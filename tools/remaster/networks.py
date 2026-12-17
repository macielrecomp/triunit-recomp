"""The two 4x super-resolution networks of the Remastered picture, run through ONNX Runtime.

Weights are the upstream Real-ESRGAN release files, which the user provides (they are not in this repository; provide.py):
`RealESRGAN_x4plus.pth` (large) and `realesr-general-x4v3.pth` (light), checked by SHA-256. A weight file is a pickle
inside a zip: it is read by an unpickler that accepts only tensors and ordered dictionaries, so no code from the file
runs. The graph is built here from the weights; float32 only (float16 moved the result by up to 3/255).

Needs numpy, onnx and onnxruntime: onnxruntime-directml uses the GPU on Windows, the macOS onnxruntime uses Core ML (Net);
the CPU alone works, about 60 times slower than DirectML.
"""
import hashlib, io, pickle, threading, zipfile
from pathlib import Path
from collections import OrderedDict
import numpy as np
from .provide import WEIGHTS
PAD = 8   # original pixels of edge repeated around a picture, so that its border is not the network's border
# One network runs at a time in a process: two sessions running at once on the DirectML device removed it (30/11/2026).
# A run costs much more than its pixels, so a sprite's two pictures go in one run; the input keeps the picture's own size
# (rounding sizes up with more edge changed the drawn poses by up to 57/255).
GPU = threading.Lock()


class _Storage:
    def __init__(self, data): self.data = data


def _tensor(storage, offset, size, *rest): return storage.data[offset:offset + int(np.prod(size, dtype=np.int64))].reshape(size).copy()


class _Loader(pickle.Unpickler):
    def __init__(self, file, archive, prefix): super().__init__(file); self.archive, self.prefix = archive, prefix
    def find_class(self, module, name):
        if (module, name) == ('collections', 'OrderedDict'): return OrderedDict
        if (module, name) == ('torch._utils', '_rebuild_tensor_v2'): return _tensor
        if (module, name) == ('torch', 'FloatStorage'): return name
        raise pickle.UnpicklingError(f'refused {module}.{name}')
    def persistent_load(self, pid):
        if pid[0] != 'storage' or pid[1] != 'FloatStorage': raise pickle.UnpicklingError('refused storage')
        return _Storage(np.frombuffer(self.archive.read(f'{self.prefix}/data/{pid[2]}'), np.float32))


def load(path, sha256=None):
    """The weight dictionary of a release file; `sha256` (hex) is checked first when given."""
    data = Path(path).read_bytes()
    if sha256 and hashlib.sha256(data).hexdigest() != sha256: raise ValueError(f'{path}: SHA-256 differs')
    archive = zipfile.ZipFile(io.BytesIO(data))
    name = next(n for n in archive.namelist() if n.endswith('/data.pkl'))
    state = _Loader(io.BytesIO(archive.read(name)), archive, name.rsplit('/', 1)[0]).load()
    return next((state[k] for k in ('params_ema', 'params') if k in state), state)


def graph(p):
    """ONNX model bytes of a weight dictionary: the residual-dense network (`conv_first...`) or the compact one (`body.N`)."""
    from onnx import helper as h, TensorProto as T, numpy_helper
    nodes, inits = [], []
    def const(value): inits.append(numpy_helper.from_array(np.asarray(value, np.float32), f'c{len(inits)}')); return inits[-1].name
    def op(kind, inputs, **attrs): nodes.append(h.make_node(kind, inputs, [f't{len(nodes)}'], **attrs)); return nodes[-1].output[0]
    def conv(x, name): return op('Conv', [x, const(p[name + '.weight']), const(p[name + '.bias'])], kernel_shape=[3, 3], pads=[1, 1, 1, 1])
    def up(x, s): return op('Resize', [x, '', const([1, 1, s, s])], mode='nearest', coordinate_transformation_mode='asymmetric', nearest_mode='floor')
    if 'conv_first.weight' in p:
        lrelu = lambda v: op('LeakyRelu', [v], alpha=.2); fifth = const(.2)
        feat = body = conv('x', 'conv_first')
        for i in range(1 + max(int(k.split('.')[1]) for k in p if k.startswith('body.'))):
            start = body
            for r in ('rdb1', 'rdb2', 'rdb3'):
                parts = [body]
                for k in range(1, 6):
                    y = conv(op('Concat', parts, axis=1) if len(parts) > 1 else parts[0], f'body.{i}.{r}.conv{k}')
                    if k < 5: parts.append(lrelu(y))
                body = op('Add', [op('Mul', [y, fifth]), body])
            body = op('Add', [op('Mul', [body, fifth]), start])
        feat = op('Add', [feat, conv(body, 'conv_body')])
        for name in ('conv_up1', 'conv_up2'): feat = lrelu(conv(up(feat, 2), name))
        out = conv(lrelu(conv(feat, 'conv_hr')), 'conv_last')
    else:
        y = 'x'
        for i in range(1 + max(int(k.split('.')[1]) for k in p)):
            y = conv(y, f'body.{i}') if f'body.{i}.bias' in p else op('PRelu', [y, const(p[f'body.{i}.weight'].reshape(-1, 1, 1))])
        out = op('Add', [op('DepthToSpace', [y], blocksize=4, mode='CRD'), up('x', 4)])
    g = h.make_graph(nodes, 'net', [h.make_tensor_value_info('x', T.FLOAT, ['n', 3, 'h', 'w'])], [h.make_tensor_value_info(out, T.FLOAT, None)], inits)
    model = h.make_model(g, opset_imports=[h.make_opsetid('', 17)]); model.ir_version = 9
    return model.SerializeToString()


# Core ML runs the graph as an ML Program on the CPU and the GPU: float32 there, within 0.003/255 of the CPU alone on an
# M4 and 5-6 times faster (the large network, a 112 x 64 pose: 1536 ms on the CPU, 319 ms). Its older NeuralNetwork format
# runs float16 on the GPU and moved the result by 5.4/255; the Neural Engine (ALL) computes in float16 when it takes a part.
COREML = ('CoreMLExecutionProvider', {'ModelFormat': 'MLProgram', 'MLComputeUnits': 'CPUAndGPU'})


def providers(available):
    """The session's providers, the GPU's first: DirectML (Windows), Core ML (macOS), then the CPU."""
    wanted = [name for name in ('DmlExecutionProvider',) if name in available]
    if not wanted and COREML[0] in available: wanted.append(COREML)
    return wanted + [name for name in ('CPUExecutionProvider',) if name in available]


class Net:
    """A network as a function: picture (h x w x 3, float32 0..1) -> 4x picture; several pictures of one size -> a list of
    them, in one run. Threads may share it (GPU)."""
    def __init__(self, params):
        import onnxruntime as ort
        options = ort.SessionOptions(); options.log_severity_level = 3
        self.session = ort.InferenceSession(graph(params), options, providers=providers(ort.get_available_providers()))
    def __call__(self, *pictures):
        x = np.stack([np.pad(p, ((PAD, PAD), (PAD, PAD), (0, 0)), mode='edge') for p in pictures]).transpose(0, 3, 1, 2).astype(np.float32)
        with GPU: y = self.session.run(None, {'x': x})[0].transpose(0, 2, 3, 1)
        out = [np.clip(v[PAD * 4:-PAD * 4, PAD * 4:-PAD * 4], 0, 1) for v in y]
        return out[0] if len(out) == 1 else out


def nets(folder):
    """(large, light) from a folder holding the two release files."""
    return tuple(Net(load(Path(folder) / name, sha)) for name, sha in (WEIGHTS['large'], WEIGHTS['light']))
