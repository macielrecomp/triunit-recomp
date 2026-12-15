// The launcher renderer on SDL_GPU (Linux: Vulkan, macOS: Metal), behind the class launcher_renderer.cpp implements on
// D3D12. Same HLSL (tools/launcher/shaders.py compiles the string of launcher_renderer.cpp), same 16 constants per quad,
// same blend. Frames are drawn into a BGRA texture of our own and blitted to the swapchain, so capture() reads what was
// drawn whatever the swapchain format is. Text: the system font through stb_truetype, into the atlas layout of the GDI one.
// When SDL_GPU refuses the device, a shader or the pipeline (a Metal driver nobody tested, say), the same class draws through
// SDL_Renderer instead: plain quads, text and triangles, without the shader's fire, fog, reflection, scanlines and glow.
#include "launcher_renderer.hpp"
#include "../include/mk5_bezel.hpp"
#include <SDL3/SDL.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace mklauncher {
namespace {
template<class T> T* check(T* value,const char* action){if(!value)throw std::runtime_error(std::string(action)+": "+SDL_GetError());return value;}
void check(bool ok,const char* action){if(!ok)throw std::runtime_error(std::string(action)+": "+SDL_GetError());}
std::vector<unsigned char> slurp(const std::filesystem::path& path){std::ifstream in(path,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
std::filesystem::path systemFont(){
#ifdef __APPLE__
    for(const char* candidate:{"/System/Library/Fonts/Supplemental/Arial.ttf","/Library/Fonts/Arial.ttf","/System/Library/Fonts/Helvetica.ttc"})
        if(std::filesystem::is_regular_file(candidate))return candidate;
#else
    if(FILE* pipe=popen("fc-match -f '%{file}' sans-serif 2>/dev/null","r")){
        char line[4096]{};const size_t read=fread(line,1,sizeof(line)-1,pipe);pclose(pipe);
        const std::filesystem::path found(std::string(line,read));if(read&&std::filesystem::is_regular_file(found))return found;
    }
    for(const char* candidate:{"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/usr/share/fonts/TTF/DejaVuSans.ttf","/usr/share/fonts/dejavu/DejaVuSans.ttf"})
        if(std::filesystem::is_regular_file(candidate))return candidate;
#endif
    throw std::runtime_error("launcher font: no system sans-serif font found");
}
constexpr auto bgra=SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
}

struct Renderer::Impl {
    SDL_Window* window;unsigned w=0,h=0;float layout_width=baseWidth,scale=1,sx=1,sy=1,ox=0,oy=0;uint64_t count=0;bool stretched=false;
    SDL_GPUDevice* device=nullptr;SDL_GPUGraphicsPipeline* pipeline=nullptr;SDL_GPUSampler* sampler=nullptr;SDL_GPUTexture* target=nullptr;
    SDL_GPUCommandBuffer* commands=nullptr;SDL_GPURenderPass* pass=nullptr;int present=-1;
    std::vector<SDL_GPUTexture*> textures;int white=0,font=0;std::array<float,256> advances{};
    bool recording=false,bezel_enabled=true;
    SDL_Renderer* simple=nullptr;SDL_Texture* simple_target=nullptr;std::vector<SDL_Texture*> simple_textures;std::string fallback;
    explicit Impl(SDL_Window* sdl):window(sdl){
        try{
            try{init();}catch(const std::exception& e){fallback=e.what();release();simpleInit();}
            atlas();
        }catch(...){release();throw;}
    }
    ~Impl(){release();}
    void release(){
        if(simple){SDL_DestroyRenderer(simple);simple=nullptr;simple_target=nullptr;simple_textures.clear();}   // frees its textures
        if(!device)return;
        if(commands)SDL_CancelGPUCommandBuffer(commands);
        SDL_WaitForGPUIdle(device);
        for(auto* t:textures)SDL_ReleaseGPUTexture(device,t);
        if(target)SDL_ReleaseGPUTexture(device,target);
        if(sampler)SDL_ReleaseGPUSampler(device,sampler);
        if(pipeline)SDL_ReleaseGPUGraphicsPipeline(device,pipeline);
        SDL_ReleaseWindowFromGPUDevice(device,window);SDL_DestroyGPUDevice(device);device=nullptr;
        textures.clear();target=nullptr;sampler=nullptr;pipeline=nullptr;commands=nullptr;w=h=0;
    }
    void simpleInit(){
        simple=SDL_CreateRenderer(window,nullptr);if(!simple)throw std::runtime_error(fallback+"; launcher plain renderer: "+SDL_GetError());
        check(SDL_SetRenderDrawBlendMode(simple,SDL_BLENDMODE_BLEND),"launcher plain blend");white=add(1,1,{0xffffffff});resize();
    }
    SDL_GPUShader* shader(SDL_GPUShaderStage stage){
        const auto formats=SDL_GetGPUShaderFormats(device);const bool metal=!(formats&SDL_GPU_SHADERFORMAT_SPIRV);
        const char* base=SDL_GetBasePath();const bool vertex=stage==SDL_GPU_SHADERSTAGE_VERTEX;
        const auto path=std::filesystem::u8path(base?base:"")/"generated/tools/launcher-shaders"/(std::string("launcher.")+(vertex?"vertex":"fragment")+(metal?".msl":".spv"));
        auto code=slurp(path);if(code.empty())throw std::runtime_error("launcher shader missing: "+path.u8string());
        uint32_t magic=0;std::memcpy(&magic,code.data(),std::min<size_t>(4,code.size()));   // the driver is never handed bytes that are not SPIR-V
        if(!metal&&(code.size()%4||magic!=0x07230203))throw std::runtime_error("launcher shader is not SPIR-V: "+path.u8string());
        SDL_GPUShaderCreateInfo info{};info.code=code.data();info.code_size=code.size();info.entrypoint=vertex?"vs":"ps";
        info.format=metal?SDL_GPU_SHADERFORMAT_MSL:SDL_GPU_SHADERFORMAT_SPIRV;info.stage=stage;info.num_samplers=vertex?0:1;info.num_uniform_buffers=1;
        return check(SDL_CreateGPUShader(device,&info),"launcher shader");
    }
    void init(){
        device=check(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV|SDL_GPU_SHADERFORMAT_MSL,false,nullptr),"launcher GPU device");
        check(SDL_ClaimWindowForGPUDevice(device,window),"launcher window claim");
        auto* vs=shader(SDL_GPU_SHADERSTAGE_VERTEX);SDL_GPUShader* ps=nullptr;
        try{ps=shader(SDL_GPU_SHADERSTAGE_FRAGMENT);}catch(...){SDL_ReleaseGPUShader(device,vs);throw;}
        SDL_GPUColorTargetDescription color{};color.format=bgra;auto& blend=color.blend_state;blend.enable_blend=true;
        blend.src_color_blendfactor=SDL_GPU_BLENDFACTOR_SRC_ALPHA;blend.dst_color_blendfactor=SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;blend.color_blend_op=SDL_GPU_BLENDOP_ADD;
        blend.src_alpha_blendfactor=SDL_GPU_BLENDFACTOR_ONE;blend.dst_alpha_blendfactor=SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;blend.alpha_blend_op=SDL_GPU_BLENDOP_ADD;
        SDL_GPUGraphicsPipelineCreateInfo state{};state.vertex_shader=vs;state.fragment_shader=ps;state.primitive_type=SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        state.rasterizer_state.fill_mode=SDL_GPU_FILLMODE_FILL;state.rasterizer_state.cull_mode=SDL_GPU_CULLMODE_NONE;
        state.target_info.color_target_descriptions=&color;state.target_info.num_color_targets=1;
        pipeline=SDL_CreateGPUGraphicsPipeline(device,&state);SDL_ReleaseGPUShader(device,vs);SDL_ReleaseGPUShader(device,ps);check(pipeline,"launcher blend pipeline");
        SDL_GPUSamplerCreateInfo s{};s.min_filter=s.mag_filter=SDL_GPU_FILTER_LINEAR;s.mipmap_mode=SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
        s.address_mode_u=s.address_mode_v=s.address_mode_w=SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;sampler=check(SDL_CreateGPUSampler(device,&s),"launcher sampler");
        white=add(1,1,{0xffffffff});resize();
    }
    SDL_GPUTexture* image(unsigned tw,unsigned th,SDL_GPUTextureUsageFlags usage){
        SDL_GPUTextureCreateInfo t{};t.type=SDL_GPU_TEXTURETYPE_2D;t.format=bgra;t.usage=usage;t.width=tw;t.height=th;t.layer_count_or_depth=1;t.num_levels=1;
        return check(SDL_CreateGPUTexture(device,&t),"launcher texture");
    }
    void resize(){
        int pw=0,ph=0;SDL_GetWindowSizeInPixels(window,&pw,&ph);unsigned nw=unsigned(std::max(1,pw)),nh=unsigned(std::max(1,ph));if(nw==w&&nh==h&&(target||simple_target))return;
        if(simple){
            if(simple_target){SDL_DestroyTexture(simple_target);simple_target=nullptr;}
            simple_target=check(SDL_CreateTexture(simple,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,int(nw),int(nh)),"launcher plain target");
            check(SDL_SetTextureBlendMode(simple_target,SDL_BLENDMODE_NONE)&&SDL_SetTextureScaleMode(simple_target,SDL_SCALEMODE_NEAREST),"launcher plain target mode");
        }else{
            if(target){SDL_WaitForGPUIdle(device);SDL_ReleaseGPUTexture(device,target);target=nullptr;}
            target=image(nw,nh,SDL_GPU_TEXTUREUSAGE_COLOR_TARGET|SDL_GPU_TEXTUREUSAGE_SAMPLER);
        }
        w=nw;h=nh;fit();
    }
    void fit(){
        layout_width=std::clamp(float(w)*layoutHeight/h,baseWidth,wideWidth);
        scale=sx=sy=std::min(w/layout_width,h/layoutHeight);   // scale: lengths with no axis (a corner radius)
        if(stretched){sx=w/layout_width;sy=h/layoutHeight;}
        ox=(w-layout_width*sx)/2;oy=(h-layoutHeight*sy)/2;
    }
    void finish(SDL_GPUCommandBuffer* cmd){
        auto* fence=check(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd),"launcher submit");
        const bool done=SDL_WaitForGPUFences(device,true,&fence,1);SDL_ReleaseGPUFence(device,fence);check(done,"launcher GPU fence");
    }
    int add(unsigned tw,unsigned th,const std::vector<uint32_t>& pixels){
        if(recording||(simple?simple_textures.size():textures.size())>=32||tw==0||th==0||pixels.size()!=size_t(tw)*th)throw std::runtime_error("launcher invalid texture upload");
        if(simple){
            auto* t=check(SDL_CreateTexture(simple,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,int(tw),int(th)),"launcher texture");
            if(!SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND)||!SDL_UpdateTexture(t,nullptr,pixels.data(),int(tw*4))){SDL_DestroyTexture(t);check(false,"launcher texture upload");}
            simple_textures.push_back(t);return int(simple_textures.size()-1);
        }
        auto* texture=image(tw,th,SDL_GPU_TEXTUREUSAGE_SAMPLER);
        SDL_GPUTransferBufferCreateInfo b{};b.usage=SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;b.size=Uint32(pixels.size()*4);
        auto* upload=SDL_CreateGPUTransferBuffer(device,&b);if(!upload){SDL_ReleaseGPUTexture(device,texture);check(upload,"launcher upload buffer");}
        void* mapped=SDL_MapGPUTransferBuffer(device,upload,false);if(mapped){std::memcpy(mapped,pixels.data(),b.size);SDL_UnmapGPUTransferBuffer(device,upload);}
        auto* cmd=mapped?SDL_AcquireGPUCommandBuffer(device):nullptr;
        if(!cmd){SDL_ReleaseGPUTransferBuffer(device,upload);SDL_ReleaseGPUTexture(device,texture);throw std::runtime_error(std::string("launcher texture upload: ")+SDL_GetError());}
        auto* copy=SDL_BeginGPUCopyPass(cmd);SDL_GPUTextureTransferInfo from{};from.transfer_buffer=upload;from.pixels_per_row=tw;from.rows_per_layer=th;
        SDL_GPUTextureRegion to{};to.texture=texture;to.w=tw;to.h=th;to.d=1;SDL_UploadToGPUTexture(copy,&from,&to,false);SDL_EndGPUCopyPass(copy);
        try{finish(cmd);}catch(...){SDL_ReleaseGPUTransferBuffer(device,upload);SDL_ReleaseGPUTexture(device,texture);throw;}
        SDL_ReleaseGPUTransferBuffer(device,upload);textures.push_back(texture);return int(textures.size()-1);
    }
    void atlas(){
        const auto ttf=slurp(systemFont());stbtt_fontinfo face{};
        const int offset=ttf.empty()?-1:stbtt_GetFontOffsetForIndex(ttf.data(),0);
        if(offset<0||!stbtt_InitFont(&face,ttf.data(),offset))throw std::runtime_error("launcher font atlas");
        const float em=stbtt_ScaleForMappingEmToPixels(&face,46);int ascent=0,descent=0,gap=0;stbtt_GetFontVMetrics(&face,&ascent,&descent,&gap);
        std::vector<uint8_t> alpha(1024*1024);
        for(int c=32;c<256;++c){
            const int glyph=stbtt_FindGlyphIndex(&face,c);int advance=0,bearing=0;stbtt_GetGlyphHMetrics(&face,glyph,&advance,&bearing);advances[c]=std::round(advance*em);
            int x0=0,y0=0,x1=0,y1=0;stbtt_GetGlyphBitmapBox(&face,glyph,em,em,&x0,&y0,&x1,&y1);if(x1<=x0||y1<=y0)continue;
            std::vector<uint8_t> bitmap(size_t(x1-x0)*(y1-y0));stbtt_MakeGlyphBitmap(&face,bitmap.data(),x1-x0,y1-y0,x1-x0,em,em,glyph);
            const int cx=(c%16)*64,cy=(c/16)*64,px=cx+2+x0,py=cy+2+int(std::round(ascent*em))+y0;   // GDI TextOut: cell top-left at (+2,+2)
            for(int y=std::max(py,cy);y<std::min(py+y1-y0,cy+64);++y)for(int x=std::max(px,cx);x<std::min(px+x1-x0,cx+64);++x)alpha[size_t(y)*1024+x]=bitmap[size_t(y-py)*(x1-x0)+(x-px)];
        }
        std::vector<uint32_t> data(alpha.size());for(size_t i=0;i<data.size();++i)data[i]=(uint32_t(alpha[i])<<24)|0xffffff;font=add(1024,1024,data);
    }
    void draw(int id,Rect r,Rect uv,Color c,int effect,float time){
        if(!recording||id<0||size_t(id)>=(simple?simple_textures.size():textures.size()))throw std::runtime_error("launcher invalid draw");
        if(simple){simpleDraw(simple_textures[size_t(id)],r,uv,c,effect);return;}
        const float constants[16]={r.x,r.y,r.w,r.h,uv.x,uv.y,uv.w,uv.h,c.r,c.g,c.b,c.a,float(w),float(h),time,float(effect)};
        const SDL_GPUTextureSamplerBinding binding{textures[size_t(id)],sampler};SDL_BindGPUFragmentSamplers(pass,0,&binding,1);
        SDL_PushGPUVertexUniformData(commands,0,constants,sizeof constants);SDL_PushGPUFragmentUniformData(commands,0,constants,sizeof constants);
        SDL_DrawGPUPrimitives(pass,effect==10?3:6,1,0,0);
    }
    // The shader's effects without a shader: 0 textured quad, 6 rectangle (filled, or its border; square corners), 10 triangle.
    // 1-5 are procedural decoration on the white texture (fire, fog, reflection, scanlines, glow): a plain quad would cover
    // the page with solid blocks, so they are left out.
    void simpleDraw(SDL_Texture* t,Rect r,Rect uv,Color c,int effect){
        if(effect==10){
            const SDL_FColor color{c.r,c.g,c.b,c.a};const SDL_Vertex v[3]{{{r.x,r.y},color,{0,0}},{{r.w,r.h},color,{0,0}},{{uv.x,uv.y},color,{0,0}}};
            check(SDL_RenderGeometry(simple,nullptr,v,3,nullptr,0),"launcher plain triangle");return;
        }
        if(effect==6){
            const float b=uv.y;check(SDL_SetRenderDrawColorFloat(simple,c.r,c.g,c.b,c.a),"launcher plain colour");
            if(b<=0){const SDL_FRect f{r.x,r.y,r.w,r.h};check(SDL_RenderFillRect(simple,&f),"launcher plain rectangle");return;}
            const SDL_FRect edges[4]{{r.x,r.y,r.w,b},{r.x,r.y+r.h-b,r.w,b},{r.x,r.y+b,b,r.h-2*b},{r.x+r.w-b,r.y+b,b,r.h-2*b}};
            check(SDL_RenderFillRects(simple,edges,4),"launcher plain border");return;
        }
        if(effect!=0)return;
        float tw=0,th=0;SDL_GetTextureSize(t,&tw,&th);const SDL_FRect from{uv.x*tw,uv.y*th,uv.w*tw,uv.h*th},to{r.x,r.y,r.w,r.h};
        check(SDL_SetTextureColorModFloat(t,c.r,c.g,c.b)&&SDL_SetTextureAlphaModFloat(t,c.a)&&SDL_RenderTexture(simple,t,&from,&to),"launcher plain quad");
    }
};

Renderer::Renderer(HWND window):p(std::make_unique<Impl>(static_cast<SDL_Window*>(window))){}
Renderer::~Renderer()=default;
int Renderer::texture(unsigned w,unsigned h,const std::vector<uint32_t>& pixels){return p->add(w,h,pixels);}
int Renderer::texture(const std::filesystem::path& path){
    SDL_Surface* loaded=SDL_LoadPNG(path.u8string().c_str());if(!loaded)return p->add(1,1,{offMonitor});   // missing/undecodable asset: a powered-off screen, not a crash
    SDL_Surface* argb=SDL_ConvertSurface(loaded,SDL_PIXELFORMAT_ARGB8888);SDL_DestroySurface(loaded);check(argb,"launcher PNG BGRA");
    if(argb->w<=0||argb->h<=0||argb->w>8192||argb->h>8192){SDL_DestroySurface(argb);throw std::runtime_error("launcher asset dimensions");}
    std::vector<uint32_t> data(size_t(argb->w)*argb->h);for(int y=0;y<argb->h;++y)std::memcpy(data.data()+size_t(y)*argb->w,static_cast<const char*>(argb->pixels)+size_t(y)*argb->pitch,size_t(argb->w)*4);
    const unsigned w=unsigned(argb->w),h=unsigned(argb->h);SDL_DestroySurface(argb);return p->add(w,h,data);
}
void Renderer::begin(){
    if(p->recording)throw std::runtime_error("launcher begin during frame");
    p->resize();
    if(p->simple)check(SDL_SetRenderTarget(p->simple,p->simple_target)&&SDL_SetRenderDrawColorFloat(p->simple,.002f,.003f,.008f,1)&&SDL_RenderClear(p->simple),"launcher plain clear");
    else{
    p->commands=check(SDL_AcquireGPUCommandBuffer(p->device),"launcher command buffer");
    SDL_GPUColorTargetInfo target{};target.texture=p->target;target.clear_color={.002f,.003f,.008f,1};target.load_op=SDL_GPU_LOADOP_CLEAR;target.store_op=SDL_GPU_STOREOP_STORE;
    p->pass=SDL_BeginGPURenderPass(p->commands,&target,1,nullptr);if(!p->pass){SDL_CancelGPUCommandBuffer(p->commands);p->commands=nullptr;check(false,"launcher render pass");}
    SDL_BindGPUGraphicsPipeline(p->pass,p->pipeline);const SDL_GPUViewport viewport{0,0,float(p->w),float(p->h),0,1};SDL_SetGPUViewport(p->pass,&viewport);
    }
    p->recording=true;
    // The D3D12 renderer clears these bezel rectangles; an opaque quad writes the same values (alpha 1: source replaces).
    if(p->bezel_enabled)mk5bezel::draw(int(p->w),int(p->h),int(std::floor(p->ox)),int(std::floor(p->oy)),int(std::floor(p->ox+p->layout_width*p->sx)),int(std::floor(p->oy+layoutHeight*p->sy)),[&](int l,int t,int r,int b,float red,float green,float blue){p->draw(p->white,{float(l),float(t),float(r-l),float(b-t)},{0,0,1,1},{red,green,blue,1},0,0);});
}
void Renderer::bezel(bool enabled){p->bezel_enabled=enabled;}
void Renderer::stretch(bool enabled){p->stretched=enabled;p->fit();}
void Renderer::quad(int id,Rect r,Rect uv,Color c,int effect,float time){r={r.x*p->sx+p->ox,r.y*p->sy+p->oy,r.w*p->sx,r.h*p->sy};p->draw(id,r,uv,c,effect,time);}
void Renderer::fill(Rect r,Color c){quad(p->white,r,{0,0,1,1},c);}
void Renderer::rounded(Rect r,float radius,Color c,float border){quad(p->white,r,{radius*p->scale,border*p->scale,0,0},c,6);}
void Renderer::triangle(float ax,float ay,float bx,float by,float cx,float cy,Color c){p->draw(p->white,{ax*p->sx+p->ox,ay*p->sy+p->oy,bx*p->sx+p->ox,by*p->sy+p->oy},{cx*p->sx+p->ox,cy*p->sy+p->oy,0,0},c,10,0);}
void Renderer::line(float ax,float ay,float bx,float by,float t,Color c){float d=std::hypot(bx-ax,by-ay);if(d<.001f)return;float dx=-(by-ay)/d*t*.5f,dy=(bx-ax)/d*t*.5f;triangle(ax+dx,ay+dy,bx+dx,by+dy,ax-dx,ay-dy,c);triangle(ax-dx,ay-dy,bx+dx,by+dy,bx-dx,by-dy,c);}
void Renderer::text(const std::wstring& value,float x,float y,float size,Color c,float tracking){
    float origin=x;for(wchar_t ch:value){if(ch==L'\n'){x=origin;y+=size*1.45f;continue;}unsigned i=unsigned(ch)<256?unsigned(ch):unsigned('?');if(i>=32){float width=std::min(62.f,p->advances[i]+4);quad(p->font,{x,y,width/46*size,64.f/46*size},{float(i%16*64)/1024,float(i/16*64)/1024,width/1024,64.f/1024},c);}x+=p->advances[i]/46*size+tracking;}
}
float Renderer::textWidth(const std::wstring& value,float size,float tracking)const{float x=0,max=0;for(wchar_t ch:value){if(ch=='\n'){max=std::max(max,x);x=0;continue;}x+=p->advances[unsigned(ch)<256?unsigned(ch):unsigned('?')]/46*size+tracking;}return std::max(max,x);}
void Renderer::end(bool vsync){
    if(!p->recording)throw std::runtime_error("launcher end without begin");
    if(p->simple){
        p->recording=false;const int mode=vsync?1:0;if(mode!=p->present&&SDL_SetRenderVSync(p->simple,mode))p->present=mode;
        check(SDL_SetRenderTarget(p->simple,nullptr)&&SDL_RenderTexture(p->simple,p->simple_target,nullptr,nullptr)&&SDL_RenderPresent(p->simple),"launcher plain Present");++p->count;return;
    }
    SDL_EndGPURenderPass(p->pass);p->pass=nullptr;p->recording=false;auto* cmd=p->commands;p->commands=nullptr;
    const int mode=vsync?SDL_GPU_PRESENTMODE_VSYNC:SDL_WindowSupportsGPUPresentMode(p->device,p->window,SDL_GPU_PRESENTMODE_IMMEDIATE)?SDL_GPU_PRESENTMODE_IMMEDIATE:SDL_GPU_PRESENTMODE_VSYNC;
    if(mode!=p->present&&SDL_SetGPUSwapchainParameters(p->device,p->window,SDL_GPU_SWAPCHAINCOMPOSITION_SDR,SDL_GPUPresentMode(mode)))p->present=mode;
    SDL_GPUTexture* swap=nullptr;Uint32 sw=0,sh=0;
    if(!SDL_WaitAndAcquireGPUSwapchainTexture(cmd,p->window,&swap,&sw,&sh)){SDL_CancelGPUCommandBuffer(cmd);check(false,"launcher swapchain");}
    if(swap){   // null: minimized or occluded, like DXGI_STATUS_OCCLUDED
        SDL_GPUBlitInfo blit{};blit.source.texture=p->target;blit.source.w=p->w;blit.source.h=p->h;blit.destination.texture=swap;blit.destination.w=sw;blit.destination.h=sh;
        blit.load_op=SDL_GPU_LOADOP_DONT_CARE;blit.filter=SDL_GPU_FILTER_NEAREST;SDL_BlitGPUTexture(cmd,&blit);
    }
    check(SDL_SubmitGPUCommandBuffer(cmd),"launcher Present");++p->count;
}
std::vector<uint32_t> Renderer::capture(unsigned& width,unsigned& height){
    if(p->recording){throw std::runtime_error("launcher capture during frame");}
    if(p->simple){
        check(SDL_SetRenderTarget(p->simple,p->simple_target),"launcher plain readback target");
        SDL_Surface* read=SDL_RenderReadPixels(p->simple,nullptr);SDL_Surface* argb=read?SDL_ConvertSurface(read,SDL_PIXELFORMAT_ARGB8888):nullptr;SDL_DestroySurface(read);check(argb,"launcher plain readback");
        width=unsigned(argb->w);height=unsigned(argb->h);std::vector<uint32_t> pixels(size_t(width)*height);
        for(int y=0;y<argb->h;++y)std::memcpy(pixels.data()+size_t(y)*width,static_cast<const char*>(argb->pixels)+size_t(y)*argb->pitch,size_t(width)*4);
        SDL_DestroySurface(argb);return pixels;
    }
    width=p->w;height=p->h;std::vector<uint32_t> pixels(size_t(width)*height);
    SDL_GPUTransferBufferCreateInfo b{};b.usage=SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;b.size=Uint32(pixels.size()*4);
    auto* read=check(SDL_CreateGPUTransferBuffer(p->device,&b),"launcher readback buffer");
    auto* cmd=SDL_AcquireGPUCommandBuffer(p->device);if(!cmd){SDL_ReleaseGPUTransferBuffer(p->device,read);check(cmd,"launcher readback commands");}
    auto* copy=SDL_BeginGPUCopyPass(cmd);SDL_GPUTextureRegion from{};from.texture=p->target;from.w=width;from.h=height;from.d=1;
    SDL_GPUTextureTransferInfo to{};to.transfer_buffer=read;to.pixels_per_row=width;to.rows_per_layer=height;SDL_DownloadFromGPUTexture(copy,&from,&to);SDL_EndGPUCopyPass(copy);
    try{p->finish(cmd);}catch(...){SDL_ReleaseGPUTransferBuffer(p->device,read);throw;}
    const void* data=SDL_MapGPUTransferBuffer(p->device,read,false);if(data){std::memcpy(pixels.data(),data,b.size);SDL_UnmapGPUTransferBuffer(p->device,read);}
    SDL_ReleaseGPUTransferBuffer(p->device,read);check(data!=nullptr,"launcher readback map");return pixels;
}
void Renderer::saveCapture(const std::filesystem::path& path){
    unsigned w=0,h=0;auto pixels=capture(w,h);SDL_Surface* surface=check(SDL_CreateSurfaceFrom(int(w),int(h),SDL_PIXELFORMAT_ARGB8888,pixels.data(),int(w*4)),"launcher capture surface");
    const bool saved=SDL_SavePNG(surface,path.u8string().c_str());SDL_DestroySurface(surface);check(saved,"launcher PNG");
}
void Renderer::mouse(POINT pt,float& x,float& y)const{x=(pt.x-p->ox)/p->sx;y=(pt.y-p->oy)/p->sy;}
uint64_t Renderer::frames()const{return p->count;}
unsigned Renderer::width()const{return p->w;}
unsigned Renderer::height()const{return p->h;}
float Renderer::layoutWidth()const{return p->layout_width;}
const std::string& Renderer::fallback()const{return p->fallback;}
}
