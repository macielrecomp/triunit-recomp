#pragma once
// Linux and macOS: the Win32 subset that launcher_backend.cpp and launcher_operator.cpp call, written over POSIX, so their
// Windows text stays as it is (plan 2026-12-14, unit 6). A HANDLE is a heap object: an open file, a process or a "job".
// A job is the process group of the setup run (posix_spawn puts each child in a group of its own): TerminateJobObject
// and closing a kill-on-close job end the whole group, as the kill-on-close Job Object does on Windows.
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <cstddef>
#include <cwchar>
#include <string>
#include <vector>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <wctype.h>
extern char** environ;

using DWORD=uint32_t;using UINT=unsigned;using BOOL=int;using ULONGLONG=unsigned long long;
using LPARAM=intptr_t;using WPARAM=uintptr_t;using HANDLE=void*;
using HWND=void*;   // the launcher's SDL_Window; no game window is looked for (Backend::inspectGame signals the game)
struct POINT{long x,y;};
#define INVALID_HANDLE_VALUE (reinterpret_cast<HANDLE>(intptr_t(-1)))
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif
constexpr DWORD ERROR_SUCCESS=0,ERROR_FILE_NOT_FOUND=2,ERROR_PATH_NOT_FOUND=3,ERROR_ACCESS_DENIED=5,ERROR_INVALID_DATA=13,
 ERROR_GEN_FAILURE=31,ERROR_FILE_EXISTS=80,ERROR_CANCELLED=1223,STILL_ACTIVE=259,WAIT_OBJECT_0=0,WAIT_TIMEOUT=258,
 INVALID_FILE_ATTRIBUTES=0xffffffffu,FILE_ATTRIBUTE_DIRECTORY=0x10,FILE_ATTRIBUTE_NORMAL=0x80,FILE_ATTRIBUTE_REPARSE_POINT=0x400,
 GENERIC_READ=0x80000000u,GENERIC_WRITE=0x40000000u,FILE_SHARE_READ=1,FILE_SHARE_WRITE=2,FILE_SHARE_DELETE=4,
 CREATE_NEW=1,CREATE_ALWAYS=2,OPEN_EXISTING=3,MOVEFILE_REPLACE_EXISTING=1,MOVEFILE_WRITE_THROUGH=8,
 CREATE_SUSPENDED=4,CREATE_UNICODE_ENVIRONMENT=0x400,CREATE_NO_WINDOW=0x08000000,STARTF_USESHOWWINDOW=1,STARTF_USESTDHANDLES=0x100,
 JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE=0x2000,CP_UTF8=65001,MAX_PATH=260;
constexpr unsigned short SW_HIDE=0;
enum JOBOBJECTINFOCLASS{JobObjectExtendedLimitInformation=9};
struct SECURITY_ATTRIBUTES{DWORD nLength;void* lpSecurityDescriptor;BOOL bInheritHandle;};
struct STARTUPINFOW{DWORD cb;DWORD dwFlags;unsigned short wShowWindow;HANDLE hStdInput,hStdOutput,hStdError;};
struct PROCESS_INFORMATION{HANDLE hProcess,hThread;DWORD dwProcessId,dwThreadId;};
struct JOBOBJECT_EXTENDED_LIMIT_INFORMATION{struct{DWORD LimitFlags;}BasicLimitInformation;};

namespace posixwin {
struct Object{enum Kind{file,process,thread,job}kind;int fd=-1;pid_t pid=0;bool exited=false,killOnClose=false;DWORD code=STILL_ACTIVE;};
inline DWORD& lastError(){static thread_local DWORD error=0;return error;}
inline void failed(){lastError()=errno==ENOENT?ERROR_FILE_NOT_FOUND:errno==ENOTDIR?ERROR_PATH_NOT_FOUND:
 errno==EACCES||errno==EPERM?ERROR_ACCESS_DENIED:errno==EEXIST?ERROR_FILE_EXISTS:ERROR_GEN_FAILURE;}
inline Object* object(HANDLE h){return h&&h!=INVALID_HANDLE_VALUE?static_cast<Object*>(h):nullptr;}
inline std::string utf8(const wchar_t* s,size_t n){
 std::string out;
 for(size_t i=0;i<n;++i){const auto c=uint32_t(s[i]);
  if(c<0x80)out+=char(c);
  else if(c<0x800){out+=char(0xc0|c>>6);out+=char(0x80|(c&0x3f));}
  else if(c<0x10000){out+=char(0xe0|c>>12);out+=char(0x80|(c>>6&0x3f));out+=char(0x80|(c&0x3f));}
  else{out+=char(0xf0|c>>18);out+=char(0x80|(c>>12&0x3f));out+=char(0x80|(c>>6&0x3f));out+=char(0x80|(c&0x3f));}}
 return out;
}
inline std::string utf8(const wchar_t* s){return utf8(s,wcslen(s));}
inline std::wstring wide(const char* s,size_t n){   // invalid bytes become U+FFFD
 std::wstring out;
 for(size_t i=0;i<n;){const auto b=uint8_t(s[i]);const size_t len=b<0x80?1:(b>>5)==6?2:(b>>4)==14?3:(b>>3)==30?4:0;
  uint32_t c=len==1?b:len==2?b&0x1f:len==3?b&0x0f:b&0x07;bool ok=len&&i+len<=n;
  for(size_t k=1;ok&&k<len;++k){const auto x=uint8_t(s[i+k]);ok=(x&0xc0)==0x80;c=c<<6|(x&0x3f);}
  out+=ok?wchar_t(c):wchar_t(0xfffd);i+=ok?len:1;}
 return out;
}
// Linux/macOS entry of a wmain program (the tests): UTF-8 arguments, widened.
inline int wideMain(int argc,char** argv,int(*entry)(int,wchar_t**)){
 std::vector<std::wstring> w;for(int n=0;n<argc;++n)w.push_back(wide(argv[n],strlen(argv[n])));
 std::vector<wchar_t*> a;for(auto& s:w)a.push_back(s.data());a.push_back(nullptr);return entry(argc,a.data());
}
// A path or program name as the Windows text passes it: fs::path::c_str() (char here), a wide literal or nullptr.
struct Text{std::string value;bool set=false;Text(std::nullptr_t){}Text(const char* p):value(p?p:""),set(p){}Text(const wchar_t* p):value(p?utf8(p):""),set(p){}};
// The command line as CommandLineToArgvW splits it: the inverse of launcher_backend.cpp's quote().
inline std::vector<std::string> arguments(const wchar_t* line){
 std::vector<std::string> out;std::wstring arg;bool any=false,quoted=false;size_t slashes=0;
 for(const wchar_t* p=line;;++p){const wchar_t c=*p;
  if(c==L'\\'){++slashes;any=true;continue;}
  if(c==L'"'){arg.append(slashes/2,L'\\');if(slashes%2)arg+=L'"';else quoted=!quoted;slashes=0;any=true;continue;}
  arg.append(slashes,L'\\');slashes=0;
  if(!c||(!quoted&&(c==L' '||c==L'\t'))){if(any)out.push_back(utf8(arg.c_str(),arg.size()));arg.clear();any=false;if(!c)break;continue;}
  arg+=c;any=true;}
 return out;
}
}

inline DWORD GetLastError(){return posixwin::lastError();}
inline ULONGLONG GetTickCount64(){return ULONGLONG(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());}
inline DWORD GetCurrentProcessId(){return DWORD(getpid());}
inline void Sleep(DWORD ms){usleep(useconds_t(ms)*1000);}
inline int _wcsicmp(const wchar_t* a,const wchar_t* b){return wcscasecmp(a,b);}
inline int _wcsnicmp(const wchar_t* a,const wchar_t* b,size_t n){return wcsncasecmp(a,b,n);}
inline DWORD GetFileAttributesW(posixwin::Text name){
 struct stat s{};if(lstat(name.value.c_str(),&s)!=0){posixwin::failed();return INVALID_FILE_ATTRIBUTES;}
 return S_ISLNK(s.st_mode)?FILE_ATTRIBUTE_REPARSE_POINT:S_ISDIR(s.st_mode)?FILE_ATTRIBUTE_DIRECTORY:FILE_ATTRIBUTE_NORMAL;
}
inline HANDLE CreateFileW(posixwin::Text name,DWORD access,DWORD,SECURITY_ATTRIBUTES*,DWORD disposition,DWORD,HANDLE){
 auto file=name.value;if(file=="NUL")file="/dev/null";
 const int mode=(access&GENERIC_READ)&&(access&GENERIC_WRITE)?O_RDWR:access&GENERIC_WRITE?O_WRONLY:O_RDONLY;
 const int create=disposition==CREATE_NEW?O_CREAT|O_EXCL:disposition==CREATE_ALWAYS?O_CREAT|O_TRUNC:0;
 const int fd=open(file.c_str(),mode|create|O_CLOEXEC,0644);if(fd<0){posixwin::failed();return INVALID_HANDLE_VALUE;}
 return new posixwin::Object{posixwin::Object::file,fd};
}
inline BOOL ReadFile(HANDLE h,void* data,DWORD size,DWORD* done,void*){
 auto* o=posixwin::object(h);*done=0;if(!o)return FALSE;
 while(*done<size){const auto n=read(o->fd,static_cast<char*>(data)+*done,size-*done);if(n<0&&errno==EINTR)continue;if(n<0){posixwin::failed();return FALSE;}if(!n)break;*done+=DWORD(n);}
 return TRUE;
}
inline BOOL WriteFile(HANDLE h,const void* data,DWORD size,DWORD* done,void*){
 auto* o=posixwin::object(h);*done=0;if(!o)return FALSE;
 while(*done<size){const auto n=write(o->fd,static_cast<const char*>(data)+*done,size-*done);if(n<0&&errno==EINTR)continue;if(n<=0){posixwin::failed();return FALSE;}*done+=DWORD(n);}
 return TRUE;
}
inline BOOL FlushFileBuffers(HANDLE h){auto* o=posixwin::object(h);return o&&fsync(o->fd)==0;}
inline BOOL DeleteFileW(posixwin::Text name){if(unlink(name.value.c_str())==0)return TRUE;posixwin::failed();return FALSE;}
inline BOOL MoveFileExW(posixwin::Text from,posixwin::Text to,DWORD flags){
 const auto target=to.value;if(rename(from.value.c_str(),target.c_str())!=0){posixwin::failed();return FALSE;}
 if(flags&MOVEFILE_WRITE_THROUGH){   // the rename itself reaches the disk: fsync of the folder
  const auto slash=target.rfind('/');const auto folder=slash==std::string::npos?std::string("."):slash?target.substr(0,slash):std::string("/");
  const int fd=open(folder.c_str(),O_RDONLY|O_CLOEXEC);if(fd<0||fsync(fd)!=0){if(fd>=0)close(fd);posixwin::failed();return FALSE;}close(fd);}
 return TRUE;
}
// Environment: UTF-8 bytes here, UTF-32 wchar_t for the Windows text.
inline wchar_t* GetEnvironmentStringsW(){
 std::wstring block;for(char** row=environ;row&&*row;++row){block+=posixwin::wide(*row,strlen(*row));block+=L'\0';}block+=L'\0';
 auto* out=new wchar_t[block.size()];std::copy(block.begin(),block.end(),out);return out;
}
inline BOOL FreeEnvironmentStringsW(wchar_t* block){delete[] block;return TRUE;}
inline DWORD GetEnvironmentVariableW(const wchar_t* name,wchar_t* buffer,DWORD size){
 const char* raw=getenv(posixwin::utf8(name).c_str());if(!raw){posixwin::lastError()=203;return 0;}
 const auto value=posixwin::wide(raw,strlen(raw));if(!buffer||size<=value.size())return DWORD(value.size()+1);
 std::copy(value.begin(),value.end(),buffer);buffer[value.size()]=0;return DWORD(value.size());
}
inline BOOL SetEnvironmentVariableW(const wchar_t* name,const wchar_t* value){
 return (value?setenv(posixwin::utf8(name).c_str(),posixwin::utf8(value).c_str(),1):unsetenv(posixwin::utf8(name).c_str()))==0;
}
inline const wchar_t* _wgetenv(const wchar_t* name){   // valid until the next call on this thread
 static thread_local std::wstring value;const char* raw=getenv(posixwin::utf8(name).c_str());if(!raw)return nullptr;
 value=posixwin::wide(raw,strlen(raw));return value.c_str();
}
inline int MultiByteToWideChar(UINT,DWORD,const char* text,int size,wchar_t* out,int room){
 const auto value=posixwin::wide(text,size<0?strlen(text)+1:size_t(size));
 if(!out||!room)return int(value.size());
 if(size_t(room)<value.size())return 0;
 std::copy(value.begin(),value.end(),out);return int(value.size());
}
inline int WideCharToMultiByte(UINT,DWORD,const wchar_t* text,int size,char* out,int room,const char*,BOOL*){
 const auto value=posixwin::utf8(text,size<0?wcslen(text)+1:size_t(size));
 if(!out||!room)return int(value.size());
 if(size_t(room)<value.size())return 0;
 std::copy(value.begin(),value.end(),out);return int(value.size());
}
// Processes and jobs.
inline BOOL CloseHandle(HANDLE h){
 auto* o=posixwin::object(h);if(!o)return FALSE;
 if(o->kind==posixwin::Object::file)close(o->fd);
 // shortcut: a group whose leader was reaped may be gone and its id reused only by a new group leader; rare, kept
 if(o->kind==posixwin::Object::job&&o->killOnClose&&o->pid>0)killpg(o->pid,SIGKILL);
 delete o;return TRUE;
}
inline DWORD WaitForSingleObject(HANDLE h,DWORD ms){
 auto* o=posixwin::object(h);if(!o||o->kind!=posixwin::Object::process)return 0xffffffffu;
 for(const auto end=GetTickCount64()+ms;!o->exited;){
  int status=0;const pid_t done=waitpid(o->pid,&status,WNOHANG);
  if(done==o->pid){o->exited=true;o->code=WIFEXITED(status)?DWORD(WEXITSTATUS(status)):DWORD(128+WTERMSIG(status));break;}
  if(done<0&&errno!=EINTR){o->exited=true;o->code=ERROR_GEN_FAILURE;break;}
  if(GetTickCount64()>=end)return WAIT_TIMEOUT;
  usleep(10000);
 }
 return WAIT_OBJECT_0;
}
inline BOOL GetExitCodeProcess(HANDLE h,DWORD* code){auto* o=posixwin::object(h);if(!o)return FALSE;*code=o->exited?o->code:STILL_ACTIVE;return TRUE;}
inline BOOL TerminateProcess(HANDLE h,UINT){auto* o=posixwin::object(h);return o&&kill(o->pid,SIGKILL)==0;}
inline HANDLE CreateJobObjectW(void*,const wchar_t*){return new posixwin::Object{posixwin::Object::job};}
inline BOOL SetInformationJobObject(HANDLE h,JOBOBJECTINFOCLASS,void* info,DWORD){
 auto* o=posixwin::object(h);if(!o)return FALSE;
 o->killOnClose=static_cast<JOBOBJECT_EXTENDED_LIMIT_INFORMATION*>(info)->BasicLimitInformation.LimitFlags&JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;return TRUE;
}
inline BOOL AssignProcessToJobObject(HANDLE job,HANDLE process){
 auto *j=posixwin::object(job),*p=posixwin::object(process);if(!j||!p)return FALSE;j->pid=p->pid;return TRUE;   // its group, made at spawn
}
inline BOOL TerminateJobObject(HANDLE h,UINT){auto* o=posixwin::object(h);return o&&o->pid>0&&killpg(o->pid,SIGKILL)==0;}
inline DWORD ResumeThread(HANDLE){return 0;}   // the child is in its group from the start: nothing to resume
// The command line is split as Windows splits it; the environment block is UTF-32 rows; the child gets a process group.
inline BOOL CreateProcessW(posixwin::Text application,wchar_t* commandLine,void*,void*,BOOL,DWORD flags,void* environment,
                                      posixwin::Text folder,STARTUPINFOW* startup,PROCESS_INFORMATION* info){
 const auto args=posixwin::arguments(commandLine);if(args.empty()){posixwin::lastError()=ERROR_INVALID_DATA;return FALSE;}
 std::vector<std::string> rows;
 if(environment&&(flags&CREATE_UNICODE_ENVIRONMENT))
  for(const auto* row=static_cast<const wchar_t*>(environment);*row;row+=wcslen(row)+1)rows.push_back(posixwin::utf8(row));
 else for(char** row=environ;row&&*row;++row)rows.push_back(*row);
 std::vector<char*> argv,envp;
 for(auto& a:args)argv.push_back(const_cast<char*>(a.c_str()));
 argv.push_back(nullptr);
 for(auto& r:rows)envp.push_back(const_cast<char*>(r.c_str()));
 envp.push_back(nullptr);
 const auto program=application.set?application.value:args[0];
 posix_spawn_file_actions_t actions;posix_spawnattr_t attributes;posix_spawn_file_actions_init(&actions);posix_spawnattr_init(&attributes);
 sigset_t none;sigemptyset(&none);posix_spawnattr_setsigmask(&attributes,&none);
 posix_spawnattr_setpgroup(&attributes,0);posix_spawnattr_setflags(&attributes,POSIX_SPAWN_SETPGROUP|POSIX_SPAWN_SETSIGMASK);
 const auto& cwd=folder.value;
 if(!cwd.empty())posix_spawn_file_actions_addchdir_np(&actions,cwd.c_str());
 if(startup&&(startup->dwFlags&STARTF_USESTDHANDLES)){
  const HANDLE streams[3]={startup->hStdInput,startup->hStdOutput,startup->hStdError};
  for(int k=0;k<3;++k)if(auto* o=posixwin::object(streams[k]))posix_spawn_file_actions_adddup2(&actions,o->fd,k);}
 pid_t pid=0;
 const int error=program.find('/')!=std::string::npos?posix_spawn(&pid,program.c_str(),&actions,&attributes,argv.data(),envp.data()):
                                                     posix_spawnp(&pid,program.c_str(),&actions,&attributes,argv.data(),envp.data());
 posix_spawn_file_actions_destroy(&actions);posix_spawnattr_destroy(&attributes);
 if(error){errno=error;posixwin::failed();return FALSE;}
 *info={new posixwin::Object{posixwin::Object::process,-1,pid},new posixwin::Object{posixwin::Object::thread},DWORD(pid),0};
 return TRUE;
}
