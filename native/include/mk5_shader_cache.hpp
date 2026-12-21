#pragma once
// The bytecode D3DCompile made for each shader, kept in build/native/shader-cache so a game's next start reads it.
// Never an error: an absent, damaged or unwritable cache only means the normal compilation.
#include "mk5_digest.hpp"
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#include <d3dcompiler.h>
#endif

namespace mk5shader {
namespace fs=std::filesystem;
constexpr uintmax_t kCacheBytes=16u<<20;   // every variant of the three games' video settings in use fits; the oldest go first
// What the bytecode depends on, each part with its length: "ab"+"c" is not "a"+"bc", and an absent part is not an empty one.
struct Key{
    std::string text="mk5-shader-1;";
    Key& add(const void* data,size_t size){text+=std::to_string(size)+":";text.append(static_cast<const char*>(data),size);return *this;}
    Key& add(const char* part){if(part)return add(part,std::char_traits<char>::length(part));text+="-;";return *this;}
    Key& add(uint64_t number){return add(std::to_string(number).c_str());}
    std::string digest()const{return mk5digest::sha256(reinterpret_cast<const uint8_t*>(text.data()),text.size());}
};
// An entry is named by its key's digest and starts with the digest of that name and the bytecode after it.
inline std::string seal(const std::string& name,const std::string& code){
    const auto whole=name+code;return mk5digest::sha256(reinterpret_cast<const uint8_t*>(whole.data()),whole.size());
}
// The bytecode kept under the name, or empty.
inline std::string load(const fs::path& folder,const std::string& name){
    try{
        const auto path=folder/(name+".cso");std::error_code failed;const auto size=fs::file_size(path,failed);
        if(failed||size<=64||size>kCacheBytes)return {};
        std::string whole(size_t(size),'\0');std::ifstream file(path,std::ios::binary);
        if(!file.read(whole.data(),std::streamsize(size)))return {};
        auto code=whole.substr(64);return whole.compare(0,64,seal(name,code))?std::string{}:code;
    }catch(...){return {};}
}
// Whole or absent: written beside and renamed over. `writer` tells apart the processes that store the same shader at once.
inline void store(const fs::path& folder,const std::string& name,const std::string& code,uint64_t writer,uintmax_t limit=kCacheBytes){
    try{
        static std::atomic<unsigned> count{0};
        std::error_code failed;fs::create_directories(folder,failed);
        const auto partial=folder/(name+"."+std::to_string(writer)+"-"+std::to_string(++count)+".tmp");
        {std::ofstream file(partial,std::ios::binary);file<<seal(name,code)<<code;file.close();
         if(file)fs::rename(partial,folder/(name+".cso"),failed);
         if(!file||failed){fs::remove(partial,failed);return;}}
        struct Kept{fs::file_time_type time;uintmax_t size;fs::path path;};std::vector<Kept> kept;uintmax_t total=0;
        for(fs::directory_iterator at(folder,failed),end;!failed&&at!=end;at.increment(failed)){
            std::error_code gone;const auto kind=at->path().extension();
            if((kind!=".cso"&&kind!=".tmp")||!at->is_regular_file(gone))continue;
            const auto size=at->file_size(gone);if(gone)continue;
            const auto time=at->last_write_time(gone);if(gone)continue;
            kept.push_back({time,size,at->path()});total+=size;
        }
        std::sort(kept.begin(),kept.end(),[](const Kept& a,const Kept& b){return a.time<b.time;});
        for(const auto& old:kept){if(total<=limit)break;if(fs::remove(old.path,failed))total-=old.size;}
    }catch(...){}
}
#ifdef _WIN32
// build/native/shader-cache above the executable (the checkout, a release and the tests), or the folder MK5_SHADER_CACHE names.
inline const fs::path& cache_folder(){
    static const fs::path folder=[]()->fs::path{
        try{
            std::wstring text(32768,L'\0');
            if(const DWORD named=GetEnvironmentVariableW(L"MK5_SHADER_CACHE",text.data(),DWORD(text.size()));named&&named<text.size()){text.resize(named);return text;}
            text.resize(GetModuleFileNameW(nullptr,text.data(),DWORD(text.size())));
            for(auto at=fs::path(text).parent_path();;at=at.parent_path()){
                std::error_code failed;if(fs::is_directory(at/L"build/native",failed))return at/L"build/native/shader-cache";
                if(at==at.parent_path())return {};
            }
        }catch(...){return {};}
    }();
    return folder;
}
// D3DCompile without includes, through the cache.
inline HRESULT compile(const void* source,size_t size,const char* file,const D3D_SHADER_MACRO* defines,const char* entry,const char* target,
                       UINT flags,ID3DBlob** code,ID3DBlob** errors){
    std::string name;
    try{
        // The compiler is a system file that Windows updates: its link stamp, checksum and size tell the builds apart.
        const auto* base=reinterpret_cast<const uint8_t*>(GetModuleHandleW(D3DCOMPILER_DLL_W));
        if(base&&!cache_folder().empty()){
            const auto& pe=*reinterpret_cast<const IMAGE_NT_HEADERS*>(base+reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
            Key key;key.add(pe.FileHeader.TimeDateStamp).add(pe.OptionalHeader.CheckSum).add(pe.OptionalHeader.SizeOfImage);
            key.add(source,size).add(file).add(entry).add(target).add(flags);
            for(auto* define=defines;define&&define->Name;++define)key.add(define->Name).add(define->Definition);
            name=key.digest();
            if(const auto kept=load(cache_folder(),name);!kept.empty()&&SUCCEEDED(D3DCreateBlob(kept.size(),code))){
                std::copy(kept.begin(),kept.end(),static_cast<char*>((*code)->GetBufferPointer()));return S_OK;
            }
        }
    }catch(...){name.clear();}
    const HRESULT made=D3DCompile(source,size,file,defines,nullptr,entry,target,flags,0,code,errors);
    if(SUCCEEDED(made)&&!name.empty())try{
        store(cache_folder(),name,{static_cast<const char*>((*code)->GetBufferPointer()),(*code)->GetBufferSize()},GetCurrentProcessId());
    }catch(...){}
    return made;
}
#endif
}
