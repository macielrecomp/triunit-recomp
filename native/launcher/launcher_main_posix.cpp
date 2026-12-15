// The launcher's entry on Linux and macOS (launcher_main.cpp is the Windows one). Today: --prepare, the setup without a
// window for other launchers (RecompLauncher); the window comes with plan 2026-12-14 unit 7.
#include "launcher_backend.hpp"
#include "launcher_legal.hpp"
#include <algorithm>
#include <array>
#include <climits>
#include <cstdio>
#include <stdexcept>
#include <sys/file.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
namespace fs=std::filesystem;
using namespace mklauncher;
namespace {
fs::path executableFolder(){
#ifdef __APPLE__
 uint32_t size=0;_NSGetExecutablePath(nullptr,&size);std::string path(size,'\0');
 if(_NSGetExecutablePath(path.data(),&size)!=0)throw std::runtime_error("launcher executable path");
 return fs::canonical(path.c_str()).parent_path();
#else
 return fs::canonical("/proc/self/exe").parent_path();
#endif
}
void write(FILE* stream,const std::wstring& text){const auto bytes=posixwin::utf8(text.c_str(),text.size())+"\n";std::fwrite(bytes.data(),1,bytes.size(),stream);std::fflush(stream);}
// launcher_main.cpp's prepare(): the same arguments, steps, progress lines and exit codes. The single-instance check is a
// flock on build/native/launcher-profile/launcher.lock (the file stays; the lock ends with the process), not a mutex.
// shortcut: a copy of the Windows prepare() with its messages for Linux and macOS; unit 7 may share one body.
int prepare(const fs::path& root,const std::vector<std::wstring>& args){
 fs::path roms;bool confirm=false;
 for(size_t i=1;i<args.size();++i){if(args[i]==L"--roms"&&i+1<args.size())roms=args[++i];else if(args[i]==L"--confirm-roms")confirm=true;else throw std::runtime_error("unknown prepare argument");}
 if(roms.empty())throw std::runtime_error("--prepare needs --roms <folder>");
 std::wstring last;
 const auto say=[&](double done,const std::wstring& text){
  char number[16];std::snprintf(number,sizeof(number),"%.3f",std::clamp(done,0.,1.));
  const auto line=L"progress "+posixwin::wide(number,std::strlen(number))+L" "+text;if(line==last)return;last=line;write(stdout,line);};
 // A failure also goes to stderr as plain text: RecompLauncher shows the step's last words, not its progress lines.
 const auto fail=[&](int code,double done,const std::wstring& text){say(done,text);write(stderr,text);return code;};
 const auto lockPath=root/"build/native/launcher-profile/launcher.lock";fs::create_directories(lockPath.parent_path());
 const int lock=open(lockPath.c_str(),O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0644);if(lock<0)throw std::runtime_error("launcher lock");
 if(flock(lock,LOCK_EX|LOCK_NB)!=0)return fail(6,0,L"Close the TriUnit Recomp window first, then run the setup again.");
 Backend backend(root);
 if(confirm&&!backend.romsAcknowledged()&&!backend.acknowledgeRoms(true))throw std::runtime_error("ROM ownership confirmation not saved");
 if(!backend.romsAcknowledged())return fail(3,0,L"Confirm that you own the original ROM files.");
 const auto wait=[&](const auto& report){while(backend.setupRunning()){report();Sleep(250);}report();};
 say(0,L"Checking Python and the compiler");backend.checkRequirements();wait([]{});
 const auto& r=backend.setupRequirements();
 const auto python=[&]{return posixwin::wide(r.python.data(),r.python.size());};
#ifdef __APPLE__
 const wchar_t* compiler=L"no C++ compiler. In a terminal, run: xcode-select --install (README, Requirements).";
#else
 const wchar_t* compiler=L"no g++. Install it with your system's packages, for example: sudo apt install g++ (README, Requirements).";
#endif
 if(r.python.empty())return fail(5,0,backend.status()==L"Python 3 was not found on PATH."?
  L"Python 3.12 or later was not found on PATH (python3). Install it and run the setup again (README, Requirements).":
  L"The check of Python and the compiler could not run. "+backend.status());
 if(!r.pythonSupported)return fail(5,0,L"Python "+python()+L" was found; the setup needs Python 3.12 or later (README, Requirements).");
 if(r.compiler.empty())return fail(5,0,L"Python "+python()+L" was found, but "+compiler);
 std::array<fs::path,3> before;for(int i=0;i<3;++i)before[size_t(i)]=backend.setupGame(i).folder;
 for(int i=0;i<3;++i){if(!backend.setRomFolder(i,roms))return fail(2,0,L"This ROM folder can't be used.");backend.queueSetup(i,true);}
 wait([&]{say(.02,L"Checking your ROM files");});
 std::vector<int> found;
 for(int i=0;i<3;++i){if(backend.setupGame(i).state=="done")found.push_back(i);else if(!before[size_t(i)].empty())backend.setRomFolder(i,before[size_t(i)]);}
 if(found.empty())return fail(2,.05,L"No supported ROM set in this folder, in its mk1, mk2 and mk3 subfolders or in mk.zip, mk2.zip and mk3.zip there (README, Compatibility).");
 const std::array<std::pair<const char*,const wchar_t*>,8> steps{{{"verify",L"checking the ROM files"},{"stage",L"staging the ROM files"},
  {"decoder",L"building the decoder"},{"generate",L"generating the C++"},{"accept",L"checking the generated C++"},{"compile",L"compiling"},
  {"seed",L"making the factory settings"},{"install",L"installing"}}};
 std::wstring failed;   // the first game that did not build, in words
 for(size_t k=0;k<found.size();++k){
  const int i=found[k];const std::wstring title=compatibleGames[size_t(i)].title;
  if(!backend.queueSetup(i,false))throw std::runtime_error("setup not queued");
  wait([&]{
   const auto& g=backend.setupGame(i);size_t s=0;while(s<steps.size()&&g.step!=steps[s].first)++s;if(s==steps.size())s=0;
   const double part=s<5?.04*double(s):s==5?.2+.7*(g.unitsTotal?double(g.unitsDone)/g.unitsTotal:0):.9+.05*double(s-5);
   auto text=title+L": "+steps[s].second;if(s==5&&g.unitsTotal)text+=L" "+std::to_wstring(g.unitsDone)+L"/"+std::to_wstring(g.unitsTotal);
   say(.05+.95*(double(k)+part)/double(found.size()),text);});
  if(backend.setupGame(i).state!="done"){const auto why=title+L": "+backend.failureText(i);if(failed.empty())failed=why+L" "+backend.failureHint(i);say(.05+.95*double(k+1)/double(found.size()),why);}
 }
 if(!failed.empty())return fail(1,1,failed);
 say(1,L"Ready to play");return 0;
}
}

int main(int argc,char** argv){
 try{
  const auto root=executableFolder();
  std::vector<std::wstring> args;for(int i=1;i<argc;++i)args.push_back(posixwin::wide(argv[i],std::strlen(argv[i])));
  if(!args.empty()&&args[0]==L"--prepare")return prepare(root,args);
  write(stderr,L"This build of TriUnit Recomp has no window yet: run it with --prepare --roms <folder> [--confirm-roms].");return 4;
 }catch(const std::exception& e){write(stderr,L"The launcher could not start: "+posixwin::wide(e.what(),std::strlen(e.what())));return 4;}
}
