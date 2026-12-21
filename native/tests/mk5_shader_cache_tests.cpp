// mk5_shader_cache.hpp: a hit, a miss, damaged entries, a folder that cannot be written, two writers and the size limit.
// On Windows also D3DCompile through it, with a small shader and no GPU.
#include "mk5_shader_cache.hpp"
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <thread>

namespace {
namespace fs=std::filesystem;using namespace mk5shader;
void verify(bool value,const char* why){if(!value)throw std::runtime_error(why);}
std::string read(const fs::path& path){std::ifstream file(path,std::ios::binary);return {std::istreambuf_iterator<char>(file),{}};}
void write(const fs::path& path,const std::string& bytes){std::ofstream(path,std::ios::binary)<<bytes;}
size_t files(const fs::path& folder){return size_t(std::distance(fs::directory_iterator(folder),fs::directory_iterator()));}

void entries(const fs::path& folder){
    const std::string name=Key().add("a").digest(),other=Key().add("b").digest(),code("DXBC\0\r\n\x1a rest",15);
    verify(load(folder,name).empty(),"a hit without a folder");
    store(folder,name,code,1);
    verify(load(folder,name)==code&&load(folder,other).empty()&&files(folder)==1,"the entry is not what was stored");
    const auto path=folder/(name+".cso");const auto whole=read(path);
    for(size_t size:{size_t(0),size_t(10),size_t(64),whole.size()-1}){write(path,whole.substr(0,size));verify(load(folder,name).empty(),"a truncated entry was used");}
    for(size_t at:{size_t(0),size_t(64),whole.size()-1}){auto bad=whole;bad[at]^=1;write(path,bad);verify(load(folder,name).empty(),"a damaged entry was used");}
    write(folder/(other+".cso"),whole);verify(load(folder,other).empty(),"another shader's entry was used");
    store(folder,name,code,1);verify(load(folder,name)==code,"a damaged entry was not replaced");
    write(folder/"file","");store(folder/"file",name,code,1);verify(load(folder/"file",name).empty(),"a hit where no folder can be");   // a file has the folder's name
    fs::create_directories(folder/"taken"/(name+".cso"));store(folder/"taken",name,code,1);                                          // the entry cannot be replaced
    verify(load(folder/"taken",name).empty()&&files(folder/"taken")==1,"a failed store left its temporary file");
}
void writers(const fs::path& folder){   // two games opening together: readers see nothing or the whole entry
    const std::string name=Key().add("shared").digest(),code(200000,'x');std::atomic<int> wrong{0};
    const auto game=[&](uint64_t process){for(int n=0;n<40;++n){store(folder,name,code,process);const auto seen=load(folder,name);wrong+=!seen.empty()&&seen!=code;}};
    std::thread first(game,1),second(game,2);first.join();second.join();
    verify(!wrong&&load(folder,name)==code&&files(folder)==1,"two writers damaged the entry or left files");
}
void limit(const fs::path& folder){
    std::string names[4];const std::string code(1000,'x');
    for(int n=0;n<4;++n){names[n]=Key().add(uint64_t(n)).digest();store(folder,names[n],code,1,3500);
        std::error_code gone;fs::last_write_time(folder/(names[n]+".cso"),fs::file_time_type::clock::now()-std::chrono::hours(10-n),gone);}
    verify(load(folder,names[0]).empty()&&!load(folder,names[1]).empty()&&!load(folder,names[3]).empty(),"the limit did not remove the oldest entry");
}
void keys(){
    const char* none=nullptr;std::set<std::string> seen;
    for(const Key& key:{Key(),Key().add("ab").add("c"),Key().add("a").add("bc"),Key().add("").add("abc"),Key().add(none).add("abc"),Key().add("abc"),Key().add("abc").add(none)})
        verify(seen.insert(key.digest()).second,"two different shaders share a key");
}
#ifdef _WIN32
std::string through(const char* source,const D3D_SHADER_MACRO* defines,const char* entry,const char* target,UINT flags){
    ID3DBlob *code=nullptr,*errors=nullptr;
    verify(SUCCEEDED(compile(source,strlen(source),nullptr,defines,entry,target,flags,&code,&errors)),"the shader did not compile");
    std::string bytes(static_cast<const char*>(code->GetBufferPointer()),code->GetBufferSize());
    ID3DBlob* fresh=nullptr;verify(SUCCEEDED(D3DCompile(source,strlen(source),nullptr,defines,nullptr,entry,target,flags,0,&fresh,&errors)),"D3DCompile failed");
    verify(bytes.size()==fresh->GetBufferSize()&&!memcmp(bytes.data(),fresh->GetBufferPointer(),bytes.size()),"the cached bytecode is not D3DCompile's");
    code->Release();fresh->Release();return bytes;
}
void compiler(const fs::path& folder){
    SetEnvironmentVariableW(L"MK5_SHADER_CACHE",folder.c_str());
    const char* source="float4 a(float4 p:SV_Position):SV_Target{return p*K;} float4 b(float4 p:SV_Position):SV_Target{return p+K;}";
    const D3D_SHADER_MACRO two[]={{"K","2"},{nullptr,nullptr}},three[]={{"K","3"},{nullptr,nullptr}};
    const auto first=through(source,two,"a","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3);
    verify(files(folder)==1,"the compiled shader was not kept");
    const auto path=fs::directory_iterator(folder)->path();const auto name=path.stem().string();
    store(folder,name,"stand-in",1);   // a hit answers from the file: the compiler would not say this
    ID3DBlob *code=nullptr,*errors=nullptr;
    verify(compile(source,strlen(source),nullptr,two,"a","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,&code,&errors)==S_OK&&code->GetBufferSize()==8,"a hit compiled again");code->Release();
    write(path,"damaged");
    verify(through(source,two,"a","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3)==first&&load(folder,name)==first,"a damaged entry was not compiled and kept again");
    verify(through(source,two,"a","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3)==first&&files(folder)==1,"the hit is not the compiled shader");
    through(source,three,"a","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3);through(source,two,"b","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3);
    through(source,two,"a","ps_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3);through(source,two,"a","ps_5_0",D3DCOMPILE_SKIP_OPTIMIZATION);
    through((std::string(source)+" ").c_str(),two,"a","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3);
    verify(files(folder)==6,"a macro, entry, target, option or text does not change the key");
    code=errors=nullptr;
    verify(FAILED(compile("broken",6,nullptr,nullptr,"a","ps_5_0",0,&code,&errors))&&errors&&files(folder)==6,"a failed compilation was kept");errors->Release();
}
#endif
}
int main(int argc,char** argv){try{
    const fs::path folder=fs::absolute(argc>1?argv[1]:"shader-cache-tests");fs::remove_all(folder);
    keys();entries(folder/"entries");writers(folder/"writers");limit(folder/"limit");
#ifdef _WIN32
    compiler(folder/"compiler");
#endif
    fs::remove_all(folder);std::cout<<"PASS shader cache\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<"\n";return 1;}}
