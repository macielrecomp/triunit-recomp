#pragma once
// Field crash report: one state line, a minidump (Windows) and the session replay, then the process still dies.
// Deliberate stops at untranslated code are reported by the game's own catch; this covers what escapes it.
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dbghelp.h>
#else
#include <csignal>
#include <initializer_list>
#include <unistd.h>
#endif

namespace mk5crash {
// Written once per emulation chunk by the game loop; read only by the report.
inline std::atomic<uint64_t> tick{0};
inline std::atomic<uint32_t> input{0xffffffffu},dsp_pc{0};
inline const char* game="game";
inline char context[160]{};          // edition flags, formatted once at install
inline void (*replay)()=nullptr;     // best effort, last: it formats text and may need the heap
inline std::atomic<bool> reported{false};

inline void Raw(const char* text,int length) {
    if(length<=0)return;
#ifdef _WIN32
    DWORD written=0;WriteFile(GetStdHandle(STD_ERROR_HANDLE),text,DWORD(length),&written,nullptr);
#else
    (void)!::write(2,text,size_t(length));
#endif
}

#ifdef _WIN32
using DumpFn=BOOL(WINAPI*)(HANDLE,DWORD,HANDLE,MINIDUMP_TYPE,PMINIDUMP_EXCEPTION_INFORMATION,PMINIDUMP_USER_STREAM_INFORMATION,PMINIDUMP_CALLBACK_INFORMATION);
inline DumpFn dump_fn=nullptr;
inline wchar_t dump_path[MAX_PATH]{};
inline char dump_name[64]{};
inline LPTOP_LEVEL_EXCEPTION_FILTER previous=nullptr;
#endif

// kind: "exception" (Windows SEH), "signal" (POSIX) or "terminate"; what: the C++ message for terminate.
inline void Report(const char* kind,unsigned long code,const void* address,const char* what,void* pointers) {
    if(reported.exchange(true))return;
    static char line[1024];
    char where[320]="?";
#ifdef _WIN32
    HMODULE module=nullptr;
    if(address && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                     static_cast<const char*>(address),&module)) {
        char file[MAX_PATH]="?";GetModuleFileNameA(module,file,MAX_PATH);
        const char* base=file;for(const char* p=file;*p;++p)if(*p=='\\'||*p=='/')base=p+1;
        std::snprintf(where,sizeof where,"%s+0x%llx",base,(unsigned long long)(uintptr_t(address)-uintptr_t(module)));
    } else if(address) std::snprintf(where,sizeof where,"0x%llx",(unsigned long long)uintptr_t(address));
    const unsigned long thread=GetCurrentThreadId();
#else
    if(address)std::snprintf(where,sizeof where,"fault address 0x%llx",(unsigned long long)uintptr_t(address));
    const unsigned long thread=0;
#endif
    const int length=std::snprintf(line,sizeof line,
        "%s crash (%s): code=0x%08lx at %s thread=%lu; last chunk tick=%llu input=%u DSP PC=%u; %s; %s\n",
        game,kind,code,where,thread,(unsigned long long)tick.load(),unsigned(input.load()),unsigned(dsp_pc.load()),
        context,what?what:"no C++ message");
    Raw(line,length<int(sizeof line)?length:int(sizeof line)-1);
#ifdef _WIN32
    const char* outcome="minidump not written";
    if(dump_fn && dump_path[0]) {
        const HANDLE file=CreateFileW(dump_path,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file!=INVALID_HANDLE_VALUE) {
            MINIDUMP_EXCEPTION_INFORMATION info{GetCurrentThreadId(),static_cast<EXCEPTION_POINTERS*>(pointers),FALSE};
            if(dump_fn(GetCurrentProcess(),GetCurrentProcessId(),file,MiniDumpNormal,pointers?&info:nullptr,nullptr,nullptr))
                outcome=dump_name;
            CloseHandle(file);
        }
    }
    const int dumped=std::snprintf(line,sizeof line,"%s crash minidump: %s\n",game,outcome);
    Raw(line,dumped);
#else
    (void)pointers;
#endif
    if(replay)replay();
}

inline void Terminate() {
    const char* what="terminate without an active exception";
    try {if(const auto error=std::current_exception())std::rethrow_exception(error);}
    catch(const std::exception& error){what=error.what();}
    catch(const char* text){what=text;}
    catch(...){what="non-standard C++ exception";}
    Report("terminate",0,nullptr,what,nullptr);
    std::abort();
}

#ifdef _WIN32
inline LONG WINAPI Filter(EXCEPTION_POINTERS* pointers) {
    // An uncaught GCC throw passes here first; the CRT's filter resumes it so std::terminate reports its message.
    if(pointers->ExceptionRecord->ExceptionCode!=0x20474343)Report("exception",pointers->ExceptionRecord->ExceptionCode,pointers->ExceptionRecord->ExceptionAddress,nullptr,pointers);
    return previous?previous(pointers):EXCEPTION_CONTINUE_SEARCH;   // the process still dies with the exception's code
}
#else
inline void Signal(int number,siginfo_t* info,void*) {
    Report("signal",(unsigned long)number,info?info->si_addr:nullptr,nullptr,nullptr);
    std::signal(number,SIG_DFL);std::raise(number);
}
#endif

// name: the game ("mk2"); the dump goes to logs/<name>-crash.dmp under the working folder, overwritten each time.
inline void Install(const char* name,const char* flags,void (*write_replay)()) {
    game=name;replay=write_replay;
    std::snprintf(context,sizeof context,"%s",flags);
    std::set_terminate(Terminate);
#ifdef _WIN32
    std::snprintf(dump_name,sizeof dump_name,"logs\\%s-crash.dmp",name);
    wchar_t relative[64]{};for(size_t n=0;dump_name[n]&&n+1<64;++n)relative[n]=wchar_t(dump_name[n]);
    if(!GetFullPathNameW(relative,MAX_PATH,dump_path,nullptr))dump_path[0]=0;
    if(const HMODULE library=LoadLibraryW(L"dbghelp.dll"))
        dump_fn=reinterpret_cast<DumpFn>(reinterpret_cast<void*>(GetProcAddress(library,"MiniDumpWriteDump")));
    previous=SetUnhandledExceptionFilter(Filter);
#else
    struct sigaction action{};action.sa_sigaction=Signal;action.sa_flags=SA_SIGINFO;sigemptyset(&action.sa_mask);
    for(const int number:{SIGSEGV,SIGBUS,SIGFPE,SIGILL})sigaction(number,&action,nullptr);
#endif
}
}
