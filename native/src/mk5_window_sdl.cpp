// Mk5Window on Linux/macOS (SDL3 + SDL_GPU). Everything runs on the game's thread (SDL wants its window and events on
// one thread, the main one on macOS): Pump handles the events, Present paces the producer and draws. The swapchain is
// acquired without waiting: a frame with no free image is counted as coalesced.
// The presentation pass of mk5_window.cpp, from the same HLSL (tools/window/shaders.py builds it for SDL_GPU into
// generated/tools/game-shaders): the sampler (MK1_FILTER), the CRT presets, the ARCADE and WARM colours, brightness, the
// integer scales, the TV frame and the training overlay, over the same viewport and constants as Windows. Without those
// files the frame is blitted nearest, letterboxed, as before them.
// shortcut: ScaleFX, SMAA, CAS, the bilateral filter, a TV frame picture of the user's, HDR, the backdrop and the 8x
// pictures are not drawn yet (stages 3b-3d of the SDL_GPU port); presentation_json lists them as off.
#include "mk5_window.hpp"
#include "mk5_audio_link.hpp"
#include "mk5_audio_output.hpp"
#include "mk5_bezel.hpp"
#include "mk5_controls.hpp"
#include "mk5_crt.hpp"
#include "mk5_look23.hpp"
#include "mk5_sdl_input.hpp"
#include "mk5_timing.hpp"
#include "mk5_video.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>

// The producer's clock, in ns. Not SDL's performance counter: on Linux that is CLOCK_MONOTONIC_RAW, which under WSL2
// ran 3-9% fast against real time (and the 48 kHz device), so the game outran its audio and waited on the full queue.
static uint64_t clock_ns(){return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());}

BootDiInputs Mk5KeyboardInputs(const std::array<bool,256>& keys,BootDiInputs base){   // as mk5_window.cpp (VK_UP 0x26 ...)
    struct Mapping{unsigned key,bit;};
    constexpr Mapping map[]={{0x26,0},{0x28,1},{0x25,2},{0x27,3},{'A',4},{'S',5},{'D',6},
        {'I',8},{'K',9},{'J',10},{'L',11},{'F',12},{'G',13},{'H',14},
        {'5',16},{'6',17},{'1',18},{'2',21},{'V',25},{'B',26},{'Z',28},{'X',29}};
    for(auto m:map)if(keys[m.key])base.in01&=~(1u<<m.bit);
    return base;
}
// The keys the maps name (mk5controls, Mk5KeyboardInputs, mk3host's cabinet switches) and the window's own.
static_assert(mk5sdl::VirtualKey(SDL_SCANCODE_UP)==0x26&&mk5sdl::VirtualKey(SDL_SCANCODE_DOWN)==0x28&&mk5sdl::VirtualKey(SDL_SCANCODE_LEFT)==0x25&&
              mk5sdl::VirtualKey(SDL_SCANCODE_RIGHT)==0x27&&mk5sdl::VirtualKey(SDL_SCANCODE_A)=='A'&&mk5sdl::VirtualKey(SDL_SCANCODE_C)=='C'&&
              mk5sdl::VirtualKey(SDL_SCANCODE_X)=='X'&&mk5sdl::VirtualKey(SDL_SCANCODE_Z)=='Z'&&mk5sdl::VirtualKey(SDL_SCANCODE_I)=='I'&&
              mk5sdl::VirtualKey(SDL_SCANCODE_L)=='L'&&mk5sdl::VirtualKey(SDL_SCANCODE_1)=='1'&&mk5sdl::VirtualKey(SDL_SCANCODE_5)=='5'&&
              mk5sdl::VirtualKey(SDL_SCANCODE_9)=='9'&&mk5sdl::VirtualKey(SDL_SCANCODE_0)=='0'&&mk5sdl::VirtualKey(SDL_SCANCODE_F2)==mk5sdl::winapi::VK_F2&&
              mk5sdl::VirtualKey(SDL_SCANCODE_MINUS)==mk5sdl::winapi::VK_OEM_MINUS&&mk5sdl::VirtualKey(SDL_SCANCODE_EQUALS)==mk5sdl::winapi::VK_OEM_PLUS&&
              mk5sdl::VirtualKey(SDL_SCANCODE_BACKSPACE)==mk5sdl::winapi::VK_BACK&&mk5sdl::VirtualKey(SDL_SCANCODE_F5)==0x74&&
              mk5sdl::VirtualKey(SDL_SCANCODE_F7)==0x76&&mk5sdl::VirtualKey(SDL_SCANCODE_ESCAPE)==0x1b,"scancode -> virtual key");
namespace {
[[noreturn]] void fail(const char* what){throw std::runtime_error(std::string("MK5 SDL window: ")+what+": "+SDL_GetError());}
bool flag(const char* name,bool fallback){
    const char* v=std::getenv(name);if(!v||!*v)return fallback;
    if(std::string(v)!="0"&&std::string(v)!="1")throw std::runtime_error(std::string(name)+" must be 0 or 1");
    return *v=='1';
}
std::string env(const char* name){const char* v=std::getenv(name);return v?std::string(v):std::string();}
// The presentation settings of mk5_window.cpp (Impl::settings), read and checked as there.
struct Look {
    mk5video::Sampling filter=mk5video::Sampling::nearest;unsigned scale_mode=0,scalefx=0,cas=0,bilateral=0;
    mk5crt::Settings crt;bool bezel=true,fill=false,smaa=false,bezel_image=false;int color_mode=0,brightness=100;
    void load(){
        const auto sampling=env("MK1_FILTER");const auto& names=mk5video::sampling_names;
        const auto found=std::find(names.begin(),names.end(),sampling);
        if(!sampling.empty()&&found==names.end())throw std::runtime_error("MK1_FILTER must be nearest, linear, sharp-bilinear or bicubic");
        if(!sampling.empty())filter=mk5video::Sampling(found-names.begin());
        const auto percent=[](const char* key){
            const auto value=env(key);if(value.empty())return 0u;
            if(value.size()>3||value.find_first_not_of("0123456789")!=std::string::npos||std::stoul(value)>100)
                throw std::runtime_error(std::string(key)+" must be an integer from 0 to 100");
            return unsigned(std::stoul(value));};
        scalefx=percent("MK1_SCALEFX");cas=percent("MK1_CAS");bilateral=percent("MK1_BILATERAL");
        const auto scale=env("MK1_SCALE_MODE");
        if(!scale.empty()){
            if(scale.size()!=1||scale.front()<'0'||scale.front()>'5')throw std::runtime_error("MK1_SCALE_MODE must be an integer from 0 to 5");
            scale_mode=unsigned(scale.front()-'0');}
        crt.load(env);
        smaa=flag("MK1_SMAA",false);bezel=flag("MK1_BEZEL",true);fill=flag("MK1_FILL",false);
        const auto palette=env("MK1_COLOR");
        if(!palette.empty()&&palette!="original"&&palette!="arcade"&&palette!="warm")throw std::runtime_error("MK1_COLOR must be original, arcade or warm");
        color_mode=palette=="arcade"?1:(palette=="warm"?2:0);
        const auto light=env("MK1_BRIGHTNESS");
        if(!light.empty()&&light!="80"&&light!="90"&&light!="100"&&light!="110"&&light!="120")throw std::runtime_error("MK1_BRIGHTNESS must be 80, 90, 100, 110 or 120");
        brightness=light.empty()?100:std::stoi(light);
        bezel_image=!env("MK1_BEZEL_IMAGE").empty();
    }
    // Windows decodes Phosphor's sRGB in the shader once a pass sits before it; here only the sampler can (no chain yet).
    bool decode_phosphor()const{return crt.phosphor()&&filter!=mk5video::Sampling::nearest;}
};
// generated/tools/game-shaders (tools/window/shaders.py) above the game's executable: the release and a checkout keep
// the games under build/native or generated/<game>. MK5_GAME_SHADERS names another folder (work on the shaders).
std::filesystem::path shader_folder(){
    if(const auto named=env("MK5_GAME_SHADERS");!named.empty())return std::filesystem::u8path(named);
    const char* base=SDL_GetBasePath();std::filesystem::path at=std::filesystem::u8path(base?base:"");
    for(int up=0;up<10&&!at.empty();++up){
        const auto folder=at/"generated/tools/game-shaders";
        std::error_code error;if(std::filesystem::is_regular_file(folder/"manifest.json",error))return folder;
        const auto parent=at.parent_path();if(parent==at){break;}at=parent;
    }
    return {};
}
std::string slurp(const std::filesystem::path& path){
    std::ifstream file(path,std::ios::binary);return {std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
}
// mk5_window.cpp's bezel_area: the glass, or Phosphor's whole-line raster inside it.
mk5crt::Viewport bezel_area(const mk5bezel::Tv& tv,unsigned source_height,const mk5crt::Settings& crt){
    const float w=float(tv.right-tv.left),h=float(tv.bottom-tv.top);
    if(!crt.phosphor())return {float(tv.left),float(tv.top),w,h};
    auto area=mk5crt::phosphor_viewport(unsigned(w),unsigned(h),source_height);
    area.x+=float(tv.left);area.y+=float(tv.top);return area;
}
}
struct Mk5Window::Impl {
    unsigned across=4,down=3;bool fullscreen=true,legacy_pacing=false,running=true;
    SDL_Window* window=nullptr;SDL_GPUDevice* device=nullptr;SDL_GPUTexture* texture=nullptr;SDL_GPUTransferBuffer* upload=nullptr;
    unsigned width=0,height=0;std::string present_mode="vsync";
    mk5controls::Config controls;mutable std::array<mk5controls::Socd,2> socd{};mutable unsigned pads=0;
    std::vector<Mk5Window::StateRequest> requests;
    uint64_t frames=0,events=0,displayed=0,coalesced=0,late_frames=0;unsigned hitch_lines=0;
    uint64_t frequency=0,interval=0,next_due=0,work_from=0;unsigned ahead_low=0,ahead_late=0;bool ahead_stopped=false;
    mk5timing::Stats producer_timing,work_timing;
    mk5training::History history;std::vector<uint32_t> overlay;
    std::array<unsigned,4> viewport{};
    // The presentation pass (empty `shaders`: the nearest blit). The 7 textures of mk5crt::shader: the frame, then the
    // Remastered ones (4x stage, 8x fighters, writers, places, atlas, shadows), here 1x1 stand-ins its flags never read.
    Look look;std::filesystem::path shaders;std::string shader_error;
    SDL_GPUGraphicsPipeline *main_pipeline=nullptr,*overlay_pipeline=nullptr,*bezel_pipeline=nullptr;SDL_GPUSampler* linear=nullptr;
    SDL_GPUTexture *overlay_texture=nullptr,*bezel_texture=nullptr;std::array<SDL_GPUTexture*,6> standins{};bool standins_ready=false;
    SDL_GPUTransferBuffer *overlay_upload=nullptr,*bezel_upload=nullptr;unsigned overlay_w=0,overlay_h=0;
    mk5bezel::Tv tv;std::vector<uint32_t> bezel_pixels;bool bezel_dirty=false;
    void open(){
        if(!SDL_InitSubSystem(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD))fail("init");
        device=SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV|SDL_GPU_SHADERFORMAT_MSL|SDL_GPU_SHADERFORMAT_METALLIB,false,nullptr);
        if(!device)fail("GPU device");
        // Native pixels (Retina): Phosphor and the integer scales count them, as Windows' swap chain does without scaling.
        window=SDL_CreateWindow("TriUnit Recomp | Alt+Enter tela cheia | Esc",int(800*across*3/(down*4)),508,
                                SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY|(fullscreen?SDL_WINDOW_FULLSCREEN:0));
        if(!window||!SDL_ClaimWindowForGPUDevice(device,window))fail("window");
        if(SDL_WindowSupportsGPUPresentMode(device,window,SDL_GPU_PRESENTMODE_MAILBOX)){
            if(!SDL_SetGPUSwapchainParameters(device,window,SDL_GPU_SWAPCHAINCOMPOSITION_SDR,SDL_GPU_PRESENTMODE_MAILBOX))fail("present mode");
            present_mode="mailbox";
        }
        // Show the window and finish its fullscreen transition here, before the game's audio starts: on macOS the first
        // event pumps after it run that transition (~150 ms on this thread, the producer's), which emptied the audio
        // queue at the first frame and kept the session on the reserve an underrun restores.
        SDL_SyncWindow(window);SDL_PumpEvents();
        // The shaders (a first session compiles them: ~0.8 s on an M4, then the system's cache) and the TV frame at the
        // window's size, here too: before the audio starts.
        try{
            shaders=shader_folder();if(shaders.empty())throw std::runtime_error("generated/tools/game-shaders not found");
            make_pipelines();
            if(look.bezel){int pw=0,ph=0;SDL_GetWindowSizeInPixels(window,&pw,&ph);prepare_bezel(unsigned(std::max(1,pw)),unsigned(std::max(1,ph)));}
        }catch(const std::exception& error){release_shaded();shaders.clear();shader_error=error.what();
            for(char& ch:shader_error)if(ch=='"'||ch=='\\'||static_cast<unsigned char>(ch)<0x20)ch='\'';}   // into presentation_json as it is
    }
    SDL_GPUShader* shader(const std::string& name,SDL_GPUShaderStage stage,unsigned samplers,unsigned uniforms){
        const bool msl=!(SDL_GetGPUShaderFormats(device)&SDL_GPU_SHADERFORMAT_SPIRV);
        const auto path=shaders/(name+(msl?".msl":".spv"));const auto code=slurp(path);
        if(code.empty())throw std::runtime_error("game shader missing: "+path.u8string());
        SDL_GPUShaderCreateInfo info{};info.code=reinterpret_cast<const Uint8*>(code.data());info.code_size=code.size();
        info.entrypoint=stage==SDL_GPU_SHADERSTAGE_VERTEX?"vs":"ps";info.format=msl?SDL_GPU_SHADERFORMAT_MSL:SDL_GPU_SHADERFORMAT_SPIRV;
        info.stage=stage;info.num_samplers=samplers;info.num_uniform_buffers=uniforms;
        auto* made=SDL_CreateGPUShader(device,&info);
        if(!made)throw std::runtime_error("game shader "+name+": "+SDL_GetError());
        return made;
    }
    SDL_GPUGraphicsPipeline* pipeline(SDL_GPUShader* vs,SDL_GPUShader* ps,bool blend){
        SDL_GPUColorTargetDescription color{};color.format=SDL_GetGPUSwapchainTextureFormat(device,window);
        if(blend){auto& b=color.blend_state;b.enable_blend=true;b.color_blend_op=b.alpha_blend_op=SDL_GPU_BLENDOP_ADD;
            b.src_color_blendfactor=b.src_alpha_blendfactor=SDL_GPU_BLENDFACTOR_SRC_ALPHA;
            b.dst_color_blendfactor=b.dst_alpha_blendfactor=SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;}
        SDL_GPUGraphicsPipelineCreateInfo state{};state.vertex_shader=vs;state.fragment_shader=ps;
        state.primitive_type=SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;state.rasterizer_state.fill_mode=SDL_GPU_FILLMODE_FILL;
        state.rasterizer_state.cull_mode=SDL_GPU_CULLMODE_NONE;state.target_info.color_target_descriptions=&color;state.target_info.num_color_targets=1;
        auto* made=SDL_CreateGPUGraphicsPipeline(device,&state);
        if(!made)throw std::runtime_error(std::string("game pipeline: ")+SDL_GetError());
        return made;
    }
    // The session's variant: its CRT mode, sampler and ARCADE in SDR, the defines mk5_window.cpp compiles it with.
    void make_pipelines(){
        const std::string variant="crt-m"+std::to_string(int(look.crt.mode))+"-s"+std::to_string(int(look.filter))+"-a"+(look.color_mode==1?"1":"0")+".fragment";
        SDL_GPUShader* vs=shader("crt.vertex",SDL_GPU_SHADERSTAGE_VERTEX,0,0);
        SDL_GPUShader *ps=nullptr,*over=nullptr,*frame=nullptr;
        try{
            ps=shader(variant,SDL_GPU_SHADERSTAGE_FRAGMENT,7,1);over=shader("overlay.fragment",SDL_GPU_SHADERSTAGE_FRAGMENT,1,1);
            frame=shader("bezel.fragment",SDL_GPU_SHADERSTAGE_FRAGMENT,1,0);
            main_pipeline=pipeline(vs,ps,false);overlay_pipeline=pipeline(vs,over,true);bezel_pipeline=pipeline(vs,frame,false);
        }catch(...){for(auto* s:{vs,ps,over,frame}){if(s)SDL_ReleaseGPUShader(device,s);}throw;}
        for(auto* s:{vs,ps,over,frame})SDL_ReleaseGPUShader(device,s);
        SDL_GPUSamplerCreateInfo s{};s.min_filter=s.mag_filter=SDL_GPU_FILTER_LINEAR;s.mipmap_mode=SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        s.address_mode_u=s.address_mode_v=s.address_mode_w=SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        linear=SDL_CreateGPUSampler(device,&s);if(!linear)throw std::runtime_error(std::string("game sampler: ")+SDL_GetError());
        constexpr std::array<SDL_GPUTextureFormat,6> formats{SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,
            SDL_GPU_TEXTUREFORMAT_R32_UINT,SDL_GPU_TEXTUREFORMAT_R32G32B32A32_INT,SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM};
        for(size_t i=0;i<formats.size();++i)standins[i]=texture_of(formats[i],1,1,"stand-in");
    }
    SDL_GPUTexture* texture_of(SDL_GPUTextureFormat format,unsigned w,unsigned h,const char* what){
        SDL_GPUTextureCreateInfo t{};t.type=SDL_GPU_TEXTURETYPE_2D;t.format=format;t.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER;
        t.width=w;t.height=h;t.layer_count_or_depth=1;t.num_levels=1;
        auto* made=SDL_CreateGPUTexture(device,&t);if(!made)throw std::runtime_error(std::string("game texture (")+what+"): "+SDL_GetError());
        return made;
    }
    SDL_GPUTransferBuffer* upload_of(size_t bytes){
        SDL_GPUTransferBufferCreateInfo b{};b.usage=SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;b.size=Uint32(bytes);
        auto* made=SDL_CreateGPUTransferBuffer(device,&b);if(!made){fail("upload buffer");}return made;
    }
    // The TV frame at the output size, drawn in code (mk5_bezel.hpp) on every core, as mk5_window.cpp's load_bezel.
    // shortcut: the user's own frame (MK1_BEZEL_IMAGE, a PNG) needs a PNG reader off Windows; the built-in one shows.
    void prepare_bezel(unsigned w,unsigned h){
        tv=mk5bezel::tv_layout(int(w),int(h));bezel_pixels.assign(size_t(w)*h,0);
        const int workers=int(std::max(1u,std::thread::hardware_concurrency()));std::vector<std::thread> threads;
        for(int k=0;k<workers;++k)threads.emplace_back([&,k]{
            for(int y=k;y<tv.height;y+=workers)for(int x=0;x<tv.width;++x)bezel_pixels[size_t(y)*w+size_t(x)]=mk5bezel::tv_pixel(tv,x,y);});
        for(auto& thread:threads)thread.join();
        if(bezel_texture)SDL_ReleaseGPUTexture(device,bezel_texture);
        if(bezel_upload)SDL_ReleaseGPUTransferBuffer(device,bezel_upload);
        bezel_texture=texture_of(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,w,h,"TV frame");bezel_upload=upload_of(bezel_pixels.size()*4);
        void* mapped=SDL_MapGPUTransferBuffer(device,bezel_upload,false);if(!mapped)fail("map");
        std::memcpy(mapped,bezel_pixels.data(),bezel_pixels.size()*4);SDL_UnmapGPUTransferBuffer(device,bezel_upload);bezel_dirty=true;
    }
    void release_shaded(){
        if(!device)return;
        for(auto* p:{main_pipeline,overlay_pipeline,bezel_pipeline})if(p)SDL_ReleaseGPUGraphicsPipeline(device,p);
        main_pipeline=overlay_pipeline=bezel_pipeline=nullptr;
        if(linear){SDL_ReleaseGPUSampler(device,linear);linear=nullptr;}
        for(auto*& t:standins){if(t){SDL_ReleaseGPUTexture(device,t);t=nullptr;}}
        for(auto** t:{&overlay_texture,&bezel_texture}){if(*t)SDL_ReleaseGPUTexture(device,*t);*t=nullptr;}
        for(auto** b:{&overlay_upload,&bezel_upload}){if(*b)SDL_ReleaseGPUTransferBuffer(device,*b);*b=nullptr;}
    }
    ~Impl(){
        if(device){release_shaded();if(texture)SDL_ReleaseGPUTexture(device,texture);if(upload)SDL_ReleaseGPUTransferBuffer(device,upload);
            if(window)SDL_ReleaseWindowFromGPUDevice(device,window);}
        if(window)SDL_DestroyWindow(window);
        if(device)SDL_DestroyGPUDevice(device);
        SDL_QuitSubSystem(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD);
    }
    void pump(){
        for(SDL_Event e;SDL_PollEvent(&e);){
            switch(e.type){
            case SDL_EVENT_QUIT:case SDL_EVENT_WINDOW_CLOSE_REQUESTED:running=false;break;
            case SDL_EVENT_WINDOW_FOCUS_LOST:++events;break;   // Keys() reads nothing without the focus
            case SDL_EVENT_GAMEPAD_ADDED:SDL_OpenGamepad(e.gdevice.which);break;
            case SDL_EVENT_GAMEPAD_REMOVED:if(SDL_Gamepad* g=SDL_GetGamepadFromID(e.gdevice.which))SDL_CloseGamepad(g);break;
            case SDL_EVENT_KEY_DOWN:case SDL_EVENT_KEY_UP:{
                if(e.key.repeat)break;
                const bool pressed=e.type==SDL_EVENT_KEY_DOWN;const auto s=e.key.scancode;
                if(pressed&&s==SDL_SCANCODE_ESCAPE){running=false;break;}
                if(s==SDL_SCANCODE_F5||s==SDL_SCANCODE_F7){   // F5 saves, F7 loads (the requests wait for a state boundary)
                    if(pressed&&requests.size()<16)requests.push_back(s==SDL_SCANCODE_F5?StateRequest::Save:StateRequest::Load);
                    break;}
                if(pressed&&s==SDL_SCANCODE_RETURN&&(e.key.mod&SDL_KMOD_ALT)){
                    SDL_SetWindowFullscreen(window,!(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN));break;}
                ++events;break;
            }
            default:break;
            }
        }
    }
    // The frame's texture: BGRA bytes are the 0xAARRGGBB words as they are. Phosphor read without a pass before it takes
    // its sRGB decode from the texture's format, as mk5_window.cpp's sRGB view.
    void frame_texture(unsigned w,unsigned h){
        if(w==width&&h==height&&texture)return;
        if(texture)SDL_ReleaseGPUTexture(device,texture);
        if(upload)SDL_ReleaseGPUTransferBuffer(device,upload);
        texture=nullptr;upload=nullptr;
        const bool srgb=look.crt.phosphor()&&!look.decode_phosphor();
        texture=texture_of(srgb?SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB:SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,w,h,"frame");
        upload=upload_of(size_t(w)*h*4);width=w;height=h;
    }
    static void copy_to(SDL_GPUCopyPass* copy,SDL_GPUTransferBuffer* from,SDL_GPUTexture* to,unsigned w,unsigned h,bool cycle){
        SDL_GPUTextureTransferInfo source{};source.transfer_buffer=from;
        SDL_GPUTextureRegion region{};region.texture=to;region.w=w;region.h=h;region.d=1;
        SDL_UploadToGPUTexture(copy,&source,&region,cycle);
    }
    // mk5_window.cpp's draw for an SDR frame without the chain passes: the presentation pass over the game area, the
    // training overlay over it, then the TV frame (its rounded glass corners cover the picture's).
    void draw_shaded(const std::vector<uint32_t>& pixels,unsigned w,unsigned h){
        frame_texture(w,h);
        void* mapped=SDL_MapGPUTransferBuffer(device,upload,true);if(!mapped)fail("map");
        std::memcpy(mapped,pixels.data(),pixels.size()*4);SDL_UnmapGPUTransferBuffer(device,upload);
        const bool over=overlay.size()==pixels.size();
        if(over){
            if(overlay_w!=w||overlay_h!=h){
                if(overlay_texture)SDL_ReleaseGPUTexture(device,overlay_texture);
                if(overlay_upload)SDL_ReleaseGPUTransferBuffer(device,overlay_upload);
                overlay_texture=nullptr;overlay_upload=nullptr;
                overlay_texture=texture_of(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,w,h,"overlay");overlay_upload=upload_of(size_t(w)*h*4);
                overlay_w=w;overlay_h=h;
            }
            void* o=SDL_MapGPUTransferBuffer(device,overlay_upload,true);if(!o)fail("map");
            std::memcpy(o,overlay.data(),overlay.size()*4);SDL_UnmapGPUTransferBuffer(device,overlay_upload);
        }
        SDL_GPUCommandBuffer* cmd=SDL_AcquireGPUCommandBuffer(device);if(!cmd)fail("command buffer");
        SDL_GPUTexture* target=nullptr;Uint32 tw=0,th=0;
        if(!SDL_AcquireGPUSwapchainTexture(cmd,window,&target,&tw,&th))fail("swapchain");
        const bool wide=across*3!=down*4,framed=look.bezel&&!wide;   // the TV frame's glass is 4:3
        if(target&&tw&&th&&framed&&(int(tw)!=tv.width||int(th)!=tv.height))prepare_bezel(tw,th);
        SDL_GPUCopyPass* copy=SDL_BeginGPUCopyPass(cmd);
        copy_to(copy,upload,texture,w,h,true);
        if(over)copy_to(copy,overlay_upload,overlay_texture,w,h,true);
        if(framed&&bezel_dirty){copy_to(copy,bezel_upload,bezel_texture,unsigned(tv.width),unsigned(tv.height),false);bezel_dirty=false;}
        if(!standins_ready){   // zeros once: the flags keep them unread, a defined content all the same
            auto* zeros=upload_of(16);void* z=SDL_MapGPUTransferBuffer(device,zeros,false);if(!z)fail("map");
            std::memset(z,0,16);SDL_UnmapGPUTransferBuffer(device,zeros);
            for(auto* t:standins)copy_to(copy,zeros,t,1,1,false);
            SDL_ReleaseGPUTransferBuffer(device,zeros);standins_ready=true;
        }
        SDL_EndGPUCopyPass(copy);
        if(!target||!tw||!th){++coalesced;if(!SDL_SubmitGPUCommandBuffer(cmd)){fail("submit");}return;}
        // mk5_window.cpp's game area: a whole-line height under a CRT (not for a wide frame), Phosphor's raster, the glass
        // with a TV frame, then the integer scale; MK1_FILL stretches a wide frame over the surface.
        auto area=look.crt.phosphor()?mk5crt::phosphor_viewport(tw,th,h,across,down)
                                     :mk5crt::viewport(tw,th,h,look.crt.enabled()&&!wide,across,down);
        mk5crt::Viewport bounds{0,0,float(tw),float(th)};
        if(framed){area=bezel_area(tv,h,look.crt);bounds=area;}
        area=mk5video::scaled_viewport(bounds,area,w,h,wide?0:look.scale_mode,across,down);
        if(wide&&look.fill&&!look.crt.phosphor())area=bounds;
        viewport={unsigned(area.x),unsigned(area.y),unsigned(area.width),unsigned(area.height)};
        const auto& c=look.crt;
        const float settings[32]={float(h),0,float(w),0,c.scanline_strength,c.beam_min,c.beam_max,c.mask_strength,
            c.mask_scale,c.horizontal_blend,c.halation,c.gamma_in,c.gamma_out,c.gain,c.curvature,area.height/float(h),
            c.horizontal_sharpness,float(look.color_mode),float(look.brightness)/100,0,area.x,area.y,area.width,area.height,
            float(look.decode_phosphor()),0,0,0,0,0,0,0};
        SDL_PushGPUFragmentUniformData(cmd,0,settings,sizeof settings);
        SDL_GPUColorTargetInfo color{};color.texture=target;color.load_op=SDL_GPU_LOADOP_CLEAR;color.store_op=SDL_GPU_STOREOP_STORE;
        color.clear_color={0,0,0,1};
        SDL_GPURenderPass* pass=SDL_BeginGPURenderPass(cmd,&color,1,nullptr);
        const SDL_GPUViewport game{area.x,area.y,area.width,area.height,0,1};SDL_SetGPUViewport(pass,&game);
        const SDL_Rect whole{0,0,int(tw),int(th)};SDL_SetGPUScissor(pass,&whole);
        SDL_BindGPUGraphicsPipeline(pass,main_pipeline);
        const std::array<SDL_GPUTextureSamplerBinding,7> bound{{{texture,linear},{standins[0],linear},{standins[1],linear},
            {standins[2],linear},{standins[3],linear},{standins[4],linear},{standins[5],linear}}};
        SDL_BindGPUFragmentSamplers(pass,0,bound.data(),Uint32(bound.size()));
        SDL_DrawGPUPrimitives(pass,3,1,0,0);
        if(over){
            SDL_BindGPUGraphicsPipeline(pass,overlay_pipeline);
            const SDL_GPUTextureSamplerBinding drawn{overlay_texture,linear};SDL_BindGPUFragmentSamplers(pass,0,&drawn,1);
            SDL_DrawGPUPrimitives(pass,3,1,0,0);
        }
        if(framed){
            const SDL_GPUViewport full{0,0,float(tw),float(th),0,1};SDL_SetGPUViewport(pass,&full);
            SDL_BindGPUGraphicsPipeline(pass,bezel_pipeline);
            const SDL_GPUTextureSamplerBinding art{bezel_texture,linear};SDL_BindGPUFragmentSamplers(pass,0,&art,1);
            SDL_DrawGPUPrimitives(pass,3,1,0,0);
        }
        SDL_EndGPURenderPass(pass);++displayed;
        if(!SDL_SubmitGPUCommandBuffer(cmd))fail("submit");
    }
    void draw(const std::vector<uint32_t>& pixels,unsigned w,unsigned h){
        if(main_pipeline){draw_shaded(pixels,w,h);return;}
        if(w!=width||h!=height){
            if(texture)SDL_ReleaseGPUTexture(device,texture);
            if(upload)SDL_ReleaseGPUTransferBuffer(device,upload);
            SDL_GPUTextureCreateInfo ti{};ti.type=SDL_GPU_TEXTURETYPE_2D;ti.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
            ti.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER;ti.width=w;ti.height=h;ti.layer_count_or_depth=1;ti.num_levels=1;
            texture=SDL_CreateGPUTexture(device,&ti);
            SDL_GPUTransferBufferCreateInfo bi{};bi.usage=SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;bi.size=w*h*4;
            upload=SDL_CreateGPUTransferBuffer(device,&bi);
            if(!texture||!upload)fail("frame resources");
            width=w;height=h;
        }
        // R8G8B8A8 bytes from 0xAARRGGBB words, opaque; the training overlay (mk5_training.hpp) wins where it is drawn.
        auto* out=static_cast<uint32_t*>(SDL_MapGPUTransferBuffer(device,upload,true));if(!out)fail("map");
        const bool over=overlay.size()==pixels.size();
        for(size_t i=0;i<pixels.size();++i){const uint32_t v=over&&(overlay[i]>>24)?overlay[i]:pixels[i];
            out[i]=0xff000000u|(v&0xff00u)|((v>>16)&0xffu)|((v&0xffu)<<16);}
        SDL_UnmapGPUTransferBuffer(device,upload);
        SDL_GPUCommandBuffer* cmd=SDL_AcquireGPUCommandBuffer(device);if(!cmd)fail("command buffer");
        SDL_GPUCopyPass* copy=SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTextureTransferInfo from{};from.transfer_buffer=upload;
        SDL_GPUTextureRegion to{};to.texture=texture;to.w=w;to.h=h;to.d=1;
        SDL_UploadToGPUTexture(copy,&from,&to,true);SDL_EndGPUCopyPass(copy);
        SDL_GPUTexture* target=nullptr;Uint32 tw=0,th=0;
        if(!SDL_AcquireGPUSwapchainTexture(cmd,window,&target,&tw,&th))fail("swapchain");
        if(target&&tw&&th){
            // The largest rectangle of the physical aspect, centred; the rest cleared black.
            unsigned vw=tw,vh=unsigned(uint64_t(tw)*down/across);
            if(vh>th){vh=th;vw=unsigned(uint64_t(th)*across/down);}
            viewport={(tw-vw)/2,(th-vh)/2,vw,vh};
            SDL_GPUBlitInfo blit{};blit.source.texture=texture;blit.source.w=w;blit.source.h=h;
            blit.destination.texture=target;blit.destination.x=viewport[0];blit.destination.y=viewport[1];
            blit.destination.w=vw;blit.destination.h=vh;blit.load_op=SDL_GPU_LOADOP_CLEAR;blit.clear_color={0,0,0,1};
            blit.filter=SDL_GPU_FILTER_NEAREST;SDL_BlitGPUTexture(cmd,&blit);++displayed;
        }else ++coalesced;
        if(!SDL_SubmitGPUCommandBuffer(cmd))fail("submit");
    }
    void present(const std::vector<uint32_t>& pixels,unsigned w,unsigned h,const std::vector<uint32_t>& backdrop,
                 const std::vector<mk5training::Box>& boxes){
        if(!running)return;
        if(!w||!h||pixels.size()!=size_t(w)*h)throw std::runtime_error("MK5 window requires complete RGB frame");
        if(!backdrop.empty()&&backdrop.size()!=pixels.size())throw std::runtime_error("MK5 window requires complete backdrop frame");
        const uint64_t entry=clock_ns(),audio=uint64_t(std::max<int64_t>(0,mk5audio::push_ticks.exchange(0)));
        if(work_from&&frames>=60){work_timing.duration(entry-work_from,frequency);late_frames+=next_due&&entry>next_due;
            // A frame over 25 ms, as mk5_window.cpp records it: work since the last present and, of it, the wait in the
            // audio sink (a full queue). The other sections (issue #28) are not measured here yet.
            if(hitch_lines<200&&entry-work_from>25000000ull){++hitch_lines;
                std::fprintf(stderr,"{\"hitch_frame\":%llu,\"work_ms\":%.2f,\"audio\":%.2f}\n",static_cast<unsigned long long>(frames),
                             double(entry-work_from)/1e6,double(audio)/1e6);}}
        if(!(legacy_pacing&&mk5audio::GameAudioUsesOutputClock())){
            // The native raster clock and the run-ahead guard of mk5_window.cpp's present_frame, in clock_ns.
            uint64_t now=clock_ns();
            if(controls.runAhead&&!ahead_stopped&&frames>=60){
                const int reserve=mk5audio::output_reserve_percent;
                ahead_late=next_due>now?0:ahead_late+1;
                ahead_low=reserve>=0&&reserve<50?ahead_low+1:0;
                ahead_stopped=ahead_low>=8||(ahead_late>=4&&reserve>=0&&reserve<75);
            }
            if(next_due>now){std::this_thread::sleep_until(std::chrono::steady_clock::time_point(std::chrono::nanoseconds(next_due)));now=clock_ns();}
            const bool output_clock=mk5audio::GameAudioUsesOutputClock();const int reserve=mk5audio::output_reserve_percent;
            next_due=mk5timing::ProducerDeadline(next_due,now,mk5timing::ProducerInterval(interval,output_clock,reserve),output_clock,reserve>=100);
        }
        if(controls.training){for(unsigned p=0;p<2;++p)history.Push(p,mk5training::held[p]);mk5training::Draw(overlay,w,h,history,boxes);}
        else overlay.clear();
        draw(pixels,w,h);
        const uint64_t stamp=clock_ns();if(frames>=60)producer_timing.observe(stamp,frequency);
        work_from=stamp;++frames;
    }
};
Mk5Window::Mk5Window(bool,unsigned across,unsigned down):impl(std::make_unique<Impl>()){
    impl->across=across;impl->down=down;
    impl->fullscreen=flag("MK1_FULLSCREEN",true);impl->legacy_pacing=flag("MK1_DIAGNOSTIC_LEGACY_PACING",false);
    if(const char* text=std::getenv("MK1_CONTROLS");text&&*text&&(std::string(text).size()>=4096||!mk5controls::parse(text,impl->controls)))
        throw std::runtime_error("MK1_CONTROLS is invalid");
    impl->frequency=1000000000ull;impl->interval=(impl->frequency*146234+4000000)/8000000;
    impl->look.load();
    mk5look23::emissive_wanted=false;   // the emissive masks feed the HDR pass alone (mk5_window.cpp): none here
    impl->open();
}
Mk5Window::~Mk5Window()=default;
bool Mk5Window::Pump(){impl->pump();return impl->running;}
void Mk5Window::Mark(Section){}
std::vector<Mk5Window::StateRequest> Mk5Window::TakeStateRequests(){return std::exchange(impl->requests,{});}
BootDiInputs Mk5Window::Inputs(BootDiInputs base)const{
    const auto keys=mk5sdl::Keys();const auto& c=impl->controls;
    std::array<uint32_t,2> held{{mk5controls::from_keys(c,0,keys),mk5controls::from_keys(c,1,keys)}};
    const auto pads=mk5sdl::Pads();impl->pads=unsigned(pads.size());
    for(unsigned p=0;p<2&&p<pads.size();++p)held[p]|=mk5controls::from_pad(c,p,pads[p].buttons,pads[p].directions);
    for(unsigned p=0;p<2;++p){held[p]=mk5controls::clean(held[p],c.socd,impl->socd[p]);mk5training::held[p]=held[p];}
    base.in01=mk5controls::shared(held[0],held[1],base.in01,true);
    return base;
}
bool Mk5Window::RunAhead()const{return impl->controls.runAhead&&!impl->ahead_stopped;}
bool Mk5Window::Training()const{return impl->controls.training;}
void Mk5Window::Present(const std::vector<uint32_t>& pixels,unsigned width,unsigned height,const std::vector<uint32_t>& backdrop,
                        const mk5presentation::FighterFrame&,const std::vector<mk5training::Box>& boxes,const mk5draw::Frame&,
                        const std::vector<uint8_t>&){impl->present(pixels,width,height,backdrop,boxes);}
// Nothing is swapped: the caller's buffers keep this frame, which the contract allows (no frame's content to read).
void Mk5Window::PresentSwap(std::vector<uint32_t>& pixels,unsigned width,unsigned height,std::vector<uint32_t>& backdrop,
                            mk5presentation::FighterFrame&,const std::vector<mk5training::Box>& boxes,mk5draw::Frame&,
                            std::vector<uint8_t>*){impl->present(pixels,width,height,backdrop,boxes);}
void Mk5Window::Frontier(uint32_t pc){
    char title[128];std::snprintf(title,sizeof title,"TriUnit Recomp | fronteira 0x%08x | Esc para fechar",unsigned(pc));
    SDL_SetWindowTitle(impl->window,title);
}
uint64_t Mk5Window::frames()const{return impl->frames;}
uint64_t Mk5Window::input_events()const{return impl->events;}
bool Mk5Window::GraphicsValidationEnabled()const{return false;}
std::string Mk5Window::presentation_json(bool)const{
    const auto& i=*impl;std::ostringstream s;
    s<<"{\"renderer\":\"SDL_GPU-"<<SDL_GetGPUDeviceDriver(i.device)<<"\",\"video_driver\":\""<<SDL_GetCurrentVideoDriver()<<"\""
     <<",\"present_mode\":\""<<i.present_mode<<"\",\"fullscreen_start\":"<<(i.fullscreen?"true":"false")
     <<",\"gamepads_connected\":"<<i.pads<<",\"native_frame_ms\":18.27925"
     <<",\"run_ahead\":\""<<(!i.controls.runAhead?"off":i.ahead_stopped?"stopped":"on")<<"\""
     <<",\"audio_reserve_percent\":"<<mk5audio::output_reserve_percent.load()
     <<",\"producer_intervals\":"<<i.producer_timing.json()<<",\"producer_work_ms\":"<<i.work_timing.json()<<",\"late_frames\":"<<i.late_frames<<",\"hitch_lines\":"<<i.hitch_lines
     <<",\"submitted_frames\":"<<i.frames<<",\"displayed_frames\":"<<i.displayed<<",\"coalesced_host_frames\":"<<i.coalesced
     <<",\"shaders\":\""<<(i.main_pipeline?"game-shaders":"none")<<"\""
     <<",\"filter\":\""<<(i.main_pipeline?mk5video::sampling_names[size_t(i.look.filter)]:std::string_view("nearest"))<<"\""
     <<",\"scale_mode\":"<<(i.main_pipeline?i.look.scale_mode:0)<<",\"color_mode\":"<<(i.main_pipeline?i.look.color_mode:0)
     <<",\"brightness\":"<<(i.main_pipeline?i.look.brightness:100)<<",\"bezel\":"<<(i.main_pipeline&&i.look.bezel&&i.across*3==i.down*4?"true":"false")
     <<","<<(i.main_pipeline?i.look.crt:mk5crt::Settings{}).json(false)
     <<",\"source_width\":"<<i.width<<",\"source_height\":"<<i.height
     <<",\"viewport_x\":"<<i.viewport[0]<<",\"viewport_y\":"<<i.viewport[1]<<",\"viewport_width\":"<<i.viewport[2]<<",\"viewport_height\":"<<i.viewport[3]
     <<",\"physical_aspect\":\""<<(i.across*3==i.down*4?"4:3":"wide")<<"\""
     <<",\"off\":[\"backdrop\",\"fighters_8x\",\"scenery_8x\""<<(i.main_pipeline?"":",\"crt\",\"bezel\"")
     <<",\"scalefx\",\"smaa\",\"cas\",\"bilateral\",\"hdr\",\"high_refresh\",\"emissive\",\"graphics_validation\",\"work_sections\""
     <<(i.main_pipeline&&i.look.bezel_image?",\"bezel_image\"":"")<<"]"
     <<",\"off_reason\":\""<<(i.main_pipeline?std::string("stage 3a of the SDL_GPU port: the chain passes, the Remastered pictures and HDR come later")
                                            :"no game shaders: "+i.shader_error)<<"\"}";
    return s.str();
}
