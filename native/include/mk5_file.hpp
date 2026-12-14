#pragma once
#include <cstddef>
#include <filesystem>
#include <system_error>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace mk5file {
// Exclusive creation atomically refuses existing files (original ROMs included); a partial file is removed.
// Returns false when the file exists, cannot be created or is not written whole.
inline bool WriteNew(const std::filesystem::path& path,const void* data,std::size_t size){
#ifdef _WIN32
    if(size>MAXDWORD)return false;
    HANDLE file=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    DWORD written=0;const bool ok=WriteFile(file,data,DWORD(size),&written,nullptr)!=0;
    const bool complete=CloseHandle(file)!=0 && ok && written==size;
#else
    const int file=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0644);
    if(file<0)return false;
    const bool ok=write(file,data,size)==ssize_t(size);
    const bool complete=close(file)==0 && ok;
#endif
    if(!complete){std::error_code ignored;std::filesystem::remove(path,ignored);}
    return complete;
}
}
