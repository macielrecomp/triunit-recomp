"""A crash that escapes the game leaves one state line, a minidump (Windows) and the replay, and still kills the process."""
import os
import sys
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from tools.quality import run as q

SOURCE=r'''#include "native/include/mk5_crash.hpp"
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
int main(int argc,char** argv) {
    mk5crash::Install("probe","music=test",[]{std::cerr<<"REPLAY_MARK\n";});
    mk5crash::tick=42;mk5crash::input=7;mk5crash::dsp_pc=9;
    const std::string mode=argv[1];
    if(mode=="fault"){volatile int* p=reinterpret_cast<volatile int*>(std::uintptr_t(argc-2));*p=1;}
    if(mode=="thread")std::thread([]{throw std::runtime_error("thread boom");}).join();
    if(mode=="terminate")std::terminate();
    try{throw std::runtime_error("caught");}catch(const std::exception&){}   // handled throws stay silent
    return 0;
}
'''


class CrashReportTests(unittest.TestCase):
    def test_escaping_failures_are_reported_once_and_still_fatal(self):
        windows=os.name=='nt'
        if windows:
            import ctypes
            ctypes.windll.kernel32.SetErrorMode(0x0002)   # no WER dialog in the children (inherited)
        with q.scratch_tree() as (scratch, cleanup):
            path=scratch/'probe.cpp';path.write_text(SOURCE)
            executable=scratch/('probe.exe' if windows else 'probe')
            env={'PATH':str(q.DEFAULT_CC.parent)+os.pathsep+os.environ['PATH']}
            build=q.command([q.DEFAULT_CC,'-std=c++17','-O2','-Wall','-Wextra','-Werror','-pthread',*(['-static'] if windows else []),
                             '-I'+str(q.ROOT),path,'-o',executable],scratch,env=env)
            self.assertTrue(build['passed'],build['stdout'])
            (scratch/'logs').mkdir()
            clean=q.command([executable,'none'],scratch,env=env,cwd=scratch,timeout=30)
            self.assertTrue(clean['passed'],clean['stdout']);self.assertNotIn('crash',clean['stdout'])
            for mode,kind,message in (('fault','exception' if windows else 'signal','code=0xc0000005' if windows else 'code=0x0000000b'),
                                      ('thread','terminate','thread boom'),('terminate','terminate','terminate without')):
                with self.subTest(mode=mode):
                    dump=scratch/'logs/probe-crash.dmp'
                    if dump.exists():dump.unlink()
                    result=q.command([executable,mode],scratch,env=env,cwd=scratch,timeout=30)
                    text=result['stdout']
                    self.assertFalse(result['passed'],text);self.assertFalse(result.get('timed_out'),text)
                    self.assertEqual(text.count('probe crash ('),1,text)
                    self.assertIn('probe crash ('+kind+')',text)
                    self.assertIn(message,text)
                    self.assertIn('tick=42 input=7 DSP PC=9; music=test',text)
                    self.assertIn('REPLAY_MARK',text)
                    if windows:
                        self.assertIn('probe crash minidump: logs\\probe-crash.dmp',text)
                        self.assertGreater(dump.stat().st_size,0)
                        if mode=='fault':self.assertIn('at probe.exe+0x',text)
        self.assertFalse(cleanup['exists_after'])


if __name__=='__main__':unittest.main()
