// Mk5Window on Linux/macOS (SDL3 + SDL_GPU), the Original path only: the frame uploaded through a transfer buffer and
// drawn by a nearest SDL_BlitGPUTexture, letterboxed to the frame's physical aspect. Everything runs on the game's thread
// (SDL wants its window and events on one thread, the main one on macOS): Pump handles the events, Present paces the
// producer and draws. The swapchain is acquired without waiting: a frame with no free image is counted as coalesced.
// shortcut: CRT, ScaleFX, SMAA, the TV frame, HDR, the backdrop and the 8x pictures need shaders (DXC SPIR-V, not
// approved yet); they are off and listed as such in presentation_json. Add them with the shaders.
#include "mk5_window.hpp"
#include "mk5_audio_link.hpp"
#include "mk5_audio_output.hpp"
#include "mk5_controls.hpp"
#include "mk5_sdl_input.hpp"
#include "mk5_timing.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>

// The producer's clock, in ns. Not SDL's performance counter: on Linux that is CLOCK_MONOTONIC_RAW, which under WSL2
// ran 3-9% fast against real time (and the 48 kHz device), so the game outran its audio and waited on the full queue.
static uint64_t clock_ns(){return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());}

BootDiInputs Mk5KeyboardInputs(const std::array<bool,256>& keys,BootDiInputs base){   // as mk5_window.cpp (VK_UP 0x26 ...)
    struct Mapping{unsigned key,bit;};
    constexpr Mapping map[]={{0x26,0},{0x28,1},{0x25,2},{0x27,3},{'A',4},{'S',5},{'D',6},
        {'I',8},{'K',9},{'J',10},{'L',11},{'F',12},{'G',13},{'H',14},
        {'5',16},{'6',17},{'1',18},{'2',21},{'V',25},{'B',26},{'Z',28},{'X',29}};
    for(auto m:map)if(keys[m.key])base.in01&=~(1u<<m.bit);
    return base;
}
// The keys the maps name (mk5controls, Mk5KeyboardInputs, mk3host's cabinet switches) and the window's own.
static_assert(mk5sdl::VirtualKey(SDL_SCANCODE_UP)==0x26&&mk5sdl::VirtualKey(SDL_SCANCODE_DOWN)==0x28&&mk5sdl::VirtualKey(SDL_SCANCODE_LEFT)==0x25&&
              mk5sdl::VirtualKey(SDL_SCANCODE_RIGHT)==0x27&&mk5sdl::VirtualKey(SDL_SCANCODE_A)=='A'&&mk5sdl::VirtualKey(SDL_SCANCODE_C)=='C'&&
              mk5sdl::VirtualKey(SDL_SCANCODE_X)=='X'&&mk5sdl::VirtualKey(SDL_SCANCODE_Z)=='Z'&&mk5sdl::VirtualKey(SDL_SCANCODE_I)=='I'&&
              mk5sdl::VirtualKey(SDL_SCANCODE_L)=='L'&&mk5sdl::VirtualKey(SDL_SCANCODE_1)=='1'&&mk5sdl::VirtualKey(SDL_SCANCODE_5)=='5'&&
              mk5sdl::VirtualKey(SDL_SCANCODE_9)=='9'&&mk5sdl::VirtualKey(SDL_SCANCODE_0)=='0'&&mk5sdl::VirtualKey(SDL_SCANCODE_F2)==mk5sdl::winapi::VK_F2&&
              mk5sdl::VirtualKey(SDL_SCANCODE_MINUS)==mk5sdl::winapi::VK_OEM_MINUS&&mk5sdl::VirtualKey(SDL_SCANCODE_EQUALS)==mk5sdl::winapi::VK_OEM_PLUS&&
              mk5sdl::VirtualKey(SDL_SCANCODE_BACKSPACE)==mk5sdl::winapi::VK_BACK&&mk5sdl::VirtualKey(SDL_SCANCODE_F5)==0x74&&
              mk5sdl::VirtualKey(SDL_SCANCODE_F7)==0x76&&mk5sdl::VirtualKey(SDL_SCANCODE_ESCAPE)==0x1b,"scancode -> virtual key");
namespace {
[[noreturn]] void fail(const char* what){throw std::runtime_error(std::string("MK5 SDL window: ")+what+": "+SDL_GetError());}
bool flag(const char* name,bool fallback){
    const char* v=std::getenv(name);if(!v||!*v)return fallback;
    if(std::string(v)!="0"&&std::string(v)!="1")throw std::runtime_error(std::string(name)+" must be 0 or 1");
    return *v=='1';
}
}
struct Mk5Window::Impl {
    unsigned across=4,down=3;bool fullscreen=true,legacy_pacing=false,running=true;
    SDL_Window* window=nullptr;SDL_GPUDevice* device=nullptr;SDL_GPUTexture* texture=nullptr;SDL_GPUTransferBuffer* upload=nullptr;
    unsigned width=0,height=0;std::string present_mode="vsync";
    mk5controls::Config controls;mutable std::array<mk5controls::Socd,2> socd{};mutable unsigned pads=0;
    std::vector<Mk5Window::StateRequest> requests;
    uint64_t frames=0,events=0,displayed=0,coalesced=0,late_frames=0;unsigned hitch_lines=0;
    uint64_t frequency=0,interval=0,next_due=0,work_from=0;unsigned ahead_low=0,ahead_late=0;bool ahead_stopped=false;
    mk5timing::Stats producer_timing,work_timing;
    mk5training::History history;std::vector<uint32_t> overlay;
    std::array<unsigned,4> viewport{};
    void open(){
        if(!SDL_InitSubSystem(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD))fail("init");
        // No shader of our own yet: any backend will do.
        device=SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV|SDL_GPU_SHADERFORMAT_MSL|SDL_GPU_SHADERFORMAT_METALLIB,false,nullptr);
        if(!device)fail("GPU device");
        window=SDL_CreateWindow("TriUnit Recomp | Alt+Enter tela cheia | Esc",int(800*across*3/(down*4)),508,
                                SDL_WINDOW_RESIZABLE|(fullscreen?SDL_WINDOW_FULLSCREEN:0));
        if(!window||!SDL_ClaimWindowForGPUDevice(device,window))fail("window");
        if(SDL_WindowSupportsGPUPresentMode(device,window,SDL_GPU_PRESENTMODE_MAILBOX)){
            if(!SDL_SetGPUSwapchainParameters(device,window,SDL_GPU_SWAPCHAINCOMPOSITION_SDR,SDL_GPU_PRESENTMODE_MAILBOX))fail("present mode");
            present_mode="mailbox";
        }
        // Show the window and finish its fullscreen transition here, before the game's audio starts: on macOS the first
        // event pumps after it run that transition (~150 ms on this thread, the producer's), which emptied the audio
        // queue at the first frame and kept the session on the reserve an underrun restores.
        SDL_SyncWindow(window);SDL_PumpEvents();
    }
    ~Impl(){
        if(device){if(texture)SDL_ReleaseGPUTexture(device,texture);if(upload)SDL_ReleaseGPUTransferBuffer(device,upload);
            if(window)SDL_ReleaseWindowFromGPUDevice(device,window);}
        if(window)SDL_DestroyWindow(window);
        if(device)SDL_DestroyGPUDevice(device);
        SDL_QuitSubSystem(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD);
    }
    void pump(){
        for(SDL_Event e;SDL_PollEvent(&e);){
            switch(e.type){
            case SDL_EVENT_QUIT:case SDL_EVENT_WINDOW_CLOSE_REQUESTED:running=false;break;
            case SDL_EVENT_WINDOW_FOCUS_LOST:++events;break;   // Keys() reads nothing without the focus
            case SDL_EVENT_GAMEPAD_ADDED:SDL_OpenGamepad(e.gdevice.which);break;
            case SDL_EVENT_GAMEPAD_REMOVED:if(SDL_Gamepad* g=SDL_GetGamepadFromID(e.gdevice.which))SDL_CloseGamepad(g);break;
            case SDL_EVENT_KEY_DOWN:case SDL_EVENT_KEY_UP:{
                if(e.key.repeat)break;
                const bool pressed=e.type==SDL_EVENT_KEY_DOWN;const auto s=e.key.scancode;
                if(pressed&&s==SDL_SCANCODE_ESCAPE){running=false;break;}
                if(s==SDL_SCANCODE_F5||s==SDL_SCANCODE_F7){   // F5 saves, F7 loads (the requests wait for a state boundary)
                    if(pressed&&requests.size()<16)requests.push_back(s==SDL_SCANCODE_F5?StateRequest::Save:StateRequest::Load);
                    break;}
                if(pressed&&s==SDL_SCANCODE_RETURN&&(e.key.mod&SDL_KMOD_ALT)){
                    SDL_SetWindowFullscreen(window,!(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN));break;}
                ++events;break;
            }
            default:break;
            }
        }
    }
    void draw(const std::vector<uint32_t>& pixels,unsigned w,unsigned h){
        if(w!=width||h!=height){
            if(texture)SDL_ReleaseGPUTexture(device,texture);
            if(upload)SDL_ReleaseGPUTransferBuffer(device,upload);
            SDL_GPUTextureCreateInfo ti{};ti.type=SDL_GPU_TEXTURETYPE_2D;ti.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
            ti.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER;ti.width=w;ti.height=h;ti.layer_count_or_depth=1;ti.num_levels=1;
            texture=SDL_CreateGPUTexture(device,&ti);
            SDL_GPUTransferBufferCreateInfo bi{};bi.usage=SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;bi.size=w*h*4;
            upload=SDL_CreateGPUTransferBuffer(device,&bi);
            if(!texture||!upload)fail("frame resources");
            width=w;height=h;
        }
        // R8G8B8A8 bytes from 0xAARRGGBB words, opaque; the training overlay (mk5_training.hpp) wins where it is drawn.
        auto* out=static_cast<uint32_t*>(SDL_MapGPUTransferBuffer(device,upload,true));if(!out)fail("map");
        const bool over=overlay.size()==pixels.size();
        for(size_t i=0;i<pixels.size();++i){const uint32_t v=over&&(overlay[i]>>24)?overlay[i]:pixels[i];
            out[i]=0xff000000u|(v&0xff00u)|((v>>16)&0xffu)|((v&0xffu)<<16);}
        SDL_UnmapGPUTransferBuffer(device,upload);
        SDL_GPUCommandBuffer* cmd=SDL_AcquireGPUCommandBuffer(device);if(!cmd)fail("command buffer");
        SDL_GPUCopyPass* copy=SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTextureTransferInfo from{};from.transfer_buffer=upload;
        SDL_GPUTextureRegion to{};to.texture=texture;to.w=w;to.h=h;to.d=1;
        SDL_UploadToGPUTexture(copy,&from,&to,true);SDL_EndGPUCopyPass(copy);
        SDL_GPUTexture* target=nullptr;Uint32 tw=0,th=0;
        if(!SDL_AcquireGPUSwapchainTexture(cmd,window,&target,&tw,&th))fail("swapchain");
        if(target&&tw&&th){
            // The largest rectangle of the physical aspect, centred; the rest cleared black.
            unsigned vw=tw,vh=unsigned(uint64_t(tw)*down/across);
            if(vh>th){vh=th;vw=unsigned(uint64_t(th)*across/down);}
            viewport={(tw-vw)/2,(th-vh)/2,vw,vh};
            SDL_GPUBlitInfo blit{};blit.source.texture=texture;blit.source.w=w;blit.source.h=h;
            blit.destination.texture=target;blit.destination.x=viewport[0];blit.destination.y=viewport[1];
            blit.destination.w=vw;blit.destination.h=vh;blit.load_op=SDL_GPU_LOADOP_CLEAR;blit.clear_color={0,0,0,1};
            blit.filter=SDL_GPU_FILTER_NEAREST;SDL_BlitGPUTexture(cmd,&blit);++displayed;
        }else ++coalesced;
        if(!SDL_SubmitGPUCommandBuffer(cmd))fail("submit");
    }
    void present(const std::vector<uint32_t>& pixels,unsigned w,unsigned h,const std::vector<uint32_t>& backdrop,
                 const std::vector<mk5training::Box>& boxes){
        if(!running)return;
        if(!w||!h||pixels.size()!=size_t(w)*h)throw std::runtime_error("MK5 window requires complete RGB frame");
        if(!backdrop.empty()&&backdrop.size()!=pixels.size())throw std::runtime_error("MK5 window requires complete backdrop frame");
        const uint64_t entry=clock_ns(),audio=uint64_t(std::max<int64_t>(0,mk5audio::push_ticks.exchange(0)));
        if(work_from&&frames>=60){work_timing.duration(entry-work_from,frequency);late_frames+=next_due&&entry>next_due;
            // A frame over 25 ms, as mk5_window.cpp records it: work since the last present and, of it, the wait in the
            // audio sink (a full queue). The other sections (issue #28) are not measured here yet.
            if(hitch_lines<200&&entry-work_from>25000000ull){++hitch_lines;
                std::fprintf(stderr,"{\"hitch_frame\":%llu,\"work_ms\":%.2f,\"audio\":%.2f}\n",static_cast<unsigned long long>(frames),
                             double(entry-work_from)/1e6,double(audio)/1e6);}}
        if(!(legacy_pacing&&mk5audio::GameAudioUsesOutputClock())){
            // The native raster clock and the run-ahead guard of mk5_window.cpp's present_frame, in clock_ns.
            uint64_t now=clock_ns();
            if(controls.runAhead&&!ahead_stopped&&frames>=60){
                const int reserve=mk5audio::output_reserve_percent;
                ahead_late=next_due>now?0:ahead_late+1;
                ahead_low=reserve>=0&&reserve<50?ahead_low+1:0;
                ahead_stopped=ahead_low>=8||(ahead_late>=4&&reserve>=0&&reserve<75);
            }
            if(next_due>now){std::this_thread::sleep_until(std::chrono::steady_clock::time_point(std::chrono::nanoseconds(next_due)));now=clock_ns();}
            const bool output_clock=mk5audio::GameAudioUsesOutputClock();const int reserve=mk5audio::output_reserve_percent;
            next_due=mk5timing::ProducerDeadline(next_due,now,mk5timing::ProducerInterval(interval,output_clock,reserve),output_clock,reserve>=100);
        }
        if(controls.training){for(unsigned p=0;p<2;++p)history.Push(p,mk5training::held[p]);mk5training::Draw(overlay,w,h,history,boxes);}
        else overlay.clear();
        draw(pixels,w,h);
        const uint64_t stamp=clock_ns();if(frames>=60)producer_timing.observe(stamp,frequency);
        work_from=stamp;++frames;
    }
};
Mk5Window::Mk5Window(bool,unsigned across,unsigned down):impl(std::make_unique<Impl>()){
    impl->across=across;impl->down=down;
    impl->fullscreen=flag("MK1_FULLSCREEN",true);impl->legacy_pacing=flag("MK1_DIAGNOSTIC_LEGACY_PACING",false);
    if(const char* text=std::getenv("MK1_CONTROLS");text&&*text&&(std::string(text).size()>=4096||!mk5controls::parse(text,impl->controls)))
        throw std::runtime_error("MK1_CONTROLS is invalid");
    impl->frequency=1000000000ull;impl->interval=(impl->frequency*146234+4000000)/8000000;
    impl->open();
}
Mk5Window::~Mk5Window()=default;
bool Mk5Window::Pump(){impl->pump();return impl->running;}
void Mk5Window::Mark(Section){}
std::vector<Mk5Window::StateRequest> Mk5Window::TakeStateRequests(){return std::exchange(impl->requests,{});}
BootDiInputs Mk5Window::Inputs(BootDiInputs base)const{
    const auto keys=mk5sdl::Keys();const auto& c=impl->controls;
    std::array<uint32_t,2> held{{mk5controls::from_keys(c,0,keys),mk5controls::from_keys(c,1,keys)}};
    const auto pads=mk5sdl::Pads();impl->pads=unsigned(pads.size());
    for(unsigned p=0;p<2&&p<pads.size();++p)held[p]|=mk5controls::from_pad(c,p,pads[p].buttons,pads[p].directions);
    for(unsigned p=0;p<2;++p){held[p]=mk5controls::clean(held[p],c.socd,impl->socd[p]);mk5training::held[p]=held[p];}
    base.in01=mk5controls::shared(held[0],held[1],base.in01,true);
    return base;
}
bool Mk5Window::RunAhead()const{return impl->controls.runAhead&&!impl->ahead_stopped;}
bool Mk5Window::Training()const{return impl->controls.training;}
void Mk5Window::Present(const std::vector<uint32_t>& pixels,unsigned width,unsigned height,const std::vector<uint32_t>& backdrop,
                        const mk5presentation::FighterFrame&,const std::vector<mk5training::Box>& boxes,const mk5draw::Frame&,
                        const std::vector<uint8_t>&){impl->present(pixels,width,height,backdrop,boxes);}
// Nothing is swapped: the caller's buffers keep this frame, which the contract allows (no frame's content to read).
void Mk5Window::PresentSwap(std::vector<uint32_t>& pixels,unsigned width,unsigned height,std::vector<uint32_t>& backdrop,
                            mk5presentation::FighterFrame&,const std::vector<mk5training::Box>& boxes,mk5draw::Frame&,
                            std::vector<uint8_t>*){impl->present(pixels,width,height,backdrop,boxes);}
void Mk5Window::Frontier(uint32_t pc){
    char title[128];std::snprintf(title,sizeof title,"TriUnit Recomp | fronteira 0x%08x | Esc para fechar",unsigned(pc));
    SDL_SetWindowTitle(impl->window,title);
}
uint64_t Mk5Window::frames()const{return impl->frames;}
uint64_t Mk5Window::input_events()const{return impl->events;}
bool Mk5Window::GraphicsValidationEnabled()const{return false;}
std::string Mk5Window::presentation_json(bool)const{
    const auto& i=*impl;std::ostringstream s;
    s<<"{\"renderer\":\"SDL_GPU-"<<SDL_GetGPUDeviceDriver(i.device)<<"\",\"video_driver\":\""<<SDL_GetCurrentVideoDriver()<<"\""
     <<",\"present_mode\":\""<<i.present_mode<<"\",\"fullscreen_start\":"<<(i.fullscreen?"true":"false")
     <<",\"gamepads_connected\":"<<i.pads<<",\"native_frame_ms\":18.27925"
     <<",\"run_ahead\":\""<<(!i.controls.runAhead?"off":i.ahead_stopped?"stopped":"on")<<"\""
     <<",\"audio_reserve_percent\":"<<mk5audio::output_reserve_percent.load()
     <<",\"producer_intervals\":"<<i.producer_timing.json()<<",\"producer_work_ms\":"<<i.work_timing.json()<<",\"late_frames\":"<<i.late_frames<<",\"hitch_lines\":"<<i.hitch_lines
     <<",\"submitted_frames\":"<<i.frames<<",\"displayed_frames\":"<<i.displayed<<",\"coalesced_host_frames\":"<<i.coalesced
     <<",\"filter\":\"nearest\",\"source_width\":"<<i.width<<",\"source_height\":"<<i.height
     <<",\"viewport_x\":"<<i.viewport[0]<<",\"viewport_y\":"<<i.viewport[1]<<",\"viewport_width\":"<<i.viewport[2]<<",\"viewport_height\":"<<i.viewport[3]
     <<",\"physical_aspect\":\""<<(i.across*3==i.down*4?"4:3":"wide")<<"\""
     <<",\"off\":[\"backdrop\",\"fighters_8x\",\"scenery_8x\",\"crt\",\"scalefx\",\"smaa\",\"cas\",\"bilateral\",\"bezel\",\"hdr\",\"high_refresh\",\"emissive\",\"graphics_validation\",\"work_sections\"]"
     <<",\"off_reason\":\"the SDL_GPU shaders need the DXC SPIR-V, not approved yet\"}";
    return s.str();
}
