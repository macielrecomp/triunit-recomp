// Mk5Window on Linux/macOS (SDL3 + SDL_GPU). Everything runs on the game's thread (SDL wants its window and events on
// one thread, the main one on macOS): Pump handles the events, Present paces the producer and draws. The swapchain is
// acquired without waiting: a frame with no free image is counted as coalesced.
// The presentation pass of mk5_window.cpp, from the same HLSL (tools/window/shaders.py builds it for SDL_GPU into
// generated/tools/game-shaders): the sampler (MK1_FILTER), the CRT presets, the ARCADE and WARM colours, brightness, the
// integer scales, the TV frame and the training overlay, over the same viewport and constants as Windows. Without those
// files the frame is blitted nearest, letterboxed, as before them.
// The chain before it too: ScaleFX, SMAA, the bilateral filter and CAS (MK1_SCALEFX, MK1_SMAA, MK1_BILATERAL, MK1_CAS).
// And the Remastered pictures of mk5_window.cpp's prepare_frame and upload: the stage at 4x (the backdrop's bicubic, the
// fighters' layers composed at 4x, MK1's stars) and the HUD's and a chosen screen's text at 8x (the atlas, the writers'
// map and the places), from the same headers, on the game's thread (prepare_ms in the log).
// The fighters at 8x too (MK1_FIGHTERS_8X, Hi-Res Art): their pictures read by mk5_large_store.hpp with SDL's PNG loader,
// composed into tiles of an 8x texture of the frame, with mk5_window.cpp's guard for a session that runs late.
// The TV frame is the one drawn in code or the user's own picture (MK1_BEZEL_IMAGE, mk5_user_bezel.hpp); a picture that
// cannot be used leaves the drawn frame, and the log says why (on Windows the game stops).
// The MK1 stages painted on the GPU (mk5_stage_gpu.hpp): paint_stage makes the passes of that header's Pipeline, from the
// shaders tools/window/shaders.py builds of its texts; the CPU's passes draw a stage whose shaders are not there.
// HDR (MK1_HDR) is macOS's EDR: the frame drawn into a BGRA8 scene, then mk5_hdr.hpp's pass (tools/window/shaders.py edr)
// into an extended linear swap chain, with the ARCADE curve, the highlights and the emissive masks of Windows; paper white
// is the system's SDR white (1) and the peak its headroom now, so MK1_HDR_PAPER_WHITE and MK1_HDR_PEAK are not used here.
// shortcut: the 8x scenery is not drawn yet (off unless asked on Windows too); presentation_json lists it as off.
#include "mk5_window.hpp"
#include "mk5_audio_link.hpp"
#include "mk5_audio_output.hpp"
#include "mk5_bezel.hpp"
#include "mk5_controls.hpp"
#include "mk5_crt.hpp"
#include "mk5_hud_8x.hpp"
#include "mk5_large_store.hpp"
#include "mk5_look.hpp"
#include "mk5_look23.hpp"
#include "mk5_pieces_8x.hpp"
#include "mk5_sdl_input.hpp"
#include "mk5_smaa_shader.hpp"   // SMAA's area and search tables (the upstream LUTs)
#include "mk5_stage_bicubic.hpp"
#include "mk5_stage_gpu.hpp"
#include "mk5_timing.hpp"
#include "mk5_user_bezel.hpp"
#include "mk5_video.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <mutex>
#include <thread>
#include <unordered_set>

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
std::string env(const char* name){const char* v=std::getenv(name);return v?std::string(v):std::string();}
// The presentation settings of mk5_window.cpp (Impl::settings), read and checked as there.
struct Look {
    mk5video::Sampling filter=mk5video::Sampling::nearest;unsigned scale_mode=0,scalefx=0,cas=0,bilateral=0;
    mk5crt::Settings crt;bool bezel=true,fill=false,smaa=false;std::string bezel_image;bool painted=false;int color_mode=0,brightness=100,hdr_mode=0;unsigned highlights=0;
    void load(){
        const auto sampling=env("MK1_FILTER");const auto& names=mk5video::sampling_names;
        const auto found=std::find(names.begin(),names.end(),sampling);
        if(!sampling.empty()&&found==names.end())throw std::runtime_error("MK1_FILTER must be nearest, linear, sharp-bilinear or bicubic");
        if(!sampling.empty())filter=mk5video::Sampling(found-names.begin());
        const auto percent=[](const char* key){
            const auto value=env(key);if(value.empty())return 0u;
            if(value.size()>3||value.find_first_not_of("0123456789")!=std::string::npos||std::stoul(value)>100)
                throw std::runtime_error(std::string(key)+" must be an integer from 0 to 100");
            return unsigned(std::stoul(value));};
        scalefx=percent("MK1_SCALEFX");cas=percent("MK1_CAS");bilateral=percent("MK1_BILATERAL");
        const auto scale=env("MK1_SCALE_MODE");
        if(!scale.empty()){
            if(scale.size()!=1||scale.front()<'0'||scale.front()>'5')throw std::runtime_error("MK1_SCALE_MODE must be an integer from 0 to 5");
            scale_mode=unsigned(scale.front()-'0');}
        crt.load(env);
        smaa=flag("MK1_SMAA",false);bezel=flag("MK1_BEZEL",true);fill=flag("MK1_FILL",false);
        const auto palette=env("MK1_COLOR");
        if(!palette.empty()&&palette!="original"&&palette!="arcade"&&palette!="warm")throw std::runtime_error("MK1_COLOR must be original, arcade or warm");
        color_mode=palette=="arcade"?1:(palette=="warm"?2:0);
        const auto light=env("MK1_BRIGHTNESS");
        if(!light.empty()&&light!="80"&&light!="90"&&light!="100"&&light!="110"&&light!="120")throw std::runtime_error("MK1_BRIGHTNESS must be 80, 90, 100, 110 or 120");
        brightness=light.empty()?100:std::stoi(light);
        bezel_image=env("MK1_BEZEL_IMAGE");
        const auto mode=env("MK1_HDR");   // mk5_window.cpp settings: off, auto (an HDR display) or force
        if(!mode.empty()&&mode!="off"&&mode!="auto"&&mode!="force")throw std::runtime_error("MK1_HDR must be off, auto or force");
        hdr_mode=mode=="auto"?1:mode=="force"?2:0;highlights=percent("MK1_HDR_HIGHLIGHTS");
    }
    unsigned prefilter_passes()const{return unsigned(bilateral!=0)+unsigned(cas!=0);}
    bool chain()const{return scalefx||smaa||prefilter_passes();}
    // mk5_window.cpp's decode_phosphor: once a pass sits before it or the sampler filters, Phosphor decodes in the shader.
    // Here also where a stage may be painted on the GPU (painted): its passes read the 4x picture as it is, not through sRGB.
    bool decode_phosphor()const{return crt.phosphor()&&(chain()||painted||filter!=mk5video::Sampling::nearest);}
};
// generated/tools/game-shaders (tools/window/shaders.py) above the game's executable: the release and a checkout keep
// the games under build/native or generated/<game>. MK5_GAME_SHADERS names another folder (work on the shaders).
// `name` in a folder above the game's executable, or empty.
std::filesystem::path above(const char* name){
    const char* base=SDL_GetBasePath();std::filesystem::path at=std::filesystem::u8path(base?base:"");
    for(int up=0;up<10&&!at.empty();++up){
        std::error_code error;if(std::filesystem::is_regular_file(at/name,error))return at/name;
        const auto parent=at.parent_path();if(parent==at){break;}at=parent;
    }
    return {};
}
std::filesystem::path shader_folder(){
    if(const auto named=env("MK5_GAME_SHADERS");!named.empty())return std::filesystem::u8path(named);
    return above("generated/tools/game-shaders/manifest.json").parent_path();
}
// A Hi-Res Art picture (mk5_large_store.hpp's reader, on its thread): the PNG as 0xAARRGGBB words, or null.
std::shared_ptr<mk5presentation::LargeFighter> read_png(const std::filesystem::path& path){
    SDL_Surface* loaded=SDL_LoadPNG(path.u8string().c_str());if(!loaded){return nullptr;}
    SDL_Surface* argb=SDL_ConvertSurface(loaded,SDL_PIXELFORMAT_ARGB8888);SDL_DestroySurface(loaded);if(!argb){return nullptr;}
    auto art=std::make_shared<mk5presentation::LargeFighter>();art->width=unsigned(argb->w);art->height=unsigned(argb->h);
    art->pixels.resize(size_t(art->width)*art->height);
    for(unsigned y=0;y<art->height;++y)
        std::memcpy(art->pixels.data()+size_t(y)*art->width,static_cast<const unsigned char*>(argb->pixels)+size_t(y)*size_t(argb->pitch),size_t(art->width)*4);
    SDL_DestroySurface(argb);return art;
}
std::string slurp(const std::filesystem::path& path){
    std::ifstream file(path,std::ios::binary);return {std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
}
// mk5_window.cpp's bezel_area: the glass, or Phosphor's whole-line raster inside it.
mk5crt::Viewport bezel_area(const mk5bezel::Tv& tv,unsigned source_height,const mk5crt::Settings& crt){
    const float w=float(tv.right-tv.left),h=float(tv.bottom-tv.top);
    if(!crt.phosphor())return {float(tv.left),float(tv.top),w,h};
    auto area=mk5crt::phosphor_viewport(unsigned(w),unsigned(h),source_height);
    area.x+=float(tv.left);area.y+=float(tv.top);return area;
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
    // The presentation pass (empty `shaders`: the nearest blit). The 8 textures of mk5crt::shader: the frame, then the
    // Remastered ones (4x stage, 8x fighters, writers, places, atlas, shadows, the stage painted on the GPU), here 1x1
    // stand-ins its flags never read.
    Look look;std::filesystem::path shaders;std::string shader_error;
    SDL_GPUGraphicsPipeline *main_pipeline=nullptr,*overlay_pipeline=nullptr,*bezel_pipeline=nullptr;SDL_GPUSampler* linear=nullptr;
    SDL_GPUTexture *overlay_texture=nullptr,*bezel_texture=nullptr;std::array<SDL_GPUTexture*,6> standins{};bool standins_ready=false;
    SDL_GPUTransferBuffer *overlay_upload=nullptr,*bezel_upload=nullptr;unsigned overlay_w=0,overlay_h=0;
    mk5bezel::Tv tv;std::vector<uint32_t> bezel_pixels;bool bezel_dirty=false;
    std::shared_ptr<mk5presentation::LargeFighter> user_frame;std::string bezel_refused;   // the user's picture, read once; why it is not shown
    // The chain before the presentation pass (mk5_window.cpp draw): ScaleFX's five passes (1x RGBA32F, the last BGRA8 at
    // 3x), SMAA's three at the scaled size (edges RG8, weights RGBA8, the blend BGRA8), then the prefilters (BGRA8).
    std::array<SDL_GPUGraphicsPipeline*,5> scalefx_pipelines{};std::array<SDL_GPUGraphicsPipeline*,3> smaa_pipelines{};
    SDL_GPUGraphicsPipeline* prefilter_pipeline=nullptr;SDL_GPUSampler* point=nullptr;
    std::array<SDL_GPUTexture*,5> scalefx_images{};std::array<SDL_GPUTexture*,3> smaa_images{};std::array<SDL_GPUTexture*,2> prefiltered{};
    SDL_GPUTexture *smaa_area=nullptr,*smaa_search=nullptr,*float_standin=nullptr;bool smaa_lut_ready=false;unsigned chain_w=0,chain_h=0;
    // The Remastered pictures (mk5_window.cpp prepare_frame, upload and upload_pieces, without the 8x fighters and the 8x
    // scenery): the stage at 4x and the HUD's pictures. The atlas (kAtlas square) keeps the blocks' pictures from its top
    // and the HUD's from its bottom; a frame's new pictures go through atlas_upload (at most kAtlasUpload bytes a frame).
    mk5presentation::HudPictures hud_pictures,screen_text;mk5select::Maker select_maker;mk5presentation::PieceFrame pieces;std::vector<uint32_t> scaled;
    SDL_GPUTexture *stage_texture=nullptr,*writer_texture=nullptr,*shadow_texture=nullptr,*place_texture=nullptr,*atlas=nullptr;
    SDL_GPUTransferBuffer *stage_upload=nullptr,*writer_upload=nullptr,*place_upload=nullptr,*atlas_upload=nullptr;
    unsigned stage_w=0,stage_h=0,pieces_w=0,pieces_h=0,place_width=0;size_t atlas_upload_size=0;bool shadow_cleared=false;
    std::array<std::map<const mk5presentation::LargeFighter*,std::pair<int,int>>,2> atlas_at;      // a picture's place in the atlas
    std::array<std::vector<std::shared_ptr<const mk5presentation::LargeFighter>>,2> atlas_held;    // the pictures it holds (kept alive)
    std::array<mk5presentation::AtlasShelf,2> shelf;
    struct AtlasCopy{Uint32 offset;unsigned width,height;int x,y;};std::vector<AtlasCopy> atlas_copies;
    static constexpr unsigned kAtlas=8192;static constexpr size_t kAtlasUpload=size_t(96)<<20;
    mk5timing::Stats prepare_timing;uint64_t stage_frames=0,piece_frames=0,piece_pixels=0,hud_made=0;
    // The 8x fighters (mk5_window.cpp: large_store, the 8x texture, the guard): a texture of the whole frame at 8x that
    // receives only the fighters' tiles, last frame's tiles emptied before this frame's are written (large_copies, made
    // in draw_shaded's copy pass). guard: 0 armed, 1 testing at 4x, 2 stopped (4x kept), 3 restored (8x, no more tests).
    std::unique_ptr<mk5presentation::LargeStore> large_store;std::vector<mk5presentation::LargeTile> tiles;
    SDL_GPUTexture* large_texture=nullptr;SDL_GPUTransferBuffer* large_upload=nullptr;size_t large_upload_size=0;
    unsigned large_w=0,large_h=0;bool large_cleared=false;
    struct Box{unsigned x,y,w,h;};std::vector<Box> large_boxes;   // the tiles in the texture now
    struct LargeCopy{Uint32 offset;Box box;};std::vector<LargeCopy> large_copies;
    unsigned guard=0,guard_late=0;uint64_t guard_at=0,late_next=0;std::array<uint64_t,8> late_at{};bool large_stopped=false;
    uint64_t large_frames=0;
    mk5presentation::FighterFrame held;mk5draw::Frame held_draws;   // Present's copies: prepare takes a frame apart
    // HDR (macOS EDR): the scene (BGRA8, the output's size) the passes draw into, the EDR pass, the emissive mask (R8, the
    // frame's size, ARCADE only). hdr_state: 0 off, 1 on, 2 no HDR display (auto), 3 no extended linear swap chain.
    struct Shown{const std::vector<uint32_t>* image=nullptr;bool stage=false,fighters=false,pieces=false,large=false,painted=false;};   // what prepare() made of a frame
    // The MK1 stages painted on the GPU (mk5_stage_gpu.hpp Pipeline): each stage's three pipelines, made on a thread of their
    // own from the session's start (ready: bit arena - 1), the passes' images, and the frame's pass.
    struct StageGpu{
        SDL_GPUGraphicsPipeline *lattice=nullptr,*masks=nullptr,*actors=nullptr;std::array<std::array<SDL_GPUGraphicsPipeline*,3>,mk5stagegpu::kStages+1> stage{};
        std::array<SDL_GPUGraphicsPipeline*,5> select{};SDL_GPUTexture *sheet=nullptr,*text=nullptr,*rock=nullptr;std::array<SDL_GPUTexture*,3> baked{};decltype(mk5select::Screen::sheet) held{};   // the select screen (mk5_select.hpp): Scene, Floor, Text, Post, Bake;
        bool sheet_fresh=false,stone=false,lettered=false;std::array<int,4> cursors{};unsigned rw=0,rh=0;   // its sheet, whether the levels are due, baked holds its lit stone and text its letters
        std::thread maker;std::atomic<uint32_t> ready{0};std::atomic<bool> stop{false};
        SDL_GPUTexture *noise=nullptr,*figures=nullptr,*scene=nullptr,*floor=nullptr,*out=nullptr,*colours=nullptr,*kinds=nullptr;std::array<SDL_GPUTexture*,4> prep{};
        std::array<SDL_GPUTexture*,mk5stagegpu::kStages+1> art{};   // a stage's picture of figures (mk5stagegpu::LoadArt), nullptr: it has none
        SDL_GPUSampler *clamp=nullptr,*wrap=nullptr;SDL_GPUTransferBuffer* upload=nullptr;
        unsigned width=0,height=0,pw=0,ph=0,ow=0,oh=0;float rung=1;std::atomic<unsigned> step{0};bool noise_ready=false,due=false;uint64_t frames=0;   // due: the pass is not in `out` yet
        mk5stage::StagePass pass;
        // The ladder's rung (step) and the guard's verdict (mk5stagegpu::Ladder): SDL has no GPU clock, so a thread looks at the fence of a painted frame's work,
        // submitted apart from the pass over the window's image (which may wait for the display). `lock` holds `sent`.
        std::thread watch;std::mutex lock;std::condition_variable wake;SDL_GPUFence* sent=nullptr;
    };
    std::unique_ptr<StageGpu> stage_gpu;std::string stage_shot;   // MK1_STAGE_SHOT, as mk5_window.cpp's (SDR; rows in the swap chain's format)
    // MK1_HIGH_REFRESH: the frame last drawn (its textures stay) and the display's cadence; repeats: presents of it again.
    struct Last{SDL_GPUTexture* input=nullptr;Shown shown;unsigned w=0,h=0;bool over=false,lit=false,valid=false;} last;
    bool high_refresh=false;unsigned display_hz=0;mk5timing::Cadence repeat_clock;uint64_t repeats=0,repeat_misses=0;
    mk5timing::Stats acquire_timing,repeat_acquire_timing;   // the swap chain image's wait (Metal's nextDrawable), new frames and repeats
    bool hdr=false;int hdr_state=0;float headroom=1;SDL_GPUGraphicsPipeline* hdr_pipeline=nullptr;
    SDL_GPUTexture *scene=nullptr,*emissive_texture=nullptr;SDL_GPUTransferBuffer* emissive_upload=nullptr;
    unsigned scene_w=0,scene_h=0,emissive_w=0,emissive_h=0;
    void open(){
        if(!SDL_InitSubSystem(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD))fail("init");
        device=SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV|SDL_GPU_SHADERFORMAT_MSL|SDL_GPU_SHADERFORMAT_METALLIB,false,nullptr);
        if(!device)fail("GPU device");
        // Native pixels (Retina): Phosphor and the integer scales count them, as Windows' swap chain does without scaling.
        window=SDL_CreateWindow("TriUnit Recomp | Alt+Enter tela cheia | Esc",int(800*across*3/(down*4)),508,
                                SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY|(fullscreen?SDL_WINDOW_FULLSCREEN:0));
        if(!window||!SDL_ClaimWindowForGPUDevice(device,window))fail("window");
        const bool mailbox=SDL_WindowSupportsGPUPresentMode(device,window,SDL_GPU_PRESENTMODE_MAILBOX);
        if(mailbox){
            if(!SDL_SetGPUSwapchainParameters(device,window,SDL_GPU_SWAPCHAINCOMPOSITION_SDR,SDL_GPU_PRESENTMODE_MAILBOX))fail("present mode");
            present_mode="mailbox";
        }
        // HDR (mk5_window.cpp enable_hdr): auto wants the display's HDR on (macOS: System Settings > Displays > High Dynamic
        // Range), force only the swap chain; the game area and the TV frame stay in SDR whites, as on Windows.
        if(look.hdr_mode){
            const bool display=SDL_GetBooleanProperty(SDL_GetDisplayProperties(SDL_GetDisplayForWindow(window)),SDL_PROP_DISPLAY_HDR_ENABLED_BOOLEAN,false);
            if(!SDL_WindowSupportsGPUSwapchainComposition(device,window,SDL_GPU_SWAPCHAINCOMPOSITION_HDR_EXTENDED_LINEAR))hdr_state=3;
            else if(!display&&look.hdr_mode==1)hdr_state=2;
            else if(SDL_SetGPUSwapchainParameters(device,window,SDL_GPU_SWAPCHAINCOMPOSITION_HDR_EXTENDED_LINEAR,mailbox?SDL_GPU_PRESENTMODE_MAILBOX:SDL_GPU_PRESENTMODE_VSYNC)){hdr=true;hdr_state=1;}
            else hdr_state=3;
        }
        mk5look23::emissive_wanted=hdr&&look.color_mode==1;   // the masks cost CPU only where shown
        // Show the window and finish its fullscreen transition here, before the game's audio starts: on macOS the first
        // event pumps after it run that transition (~150 ms on this thread, the producer's), which emptied the audio
        // queue at the first frame and kept the session on the reserve an underrun restores.
        SDL_SyncWindow(window);SDL_PumpEvents();
        show_loading();
        // The display's rate for MK1_HIGH_REFRESH's repeats (mk5_window.cpp: at most 360 Hz; presentation only).
        const SDL_DisplayMode* mode=SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
        display_hz=mode&&mode->refresh_rate>1?unsigned(std::lround(mode->refresh_rate)):60;
        repeat_clock.interval=1000000000ull/std::min(360u,display_hz);
        // The shaders (a first session compiles them: ~0.8 s on an M4, then the system's cache) and the TV frame at the
        // window's size, here too: before the audio starts.
        try{
            shaders=shader_folder();if(shaders.empty())throw std::runtime_error("generated/tools/game-shaders not found");
            // Not on Mesa's software Vulkan (llvmpipe: no GPU driver, a virtual machine), unless asked: it can take minutes to
            // compile one of the stages' shaders.
            const std::string asked=env("MK1_STAGE_GPU"),gpu=SDL_GetStringProperty(SDL_GetGPUDeviceProperties(device),SDL_PROP_GPU_DEVICE_NAME_STRING,"");
            look.painted=mk5stage::gpu_width&&asked!="0"&&(asked=="1"||gpu.find("llvmpipe")==std::string::npos);
            make_pipelines();if(look.painted)make_stage_gpu(asked!="1");
            if(look.bezel){int pw=0,ph=0;SDL_GetWindowSizeInPixels(window,&pw,&ph);prepare_bezel(unsigned(std::max(1,pw)),unsigned(std::max(1,ph)));}
        }catch(const std::exception& error){release_shaded();shaders.clear();shader_error=error.what();
            for(char& ch:shader_error)if(ch=='"'||ch=='\\'||static_cast<unsigned char>(ch)<0x20)ch='\'';}   // into presentation_json as it is
    }
    // The loading picture until the game's first frame (mk5_window.cpp's Loading; without its moving bar: this thread is the
    // one that loads the game). Never an error: without the picture the window opens black.
    void show_loading(){
        int pw=0,ph=0;SDL_GetWindowSizeInPixels(window,&pw,&ph);const auto file=above("docs/assets/brand/triunit-loading.png");
        SDL_Surface* loaded=file.empty()||pw<8||ph<8?nullptr:SDL_LoadPNG(file.u8string().c_str());if(!loaded)return;
        const int vw=std::min(pw,int(int64_t(ph)*across/down)),vh=int(int64_t(vw)*down/across),w=std::min(vw,pw*42/100),h=std::min(vh,w*loaded->h/loaded->w);
        SDL_Surface* argb=SDL_ConvertSurface(loaded,SDL_PIXELFORMAT_ARGB8888);SDL_DestroySurface(loaded);
        SDL_Surface* art=argb?SDL_ScaleSurface(argb,w,h,SDL_SCALEMODE_LINEAR):nullptr;SDL_DestroySurface(argb);if(!art)return;
        std::vector<uint32_t> canvas(size_t(vw)*size_t(vh),0xff000000u);
        for(int y=0;y<h;++y)std::memcpy(canvas.data()+size_t((vh-h)/2+y)*size_t(vw)+size_t((vw-w)/2),static_cast<const unsigned char*>(art->pixels)+size_t(y)*size_t(art->pitch),size_t(w)*4);
        SDL_DestroySurface(art);
        if(hdr){   // the swap chain is linear
            std::array<uint32_t,256> linear_of{};for(unsigned v=0;v<256;++v)linear_of[v]=uint32_t(std::lround(255*std::pow(v/255.0,2.2)));
            for(auto& v:canvas)v=0xff000000u|(linear_of[(v>>16)&255]<<16)|(linear_of[(v>>8)&255]<<8)|linear_of[v&255];
        }
        try{draw(canvas,unsigned(vw),unsigned(vh),{},held,{},held_draws);}catch(const std::exception&){}
        displayed=coalesced=0;   // no game frame
    }
    SDL_GPUShader* shader(const std::string& name,SDL_GPUShaderStage stage,unsigned samplers,unsigned uniforms,const char* entry=nullptr){
        const bool msl=!(SDL_GetGPUShaderFormats(device)&SDL_GPU_SHADERFORMAT_SPIRV);
        const auto path=shaders/(name+(msl?".msl":".spv"));const auto code=slurp(path);
        if(code.empty())throw std::runtime_error("game shader missing: "+path.u8string());
        SDL_GPUShaderCreateInfo info{};info.code=reinterpret_cast<const Uint8*>(code.data());info.code_size=code.size();
        info.entrypoint=entry?entry:stage==SDL_GPU_SHADERSTAGE_VERTEX?"vs":"ps";   // tools/window/shaders.py variants()
        info.format=msl?SDL_GPU_SHADERFORMAT_MSL:SDL_GPU_SHADERFORMAT_SPIRV;
        // Metal: the uniforms the shader reads, from its text (a compiler drops a buffer no code reads); SPIR-V: as declared.
        if(msl)uniforms=code.find("[[buffer(0)]]")!=std::string::npos?1u:0u;
        info.stage=stage;info.num_samplers=samplers;info.num_uniform_buffers=uniforms;
        auto* made=SDL_CreateGPUShader(device,&info);
        if(!made)throw std::runtime_error("game shader "+name+": "+SDL_GetError());
        return made;
    }
    SDL_GPUGraphicsPipeline* pipeline(SDL_GPUShader* vs,SDL_GPUShader* ps,bool blend,SDL_GPUTextureFormat target=SDL_GPU_TEXTUREFORMAT_INVALID,unsigned targets=1){
        std::array<SDL_GPUColorTargetDescription,4> colors{};auto& color=colors[0];color.format=target!=SDL_GPU_TEXTUREFORMAT_INVALID?target:SDL_GetGPUSwapchainTextureFormat(device,window);
        if(blend){auto& b=color.blend_state;b.enable_blend=true;b.color_blend_op=b.alpha_blend_op=SDL_GPU_BLENDOP_ADD;
            b.src_color_blendfactor=SDL_GPU_BLENDFACTOR_SRC_ALPHA;b.dst_color_blendfactor=SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            b.src_alpha_blendfactor=SDL_GPU_BLENDFACTOR_ZERO;b.dst_alpha_blendfactor=SDL_GPU_BLENDFACTOR_ONE;}   // the alpha stays the picture's (HDR: its light)
        colors.fill(SDL_GPUColorTargetDescription(color));
        SDL_GPUGraphicsPipelineCreateInfo state{};state.vertex_shader=vs;state.fragment_shader=ps;
        state.primitive_type=SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;state.rasterizer_state.fill_mode=SDL_GPU_FILLMODE_FILL;
        state.rasterizer_state.cull_mode=SDL_GPU_CULLMODE_NONE;state.target_info.color_target_descriptions=colors.data();state.target_info.num_color_targets=targets;
        auto* made=SDL_CreateGPUGraphicsPipeline(device,&state);
        if(!made)throw std::runtime_error(std::string("game pipeline: ")+SDL_GetError());
        return made;
    }
    // The session's variant: its CRT mode, sampler and ARCADE in SDR, the defines mk5_window.cpp compiles it with.
    void make_pipelines(){
        // ARCADE: in the main pass in SDR (1); in HDR the EDR pass grades it, in float (2: the main pass then leaves in its
        // alpha what a painted stage has of light), as mk5_window.cpp's MK5_ARCADE.
        const std::string variant="crt-m"+std::to_string(int(look.crt.mode))+"-s"+std::to_string(int(look.filter))+"-a"+(look.color_mode!=1?"0":hdr?"2":"1")+".fragment";
        SDL_GPUShader* vs=shader("crt.vertex",SDL_GPU_SHADERSTAGE_VERTEX,0,0);
        SDL_GPUShader *ps=nullptr,*over=nullptr,*frame=nullptr;
        try{
            ps=shader(variant,SDL_GPU_SHADERSTAGE_FRAGMENT,8,1);over=shader("overlay.fragment",SDL_GPU_SHADERSTAGE_FRAGMENT,1,1);
            frame=shader("bezel.fragment",SDL_GPU_SHADERSTAGE_FRAGMENT,1,0);
            const auto drawn=hdr?SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM:SDL_GPU_TEXTUREFORMAT_INVALID;   // HDR: into the scene
            main_pipeline=pipeline(vs,ps,false,drawn);overlay_pipeline=pipeline(vs,over,true,drawn);bezel_pipeline=pipeline(vs,frame,false,drawn);
            if(hdr){
                const bool arcade=look.color_mode==1;
                if(SDL_GPUShader* edr=shader(arcade?"edr-a2.fragment":"edr-a0.fragment",SDL_GPU_SHADERSTAGE_FRAGMENT,arcade?3:1,1)){
                    try{hdr_pipeline=pipeline(vs,edr,false);}catch(...){SDL_ReleaseGPUShader(device,edr);throw;}
                    SDL_ReleaseGPUShader(device,edr);
                }
            }
        }catch(...){for(auto* s:{vs,ps,over,frame}){if(s)SDL_ReleaseGPUShader(device,s);}throw;}
        for(auto* s:{vs,ps,over,frame})SDL_ReleaseGPUShader(device,s);
        SDL_GPUSamplerCreateInfo s{};s.min_filter=s.mag_filter=SDL_GPU_FILTER_LINEAR;s.mipmap_mode=SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        s.address_mode_u=s.address_mode_v=s.address_mode_w=SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        linear=SDL_CreateGPUSampler(device,&s);if(!linear)throw std::runtime_error(std::string("game sampler: ")+SDL_GetError());
        constexpr std::array<SDL_GPUTextureFormat,6> formats{SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,
            SDL_GPU_TEXTUREFORMAT_R32_UINT,SDL_GPU_TEXTUREFORMAT_R32G32B32A32_INT,SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM};
        for(size_t i=0;i<formats.size();++i)standins[i]=texture_of(formats[i],1,1,"stand-in");
        if(look.chain())make_chain_pipelines();
    }
    void make_chain_pipelines(){
        constexpr auto bgra=SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,rgba=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,wide=SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
        const auto pair=[&](const std::string& vs_name,const char* vs_entry,const std::string& ps_name,const char* ps_entry,unsigned samplers,
                            SDL_GPUTextureFormat target){
            SDL_GPUShader* vs=shader(vs_name,SDL_GPU_SHADERSTAGE_VERTEX,0,1,vs_entry);SDL_GPUShader* ps=nullptr;
            try{ps=shader(ps_name,SDL_GPU_SHADERSTAGE_FRAGMENT,samplers,1,ps_entry);auto* made=pipeline(vs,ps,false,target);
                SDL_ReleaseGPUShader(device,vs);SDL_ReleaseGPUShader(device,ps);return made;}
            catch(...){SDL_ReleaseGPUShader(device,vs);if(ps){SDL_ReleaseGPUShader(device,ps);}throw;}};
        if(look.prefilter_passes())prefilter_pipeline=pair("crt.vertex","vs","prefilter.fragment","psPrefilter",7,bgra);
        constexpr const char* scalefx_entries[5]={"ps0","ps1","ps2","ps3","ps4"};
        if(look.scalefx)for(unsigned n=0;n<5;++n)
            scalefx_pipelines[n]=pair("scalefx.vertex","vs","scalefx-"+std::to_string(n)+".fragment",scalefx_entries[n],5,n==4?bgra:wide);
        if(look.smaa){
            constexpr const char* names[3]={"edge","weights","blend"};
            constexpr const char* vertex[3]={"edgeVS","weightsVS","neighborhoodVS"};
            constexpr const char* pixel[3]={"edgePS","weightsPS","neighborhoodPS"};
            // The edges are an RG target here: edgePS writes a float2, which Metal does not widen to RGBA8 as D3D12 does.
            constexpr SDL_GPUTextureFormat targets[3]={SDL_GPU_TEXTUREFORMAT_R8G8_UNORM,rgba,bgra};
            for(unsigned n=0;n<3;++n)smaa_pipelines[n]=pair(std::string("smaa-")+names[n]+".vertex",vertex[n],std::string("smaa-")+names[n]+".fragment",pixel[n],3,targets[n]);
            smaa_area=texture_of(SDL_GPU_TEXTUREFORMAT_R8G8_UNORM,mk5smaa::upstream::area_width,mk5smaa::upstream::area_height,"SMAA area");
            smaa_search=texture_of(SDL_GPU_TEXTUREFORMAT_R8_UNORM,mk5smaa::upstream::search_width,mk5smaa::upstream::search_height,"SMAA search");
        }
        if(look.scalefx)float_standin=texture_of(wide,1,1,"stand-in");
        SDL_GPUSamplerCreateInfo s{};s.min_filter=s.mag_filter=SDL_GPU_FILTER_NEAREST;s.mipmap_mode=SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;   // ScaleFX's
        s.address_mode_u=s.address_mode_v=s.address_mode_w=SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        point=SDL_CreateGPUSampler(device,&s);if(!point)throw std::runtime_error(std::string("game sampler: ")+SDL_GetError());
    }
    SDL_GPUTexture* target_of(SDL_GPUTextureFormat format,unsigned w,unsigned h,unsigned mips=1){
        SDL_GPUTextureCreateInfo t{};t.type=SDL_GPU_TEXTURETYPE_2D;t.format=format;t.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER|SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        t.width=w;t.height=h;t.layer_count_or_depth=1;t.num_levels=mips;
        auto* made=SDL_CreateGPUTexture(device,&t);if(!made)throw std::runtime_error(std::string("game chain texture: ")+SDL_GetError());
        return made;
    }
    // The chain's images at the frame's size (mk5_window.cpp makes them where the frame's texture changes size).
    void chain_images(unsigned w,unsigned h){
        if(!look.chain()||(w==chain_w&&h==chain_h))return;
        release_chain_images();
        const unsigned sw=w*(look.scalefx?3:1),sh=h*(look.scalefx?3:1);
        if(look.scalefx)for(unsigned n=0;n<5;++n)scalefx_images[n]=n==4?target_of(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,sw,sh):target_of(SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT,w,h);
        if(look.smaa){constexpr SDL_GPUTextureFormat formats[3]={SDL_GPU_TEXTUREFORMAT_R8G8_UNORM,SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM};
            for(unsigned n=0;n<3;++n)smaa_images[n]=target_of(formats[n],sw,sh);}
        for(unsigned n=0;n<look.prefilter_passes();++n)prefiltered[n]=target_of(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,sw,sh);
        chain_w=w;chain_h=h;
    }
    void release_chain_images(){
        for(auto*& t:scalefx_images){if(t){SDL_ReleaseGPUTexture(device,t);t=nullptr;}}
        for(auto*& t:smaa_images){if(t){SDL_ReleaseGPUTexture(device,t);t=nullptr;}}
        for(auto*& t:prefiltered){if(t){SDL_ReleaseGPUTexture(device,t);t=nullptr;}}
        chain_w=chain_h=0;
    }
    SDL_GPUTexture* texture_of(SDL_GPUTextureFormat format,unsigned w,unsigned h,const char* what){
        SDL_GPUTextureCreateInfo t{};t.type=SDL_GPU_TEXTURETYPE_2D;t.format=format;t.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER;
        t.width=w;t.height=h;t.layer_count_or_depth=1;t.num_levels=1;
        auto* made=SDL_CreateGPUTexture(device,&t);if(!made)throw std::runtime_error(std::string("game texture (")+what+"): "+SDL_GetError());
        return made;
    }
    SDL_GPUTransferBuffer* upload_of(size_t bytes){
        SDL_GPUTransferBufferCreateInfo b{};b.usage=SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;b.size=Uint32(bytes);
        auto* made=SDL_CreateGPUTransferBuffer(device,&b);if(!made){fail("upload buffer");}return made;
    }
    // A stage's picture with its levels, sent on its own (the stages' thread).
    SDL_GPUTexture* picture_of(const mk5stagegpu::Art& a){
        auto* made=target_of(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,a.width,a.height,mk5stagegpu::kArtMips);SDL_GPUTransferBuffer* from=nullptr;
        try{
            from=upload_of(a.rgba.size());void* to=SDL_MapGPUTransferBuffer(device,from,false);if(!to)fail("map");
            std::memcpy(to,a.rgba.data(),a.rgba.size());SDL_UnmapGPUTransferBuffer(device,from);
            auto* cmd=SDL_AcquireGPUCommandBuffer(device);if(!cmd)fail("command buffer");
            auto* copy=SDL_BeginGPUCopyPass(cmd);SDL_GPUTextureTransferInfo source{};source.transfer_buffer=from;SDL_GPUTextureRegion region{};region.texture=made;region.w=a.width;region.h=a.height;region.d=1;
            SDL_UploadToGPUTexture(copy,&source,&region,false);SDL_EndGPUCopyPass(copy);SDL_GenerateMipmapsForGPUTexture(cmd,made);if(!SDL_SubmitGPUCommandBuffer(cmd))fail("submit");
        }catch(...){if(from)SDL_ReleaseGPUTransferBuffer(device,from);SDL_ReleaseGPUTexture(device,made);throw;}
        SDL_ReleaseGPUTransferBuffer(device,from);return made;}
    // The stages' images and pipelines (mk5_stage_gpu.hpp Pipeline). A failure leaves the CPU's passes on, for the session.
    void make_stage_gpu(bool guarded){
        namespace gpu=mk5stagegpu;constexpr auto rgba=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,half=SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
        stage_gpu=std::make_unique<StageGpu>();auto& g=*stage_gpu;const unsigned w=mk5stage::gpu_width,h=gpu::kHeight;
        try{
            g.noise=target_of(SDL_GPU_TEXTUREFORMAT_R16_UNORM,1024,1024);for(auto*& t:g.prep)t=target_of(rgba,mk5stagegpu::Grid(w,1),mk5stagegpu::Grid(h,1),6);g.figures=target_of(rgba,w*2,h*2,6);
            g.colours=texture_of(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,w,h,"stage colours");g.kinds=texture_of(SDL_GPU_TEXTUREFORMAT_R8_UINT,w,h,"stage kinds");g.upload=upload_of(size_t(w)*h*5);
            for(auto** made:{&g.clamp,&g.wrap}){
                SDL_GPUSamplerCreateInfo s{};s.min_filter=s.mag_filter=SDL_GPU_FILTER_LINEAR;s.mipmap_mode=SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;s.max_lod=1000;
                s.address_mode_u=s.address_mode_v=s.address_mode_w=made==&g.wrap?SDL_GPU_SAMPLERADDRESSMODE_REPEAT:SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
                *made=SDL_CreateGPUSampler(device,&s);if(!*made)throw std::runtime_error(std::string("game sampler: ")+SDL_GetError());}
        }catch(const std::exception& e){std::fprintf(stderr,"mk5 stage gpu: %s\n",e.what());release_stage_gpu();return;}
        g.maker=std::thread([this,&g]{
            SDL_GPUShader* vs=nullptr;
            try{
                vs=shader("stage.vertex",SDL_GPU_SHADERSTAGE_VERTEX,0,0,"VS");
                const auto make=[&](const std::string& name,const char* entry,SDL_GPUTextureFormat format,unsigned targets=1,unsigned textures=10){
                    SDL_GPUShader* ps=shader(name+".fragment",SDL_GPU_SHADERSTAGE_FRAGMENT,textures,1,entry);
                    try{auto* made=pipeline(vs,ps,false,format,targets);SDL_ReleaseGPUShader(device,ps);return made;}catch(...){SDL_ReleaseGPUShader(device,ps);throw;}};
                g.lattice=make("stage-lattice","Lattice",SDL_GPU_TEXTUREFORMAT_R16_UNORM);g.masks=make("stage-masks","Masks",rgba,4);g.actors=make("stage-actors","Actors",rgba);
                const auto arrived=[&](unsigned arena){g.ready.fetch_or(1u<<(arena-1),std::memory_order_release);mk5stage::gpu_stages.fetch_or(1u<<(arena-1));};
                for(const unsigned k:{mk5select::kArena,mk5select::kArena2})if(mk5stage::Wanted(k)){const std::string name=k==mk5select::kArena2?"select2-":"select-";g.select={make(name+"scene","Scene",half),make(name+"floor","Floor",half),make(name+"text","Text",rgba),make(name+"post","Post",rgba),make(name+"bake","Bake",half,3)};arrived(k);}
                for(unsigned k=1;k<=gpu::kStages&&!g.stop;++k)if(gpu::kStage[k].source&&mk5stage::Wanted(k)){
                    if(gpu::kStage[k].art[0])try{const gpu::Art a=gpu::LoadArt(k);if(!a)throw std::runtime_error("the game gave no ROM");g.art[k]=picture_of(a);}
                        catch(const std::exception& e){std::fprintf(stderr,"mk5 stage gpu: no figures for stage %u, the arcade's own shows: %s\n",k,e.what());continue;}
                    const std::string name="stage-"+std::to_string(k);const unsigned n=g.art[k]?11:10;
                    g.stage[k]={make(name+"-scene","Scene",half,1,n),make(name+"-floor","Floor",half,1,n),make(name+"-post","Post",rgba,1,n)};
                    arrived(k);}
            }catch(const std::exception& e){std::fprintf(stderr,"mk5 stage gpu: %s\n",e.what());}
            if(vs)SDL_ReleaseGPUShader(device,vs);});
        if(guarded)g.watch=std::thread([this,&g]{
            mk5stagegpu::Ladder ladder;std::unique_lock<std::mutex> held(g.lock);
            for(;;){
                g.wake.wait(held,[&]{return g.stop||g.sent;});if(g.stop)return;
                held.unlock();const uint64_t from=clock_ns(),until=from+uint64_t(mk5stagegpu::kLateUs)*8000;
                while(!SDL_QueryGPUFence(device,g.sent)&&clock_ns()<until)std::this_thread::sleep_for(std::chrono::milliseconds(1));
                SDL_ReleaseGPUFence(device,g.sent);ladder.Judge(unsigned((clock_ns()-from)/1000));g.step=ladder.rung;held.lock();g.sent=nullptr;
            }});
    }
    void release_stage_gpu(){
        if(!stage_gpu)return;
        auto& g=*stage_gpu;{std::lock_guard<std::mutex> held(g.lock);g.stop=true;}
        g.wake.notify_one();if(g.maker.joinable())g.maker.join();if(g.watch.joinable())g.watch.join();
        mk5stage::gpu_stages=0;if(g.sent)SDL_ReleaseGPUFence(device,g.sent);
        for(auto* p:{g.lattice,g.masks,g.actors})if(p)SDL_ReleaseGPUGraphicsPipeline(device,p);
        for(const auto& stage:g.stage)for(auto* p:stage)if(p)SDL_ReleaseGPUGraphicsPipeline(device,p);
        for(auto* p:g.select)if(p)SDL_ReleaseGPUGraphicsPipeline(device,p);
        for(auto* t:{g.noise,g.figures,g.scene,g.floor,g.out,g.colours,g.kinds,g.sheet,g.text,g.rock,g.baked[0],g.baked[1],g.baked[2],g.prep[0],g.prep[1],g.prep[2],g.prep[3]})if(t)SDL_ReleaseGPUTexture(device,t);
        for(auto* t:g.art)if(t)SDL_ReleaseGPUTexture(device,t);
        for(auto* s:{g.clamp,g.wrap})if(s)SDL_ReleaseGPUSampler(device,s);
        if(g.upload)SDL_ReleaseGPUTransferBuffer(device,g.upload);
        stage_gpu.reset();
    }
    // The picture's size (mk5_stage_gpu.hpp Resize): the scene no finer than its masks, Post brings it to the screen's size.
    void size_stage(unsigned w,unsigned h){
        auto& g=*stage_gpu;const float rung=mk5stagegpu::kRungs[g.step];if(g.out&&g.width==w&&g.height==h&&g.rung==rung)return;
        const unsigned mh=mk5stagegpu::Rung(mk5stagegpu::kHeight*4,rung);
        if(g.rung!=rung)for(auto*& t:g.prep){if(t){SDL_ReleaseGPUTexture(device,t);}t=nullptr;t=target_of(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,mk5stagegpu::Grid(mk5stage::gpu_width,rung),mk5stagegpu::Grid(mk5stagegpu::kHeight,rung),6);}
        g.width=w;g.height=h;g.rung=rung;g.ow=w=mk5stagegpu::Rung(w,rung);g.oh=h=mk5stagegpu::Rung(h,rung);
        for(auto** t:{&g.scene,&g.floor,&g.out,&g.text,&g.rock,&g.baked[0],&g.baked[1],&g.baked[2]}){if(*t){SDL_ReleaseGPUTexture(device,*t);}*t=nullptr;}
        constexpr auto half=SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
        g.ph=std::min(h,mh);g.pw=g.ph==h?w:std::max(1u,w*g.ph/h);unsigned mips=1;while(mips<9&&(std::max(g.pw,g.ph)>>mips))++mips;
        g.scene=target_of(half,g.pw,g.ph,mips);g.floor=target_of(half,g.pw,g.ph,mips);g.out=target_of(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,w,h);
        g.due=true;
    }
    // mk5_stage_gpu.hpp UploadSheet: the parts of the select screen's sheet that changed.
    void copy_sheet(SDL_GPUCopyPass* copy){
        using namespace mk5select;auto& g=*stage_gpu;const auto& now=g.pass.select.sheet;
        if(!g.sheet)g.sheet=target_of(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,g.pass.select.layout->sheet_width,g.pass.select.layout->sheet_height,5);
        for(size_t k=0;k<now.size();++k){const auto& p=now[k];if(!p||p==g.held[k])continue;
            auto* from=upload_of(p->pixels.size()*4);void* to=SDL_MapGPUTransferBuffer(device,from,false);if(!to)fail("map");
            std::memcpy(to,p->pixels.data(),p->pixels.size()*4);SDL_UnmapGPUTransferBuffer(device,from);
            SDL_GPUTextureTransferInfo source{};source.transfer_buffer=from;SDL_GPUTextureRegion region{};region.texture=g.sheet;region.x=p->x;region.y=p->y;region.w=p->width;region.h=p->height;region.d=1;
            SDL_UploadToGPUTexture(copy,&source,&region,false);SDL_ReleaseGPUTransferBuffer(device,from);
            g.held[k]=p;g.sheet_fresh=true;if(k==g.pass.select.layout->stone)g.stone=false;if(k==2*g.pass.select.layout->cells)g.lettered=false;}
    }
    // mk5_stage_gpu.hpp Draw: the frame's scenery into masks, the fighters' picture for the wet floors, the scene, its floor, the
    // finished picture. large: the 8x fighters are shown.
    void paint_stage(SDL_GPUCommandBuffer* cmd,bool large){
        auto& g=*stage_gpu;const auto& s=g.pass;const unsigned w=mk5stage::gpu_width,h=mk5stagegpu::kHeight;
        float constants[mk5stagegpu::kConstants]{};mk5stagegpu::Constants(constants,s,w,true,large,g.rung);
        const auto draw_into=[&](SDL_GPUGraphicsPipeline* state,std::initializer_list<SDL_GPUTexture*> to,unsigned tw,unsigned th,std::initializer_list<SDL_GPUTexture*> in){
            constants[0]=float(tw);constants[1]=float(th);SDL_PushGPUFragmentUniformData(cmd,0,constants,sizeof constants);
            std::array<SDL_GPUColorTargetInfo,4> color{};Uint32 n=0;for(auto* t:to){color[n].texture=t;color[n].load_op=SDL_GPU_LOADOP_DONT_CARE;color[n++].store_op=SDL_GPU_STOREOP_STORE;}
            std::array<SDL_GPUTextureSamplerBinding,11> bound;bound.fill({standins[0],g.clamp});size_t k=0;for(auto* t:in){if(t){bound[k].texture=t;}++k;}
            bound[1].sampler=g.wrap;bound[9].texture=g.kinds;   // s1 repeats; t9 the kinds; t10 the stage's picture, for its own passes
            SDL_GPURenderPass* pass=SDL_BeginGPURenderPass(cmd,color.data(),n,nullptr);SDL_BindGPUGraphicsPipeline(pass,state);
            SDL_BindGPUFragmentSamplers(pass,0,bound.data(),k>10?11u:10u);SDL_DrawGPUPrimitives(pass,3,1,0,0);SDL_EndGPURenderPass(pass);};
        const auto mips=[&](SDL_GPUTexture* t){SDL_GenerateMipmapsForGPUTexture(cmd,t);};   // linear blits, a level from the one before: the Pipeline's Down
        if(!g.noise_ready){draw_into(g.lattice,{g.noise},1024,1024,{});g.noise_ready=true;}
        if(mk5select::Is(s.arena)){   // DrawSelect
            if(!g.rock){g.stone=g.lettered=false;g.rh=std::min(g.oh,1440u);g.rw=std::max(1u,g.ow*g.rh/g.oh);unsigned levels=1;while(levels<9&&(std::max(g.rw,g.rh)>>levels))++levels;
                constexpr auto half=SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;g.rock=target_of(half,g.rw,g.rh,levels);for(auto*& t:g.baked)t=target_of(half,g.rw,g.rh);g.text=target_of(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,g.ow,g.oh);}
            if(g.sheet_fresh){mips(g.sheet);g.sheet_fresh=false;}
            draw_into(g.actors,{g.figures},w*2,h*2,{stage_texture,large?large_texture:nullptr});mips(g.figures);
            mk5select::Constants(constants,s.select,s.tick,w);
            const auto draw=[&](unsigned k,SDL_GPUTexture* to,unsigned tw,unsigned th,SDL_GPUTexture* text,SDL_GPUTexture* lit){draw_into(g.select[k],{to},tw,th,{g.sheet,g.figures,text,nullptr,lit,g.baked[0],g.baked[1],g.baked[2],g.noise});};
            const std::array<int,4> cursors{s.select.who[0],s.select.who[1],s.select.state[0]!=0,s.select.state[1]!=0};
            if(!g.stone){draw(0,g.rock,g.rw,g.rh,nullptr,nullptr);mips(g.rock);
                draw_into(g.select[4],{g.baked[0],g.baked[1],g.baked[2]},g.rw,g.rh,{nullptr,nullptr,nullptr,g.rock,nullptr,nullptr,nullptr,nullptr,g.noise});g.stone=true;}
            if(!g.lettered||cursors!=g.cursors){draw(2,g.text,g.ow,g.oh,nullptr,nullptr);g.lettered=true;g.cursors=cursors;}
            draw(1,g.rock,g.rw,g.rh,g.text,nullptr);mips(g.rock);draw(3,g.out,g.ow,g.oh,g.text,g.rock);g.due=false;++g.frames;return;
        }
        const auto& of=g.stage[s.arena];
        draw_into(g.masks,{g.prep[0],g.prep[1],g.prep[2],g.prep[3]},mk5stagegpu::Grid(w,g.rung),mk5stagegpu::Grid(h,g.rung),{g.colours});for(auto* t:g.prep)mips(t);
        draw_into(g.actors,{g.figures},w*2,h*2,{stage_texture,large?large_texture:nullptr});mips(g.figures);
        const auto scene=[&](SDL_GPUGraphicsPipeline* state,SDL_GPUTexture* to,unsigned tw,unsigned th,SDL_GPUTexture* a,SDL_GPUTexture* b){
            if(auto* art=g.art[s.arena])draw_into(state,{to},tw,th,{g.prep[0],g.colours,g.prep[1],g.prep[2],g.prep[3],g.figures,a,b,g.noise,nullptr,art});
            else draw_into(state,{to},tw,th,{g.prep[0],g.colours,g.prep[1],g.prep[2],g.prep[3],g.figures,a,b,g.noise});};
        scene(of[0],g.scene,g.pw,g.ph,nullptr,nullptr);mips(g.scene);scene(of[1],g.floor,g.pw,g.ph,g.scene,nullptr);mips(g.floor);
        scene(of[2],g.out,g.ow,g.oh,g.scene,g.floor);g.due=false;++g.frames;
    }
    // The TV frame at the output size: the user's own picture (MK1_BEZEL_IMAGE, mk5_window.cpp's load_user_bezel), else
    // the one drawn in code (mk5_bezel.hpp) on every core, as mk5_window.cpp's load_bezel.
    void prepare_bezel(unsigned w,unsigned h){
        tv=mk5bezel::tv_layout(int(w),int(h));bezel_pixels.clear();
        if(!look.bezel_image.empty()&&bezel_refused.empty()){
            try{
                if(!user_frame){user_frame=read_png(std::filesystem::u8path(look.bezel_image));}
                if(!user_frame){throw std::runtime_error(std::string("custom frame image unreadable: ")+SDL_GetError());}
                bezel_pixels=mk5bezel::UserBezel(user_frame->pixels,user_frame->width,user_frame->height,tv);
            }catch(const std::exception& error){
                bezel_refused=error.what();user_frame.reset();tv=mk5bezel::tv_layout(int(w),int(h));bezel_pixels.clear();
                for(char& ch:bezel_refused)if(ch=='"'||ch=='\\'||static_cast<unsigned char>(ch)<0x20)ch='\'';   // into presentation_json as it is
            }
        }
        if(bezel_pixels.empty()){
            bezel_pixels.assign(size_t(w)*h,0);
            const int workers=int(std::max(1u,std::thread::hardware_concurrency()));std::vector<std::thread> threads;
            for(int k=0;k<workers;++k)threads.emplace_back([&,k]{
                for(int y=k;y<tv.height;y+=workers)for(int x=0;x<tv.width;++x)bezel_pixels[size_t(y)*w+size_t(x)]=mk5bezel::tv_pixel(tv,x,y);});
            for(auto& thread:threads)thread.join();
        }
        if(bezel_texture)SDL_ReleaseGPUTexture(device,bezel_texture);
        if(bezel_upload)SDL_ReleaseGPUTransferBuffer(device,bezel_upload);
        bezel_texture=texture_of(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,w,h,"TV frame");bezel_upload=upload_of(bezel_pixels.size()*4);
        void* mapped=SDL_MapGPUTransferBuffer(device,bezel_upload,false);if(!mapped)fail("map");
        std::memcpy(mapped,bezel_pixels.data(),bezel_pixels.size()*4);SDL_UnmapGPUTransferBuffer(device,bezel_upload);bezel_dirty=true;
    }
    void release_shaded(){
        if(!device)return;
        release_stage_gpu();
        for(auto* p:{main_pipeline,overlay_pipeline,bezel_pipeline})if(p)SDL_ReleaseGPUGraphicsPipeline(device,p);
        main_pipeline=overlay_pipeline=bezel_pipeline=nullptr;
        if(hdr_pipeline){SDL_ReleaseGPUGraphicsPipeline(device,hdr_pipeline);hdr_pipeline=nullptr;}
        for(auto** t:{&scene,&emissive_texture}){if(*t){SDL_ReleaseGPUTexture(device,*t);}*t=nullptr;}
        if(emissive_upload){SDL_ReleaseGPUTransferBuffer(device,emissive_upload);emissive_upload=nullptr;}
        scene_w=scene_h=emissive_w=emissive_h=0;last.valid=false;
        for(auto*& p:scalefx_pipelines){if(p){SDL_ReleaseGPUGraphicsPipeline(device,p);p=nullptr;}}
        for(auto*& p:smaa_pipelines){if(p){SDL_ReleaseGPUGraphicsPipeline(device,p);p=nullptr;}}
        if(prefilter_pipeline){SDL_ReleaseGPUGraphicsPipeline(device,prefilter_pipeline);prefilter_pipeline=nullptr;}
        if(point){SDL_ReleaseGPUSampler(device,point);point=nullptr;}
        release_chain_images();
        for(auto** t:{&smaa_area,&smaa_search,&float_standin}){if(*t){SDL_ReleaseGPUTexture(device,*t);}*t=nullptr;}
        if(linear){SDL_ReleaseGPUSampler(device,linear);linear=nullptr;}
        for(auto*& t:standins){if(t){SDL_ReleaseGPUTexture(device,t);t=nullptr;}}
        for(auto** t:{&overlay_texture,&bezel_texture}){if(*t){SDL_ReleaseGPUTexture(device,*t);}*t=nullptr;}
        for(auto** b:{&overlay_upload,&bezel_upload}){if(*b){SDL_ReleaseGPUTransferBuffer(device,*b);}*b=nullptr;}
        for(auto** t:{&stage_texture,&writer_texture,&shadow_texture,&place_texture,&atlas,&large_texture}){if(*t){SDL_ReleaseGPUTexture(device,*t);}*t=nullptr;}
        for(auto** b:{&stage_upload,&writer_upload,&place_upload,&atlas_upload,&large_upload}){if(*b){SDL_ReleaseGPUTransferBuffer(device,*b);}*b=nullptr;}
        stage_w=stage_h=pieces_w=pieces_h=place_width=large_w=large_h=0;atlas_upload_size=large_upload_size=0;large_boxes.clear();
    }
    ~Impl(){
        if(device){release_shaded();if(texture)SDL_ReleaseGPUTexture(device,texture);if(upload)SDL_ReleaseGPUTransferBuffer(device,upload);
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
    // The frame's texture: BGRA bytes are the 0xAARRGGBB words as they are. Phosphor read without a pass before it takes
    // its sRGB decode from the texture's format, as mk5_window.cpp's sRGB view.
    void frame_texture(unsigned w,unsigned h){
        if(w==width&&h==height&&texture)return;
        if(texture)SDL_ReleaseGPUTexture(device,texture);
        if(upload)SDL_ReleaseGPUTransferBuffer(device,upload);
        texture=nullptr;upload=nullptr;
        const bool srgb=look.crt.phosphor()&&!look.decode_phosphor();
        texture=texture_of(srgb?SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB:SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,w,h,"frame");
        upload=upload_of(size_t(w)*h*4);width=w;height=h;
    }
    static void copy_to(SDL_GPUCopyPass* copy,SDL_GPUTransferBuffer* from,SDL_GPUTexture* to,unsigned w,unsigned h,bool cycle){
        SDL_GPUTextureTransferInfo source{};source.transfer_buffer=from;
        SDL_GPUTextureRegion region{};region.texture=to;region.w=w;region.h=h;region.d=1;
        SDL_UploadToGPUTexture(copy,&source,&region,cycle);
    }
    // mk5_window.cpp's prepare_frame for a frame without the 8x scenery: the layers whose 8x picture is in memory (they
    // leave the 4x picture), the HUD's and a chosen screen's text placed by the scanout's mask, the stage at 4x, then the
    // 8x fighters' tiles. Returns the frame's own picture (the fighters' underlay
    // where the frame has their layers: the chain and the 1x pass read it, as there).
    Shown prepare(const std::vector<uint32_t>& pixels,unsigned w,unsigned h,const std::vector<uint32_t>& backdrop,
                  mk5presentation::FighterFrame& fighters,const std::vector<uint8_t>& mask,mk5draw::Frame& draws){
        const uint64_t before=clock_ns();const size_t area=size_t(w)*h;
        const bool actors=!fighters.layers.empty()&&fighters.underlay.size()==area;
        const bool scenery=actors?fighters.backdrop.size()==area:backdrop.size()==area;
        const auto& colours=actors?fighters.underlay:pixels;
        mk5presentation::LargeFighters large;std::vector<uint8_t> chosen;
        if(actors&&large_store&&!large_stopped){
            for(const auto& layer:fighters.layers)large.push_back(layer.smooth?large_store->Find(layer):nullptr);
            chosen=mk5presentation::LargeLayers(fighters.layers,large);
        }
        pieces.places.clear();pieces.writers.clear();pieces.shadow.clear();
        const uint8_t game=mk5look23::hud_game.load(std::memory_order_relaxed);
        mk5presentation::PlaceHudMask(mask,w,h,colours,fighters,game,hud_pictures,pieces,true);
        auto& stage=fighters.dressing.stage;
        const bool painted=stage_gpu&&mk5stagegpu::Painted(stage.arena)&&(stage_gpu->ready.load(std::memory_order_acquire)>>(stage.arena-1)&1)&&
                           w==mk5stage::gpu_width&&h==mk5stagegpu::kHeight&&stage.kinds.size()==area&&stage.colours.size()==area;
        const bool select=painted&&mk5select::Is(stage.arena);
        if(!select)mk5presentation::PlaceScreenText(mask,w,h,colours,game,screen_text,pieces);   // the select screen's letters are its own
        hud_made=hud_pictures.made+screen_text.made;
        if(painted){
            draws.Resolve();mk5stagegpu::TakeShadows(stage,fighters.opaque_order,draws);
            if(select){if(stage.arena==mk5select::kArena)mk5select::Lift(fighters,w);select_maker.Make(stage.select,mask,w,h,[&](const mk5presentation::FighterLayer& l){return large_store&&!large_stopped?large_store->Find(l):nullptr;});}
            mk5presentation::SceneBase4x(stage,colours,w,h,scaled);
            if(actors)mk5presentation::ComposeFighters4x(scaled,w,h,fighters.layers,fighters.opaque_order,chosen,true);
        }
        else if(actors)mk5presentation::ComposeFighterFrame4x(fighters,w,h,scaled,chosen);
        else if(scenery){mk5stage::Bicubic4x(pixels,backdrop,w,h,scaled);mk5stage::DrawDressing4x(scaled,w,h,fighters.dressing);}
        else if(!pieces.places.empty()){   // a screen without scenery whose pictures are drawn at 8x: its pixels repeated
            constexpr unsigned k=mk5stage::scale;const unsigned sw=w*k;scaled.resize(size_t(sw)*h*k);
            for(unsigned y=0;y<h*k;++y)for(unsigned x=0;x<sw;++x)scaled[size_t(y)*sw+x]=pixels[size_t(y/k)*w+x/k]&0xffffff;
        }
        else scaled.clear();
        if(std::find(chosen.begin(),chosen.end(),1)!=chosen.end())mk5presentation::ComposeFighters8x(fighters,w,h,large,chosen,tiles);
        else tiles.clear();
        if(painted){
            std::swap(stage_gpu->pass,stage);stage_gpu->due=true;}
        if(painted&&!select){const auto& s=stage_gpu->pass;auto* to=static_cast<unsigned char*>(SDL_MapGPUTransferBuffer(device,stage_gpu->upload,true));if(!to)fail("map");
            std::memcpy(to,s.colours.data(),area*4);std::memcpy(to+area*4,s.kinds.data(),area);SDL_UnmapGPUTransferBuffer(device,stage_gpu->upload);
        }
        if(frames>=60)prepare_timing.duration(clock_ns()-before,frequency);
        Shown shown{&colours,actors||scenery||!scaled.empty(),actors,!pieces.places.empty()&&pieces.writers.size()==area,!tiles.empty(),painted};
        if(shown.stage&&scaled.size()!=area*mk5stage::scale*mk5stage::scale)shown.stage=false;   // no stage: the 1x pass alone
        return shown;
    }
    // The stage texture at 4x (sRGB where the frame's is) and this frame's into its upload buffer.
    void stage_texture_for(unsigned w,unsigned h){
        const unsigned sw=w*mk5stage::scale,sh=h*mk5stage::scale;
        if(sw!=stage_w||sh!=stage_h||!stage_texture){
            if(stage_texture)SDL_ReleaseGPUTexture(device,stage_texture);
            if(stage_upload)SDL_ReleaseGPUTransferBuffer(device,stage_upload);
            stage_texture=nullptr;stage_upload=nullptr;
            const bool srgb=look.crt.phosphor()&&!look.decode_phosphor();
            stage_texture=texture_of(srgb?SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB:SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,sw,sh,"stage");
            stage_upload=upload_of(size_t(sw)*sh*4);stage_w=sw;stage_h=sh;
        }
        void* mapped=SDL_MapGPUTransferBuffer(device,stage_upload,true);if(!mapped)fail("map");
        std::memcpy(mapped,scaled.data(),scaled.size()*4);SDL_UnmapGPUTransferBuffer(device,stage_upload);
    }
    // mk5_window.cpp's upload_pieces: the frame's new pictures onto the atlas's shelves (a full atlas drops the HUD's, then
    // the blocks', before the frame is placed; a picture past this frame's upload is left at 4x, size 0), into
    // atlas_upload; the places (two texels each) and the writers' map into theirs. The copies are made in draw_shaded.
    void place_pieces(unsigned w,unsigned h){
        if(!atlas)atlas=texture_of(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,kAtlas,kAtlas,"atlas");
        if(w!=pieces_w||h!=pieces_h||!writer_texture){
            for(auto** t:{&writer_texture,&shadow_texture}){if(*t){SDL_ReleaseGPUTexture(device,*t);}*t=nullptr;}
            if(writer_upload){SDL_ReleaseGPUTransferBuffer(device,writer_upload);}writer_upload=nullptr;
            writer_texture=texture_of(SDL_GPU_TEXTUREFORMAT_R32_UINT,w,h,"writers");
            shadow_texture=texture_of(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,w,h,"shadows");shadow_cleared=false;
            writer_upload=upload_of(size_t(w)*h*4);pieces_w=w;pieces_h=h;
        }
        const unsigned texels=unsigned(2*pieces.places.size());
        if(!place_texture||place_width<texels){
            if(place_texture)SDL_ReleaseGPUTexture(device,place_texture);
            if(place_upload)SDL_ReleaseGPUTransferBuffer(device,place_upload);
            place_width=std::max(512u,texels);place_texture=texture_of(SDL_GPU_TEXTUREFORMAT_R32G32B32A32_INT,place_width,1,"places");
            place_upload=upload_of(size_t(place_width)*16);
        }
        const auto fits=[&]{   // this frame's new pictures, on a copy of the shelves
            auto trial=shelf;std::unordered_set<const mk5presentation::LargeFighter*> fresh;int ax=0,ay=0;
            for(const auto& place:pieces.places){
                const unsigned s=place.hud;
                if(atlas_at[s].count(place.art.get())||!fresh.insert(place.art.get()).second)continue;
                if(!mk5presentation::Shelve(trial[s],trial[!s],int(kAtlas),int(place.art->width),int(place.art->height),ax,ay))return false;
            }
            return true;
        };
        for(const unsigned s:{1u,0u}){if(fits()){break;}atlas_at[s].clear();atlas_held[s].clear();shelf[s]={};}
        // The new pictures' bytes first (aligned as a copy's source wants), so that the upload buffer is made once.
        size_t wanted=0;{std::unordered_set<const mk5presentation::LargeFighter*> fresh;
            for(const auto& place:pieces.places)if(!atlas_at[place.hud].count(place.art.get())&&fresh.insert(place.art.get()).second)
                wanted=((wanted+255)&~size_t(255))+size_t(place.art->width)*place.art->height*4;}
        wanted=std::min(wanted,kAtlasUpload);
        if(wanted&&wanted>atlas_upload_size){
            if(atlas_upload)SDL_ReleaseGPUTransferBuffer(device,atlas_upload);
            atlas_upload_size=std::max(wanted,size_t(4)<<20);atlas_upload=upload_of(atlas_upload_size);
        }
        atlas_copies.clear();size_t used=0;unsigned char* mapped=nullptr;
        if(wanted){mapped=static_cast<unsigned char*>(SDL_MapGPUTransferBuffer(device,atlas_upload,true));if(!mapped)fail("map");}
        for(auto& place:pieces.places){
            const unsigned s=place.hud;auto at=atlas_at[s].find(place.art.get());
            const int pw=int(place.art->width),ph=int(place.art->height);   // the whole picture (a place may show some of its rows)
            if(at==atlas_at[s].end()){
                const size_t offset=(used+255)&~size_t(255),bytes=size_t(pw)*size_t(ph)*4;
                int ax=0,ay=0;   // past the upload buffer: the next frame; no place: more pictures than an empty atlas holds
                if(!mapped||offset+bytes>atlas_upload_size||!mk5presentation::Shelve(shelf[s],shelf[!s],int(kAtlas),pw,ph,ax,ay)){place.width=place.height=0;continue;}
                if(s)ay=int(kAtlas)-ay-ph;
                std::memcpy(mapped+offset,place.art->pixels.data(),bytes);used=offset+bytes;
                atlas_copies.push_back({Uint32(offset),unsigned(pw),unsigned(ph),ax,ay});
                at=atlas_at[s].emplace(place.art.get(),std::make_pair(ax,ay)).first;atlas_held[s].push_back(place.art);
            }
            place.ax=at->second.first;place.ay=at->second.second;
        }
        if(mapped)SDL_UnmapGPUTransferBuffer(device,atlas_upload);
        void* writers=SDL_MapGPUTransferBuffer(device,writer_upload,true);if(!writers)fail("map");
        std::memcpy(writers,pieces.writers.data(),pieces.writers.size()*4);SDL_UnmapGPUTransferBuffer(device,writer_upload);
        auto* texel=static_cast<int32_t*>(SDL_MapGPUTransferBuffer(device,place_upload,true));if(!texel)fail("map");
        for(const auto& place:pieces.places){const int32_t a[8]={place.ox,place.oy,place.ax,place.ay+place.sy,int32_t(place.width),int32_t(place.height),place.shear,int32_t(place.dim)};
            std::memcpy(texel,a,sizeof a);texel+=8;}
        SDL_UnmapGPUTransferBuffer(device,place_upload);
        for(const uint32_t writer:pieces.writers)if(const uint32_t at=writer&0xffff){piece_pixels+=pieces.places[at-1].width!=0;}
        ++piece_frames;
    }
    // mk5_window.cpp's 8x fighters upload: last frame's tiles emptied (zeros), this frame's written, into one upload
    // buffer; the copies are made in draw_shaded's copy pass (a new texture is cleared first).
    void large_tiles(unsigned w,unsigned h){
        const unsigned lw=w*mk5presentation::large_scale,lh=h*mk5presentation::large_scale;
        if(!large_texture||lw!=large_w||lh!=large_h){
            if(large_texture)SDL_ReleaseGPUTexture(device,large_texture);
            large_texture=nullptr;large_texture=target_of(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,lw,lh);
            large_w=lw;large_h=lh;large_cleared=false;large_boxes.clear();
        }
        const auto align=[](size_t n){return (n+255)&~size_t(255);};
        size_t zeros=0;for(const auto& b:large_boxes){zeros=std::max(zeros,size_t(b.w)*b.h*4);}
        size_t need=align(zeros);for(const auto& tile:tiles){need+=align(size_t(tile.width)*tile.height*4);}
        large_copies.clear();
        if(!need)return;
        if(need>large_upload_size){
            if(large_upload)SDL_ReleaseGPUTransferBuffer(device,large_upload);
            large_upload=nullptr;large_upload_size=std::max(need,size_t(8)<<20);large_upload=upload_of(large_upload_size);
        }
        auto* mapped=static_cast<unsigned char*>(SDL_MapGPUTransferBuffer(device,large_upload,true));if(!mapped)fail("map");
        std::memset(mapped,0,zeros);
        if(large_cleared)for(const auto& b:large_boxes)large_copies.push_back({0,b});   // a new texture is cleared whole
        large_boxes.clear();size_t at=align(zeros);
        for(const auto& tile:tiles){
            std::memcpy(mapped+at,tile.pixels.data(),size_t(tile.width)*tile.height*4);
            const Box box{unsigned(tile.x),unsigned(tile.y),tile.width,tile.height};
            large_copies.push_back({Uint32(at),box});large_boxes.push_back(box);at+=align(size_t(tile.width)*tile.height*4);
        }
        SDL_UnmapGPUTransferBuffer(device,large_upload);
        if(!tiles.empty())++large_frames;
    }
    // The copies place_pieces prepared: the atlas's new pictures, the writers, the places (the shadows: zeros, once; only
    // the 8x scenery's floor shadows write them).
    void copy_pieces(SDL_GPUCopyPass* copy,unsigned w,unsigned h){
        for(const auto& c:atlas_copies){
            SDL_GPUTextureTransferInfo source{};source.transfer_buffer=atlas_upload;source.offset=c.offset;source.pixels_per_row=c.width;source.rows_per_layer=c.height;
            SDL_GPUTextureRegion region{};region.texture=atlas;region.x=Uint32(c.x);region.y=Uint32(c.y);region.w=c.width;region.h=c.height;region.d=1;
            SDL_UploadToGPUTexture(copy,&source,&region,false);
        }
        atlas_copies.clear();
        copy_to(copy,writer_upload,writer_texture,w,h,true);
        SDL_GPUTextureTransferInfo source{};source.transfer_buffer=place_upload;
        SDL_GPUTextureRegion region{};region.texture=place_texture;region.w=unsigned(2*pieces.places.size());region.h=1;region.d=1;
        SDL_UploadToGPUTexture(copy,&source,&region,true);
        if(!shadow_cleared){
            auto* zeros=upload_of(size_t(w)*h*4);void* z=SDL_MapGPUTransferBuffer(device,zeros,false);if(!z)fail("map");
            std::memset(z,0,size_t(w)*h*4);SDL_UnmapGPUTransferBuffer(device,zeros);copy_to(copy,zeros,shadow_texture,w,h,false);
            SDL_ReleaseGPUTransferBuffer(device,zeros);shadow_cleared=true;
        }
    }
    // mk5_window.cpp's chain, in its order: ScaleFX, SMAA, then the prefilters (bilateral first). Each pass is a render
    // pass of its own; a ScaleFX pass is handed a stand-in where its own target sits among the five inputs (SDL_GPU does
    // not sample a texture it draws into). Returns the image the presentation pass reads.
    SDL_GPUTexture* run_chain(SDL_GPUCommandBuffer* cmd,unsigned w,unsigned h){
        const unsigned sw=w*(look.scalefx?3:1),sh=h*(look.scalefx?3:1);SDL_GPUTexture* input=texture;
        const auto draw_into=[&](SDL_GPUTexture* target,unsigned tw,unsigned th,bool clear,SDL_GPUGraphicsPipeline* state,
                                 const SDL_GPUTextureSamplerBinding* bindings,Uint32 count){
            SDL_GPUColorTargetInfo color{};color.texture=target;color.load_op=clear?SDL_GPU_LOADOP_CLEAR:SDL_GPU_LOADOP_DONT_CARE;
            color.store_op=SDL_GPU_STOREOP_STORE;color.clear_color={0,0,0,0};
            SDL_GPURenderPass* pass=SDL_BeginGPURenderPass(cmd,&color,1,nullptr);
            const SDL_GPUViewport whole{0,0,float(tw),float(th),0,1};SDL_SetGPUViewport(pass,&whole);
            SDL_BindGPUGraphicsPipeline(pass,state);SDL_BindGPUFragmentSamplers(pass,0,bindings,count);
            SDL_DrawGPUPrimitives(pass,3,1,0,0);SDL_EndGPURenderPass(pass);
        };
        if(look.scalefx){   // mk5_scalefx.hpp: {width, height, amount, 0}; the amount's lerp is in pass 4
            const float settings[4]={float(w),float(h),float(look.scalefx),0};SDL_PushGPUFragmentUniformData(cmd,0,settings,sizeof settings);
            for(unsigned n=0;n<5;++n){
                std::array<SDL_GPUTextureSamplerBinding,5> b{{{texture,point},{scalefx_images[0],point},{scalefx_images[1],point},
                                                             {scalefx_images[2],point},{scalefx_images[3],point}}};
                if(n<4)b[n+1].texture=float_standin;
                draw_into(scalefx_images[n],n==4?sw:w,n==4?sh:h,false,scalefx_pipelines[n],b.data(),5);
            }
            input=scalefx_images[4];
        }
        if(look.smaa){   // mk5_smaa.hpp: SMAA_RT_METRICS for both stages; edges and weights start cleared
            const float metrics[4]={1.f/float(sw),1.f/float(sh),float(sw),float(sh)};
            SDL_PushGPUVertexUniformData(cmd,0,metrics,sizeof metrics);SDL_PushGPUFragmentUniformData(cmd,0,metrics,sizeof metrics);
            const std::array<SDL_GPUTextureSamplerBinding,3> edges{{{input,linear},{standins[0],linear},{standins[0],linear}}},
                weights{{{smaa_images[0],linear},{smaa_area,linear},{smaa_search,linear}}},blend{{{input,linear},{smaa_images[1],linear},{standins[0],linear}}};
            draw_into(smaa_images[0],sw,sh,true,smaa_pipelines[0],edges.data(),3);
            draw_into(smaa_images[1],sw,sh,true,smaa_pipelines[1],weights.data(),3);
            draw_into(smaa_images[2],sw,sh,false,smaa_pipelines[2],blend.data(),3);
            input=smaa_images[2];
        }
        float settings[32]{};settings[0]=float(sh);settings[2]=float(sw);   // mk5_window.cpp draw_prefilters
        for(unsigned n=0;n<look.prefilter_passes();++n){
            const bool bilateral=look.bilateral&&n==0;
            settings[25]=bilateral?0:float(look.cas)/100;settings[26]=bilateral?float(look.bilateral)/100:0;
            SDL_PushGPUFragmentUniformData(cmd,0,settings,sizeof settings);
            const std::array<SDL_GPUTextureSamplerBinding,7> b{{{input,linear},{standins[0],linear},{standins[1],linear},
                {standins[2],linear},{standins[3],linear},{standins[4],linear},{standins[5],linear}}};
            draw_into(prefiltered[n],sw,sh,false,prefilter_pipeline,b.data(),7);
            input=prefiltered[n];
        }
        return input;
    }
    // mk5_window.cpp's draw for an SDR frame: the presentation pass over the game area, the
    // training overlay over it, then the TV frame (its rounded glass corners cover the picture's).
    void draw_shaded(const std::vector<uint32_t>& pixels,unsigned w,unsigned h,const std::vector<uint32_t>& backdrop,
                     mk5presentation::FighterFrame& fighters,const std::vector<uint8_t>& mask,mk5draw::Frame& draws){
        const Shown shown=prepare(pixels,w,h,backdrop,fighters,mask,draws);
        frame_texture(w,h);chain_images(w,h);
        void* mapped=SDL_MapGPUTransferBuffer(device,upload,true);if(!mapped)fail("map");
        std::memcpy(mapped,shown.image->data(),size_t(w)*h*4);SDL_UnmapGPUTransferBuffer(device,upload);
        if(shown.stage){stage_texture_for(w,h);++stage_frames;}
        if(shown.pieces)place_pieces(w,h);
        if(shown.large||!large_boxes.empty())large_tiles(w,h);
        const bool over=overlay.size()==pixels.size();
        if(over){
            if(overlay_w!=w||overlay_h!=h){
                if(overlay_texture)SDL_ReleaseGPUTexture(device,overlay_texture);
                if(overlay_upload)SDL_ReleaseGPUTransferBuffer(device,overlay_upload);
                overlay_texture=nullptr;overlay_upload=nullptr;
                overlay_texture=texture_of(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,w,h,"overlay");overlay_upload=upload_of(size_t(w)*h*4);
                overlay_w=w;overlay_h=h;
            }
            void* o=SDL_MapGPUTransferBuffer(device,overlay_upload,true);if(!o)fail("map");
            std::memcpy(o,overlay.data(),overlay.size()*4);SDL_UnmapGPUTransferBuffer(device,overlay_upload);
        }
        // HDR ARCADE: the emissive bit of the scanout's mask (its bits 1..7 are the HUD's, read in prepare), per frame pixel.
        const bool lit=hdr&&look.color_mode==1&&mask.size()==size_t(w)*h;
        if(lit){
            if(w!=emissive_w||h!=emissive_h||!emissive_texture){
                if(emissive_texture)SDL_ReleaseGPUTexture(device,emissive_texture);
                if(emissive_upload)SDL_ReleaseGPUTransferBuffer(device,emissive_upload);
                emissive_texture=nullptr;emissive_upload=nullptr;
                emissive_texture=texture_of(SDL_GPU_TEXTUREFORMAT_R8_UNORM,w,h,"emissive");emissive_upload=upload_of(size_t(w)*h);
                emissive_w=w;emissive_h=h;
            }
            auto* bits=static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(device,emissive_upload,true));if(!bits)fail("map");
            for(size_t i=0;i<mask.size();++i)bits[i]=mask[i]&1;
            SDL_UnmapGPUTransferBuffer(device,emissive_upload);
        }
        SDL_GPUCommandBuffer* cmd=SDL_AcquireGPUCommandBuffer(device);if(!cmd)fail("command buffer");
        SDL_GPUCommandBuffer* work=shown.painted?SDL_AcquireGPUCommandBuffer(device):cmd;if(!work)fail("command buffer");   // the uploads and the stage
        SDL_GPUTexture* target=nullptr;Uint32 tw=0,th=0;
        const uint64_t asked=clock_ns();
        if(!(stage_shot.empty()?SDL_AcquireGPUSwapchainTexture:SDL_WaitAndAcquireGPUSwapchainTexture)(cmd,window,&target,&tw,&th))fail("swapchain");
        if(frames>=60)acquire_timing.duration(clock_ns()-asked,frequency);
        const bool framed=fit_output(target,tw,th);
        if(large_texture&&!large_cleared){   // a new 8x texture: zeros, before its first tiles
            SDL_GPUColorTargetInfo clear{};clear.texture=large_texture;clear.load_op=SDL_GPU_LOADOP_CLEAR;clear.store_op=SDL_GPU_STOREOP_STORE;
            clear.clear_color={0,0,0,0};SDL_EndGPURenderPass(SDL_BeginGPURenderPass(work,&clear,1,nullptr));large_cleared=true;
        }
        SDL_GPUCopyPass* copy=SDL_BeginGPUCopyPass(work);
        copy_to(copy,upload,texture,w,h,true);
        for(const auto& c:large_copies){
            SDL_GPUTextureTransferInfo source{};source.transfer_buffer=large_upload;source.offset=c.offset;source.pixels_per_row=c.box.w;source.rows_per_layer=c.box.h;
            SDL_GPUTextureRegion region{};region.texture=large_texture;region.x=c.box.x;region.y=c.box.y;region.w=c.box.w;region.h=c.box.h;region.d=1;
            SDL_UploadToGPUTexture(copy,&source,&region,false);
        }
        large_copies.clear();
        if(shown.stage)copy_to(copy,stage_upload,stage_texture,stage_w,stage_h,true);
        if(shown.pieces)copy_pieces(copy,w,h);
        if(shown.painted&&mk5select::Is(stage_gpu->pass.arena))copy_sheet(copy);
        else if(shown.painted){
            copy_to(copy,stage_gpu->upload,stage_gpu->colours,w,h,true);
            SDL_GPUTextureTransferInfo source{};source.transfer_buffer=stage_gpu->upload;source.offset=w*h*4;
            SDL_GPUTextureRegion region{};region.texture=stage_gpu->kinds;region.w=w;region.h=h;region.d=1;SDL_UploadToGPUTexture(copy,&source,&region,true);
        }
        if(over)copy_to(copy,overlay_upload,overlay_texture,w,h,true);
        if(lit)copy_to(copy,emissive_upload,emissive_texture,w,h,true);
        if(framed&&bezel_dirty){copy_to(copy,bezel_upload,bezel_texture,unsigned(tv.width),unsigned(tv.height),false);bezel_dirty=false;}
        if(!standins_ready){   // zeros once: the flags keep them unread, a defined content all the same
            auto* zeros=upload_of(16);void* z=SDL_MapGPUTransferBuffer(device,zeros,false);if(!z)fail("map");
            std::memset(z,0,16);SDL_UnmapGPUTransferBuffer(device,zeros);
            for(auto* t:standins)copy_to(copy,zeros,t,1,1,false);
            if(float_standin)copy_to(copy,zeros,float_standin,1,1,false);
            SDL_ReleaseGPUTransferBuffer(device,zeros);standins_ready=true;
        }
        if(smaa_area&&!smaa_lut_ready){   // SMAA's tables, once (mk5_smaa.hpp make_lookup)
            namespace up=mk5smaa::upstream;
            for(auto [image,bytes,size,w2,h2]:{std::tuple{smaa_area,up::areaTexBytes,sizeof(up::areaTexBytes),up::area_width,up::area_height},
                                             std::tuple{smaa_search,up::searchTexBytes,sizeof(up::searchTexBytes),up::search_width,up::search_height}}){
                auto* table=upload_of(size);void* t=SDL_MapGPUTransferBuffer(device,table,false);if(!t)fail("map");
                std::memcpy(t,bytes,size);SDL_UnmapGPUTransferBuffer(device,table);copy_to(copy,table,image,w2,h2,false);
                SDL_ReleaseGPUTransferBuffer(device,table);
            }
            smaa_lut_ready=true;
        }
        SDL_EndGPUCopyPass(copy);
        if(!target||!tw||!th){++coalesced;if((work!=cmd&&!SDL_SubmitGPUCommandBuffer(work))||!SDL_SubmitGPUCommandBuffer(cmd)){fail("submit");}return;}
        last={look.chain()?run_chain(work,w,h):texture,shown,w,h,over,lit,true};
        SDL_GPUTexture* shot=stage_shot.empty()||hdr?nullptr:target_of(SDL_GetGPUSwapchainTextureFormat(device,window),tw,th);
        render(cmd,shot?shot:target,tw,th,framed,work);
        if(work!=cmd){
            SDL_GPUFence* fence=SDL_SubmitGPUCommandBufferAndAcquireFence(work);if(!fence)fail("submit");
            auto& g=*stage_gpu;std::lock_guard<std::mutex> held(g.lock);   // one frame watched at a time
            if(g.sent||!g.watch.joinable()||mk5stage::gpu_slow)SDL_ReleaseGPUFence(device,fence);else{g.sent=fence;g.wake.notify_one();}
        }
        ++displayed;repeat_clock.presented(clock_ns());
        if(shot)submit_shot(cmd,shot,target,tw,th);
        else if(!SDL_SubmitGPUCommandBuffer(cmd))fail("submit");
    }
    // MK1_STAGE_SHOT (diagnostics): the picture drawn apart (a swap chain image cannot be read), then shown and written.
    void submit_shot(SDL_GPUCommandBuffer* cmd,SDL_GPUTexture* shot,SDL_GPUTexture* target,Uint32 tw,Uint32 th){
        SDL_GPUBlitInfo blit{};blit.source.texture=shot;blit.destination.texture=target;blit.source.w=blit.destination.w=tw;blit.source.h=blit.destination.h=th;
        blit.load_op=SDL_GPU_LOADOP_DONT_CARE;blit.filter=SDL_GPU_FILTER_NEAREST;SDL_BlitGPUTexture(cmd,&blit);
        SDL_GPUTransferBufferCreateInfo b{};b.usage=SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;b.size=tw*th*4;
        auto* back=SDL_CreateGPUTransferBuffer(device,&b);if(!back)fail("shot buffer");
        SDL_GPUCopyPass* copy=SDL_BeginGPUCopyPass(cmd);SDL_GPUTextureRegion from{};from.texture=shot;from.w=tw;from.h=th;from.d=1;
        SDL_GPUTextureTransferInfo to{};to.transfer_buffer=back;SDL_DownloadFromGPUTexture(copy,&from,&to);SDL_EndGPUCopyPass(copy);
        SDL_GPUFence* fence=SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);if(!fence||!SDL_WaitForGPUFences(device,true,&fence,1))fail("shot");
        SDL_ReleaseGPUFence(device,fence);const void* pixels=SDL_MapGPUTransferBuffer(device,back,false);if(!pixels)fail("map");
        const uint32_t size[2]={tw,th};std::ofstream file(std::filesystem::u8path(stage_shot),std::ios::binary);
        file.write(reinterpret_cast<const char*>(size),sizeof size);file.write(static_cast<const char*>(pixels),std::streamsize(size_t(tw)*th*4));
        SDL_UnmapGPUTransferBuffer(device,back);SDL_ReleaseGPUTransferBuffer(device,back);SDL_ReleaseGPUTexture(device,shot);
    }
    // The producer's wait for its next frame. With MK1_HIGH_REFRESH the last frame is presented again at the display's
    // cadence meanwhile (mk5_window.cpp's repeat_clock), but not within half a refresh of the deadline: the new frame's
    // present finds a free image. A refresh without a free image waits a millisecond (nothing blocks on the swap chain).
    void wait_until(uint64_t deadline){
        const auto sleep=[](uint64_t until){std::this_thread::sleep_until(std::chrono::steady_clock::time_point(std::chrono::nanoseconds(until)));};
        while(high_refresh&&last.valid){
            const uint64_t now=clock_ns();
            if(now+repeat_clock.interval>=deadline)break;
            if(!repeat_clock.due(now)){sleep(std::min(repeat_clock.next,deadline));continue;}
            if(!repeat()){++repeat_misses;sleep(std::min(now+1000000,deadline));}
        }
        if(clock_ns()<deadline)sleep(deadline);
    }
    // The scene (HDR) and the TV frame at the output's size; whether the frame is drawn (its glass is 4:3).
    bool fit_output(SDL_GPUTexture* target,Uint32 tw,Uint32 th){
        const bool wide=across*3!=down*4,framed=look.bezel&&!wide;
        if(hdr&&target&&tw&&th&&(tw!=scene_w||th!=scene_h||!scene)){
            if(scene)SDL_ReleaseGPUTexture(device,scene);
            scene=nullptr;scene=target_of(SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,tw,th);scene_w=tw;scene_h=th;
        }
        if(target&&tw&&th&&framed&&(int(tw)!=tv.width||int(th)!=tv.height))prepare_bezel(tw,th);
        return framed;
    }
    // MK1_HIGH_REFRESH (mk5_window.cpp draw(repeat)): the last frame presented again at the display's rate, from the
    // textures it left (no upload, no chain); false when no image was free (nothing waits for one).
    bool repeat(){
        if(!last.valid||!main_pipeline)return false;
        SDL_GPUCommandBuffer* cmd=SDL_AcquireGPUCommandBuffer(device);if(!cmd)fail("command buffer");
        SDL_GPUTexture* target=nullptr;Uint32 tw=0,th=0;
        const uint64_t asked=clock_ns();
        if(!SDL_AcquireGPUSwapchainTexture(cmd,window,&target,&tw,&th))fail("swapchain");
        if(frames>=60)repeat_acquire_timing.duration(clock_ns()-asked,frequency);
        if(!target||!tw||!th){if(!SDL_SubmitGPUCommandBuffer(cmd)){fail("submit");}return false;}
        const bool framed=fit_output(target,tw,th);
        if(framed&&bezel_dirty){
            SDL_GPUCopyPass* copy=SDL_BeginGPUCopyPass(cmd);
            copy_to(copy,bezel_upload,bezel_texture,unsigned(tv.width),unsigned(tv.height),false);bezel_dirty=false;SDL_EndGPUCopyPass(copy);
        }
        render(cmd,target,tw,th,framed,cmd);
        ++displayed;++repeats;repeat_clock.presented(clock_ns());
        if(!SDL_SubmitGPUCommandBuffer(cmd))fail("submit");
        return true;
    }
    // draw_shaded's passes for the frame in `last`: the presentation pass over the game area, the training overlay, the TV
    // frame, then (HDR) the EDR pass. work: where a painted stage goes, submitted before cmd (or cmd).
    void render(SDL_GPUCommandBuffer* cmd,SDL_GPUTexture* target,Uint32 tw,Uint32 th,bool framed,SDL_GPUCommandBuffer* work){
        const unsigned w=last.w,h=last.h;const Shown& shown=last.shown;SDL_GPUTexture* input=last.input;
        const bool wide=across*3!=down*4,over=last.over,lit=last.lit;
        // mk5_window.cpp's game area: a whole-line height under a CRT (not for a wide frame), Phosphor's raster, the glass
        // with a TV frame, then the integer scale; MK1_FILL stretches a wide frame over the surface.
        auto area=look.crt.phosphor()?mk5crt::phosphor_viewport(tw,th,h,across,down)
                                     :mk5crt::viewport(tw,th,h,look.crt.enabled()&&!wide,across,down);
        mk5crt::Viewport bounds{0,0,float(tw),float(th)};
        if(framed){area=bezel_area(tv,h,look.crt);bounds=area;}
        area=mk5video::scaled_viewport(bounds,area,w,h,wide?0:look.scale_mode,across,down);
        if(wide&&look.fill&&!look.crt.phosphor())area=bounds;
        viewport={unsigned(area.x),unsigned(area.y),unsigned(area.width),unsigned(area.height)};
        if(shown.painted){size_stage(std::max(1u,unsigned(area.width+.5f)),std::max(1u,unsigned(area.height+.5f)));if(stage_gpu->due)paint_stage(work,shown.large);}
        const auto& c=look.crt;
        const float settings[32]={float(h),0,float(w),0,c.scanline_strength,c.beam_min,c.beam_max,c.mask_strength,
            c.mask_scale,c.horizontal_blend,c.halation,c.gamma_in,c.gamma_out,c.gain,c.curvature,area.height/float(h),
            c.horizontal_sharpness,float(look.color_mode),float(look.brightness)/100,look.scalefx?3.f:0.f,area.x,area.y,area.width,area.height,
            float(look.decode_phosphor()),0,0,float(shown.stage),float(shown.fighters),float(shown.large),float(shown.pieces&&shown.stage),float(shown.painted)};
        SDL_PushGPUFragmentUniformData(cmd,0,settings,sizeof settings);
        SDL_GPUColorTargetInfo color{};color.texture=hdr?scene:target;color.load_op=SDL_GPU_LOADOP_CLEAR;color.store_op=SDL_GPU_STOREOP_STORE;
        color.clear_color={0,0,0,1};
        SDL_GPURenderPass* pass=SDL_BeginGPURenderPass(cmd,&color,1,nullptr);
        const SDL_GPUViewport game{area.x,area.y,area.width,area.height,0,1};SDL_SetGPUViewport(pass,&game);
        const SDL_Rect whole{0,0,int(tw),int(th)};SDL_SetGPUScissor(pass,&whole);
        SDL_BindGPUGraphicsPipeline(pass,main_pipeline);
        const auto either=[](SDL_GPUTexture* t,SDL_GPUTexture* standin){return t?t:standin;};   // the flags read only what is shown
        const std::array<SDL_GPUTextureSamplerBinding,8> bound{{{input,linear},{shown.stage?stage_texture:standins[0],linear},{shown.large?large_texture:standins[1],linear},
            {either(writer_texture,standins[2]),linear},{either(place_texture,standins[3]),linear},{either(atlas,standins[4]),linear},
            {either(shadow_texture,standins[5]),linear},{shown.painted?stage_gpu->out:standins[0],linear}}};
        SDL_BindGPUFragmentSamplers(pass,0,bound.data(),Uint32(bound.size()));
        SDL_DrawGPUPrimitives(pass,3,1,0,0);
        if(over){
            SDL_BindGPUGraphicsPipeline(pass,overlay_pipeline);
            const SDL_GPUTextureSamplerBinding drawn{overlay_texture,linear};SDL_BindGPUFragmentSamplers(pass,0,&drawn,1);
            SDL_DrawGPUPrimitives(pass,3,1,0,0);
        }
        if(framed){
            const SDL_GPUViewport full{0,0,float(tw),float(th),0,1};SDL_SetGPUViewport(pass,&full);
            SDL_BindGPUGraphicsPipeline(pass,bezel_pipeline);
            const SDL_GPUTextureSamplerBinding art{bezel_texture,linear};SDL_BindGPUFragmentSamplers(pass,0,&art,1);
            SDL_DrawGPUPrimitives(pass,3,1,0,0);
        }
        SDL_EndGPURenderPass(pass);
        if(hdr)edr_pass(cmd,target,tw,th,area,framed,lit);
    }
    // mk5_window.cpp draw's HDR pass, on EDR: paper white 1 (the system's SDR white), peak the headroom now (it follows
    // the display's brightness), the game picture's pixels (the scissor rule of validate_pixels) and the view the
    // emissive mask is read through.
    void edr_pass(SDL_GPUCommandBuffer* cmd,SDL_GPUTexture* target,Uint32 tw,Uint32 th,const mk5crt::Viewport& area,bool framed,bool lit){
        headroom=std::max(1.f,SDL_GetFloatProperty(SDL_GetWindowProperties(window),SDL_PROP_WINDOW_HDR_HEADROOM_FLOAT,1.f));
        const float curvature=look.crt.mode>=1&&look.crt.mode<=3?look.crt.curvature:0.f;   // mk5_window.cpp hdr_curvature
        // mk5color::arcade_decode, the ARCADE curve's exponent: the bvm/pvm presets (modes 1-2) carry 2.2. Not included:
        // mk5_color.hpp's HLSL text in a #define is refused by Ubuntu 22.04's g++ 11 (a raw string over lines in a macro).
        const int mode=int(look.crt.mode);const float decode=mode==1||mode==2?2.2f:2.4f;
        const float levels[16]={1.f,headroom,float(look.highlights)/100,look.color_mode==1?decode:0.f,
            std::ceil(area.x-.5f),std::ceil(area.y-.5f),std::floor(area.x+area.width),std::floor(area.y+area.height),float(framed),
            curvature,lit?float(emissive_w):0.f,lit?float(emissive_h):0.f,area.x,area.y,area.width,area.height};
        SDL_PushGPUFragmentUniformData(cmd,0,levels,sizeof levels);
        SDL_GPUColorTargetInfo out{};out.texture=target;out.load_op=SDL_GPU_LOADOP_DONT_CARE;out.store_op=SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass* pass=SDL_BeginGPURenderPass(cmd,&out,1,nullptr);
        const SDL_GPUViewport full{0,0,float(tw),float(th),0,1};SDL_SetGPUViewport(pass,&full);
        SDL_BindGPUGraphicsPipeline(pass,hdr_pipeline);
        const std::array<SDL_GPUTextureSamplerBinding,3> bound{{{scene,linear},{framed&&bezel_texture?bezel_texture:standins[0],linear},
            {lit?emissive_texture:standins[0],linear}}};
        SDL_BindGPUFragmentSamplers(pass,0,bound.data(),look.color_mode==1?3u:1u);
        SDL_DrawGPUPrimitives(pass,3,1,0,0);SDL_EndGPURenderPass(pass);
    }
    void draw(const std::vector<uint32_t>& pixels,unsigned w,unsigned h,const std::vector<uint32_t>& backdrop,
              mk5presentation::FighterFrame& fighters,const std::vector<uint8_t>& mask,mk5draw::Frame& draws){
        if(main_pipeline){draw_shaded(pixels,w,h,backdrop,fighters,mask,draws);return;}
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
                 mk5presentation::FighterFrame& fighters,const std::vector<mk5training::Box>& boxes,const std::vector<uint8_t>& mask,mk5draw::Frame& draws,bool keep=false){
        if(!running)return;
        if(!keep&&(!w||!h||pixels.size()!=size_t(w)*h))throw std::runtime_error("MK5 window requires complete RGB frame");
        if(!backdrop.empty()&&backdrop.size()!=pixels.size())throw std::runtime_error("MK5 window requires complete backdrop frame");
        const uint64_t entry=clock_ns(),audio=uint64_t(std::max<int64_t>(0,mk5audio::push_ticks.exchange(0)));
        if(work_from&&frames>=60){work_timing.duration(entry-work_from,frequency);
            const bool late=next_due&&entry>next_due;late_frames+=late;
            // mk5_window.cpp's 8x guard: 8 late frames within 1200 after the first 600 draw the next 1200 at 4x; at most 2
            // late frames there keep 4x for the session, more mean the session is late for another reason and 8x stays.
            if(large_store&&frames>=600){
                if(guard==0&&late){late_at[late_next++%late_at.size()]=frames;
                    if(late_next>=late_at.size()&&frames-late_at[late_next%late_at.size()]<1200){guard=1;guard_late=0;guard_at=frames;large_stopped=true;}}
                else if(guard==1&&(guard_late+=late,frames-guard_at>=1200)){guard=guard_late<=2?2:3;guard_at=frames;large_stopped=guard==2;}
            }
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
            if(next_due>now){wait_until(next_due);now=clock_ns();}
            const bool output_clock=mk5audio::GameAudioUsesOutputClock();const int reserve=mk5audio::output_reserve_percent;
            next_due=mk5timing::ProducerDeadline(next_due,now,mk5timing::ProducerInterval(interval,output_clock,reserve),output_clock,reserve>=100);
        }
        if(!keep){
            if(controls.training){for(unsigned p=0;p<2;++p)history.Push(p,mk5training::held[p]);mk5training::Draw(overlay,w,h,history,boxes);}
            else overlay.clear();
            draw(pixels,w,h,backdrop,fighters,mask,draws);
        }
        const uint64_t stamp=clock_ns();if(frames>=60)producer_timing.observe(stamp,frequency);
        work_from=stamp;++frames;
    }
};
Mk5Window::Mk5Window(bool,unsigned across,unsigned down):impl(std::make_unique<Impl>()){
    impl->across=across;impl->down=down;
    impl->fullscreen=flag("MK1_FULLSCREEN",true);impl->legacy_pacing=flag("MK1_DIAGNOSTIC_LEGACY_PACING",false);
    impl->high_refresh=flag("MK1_HIGH_REFRESH",false);
    if(const char* text=std::getenv("MK1_CONTROLS");text&&*text&&(std::string(text).size()>=4096||!mk5controls::parse(text,impl->controls)))
        throw std::runtime_error("MK1_CONTROLS is invalid");
    impl->frequency=1000000000ull;impl->interval=(impl->frequency*146234+4000000)/8000000;
    impl->look.load();impl->stage_shot=env("MK1_STAGE_SHOT");
    mk5look23::emissive_wanted=false;   // open() sets it: HDR with ARCADE only (mk5_window.cpp graphics)
    // MK1_FIGHTERS_8X: the folder of the fighters' 8x pictures (Hi-Res Art); absent: every fighter is drawn at 4x.
    if(const auto folder=env("MK1_FIGHTERS_8X");!folder.empty())
        impl->large_store=std::make_unique<mk5presentation::LargeStore>(std::filesystem::u8path(folder),read_png);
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
                        const mk5presentation::FighterFrame& fighters,const std::vector<mk5training::Box>& boxes,const mk5draw::Frame& draws,
                        const std::vector<uint8_t>& emissive){
    if(!emissive.empty()&&emissive.size()!=pixels.size())throw std::runtime_error("MK5 window requires a complete emissive mask");
    impl->held=fighters;impl->held_draws=draws;
    impl->present(pixels,width,height,backdrop,impl->held,boxes,emissive,impl->held_draws);
}
// The caller's buffers keep this frame, as prepare left it, which the contract allows (no frame's content to read).
void Mk5Window::PresentSwap(std::vector<uint32_t>& pixels,unsigned width,unsigned height,std::vector<uint32_t>& backdrop,
                            mk5presentation::FighterFrame& fighters,const std::vector<mk5training::Box>& boxes,mk5draw::Frame& draws,
                            std::vector<uint8_t>* emissive){
    static const std::vector<uint8_t> none;const auto& mask=emissive?*emissive:none;
    if(!mask.empty()&&mask.size()!=pixels.size())throw std::runtime_error("MK5 window requires a complete emissive mask");
    impl->present(pixels,width,height,backdrop,fighters,boxes,mask,draws);
}
void Mk5Window::Keep(const mk5draw::Frame&){mk5draw::Frame none;impl->held.layers.clear();impl->present({},0,0,{},impl->held,{},{},none,true);}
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
     <<",\"shaders\":\""<<(i.main_pipeline?"game-shaders":"none")<<"\""
     <<",\"filter\":\""<<(i.main_pipeline?mk5video::sampling_names[size_t(i.look.filter)]:std::string_view("nearest"))<<"\""
     <<",\"scale_mode\":"<<(i.main_pipeline?i.look.scale_mode:0)<<",\"color_mode\":"<<(i.main_pipeline?i.look.color_mode:0)
     <<",\"brightness\":"<<(i.main_pipeline?i.look.brightness:100)<<",\"bezel\":"<<(i.main_pipeline&&i.look.bezel&&i.across*3==i.down*4?"true":"false")
     <<","<<(i.main_pipeline?i.look.crt:mk5crt::Settings{}).json(false)
     <<",\"source_width\":"<<i.width<<",\"source_height\":"<<i.height
     <<",\"viewport_x\":"<<i.viewport[0]<<",\"viewport_y\":"<<i.viewport[1]<<",\"viewport_width\":"<<i.viewport[2]<<",\"viewport_height\":"<<i.viewport[3]
     <<",\"physical_aspect\":\""<<(i.across*3==i.down*4?"4:3":"wide")<<"\""
     <<",\"scalefx\":"<<(i.main_pipeline?i.look.scalefx:0)<<",\"smaa\":"<<(i.main_pipeline&&i.look.smaa?"true":"false")
     <<",\"cas\":"<<(i.main_pipeline?i.look.cas:0)<<",\"bilateral\":"<<(i.main_pipeline?i.look.bilateral:0)
     <<",\"stage_frames\":"<<i.stage_frames<<",\"stage_gpu\":"<<(i.stage_gpu?i.stage_gpu->ready.load():0u)<<",\"stage_gpu_frames\":"<<(i.stage_gpu?i.stage_gpu->frames:0u)<<",\"stage_gpu_scale\":"<<(i.stage_gpu?mk5stagegpu::kRungs[i.stage_gpu->step]:1.f)<<",\"stage_gpu_slow\":"<<int(mk5stage::gpu_slow)<<",\"piece_frames\":"<<i.piece_frames<<",\"piece_pixels\":"<<i.piece_pixels<<",\"hud_made\":"<<i.hud_made
     <<",\"prepare_ms\":"<<i.prepare_timing.json()
     <<",\"high_refresh\":"<<(i.high_refresh&&i.main_pipeline?"true":"false")<<",\"display_hz\":"<<i.display_hz<<",\"repeated_frames\":"<<i.repeats<<",\"repeat_misses\":"<<i.repeat_misses
     <<",\"acquire_ms\":"<<i.acquire_timing.json()<<",\"repeat_acquire_ms\":"<<i.repeat_acquire_timing.json()
     <<",\"hdr\":\""<<std::array<const char*,4>{"off","on","no HDR display","no extended linear swap chain"}[size_t(i.hdr_state)]<<"\",\"hdr_headroom\":"<<i.headroom
     <<",\"hdr_highlights\":"<<i.look.highlights
     <<",\"fighters_8x_guard\":\""<<(!i.large_store?std::string("off"):std::array<const char*,4>{"on","testing@","stopped@","restored@"}[i.guard]+(i.guard?std::to_string(i.guard_at):std::string()))<<"\""
     <<",\"large_frames\":"<<i.large_frames<<",\"large_evicted\":"<<(i.large_store?i.large_store->Evicted():0)<<",\"fighter_waits\":"<<(i.large_store?i.large_store->FighterWaits():0)
     <<",\"off\":[\"scenery_8x\""<<(i.large_store&&i.main_pipeline?"":",\"fighters_8x\"")<<(i.main_pipeline?"":",\"backdrop\",\"hud_8x\",\"crt\",\"bezel\",\"scalefx\",\"smaa\",\"cas\",\"bilateral\"")
     <<(i.hdr?"":",\"hdr\"")<<(i.high_refresh&&i.main_pipeline?"":",\"high_refresh\"")<<(i.hdr&&i.look.color_mode==1?"":",\"emissive\"")<<",\"graphics_validation\",\"work_sections\""
     <<"]"<<",\"bezel_image\":\""<<(i.look.bezel_image.empty()?std::string("none"):!i.main_pipeline||!i.look.bezel||i.across*3!=i.down*4?std::string("off"):i.bezel_refused.empty()?std::string("shown"):"refused: "+i.bezel_refused)<<"\""
     <<",\"off_reason\":\""<<(i.main_pipeline?std::string("the 8x scenery (off unless asked on Windows too) and VRR")
                                            :"no game shaders: "+i.shader_error)<<"\"}";
    return s.str();
}
