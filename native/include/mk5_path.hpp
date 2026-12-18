#pragma once
#include <filesystem>
#include <string>
#include <system_error>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace mk5path {
// std::filesystem::absolute(path).lexically_normal() that keeps a network path's \\server\share. MinGW's libstdc++ sees
// no root name in it: absolute() puts the current drive in front and lexically_normal() drops a backslash, so a project
// on a share (or a mapped drive, which Python resolves to the share) failed the setup (issue #40).
inline std::filesystem::path Absolute(const std::filesystem::path& path){
#ifdef _WIN32
    const DWORD size=GetFullPathNameW(path.c_str(),0,nullptr,nullptr);
    if(size){
        std::wstring out(size,L'\0');const DWORD n=GetFullPathNameW(path.c_str(),size,out.data(),nullptr);
        if(n&&n<size){out.resize(n);return out;}
    }
    throw std::filesystem::filesystem_error("absolute path",path,std::error_code(int(GetLastError()),std::system_category()));
#else
    return std::filesystem::absolute(path).lexically_normal();
#endif
}
}
