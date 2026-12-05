// Setup queue of the launcher against a stub tools/setup/setup.py (no ROM): Python lookup through --requirements,
// per-game progress, verify report, failure, Cancel of the whole process tree and the saved ROM folders.
#include "launcher_backend.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>
namespace fs=std::filesystem;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
const char* stub=R"(import json,os,sys,time
a=sys.argv[1:]
if '--requirements' in a:print(json.dumps(dict(windows_64bit=True,python='3.test',ok=False,compiler=dict(version=None,validated='16.1.0'))));sys.exit(1)
if '--fighters-8x' in a:
    progress=a[a.index('--progress')+1];logs=os.path.dirname(progress)
    open(os.path.join(logs,'art-argv'),'a').write(' '.join(a)+'|')
    def put(**s):
        s.update(mode='hi-res-art');open(progress+'.partial','w').write(json.dumps(s));os.replace(progress+'.partial',progress)
    if os.path.exists(os.path.join(logs,'old-python')):
        put(step='python',state='failed',code='python_version',message='Hi-Res Art needs Python 3.12 or 3.13; this is Python 3.14. Install Python 3.13 from python.org.');sys.exit(1)
    put(step='confirm',state='running',lines=['This will fetch:','  from PyPI: numpy','  no licence for the weights'])
    if '--accept-download' not in a:print('Nothing was fetched.');put(step='confirm',state='declined',lines=['This will fetch:','  from PyPI: numpy','  no licence for the weights']);sys.exit(1)
    put(step='weights',state='running',units=dict(done=1,total=2));sys.exit(0)
game=a[a.index('--game')+1];progress=a[a.index('--progress')+1];verify='--verify-only' in a
def put(**s):
    s.update(game=game,mode='verify' if verify else 'setup',elapsed=1.5)
    open(progress+'.partial','w').write(json.dumps(s));os.replace(progress+'.partial',progress)
if game=='mk1':
    put(step='verify',state='done',report=dict(ok=True,program='ok',checks=['size','sha256'],files=[dict(name='a.rom',status='ok'),dict(name='b.rom',status='ok')]))
elif game=='mk2' and os.path.exists(os.path.join(os.path.dirname(progress),'raw')):
    put(step='accept',state='failed',message='MK2 build failed: {"passed": false, "exit_code": 1}');sys.exit(1)
elif game=='mk2':
    print('g++ -c '+os.environ['USERPROFILE']+'\\Games\\a.cpp',file=sys.stderr)
    put(step='compile',state='failed',code='compile_failed',message='The game could not be compiled with g++ 16.2.0 (tested: 16.1.0).',
        hint='Open the log for details.',detail='a.cpp:1: error: x');sys.exit(1)
else:
    put(step='compile',state='running',units=dict(done=3,total=28))
    child=__import__('subprocess').Popen([sys.executable,'-c','import time;time.sleep(120)'])
    open(os.path.join(os.path.dirname(progress),'child.pid'),'w').write(str(child.pid));time.sleep(120)
)";
template<class F> bool waitFor(F done,int seconds){
 for(auto end=std::chrono::steady_clock::now()+std::chrono::seconds(seconds);std::chrono::steady_clock::now()<end;
     std::this_thread::sleep_for(std::chrono::milliseconds(50)))if(done())return true;
 return false;
}
bool alive(DWORD pid){
 HANDLE p=OpenProcess(SYNCHRONIZE,FALSE,pid);if(!p)return false;
 const bool running=WaitForSingleObject(p,0)==WAIT_TIMEOUT;CloseHandle(p);return running;
}
int wmain(int argc,wchar_t** argv){
 try{
  check(argc==2,"test root argument");const fs::path root=argv[1];
  fs::create_directories(root/L"tools/setup");fs::create_directories(root/L"roms");
  {std::ofstream f(root/L"tools/setup/setup.py",std::ios::binary);f<<stub;}
  {
   mklauncher::Backend b(root);
   check(!b.queueSetup(0,true),"no folder: setup refused");
   check(!b.setRomFolder(0,root/L"absent"),"missing folder refused");
   for(int i=0;i<3;++i)check(b.setRomFolder(i,root/L"roms"),"folder accepted");
   check(!b.romsAcknowledged()&&!b.queueSetup(0,true)&&!b.startSetup(root/L"roms"),"no verify or build before the ROM ownership confirmation");
   check(b.acknowledgeRoms(true),"confirmation saved");
  }
  mklauncher::Backend b(root);
  check(b.setupGame(2).folder==fs::absolute(root/L"roms").lexically_normal()&&b.romsAcknowledged(),"folders and confirmation persist in setup.cfg");
  check(b.queueSetup(0,true)&&b.setupGame(0).queued,"verify queued");
  check(!b.queueSetup(0,false),"one job per game at a time");
  check(waitFor([&]{return !b.setupRunning();},60),"verify finishes");
  const auto& r=b.setupRequirements();
  check(r.checked&&r.python=="3.test"&&r.windows64&&!r.ok&&r.validated=="16.1.0"&&r.compiler.empty(),"requirements parsed before the first job");
  const auto& verified=b.setupGame(0);
  check(verified.state=="done"&&verified.mode=="verify"&&verified.verified&&verified.program=="ok","verify report done");
  check(verified.files.size()==2&&verified.files[1].first=="b.rom"&&verified.files[1].second=="ok"&&verified.checks.size()==2,"per-file report");
  {std::ofstream raw(root/L"logs/raw");}
  check(b.queueSetup(1,false)&&waitFor([&]{return !b.setupRunning();},60),"failing setup finishes");
  check(b.setupGame(1).state=="failed"&&b.setupGame(1).step=="accept"&&!b.setupGame(1).verified,"failure keeps its step");
  check(b.failureText(1)==L"The setup stopped unexpectedly."&&b.setupGame(1).code=="internal","a raw error is never shown");
  check(b.setupGame(1).detail.find("MK2 build failed")==0,"the raw error stays in the detail for the report");
  fs::remove(root/L"logs/raw");
  check(b.queueSetup(1,false)&&waitFor([&]{return !b.setupRunning();},60),"coded failure finishes");
  check(b.failureText(1)==L"The game could not be compiled with g++ 16.2.0 (tested: 16.1.0)."&&b.failureHint(1)==L"Open the log for details.",
        "setup.py sentence and hint shown");
  {const auto report=b.setupReport(1);wchar_t profile[MAX_PATH]{};GetEnvironmentVariableW(L"USERPROFILE",profile,MAX_PATH);
   check(report.find(L"[compile_failed]")!=std::wstring::npos&&report.find(L"a.cpp:1: error: x")!=std::wstring::npos,"report has code and detail");
   check(report.find(L"%USERPROFILE%\\Games\\a.cpp")!=std::wstring::npos&&report.find(profile)==std::wstring::npos,"report hides the user folder");}
  check(b.queueSetup(2,false),"long setup queued");
  check(b.queueSetup(0,false),"second job queued behind the first");
  const auto pidFile=root/L"logs/child.pid";
  check(waitFor([&]{b.setupRunning();return fs::exists(pidFile)&&b.setupGame(2).unitsTotal==28;},60),"running units read");
  check(b.setupGame(2).active&&b.setupGame(2).step=="compile"&&b.setupGame(2).unitsDone==3,"progress while running");
  DWORD child=0;{std::ifstream f(pidFile);f>>child;}check(child&&alive(child),"grandchild started");
  check(!b.launch(),"no game launch while the setup runs");
  b.cancelSetup();
  check(waitFor([&]{return !b.setupRunning();},10),"cancel stops the queue");
  check(b.setupGame(2).state=="cancelled"&&!b.setupGame(2).active,"cancelled game");
  check(b.setupGame(0).state=="cancelled"&&!b.setupGame(0).queued,"queued game cancelled too");
  check(waitFor([&]{return !alive(child);},10),"Job Object ends the whole tree");
  check(fs::exists(b.setupLog(2))&&b.setupOutput(2).empty(),"log kept, no output without a record");
  // Hi-Res Art: the describe run shows provide.py's lines and fetches nothing; CONFIRM is the consent, as an argument.
  using mklauncher::Backend;const auto argv=[&]{std::ifstream f(root/L"logs/art-argv");std::string t;std::getline(f,t);return t;};
  check(!b.prepareArt(),"no CONFIRM before the lines were shown");
  check(b.describeArt()&&waitFor([&]{return !b.setupRunning();},60),"describe run finishes");
  check(b.art().state=="declined"&&b.art().lines.size()==3&&b.art().lines[2]=="  no licence for the weights","the lines shown are the ones setup.py reported");
  check(argv().rfind("--fighters-8x --progress ",0)==0&&argv().find("setup-fighters-8x.progress.json|")!=std::string::npos&&argv().find("accept")==std::string::npos,"without CONFIRM no consent argument");
  check(b.prepareArt()&&waitFor([&]{return !b.setupRunning();},60)&&b.art().state=="done","CONFIRM runs the preparation");
  {const auto t=argv();check(t.find("|--fighters-8x --progress ")!=std::string::npos&&t.size()>18&&t.compare(t.size()-19,19," --accept-download|")==0,"CONFIRM passes the consent argument");}
  check(!b.prepareArt(),"one CONFIRM per describe");
  {std::ofstream old(root/L"logs/old-python");}
  check(b.describeArt()&&waitFor([&]{return !b.setupRunning();},60),"refused Python run finishes");
  check(b.art().state=="failed"&&b.art().code=="python_version"&&b.failureText(Backend::artJob).find(L"Install Python 3.13")!=std::wstring::npos&&!b.prepareArt(),
        "a Python without the packages is refused with what to install, and nothing is confirmed");
  check(fs::exists(b.setupLog(Backend::artJob)),"its own log");
  std::cout<<"setup queue tests passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
