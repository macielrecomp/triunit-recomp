#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif
#include "launcher_renderer.hpp"
#include "launcher_backend.hpp"
#ifdef _WIN32
#include "launcher_music.hpp"
#endif
#include "launcher_legal.hpp"
#include "launcher_setup.hpp"
#ifdef _WIN32
#include <shobjidl.h>
#endif
#include "../include/mk5_video_presets.hpp"
#ifdef _WIN32
#include <windowsx.h>
#include <shellapi.h>
#include <mmsystem.h>
#include "../include/mk5_gamepad.hpp"
#include "../include/mk5_hid.hpp"
#else
#include "launcher_sdl.hpp"
#endif
#include "../include/mk5_timing.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <future>
#include <thread>
#include <fstream>
#include <vector>
#include <sstream>
#include <stdexcept>
#include <cstring>
#include <cstdio>

namespace fs=std::filesystem;
using namespace mklauncher;
namespace {
constexpr uint64_t ticksPerSecond=10000000;
uint64_t frameTicks(){
    using Tick=std::chrono::duration<uint64_t,std::ratio<1,ticksPerSecond>>;
    return std::chrono::duration_cast<Tick>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
bool frameDue(mk5timing::Cadence& cadence,uint64_t now,unsigned fps){
    const auto interval=(ticksPerSecond+fps-1)/fps;
    if(cadence.interval!=interval)cadence={0,interval};
    if(!cadence.due(now))return false;
    cadence.presented(now);
    return true;
}
// The SDL loop's wait in ms: the delay, or less when the next frame is due sooner (left, in frameTicks). A minimized
// window has no frame deadline and sleeps the whole delay, as MsgWaitForMultipleObjectsEx does on Windows; rounding a
// far deadline up must not wrap to 0, which would spin the loop on a whole core.
// The Windows game window (D3D12) has every display option; the SDL one (macOS, Linux) has no VRR (the sync row), and
// HDR on macOS alone (EDR: its paper white and peak are the system's).
#ifdef _WIN32
constexpr bool windowsGameWindow=true;
#else
constexpr bool windowsGameWindow=false;
#endif
#if defined(_WIN32)||defined(__APPLE__)
constexpr bool hdrGameWindow=true;
#else
constexpr bool hdrGameWindow=false;
#endif
#ifdef __APPLE__
constexpr bool edrGameWindow=true;
#else
constexpr bool edrGameWindow=false;
#endif
[[maybe_unused]] uint64_t idleWaitMs(bool minimized,uint64_t delay,uint64_t left){   // used by the SDL loop and the tests only
    if(minimized)return delay;
    const uint64_t ms=left/10000+(left%10000!=0);
    return std::min(delay,ms);
}
#ifdef _WIN32
struct FrameTimer {
    HANDLE handle=CreateWaitableTimerExW(nullptr,nullptr,0x00000002,TIMER_ALL_ACCESS);
    FrameTimer(){
        if(!handle)handle=CreateWaitableTimerW(nullptr,FALSE,nullptr);
        if(!handle)throw std::runtime_error("launcher frame timer");
    }
    ~FrameTimer(){CloseHandle(handle);}
    void arm(uint64_t ticks)const{
        LARGE_INTEGER due{};
        due.QuadPart=-static_cast<LONGLONG>(ticks);
        if(!SetWaitableTimer(handle,&due,0,nullptr,nullptr,FALSE))throw std::runtime_error("launcher frame timer deadline");
    }
};
#else
// The frame deadline (frameTicks) the SDL loop waits for, with the window's events.
struct FrameTimer {
    uint64_t due=0;
    void arm(uint64_t ticks){due=frameTicks()+ticks;}
};
#endif
constexpr Color red{.88f,.10f,.11f,1},redHot{1,.24f,.20f,1},gold{1,.70f,.28f,1},white{.93f,.93f,.95f,1},muted{.58f,.58f,.63f,1},blue{.10f,.43f,1,1};
constexpr Color ink{.028f,.027f,.032f,1},panelFill{.058f,.056f,.064f,.97f},panelEdge{.20f,.19f,.22f,1},fieldFill{.034f,.033f,.039f,1};
constexpr std::array<Rect,gameCount> positions={Rect{238,155,300,680},Rect{560,155,300,680},Rect{882,155,300,680},Rect{1204,155,300,680}};
constexpr std::array<float,gameCount> wideCabinetShift{18,101,184,267};
// Pages of the left navigation; Settings is the existing settings panel (App::settings).
enum Page {pageOverview,pageRoms,pageBuild,pagePlay,pageLegal};
constexpr std::array<int,6> navIds{40,41,42,10,11,43};
constexpr std::array<const wchar_t*,6> navLabels{L"Overview",L"ROM Setup",L"Build",L"Play",L"Settings",L"Legal"};
constexpr std::array<int,6> navIcons{0,2,1,3,5,4};
constexpr std::array<const wchar_t*,6> stepLabels{L"Select ROM Folder",L"Verify Files",L"Generate C++",L"Validate Digests",L"Compile Game",L"Ready"};
constexpr float contentLeft=226,headerBottom=124,footerTop=972;
std::wstring widen(const std::string& text){if(text.empty())return {};int n=MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),nullptr,0);std::wstring w(size_t(n),0);MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),w.data(),n);return w;}
void rejectLinks(fs::path path){while(!path.empty()){DWORD attr=GetFileAttributesW(path.c_str());if(attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_REPARSE_POINT))throw std::runtime_error("launcher path uses a link/junction");auto parent=path.parent_path();if(parent==path)break;path=parent;}}
void eventLog(const fs::path& root,const std::string& value){
    auto path=root/L"logs/temporaria-8/ui-latest.log";rejectLinks(path);fs::create_directories(path.parent_path());
    if(fs::exists(path)&&fs::file_size(path)>65536){std::ofstream clear(path,std::ios::trunc);}
    std::ofstream out(path,std::ios::app);out<<GetTickCount64()<<" "<<value<<"\n";
}
std::wstring clockText(double seconds){const int t=int(seconds+.5);return std::to_wstring(t/60)+(t%60<10?L":0":L":")+std::to_wstring(t%60);}
// Setup step (index into stepLabels) of a setup.py progress step.
int stepOf(const std::string& s){return s=="decoder"||s=="generate"?2:s=="accept"?3:s=="compile"||s=="seed"||s=="install"?4:1;}
std::wstring checkLabel(const std::string& key){return key=="size"?L"Size":key=="crc32"?L"CRC32":key=="sha1"?L"SHA-1":key=="sha256"?L"SHA-256":widen(key);}
// Short metallic coin/chute sound, generated once and kept alive for async WinMM.
void coinSound(){
    static const auto wav=[](){
        constexpr unsigned rate=22050,count=rate*32/100;std::vector<unsigned char> bytes(44+count*2,0);
        auto word=[&](unsigned at,unsigned n,unsigned size){for(unsigned i=0;i<size;++i)bytes[at+i]=static_cast<unsigned char>(n>>(8*i));};
        std::memcpy(bytes.data(),"RIFF",4);word(4,unsigned(bytes.size()-8),4);std::memcpy(bytes.data()+8,"WAVEfmt ",8);
        word(16,16,4);word(20,1,2);word(22,1,2);word(24,rate,4);word(28,rate*2,4);word(32,2,2);word(34,16,2);std::memcpy(bytes.data()+36,"data",4);word(40,count*2,4);
        unsigned noise=17;for(unsigned i=0;i<count;++i){double t=double(i)/rate,value=0;
            for(double strike:{0.,.047,.129})if(t>=strike){double a=t-strike;noise=noise*1664525u+1013904223u;
                value+=.12*(std::sin(6.283185307*2180*a)+.7*std::sin(6.283185307*3517*a)+.4*std::sin(6.283185307*5273*a))*std::exp(-a*34);
                value+=(double(noise>>16)/32768-1)*.22*std::exp(-a*260);}
            word(44+i*2,unsigned(int(std::clamp(value,-1.,1.)*32767)),2);
        }return bytes;
    }();
    PlaySoundW(reinterpret_cast<LPCWSTR>(wav.data()),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT);
}
struct Control{int id;Rect box;bool enabled;};
// A clickable element of the setup pages: geometry, label and state from one place, for drawing, hit-testing and focus.
enum ButtonStyle {styleNormal,stylePrimary,styleField,styleHidden,styleCheck};
struct Button{int id;Rect box;std::wstring label;bool enabled;ButtonStyle style;};
enum VideoControl {videoProfile=274,videoArenas,videoScale=276,videoCas,videoSmaa,videoBilateral,videoFullscreen};
enum MenuAudioControl {menuVolume=281,menuMute};
enum DisplayControl {hdrMode=291,hdrPaper,hdrPeak,hdrHighlights};
// Settings sections (tab id 220+n): a game's five (GAME under its cabinet) and the launcher's three (Settings in the navigation).
constexpr int gameTabs=5,launcherTab=5,controlsTab=6,supportTab=7,tabCount=8;
constexpr int fightersControl=295; // UTILITIES of MK1, native MK2 and MK3: fighters drawn at 8x in the Remastered edition (Backend::fightersNote)
constexpr int buildAllControl=75; // Build page; 70+game are its Build buttons
constexpr int finishControl=296,leaveControl=297; // closing while 8x poses are being drawn: finish them and then close, or close now (App::finishing)
constexpr int fightersHoldControl=298; // PAUSE / RESUME on the HI-RES ART page (Backend::holdFighters)
// PREPARE on UTILITIES (Backend::describeArt), then a page with what will be fetched: CONFIRM (Backend::prepareArt) or CANCEL.
constexpr int artControl=299,artConfirmControl=393,artCancelControl=394;
// CONTROLS tab cells: 300 + player*50 + column*25 + action (column 0 keyboard, 1 controller); 390 SOCD.
constexpr int controlCell=300,socdControl=390,runAheadControl=391,trainingControl=392;
std::wstring launcherMutexName(const fs::path& root){
#if defined(_WIN32) && defined(TRIUNIT_LAUNCHER_TESTS)
    return L"Local\\TriUnitRecompTest-"+std::to_wstring(std::hash<std::wstring>{}(root.lexically_normal().wstring()));
#else
    (void)root;return L"Local\\TriUnitRecompLauncher";
#endif
}
// Keep the singleton until the game and its logger have finished writing the profile.
void waitForGame(Backend& backend) noexcept {
    while(backend.running()){
        try{backend.poll(false);}catch(...){/* Reap an exited session independently of a discovery failure. */}
        if(backend.running())Sleep(100);
    }
}
int playGame(const fs::path& root,int game){
    Backend backend(root);
    const auto log=[&](const std::string& line){try{eventLog(root,line);}catch(...){/* A UI log failure cannot change the game's exit code. */}};
    // selectGame loads a profile only when changing cabinets. The initial cabinet is MK1.
    const bool loaded=game==0?backend.load(false):backend.selectGame(game,false);
    if(!loaded||!backend.available(game)){
        log("game-start-error "+std::to_string(game)+(loaded?" unavailable":" invalid profile"));return 1;
    }
    backend.countFighters(true);
    if(!backend.launch()){log("game-start-error "+std::to_string(game));return 1;}
    log("game-start "+std::to_string(game));
    waitForGame(backend);
    log("game-return exit="+std::to_string(backend.exitCode()));
    return int(backend.exitCode());
}
using Updates=Backend::Updates;
struct App {
    HWND window=nullptr;Backend backend;std::unique_ptr<Renderer> graphics;
    std::unique_ptr<MenuMusic> menuMusic;
    std::vector<Control> controls;
    int selected=0,chosen=-1,hover=-1,pressed=-1,focus=0,category=0,page=pageOverview,setupFocus=0,reportGame=0;
    bool settings=false,details=false,closing=false,active=true,fullscreen=false,restoring=false,padReady=false;
    bool requirementsAsked=false,setupBusy=false,autoChecked=false,startupCheck=false;std::wstring seenStatus;
    std::array<SetupRecord,gameCount> records{};std::array<std::vector<std::wstring>,gameCount> manifestChecks{};
    mk5pad::Devices pads;ULONGLONG nextPadRepeat=0;WORD padDirections=0;
    Config draft{};GameAdjustments draftAdjustments{};
    LauncherPreferences launcher{},draftLauncher{};
    bool artAsked=false; // the PREPARE page is open over Settings (its lines: backend.art())
    bool editingGame=false,videoRemastered=false;   // the open page is a game's; the profile its PICTURE and DISPLAY edit
    int pending=0,listOpen=-1,listFocus=0;   // pending: 211 RESTORE or 271 RESET RANKING waiting for CONFIRM / CANCEL; listOpen: the row whose list is open
    mk5controls::Config draftControls;int capture=-1;uint32_t captureHeld=0;
    RECT placement{};std::wstring notice,fightersNote;
    // Closing while the 8x fighter tool runs asks once (1) whether to finish its poses first; with yes (2) the launcher waits
    // minimized and closes by itself. Closing again, at either point, closes now: the poses left stay pending.
    int finishing=0;ULONGLONG fightersDue=0;Backend::FightersProgress fighters;
    std::array<float,gameCount> glows{};float mx=-1,my=-1;const uint64_t started=frameTicks();bool receivedInput=false;
    WORD gamepadButtons=0;ULONGLONG nextPad=0,nextPoll=0,availabilityDue=0;
    bool mk1Available=false,mk2Available=false,mk3Available=false,musicAvailable=false;
    std::array<Config,gameCount> cabinets{}; // each game's saved profile (Backend::peekProfile), drawn by its quick row on Play
    std::future<std::array<bool,3>> availability;
    int drawnFocus=-1;
    explicit App(fs::path root):backend(root){
        backend.load(false);draft=backend.config;launcher=draftLauncher=backend.loadLauncherPreferences(backend.config);notice=backend.status();mk1Available=backend.setupFinished(0);mk2Available=backend.setupFinished(1);mk3Available=backend.setupFinished(2);musicAvailable=backend.remasteredAvailable();refreshCabinets();backend.setMk3Engine(cabinets[2].mk3Engine);availabilityDue=0;   // the hashed check runs right after the first frame (poll)
        refreshRecords();readManifests();seenStatus=backend.status();
        page=std::any_of(records.begin(),records.end(),[](const SetupRecord& r){return r.finished;})?pagePlay:
             std::any_of(records.begin(),records.end(),[](const SetupRecord& r){return r.outdated;})?pageBuild:pageOverview;
    }
    ~App() noexcept {
        menuMusic.reset();
        PlaySoundW(nullptr,nullptr,0);
        // Also runs during an exception: do not release the singleton while a game/logger that we started is still writing its
        // profile. The game is never asked to close: it is the player's, and only their closing it ends this wait.
        if(backend.running()){
            try{eventLog(backend.root(),"exception-or-scope-shutdown");}catch(...){}
            waitForGame(backend);
        }
    }
    void refreshRecords(){for(size_t i=0;i<size_t(supportedGames);++i){try{records[i]=readSetup(backend.root(),compatibleGames[i].setupId);}catch(...){records[i]={};}}}
    // Digests every file of a manifest pins (the chips of each game card), read from the versioned manifest.
    void readManifests(){
        for(size_t i=0;i<size_t(supportedGames);++i){
            const auto text=tinyjson::Read(backend.root()/compatibleGames[i].manifest,1<<22);if(!text)continue;
            tinyjson::Parser parser(*text);tinyjson::Value value;if(!parser.Parse(value)||value.kind!=tinyjson::Value::Object)continue;
            const auto roms=value.fields.find("roms");if(roms==value.fields.end()||roms->second.kind!=tinyjson::Value::Array||roms->second.items.empty())continue;
            for(const char* key:{"size","crc32","sha1","sha256"})
                if(std::all_of(roms->second.items.begin(),roms->second.items.end(),[&](const tinyjson::Value& rom){return rom.fields.count(key)>0;}))
                    manifestChecks[i].push_back(checkLabel(key));
        }
    }
#ifdef _WIN32
    fs::path pickFolder(const std::wstring& title){
        const HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        struct Com{HRESULT hr;~Com(){if(SUCCEEDED(hr))CoUninitialize();}} comGuard{com};
        IFileOpenDialog* dialog=nullptr;
        if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog)))){notice=L"Folder picker unavailable.";return {};}
        DWORD options=0;dialog->GetOptions(&options);dialog->SetOptions(options|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST);
        dialog->SetTitle(title.c_str());
        fs::path folder;
        if(SUCCEEDED(dialog->Show(window))){IShellItem* item=nullptr;if(SUCCEEDED(dialog->GetResult(&item))){PWSTR path=nullptr;if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&path))){folder=path;CoTaskMemFree(path);}item->Release();}}
        dialog->Release();
        return folder;
    }
#else
    // SDL's dialog answers on its own thread or this one; the launcher waits for the answer, as for Windows' modal dialog.
    fs::path pickFolder(const std::wstring& title){
        struct Answer{std::atomic<bool> done{false};bool failed=false;std::string path;} answer;
        const SDL_PropertiesID props=SDL_CreateProperties();
        SDL_SetPointerProperty(props,SDL_PROP_FILE_DIALOG_WINDOW_POINTER,window);
        SDL_SetStringProperty(props,SDL_PROP_FILE_DIALOG_TITLE_STRING,posixwin::utf8(title.c_str()).c_str());
        SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFOLDER,[](void* data,const char* const* list,int){
            auto& a=*static_cast<Answer*>(data);a.failed=!list;if(list&&*list)a.path=*list;a.done.store(true,std::memory_order_release);},&answer,props);
        while(!answer.done.load(std::memory_order_acquire)){SDL_PumpEvents();SDL_Delay(10);}
        SDL_DestroyProperties(props);
        if(answer.failed){notice=L"Folder picker unavailable.";return {};}
        return fs::path(answer.path);
    }
#endif
    // ROM folder of one game (or of every game, game<0). Nothing runs until Verify or Build.
    void chooseFolder(int game){
        if(backend.running())return;
        const auto folder=pickFolder(game<0?std::wstring(L"Folder with the ROM files of your own boards"):L"ROM files of your own board: "+std::wstring(compatibleGames[size_t(game)].title));
        if(folder.empty())return;
        bool saved=true;for(int i=game<0?0:game;i<=(game<0?supportedGames-1:game);++i)saved=backend.setRomFolder(i,folder)&&saved;
        notice=saved?L"ROM folder saved. Use Verify to check the files.":backend.status();
        if(game>=0)setupFocus=reportGame=game;
    }
    void openPath(const fs::path& path){
        rejectLinks(path);
        if(!fs::exists(path)){notice=L"Not found: "+path.filename().wstring();return;}
        if(INT_PTR(ShellExecuteW(window,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)notice=L"Could not open "+path.filename().wstring()+L".";
    }
#ifdef _WIN32
    bool copyText(const std::wstring& text){
        if(!OpenClipboard(window))return false;
        const HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE,(text.size()+1)*sizeof(wchar_t));bool copied=false;
        if(memory){
            if(void* bytes=GlobalLock(memory)){std::memcpy(bytes,text.c_str(),(text.size()+1)*sizeof(wchar_t));GlobalUnlock(memory);
                copied=EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,memory);}
            if(!copied)GlobalFree(memory);   // on success the clipboard owns it
        }
        CloseClipboard();return copied;
    }
#else
    bool copyText(const std::wstring& text){return SDL_SetClipboardText(posixwin::utf8(text.c_str(),text.size()).c_str());}
#endif
    bool settingsEnabled()const{return !closing&&!backend.running();}
    bool ready(int game)const{return game==0?mk1Available:game==1?mk2Available:game==2&&mk3Available;}
    // MK3 card: the two editions of the native package (Original / Remastered video layer).
    const wchar_t* mk3Edition()const{return backend.mk3Engine()==2?L"REMASTERED":L"ORIGINAL ARCADE";}
    bool gameSelected()const{return settingsEnabled()&&chosen==selected&&ready(selected);}
    // ---- Play page quick row under each cabinet (D1, D2): id quickBase+game*10+k; k 0 ORIGINAL ARCADE, 1 REMASTERED, 2 HDR,
    // 3 VRR, 4 WIDE, 5 HI-RES, 6 GAME (its settings). A click selects the cabinet first, then saves at once into the edition
    // shown by its switch (the one PLAY starts), through Backend::save / chooseMk3Engine like the old Settings SAVE.
    static constexpr int quickBase=140,quickCount=7;
    static int quickId(int game,int k){return quickBase+game*10+k;}
    static bool isQuick(int id){return id>=quickBase&&id<quickBase+10*gameCount&&(id-quickBase)%10<quickCount;}
    void refreshCabinets(){for(int i=0;i<supportedGames;++i)cabinets[size_t(i)]=backend.peekProfile(i);}
    bool cabinetRemastered(int game)const{const auto& c=cabinets[size_t(game)];return game==2?c.mk3Engine==2:c.remastered;}
    bool quickEnabled(int game,int k)const{
        if(!settingsEnabled()||!ready(game))return false;
        return (k!=4&&k!=5)||(cabinetRemastered(game)&&(k==4||!backend.fighterShelf(game).locked));
    }
    bool quickOn(int game,int k)const{
        const auto& c=cabinets[size_t(game)];const auto& v=c.video(cabinetRemastered(game));
        return k<2?cabinetRemastered(game)==(k==1):k==2?v.hdr!=0:k==3?v.sync==1:k==4?v.widescreen:k==5&&c.video(true).fighters8x&&!backend.fighterShelf(game).locked;
    }
    std::wstring quickName(int game,int k)const{
        constexpr std::array<const wchar_t*,7> names{L"ORIGINAL ARCADE",L"REMASTERED",L"HDR",L"VRR",L"WIDESCREEN",L"",L"GAME SETTINGS"};
        std::wstring s=std::wstring(compatibleGames[size_t(game)].name)+L"  /  "+(k==5?artTitle():names[size_t(k)]);
        return k>=2&&k<6?s+(quickOn(game,k)?L" ON":L" OFF"):s;
    }
    std::wstring soonText(int game)const{return std::wstring(compatibleGames[size_t(game)].name)+L"  /  COMING SOON: Original Arcade and Remastered.";}
    // The bottom bar for a hovered or focused quick control: name, state and what it does, or why it is unavailable.
    std::wstring quickText(int id)const{
        const int game=(id-quickBase)/10,k=(id-quickBase)%10;
        constexpr std::array<const wchar_t*,7> help{L"The board's image and sound as the arcade makes them. PLAY starts this edition.",
            L"Filters, widescreen and Hi-Res Art. PLAY starts this edition.",L"HDR10 when Windows HDR is on for this monitor; brightness in GAME > DISPLAY & HDR.",
            L"Variable refresh: needs G-Sync / FreeSync on. Off: V-Sync.",L"The arena beyond the arcade's 4:3, without the TV frame.",
            L"The fighters drawn from 8x pictures made on this PC.",L"Picture, display & HDR, audio, arcade and Hi-Res Art of this game."};
        if(game>=supportedGames)return soonText(game);
        const auto name=quickName(game,k);
        if(!ready(game))return name+L"  /  "+missing(game);
        if(!settingsEnabled())return name+L"  /  CLOSE THE GAME FIRST";
        if((k==4||k==5)&&!cabinetRemastered(game))return name+L"  /  REMASTERED ONLY";
        if(k==5&&backend.fighterShelf(game).locked)return std::wstring(compatibleGames[size_t(game)].name)+L"  /  "+lockedText(game);
        if(k==2&&!hdrGameWindow)return name+L"  /  WINDOWS AND MACOS ONLY FOR NOW: the Linux game window has no HDR.";
        if(k==2&&edrGameWindow)return name+L"  /  HDR when macOS High Dynamic Range is on for this display; brightness in GAME > DISPLAY & HDR.";
        if(k==3&&!windowsGameWindow)return name+L"  /  WINDOWS ONLY FOR NOW: the macOS and Linux game window has no VRR.";
        return name+L"  /  "+help[size_t(k)];
    }
    std::wstring lockedText(int game)const{   // why the game's HI-RES waits
        return backend.fighterShelf(game).files?L"HI-RES is released when its poses are built: "+std::to_wstring(backend.fighterShelf(game).left)+L" left (GAME > "+artTitle()+L")."
            :L"HI-RES needs its files: GAME > "+artTitle()+L" > PREPARE.";
    }
    void quick(int game,int k){
        if(!quickEnabled(game,k))return;
        if(chosen!=game||selected!=game){selectMachine(game);if(selected!=game||chosen!=game)return;}
        if(k==6){openGame();return;}
        const auto before=backend.config;const bool remastered=game==2?before.mk3Engine==2:before.remastered;
        if(k<2){
            if(remastered==(k==1))return;
            if(game==2){if(!backend.chooseMk3Engine(k?2:1)){notice=backend.status();return;}}
            else{
                musicAvailable=backend.remasteredAvailable();
                if(k==1&&!musicAvailable){notice=L"Original Arcade: the remastered version is unavailable.";return;}
                backend.config.remastered=k==1;
                if(!backend.save()){notice=backend.status();backend.config=before;return;}
            }
            eventLog(backend.root(),game==2?"mk3-engine "+std::to_string(k+1):k?"mode-remastered":"mode-original");
        }else{
            auto& v=backend.config.video(remastered);
            if(k==2)v.hdr=!v.hdr;
            if(k==3)v.sync=v.sync==1?0:1;   // VRR off is V-SYNC; IMMEDIATE stays a choice of DISPLAY & HDR
            if(k==4){v.widescreen=!v.widescreen;v.fill=false;}
            if(k==5)backend.config.video(true).fighters8x=!backend.config.video(true).fighters8x;
            if(!backend.save()){notice=backend.status();backend.config=before;return;}
            eventLog(backend.root(),"quick "+std::to_string(game)+" "+std::to_string(k));
        }
        draft=backend.config;refreshCabinets();
        notice=quickName(game,k)+L"  /  SAVED";
    }
    bool tabEnabled(int tab)const{return tab>=0&&tab<tabCount&&(tab<gameTabs)==editingGame;}
    VideoConfig& video(){return draft.video(videoRemastered);}
    const VideoConfig& video()const{return draft.video(videoRemastered);}
    bool scaleFxActive()const{return video().scalefx;}
    // Widescreen: the Remastered profile of every game (DISPLAY > SCREEN: TV FRAME, 4:3, WIDESCREEN, WIDE STRETCHED).
    bool widescreenAvailable()const{return videoRemastered;}
    // Hi-Res Art's files: one run at a time, not while a game or a setup runs; CONFIRM once the lines of the describe run are in.
    bool artPreparable()const{return !backend.running()&&!backend.art().active&&!backend.art().queued;}
    bool artConfirmable()const{const auto& a=backend.art();return !a.active&&a.state=="declined"&&!a.lines.empty();}
    std::wstring artLine()const{   // UTILITIES, under PREPARE: ready, running (step and file count) or how the last run ended
        const auto& a=backend.art();
        if(a.active&&a.mode=="hi-res-art"&&(a.step=="packages"||a.step=="weights"))
            return a.step=="packages"?L"Installing its Python packages (pip shows no progress; minutes)...":L"Fetching the network files: "+std::to_wstring(a.unitsDone)+L" of "+std::to_wstring(a.unitsTotal)+L"...";
        if(a.state=="failed")return backend.failureText(Backend::artJob)+L" "+backend.failureHint(Backend::artJob);
        return backend.artReady()?L"The network files are in place (fighters_8x/). CHECK verifies them again.":L"Fetches its files after you confirm: shows what, from where and the size.";
    }
    int menuMusicLevel()const{
        const auto& preferences=settings&&category==launcherTab?draftLauncher:launcher;
        return preferences.musicMuted?0:preferences.musicVolume;
    }
    GameAdjustments effectiveAdjustments()const{
        auto value=draftAdjustments;
        // The legacy MK1 electrical DIP word selects USA 1; only blood/violence bits vary.
        if(selected==0&&!draft.cmosCoinage){value.coinage=1;value.freePlay=false;value.customCoinage=false;}
        return value;
    }
    void selectMachine(int index){
        if(backend.running()||settings||index<0||index>=supportedGames)return;
        if(chosen==index&&selected==index)return;   // D6: the edition is the switch under the cabinet
        const auto before=backend.config;const int previous=chosen>=0?chosen:0;
        if(!backend.selectGame(index,false)){notice=backend.status();backend.selectGame(previous,false);backend.config=before;return;}
        draft=backend.config;musicAvailable=backend.remasteredAvailable();refreshCabinets();
        selected=chosen=index;details=false;focus=index;page=pagePlay;
        if(gameSelected()){
            if(menuMusic)menuMusic->duck();
            coinSound();
        }
        notice=gameSelected()?L"":L"Game unavailable: build it on the Build page first.";
        eventLog(backend.root(),"game-select "+std::to_string(index));
    }
    void openDetails(){selectMachine(selected);}
    uint64_t awakeUntil=0;
    void awake(){awakeUntil=frameTicks()+ticksPerSecond/2;}   // drawn at the full rate this long; with nothing moving, twice a second
    void invalidate(){receivedInput=true;awake();}
    float layoutWidth()const{return graphics?graphics->layoutWidth():baseWidth;}
    float extraWidth()const{return layoutWidth()-baseWidth;}
    float contentRight()const{return layoutWidth()-20;}
    float cabinetShift(int i)const{return wideCabinetShift[size_t(i)]*extraWidth()/(wideWidth-baseWidth);}
    Rect rightAligned(Rect box)const{box.x+=extraWidth();return box;}
    // ---- Setup state shown on the pages (backend queue + finished records) ----
    bool setupQueued()const{for(int i=0;i<supportedGames;++i){const auto& s=backend.setupGame(i);if(s.queued||s.active)return true;}return false;}
    int activeGame()const{for(int i=0;i<supportedGames;++i)if(backend.setupGame(i).active)return i;return -1;}
    bool idle(int i)const{const auto& s=backend.setupGame(i);return !s.queued&&!s.active;}
    bool pythonMissing()const{const auto& r=backend.setupRequirements();return r.checked&&!r.usablePython();}
    bool canVerify(int i)const{return backend.romsAcknowledged()&&!backend.setupGame(i).folder.empty()&&idle(i)&&!backend.running()&&!backend.installingTools()&&!pythonMissing();}
    bool canBuild(int i)const{return canVerify(i)&&!(backend.setupRequirements().checked&&backend.setupRequirements().compiler.empty());}
    std::wstring buildLabel(int i)const{
        const auto& s=backend.setupGame(i);
        return s.active?(s.mode=="verify"?L"Verifying":L"Building"):s.queued?L"Queued":records[size_t(i)].finished?L"Rebuild":records[size_t(i)].outdated?L"Update":L"Build";
    }
    // CONTROLS tab cells (ids, boxes and their player / column / action).
    static std::tuple<int,int,unsigned> cell(int id){const int n=id-controlCell;return {n/50,n%50/25,unsigned(n%25)};}
    // The action after a player's is the pause (mk5_pause.hpp): one line, in player 1's columns, for both.
    static const wchar_t* actionName(unsigned a){return a<mk5controls::Count?mk5controls::names[a]:L"PAUSE";}
    static std::wstring bound(int id){const auto [player,column,action]=cell(id);return (action<mk5controls::Count?L"P"+std::to_wstring(player+1)+L" ":std::wstring())+actionName(action);}
    void bind(int id,uint32_t to){const auto [player,column,action]=cell(id);auto& c=draftControls;
        if(action==mk5controls::Count){if(column)c.pausePad=to;else c.pauseKey=uint8_t(to);}
        else if(column)c.pad[size_t(player)][action]=to;else c.keys[size_t(player)][action]=uint8_t(to);}
    static Rect cellBox(int id){const auto [player,column,action]=cell(id);return {700+float(player*2+column)*196,290+float(action)*25,190,24};}
    static std::vector<int> controlCells(){
        std::vector<int> ids;for(int player:{0,1})for(int column:{0,1})for(unsigned a=0;a<=mk5controls::Count;++a)
            if(a==mk5controls::Count?!player:!column||a>=mk5controls::HighPunch)ids.push_back(controlCell+player*50+column*25+int(a));
        return ids;
    }
    // Every controller's buttons (XInput pads and Raw Input HID) as one mk5controls mask.
    uint32_t controllerHeld()const{
        uint32_t held=0;for(unsigned i=0;i<4;++i)if(pads.connected[i])held|=mk5pad::buttons(pads.states[i].Gamepad);
        for(const auto& hid:mk5hid::shared().pads())held|=hid.buttons;
        return held;
    }
    static std::wstring keyName(uint8_t vk){
        if(!vk)return L"-";
        UINT scan=MapVirtualKeyW(vk,MAPVK_VK_TO_VSC);
        const bool extended=(vk>=VK_PRIOR&&vk<=VK_DOWN)||vk==VK_INSERT||vk==VK_DELETE||vk==VK_DIVIDE||vk==VK_NUMLOCK||vk==VK_RCONTROL||vk==VK_RMENU;
        wchar_t name[64]{};if(scan&&GetKeyNameTextW(LONG(scan<<16|(extended?1u<<24:0)),name,64)>0){std::wstring s=name;for(auto& c:s)c=wchar_t(towupper(c));return s;}
        wchar_t hex[16];swprintf(hex,16,L"KEY %02X",vk);return hex;
    }
    static std::wstring padName(uint32_t mask){
        constexpr std::array<std::pair<uint32_t,const wchar_t*>,12> named{{{mk5controls::A,L"A"},{mk5controls::B,L"B"},{mk5controls::X,L"X"},{mk5controls::Y,L"Y"},
            {mk5controls::LB,L"LB"},{mk5controls::RB,L"RB"},{mk5controls::LT,L"LT"},{mk5controls::RT,L"RT"},{mk5controls::BACK,L"BACK"},
            {mk5controls::START,L"START"},{0x40,L"L3"},{0x80,L"R3"}}};
        std::wstring out;
        for(const auto& [bit,name]:named)if(mask&bit)out+=(out.empty()?L"":L" / ")+std::wstring(name);
        for(unsigned b=0;b<32;++b){const uint32_t bit=1u<<b;bool known=false;for(const auto& n:named)known|=n.first==bit;
            if((mask&bit)&&!known)out+=(out.empty()?L"":L" / ")+(b>=18?L"BUTTON "+std::to_wstring(b-7):std::wstring(L"D-PAD"));}
        return out.empty()?L"-":out;
    }
    std::wstring badge(int i)const{
        if(i>=supportedGames)return L"Coming soon";
        const auto& s=backend.setupGame(i);
        if(s.active)return s.mode=="verify"?L"Verifying":L"Building";
        if(s.queued)return L"Queued";
        if(s.state=="failed")return L"Failed";
        if(records[size_t(i)].finished)return ready(i)?L"Ready":L"Built";
        if(records[size_t(i)].outdated)return L"Update";
        return s.verified?L"Verified":L"Supported";
    }
    // Step of one game in the six-step strip: folder, verify, generate, validate, compile, ready.
    int setupStep(int i)const{
        const auto& s=backend.setupGame(i);
        if(s.active&&s.mode=="setup")return stepOf(s.step);
        if(records[size_t(i)].finished&&s.state!="failed")return 5;
        if(s.verified)return 2;
        return s.folder.empty()?0:1;
    }
    int stepGame()const{const int a=activeGame();return a>=0?a:setupFocus;}
    // ---- Geometry of the setup pages (shared by drawing, hit-testing and keyboard focus) ----
    Rect navBox(int k)const{return {16,142+float(k)*58,192,48};}
    Rect sidePanel()const{return {contentRight()-340,206,340,464};}
    Rect cardRect(int i)const{const float right=sidePanel().x-16,w=(right-contentLeft-14)/2;return {contentLeft+float(i%2)*(w+14),246+float(i/2)*218,w,206};}
    Rect folderField(Rect card)const{const float x=card.x+218;return {x,card.y+98,card.x+card.w-14-x,28};}
    Rect romRow(int i)const{return {contentLeft,290+float(i)*80,contentRight()-contentLeft,74};}
    Rect buildRow(int i)const{return {contentLeft,228+float(i)*173,contentRight()-contentLeft,i>=supportedGames&&backend.updatesEnabled()?74.f:163.f};}
    std::vector<Button> pageButtons()const{
        std::vector<Button> b;const float x1=contentRight();
        if(page==pageOverview){
            for(int i=0;i<supportedGames;++i){const Rect c=cardRect(i);
                b.push_back({50+i,folderField(c),backend.setupGame(i).folder.wstring(),idle(i)&&!backend.running(),styleField});
                b.push_back({70+i,{c.x+c.w-118,c.y+c.h-46,104,34},buildLabel(i),canBuild(i),stylePrimary});}
        }else if(page==pageRoms){
            if(!backend.romsAcknowledged())b.push_back({43,{x1-170,238,150,36},L"Open Legal",true,stylePrimary});
            b.push_back({30,{x1-320,140,300,40},L"Use one folder for all games",!setupQueued()&&!backend.running(),styleNormal});
            for(int i=0;i<supportedGames;++i){const Rect r=romRow(i);
                b.push_back({130+i,{r.x,r.y,300,r.h},L"",true,styleHidden});
                b.push_back({50+i,{r.x+320,r.y+10,r.w-320-190,32},backend.setupGame(i).folder.wstring(),idle(i)&&!backend.running(),styleField});
                b.push_back({60+i,{x1-170,r.y+17,150,40},backend.setupGame(i).active&&backend.setupGame(i).mode=="verify"?L"Verifying":L"Verify",canVerify(i),stylePrimary});}
        }else if(page==pageBuild){
#ifdef _WIN32
            const auto& req=backend.setupRequirements();
            const bool toolsReady=req.checked&&!setupBusy&&!backend.running()&&!backend.installingTools();
            b.push_back({125,{x1-820,140,180,40},L"Locate MSYS2",toolsReady,styleNormal});
            b.push_back({126,{x1-625,140,200,40},backend.installingTools()?L"Installing...":L"Install tools",toolsReady&&(pythonMissing()||req.compiler.empty()),stylePrimary});
#endif
            b.push_back({124,{x1-410,140,220,40},L"Check requirements",!setupQueued()&&!backend.installingTools(),styleNormal});
            bool any=false;for(int i=0;i<supportedGames;++i)any=any||canBuild(i);
            b.push_back({buildAllControl,{x1-170,140,150,40},L"Build all",any,stylePrimary});
            for(int i=0;i<supportedGames;++i){const Rect r=buildRow(i);const auto& s=backend.setupGame(i);const bool done=records[size_t(i)].finished;
                b.push_back({70+i,{x1-190,r.y+14,170,40},buildLabel(i),canBuild(i),stylePrimary});
                b.push_back({80+i,{x1-190,r.y+62,170,34},L"Cancel",s.queued||s.active,styleNormal});
                b.push_back({90+i,{r.x+20,r.y+r.h-42,130,32},L"Open log",fs::exists(backend.setupLog(i)),styleNormal});
                b.push_back({95+i,{r.x+160,r.y+r.h-42,150,32},L"Open folder",done,styleNormal});
                b.push_back({100+i,{r.x+320,r.y+r.h-42,150,32},L"Copy report",s.state=="failed"&&!s.active,styleNormal});
                b.push_back({110+i,{x1-190,r.y+r.h-48,170,38},L"Play",ready(i)&&idle(i),stylePrimary});}
            if(backend.updatesEnabled()){
                const bool idleNow=!setupBusy&&!backend.running()&&backend.setupRequirements().usablePython()&&!backend.restartRequired();
                const auto& version=backend.releaseVersion();
                const auto mode=backend.updateMode();
                const auto label=mode==Updates::Auto?L"Auto-update: On":mode==Updates::Off?L"Updates: Off":
                                 mode==Updates::Notify?L"Notify only":L"Auto-update: Ask";
                b.push_back({127,{x1-650,847,194,42},label,!setupBusy,styleNormal});
                b.push_back({128,{x1-444,847,200,42},L"Check for updates",idleNow,styleNormal});
                const auto action=backend.installingRelease()?L"Updating...":version.empty()?L"Install & restart":L"Install "+widen(version);
                b.push_back({129,{x1-232,847,212,42},action,idleNow&&!version.empty()&&!backend.drawingFighters(),stylePrimary});
            }
        }else if(page==pageLegal){
            b.push_back({120,{contentLeft+30,790,x1-contentLeft-60,44},
                         L"I own the original board / ROM files of the games I set up, and I obtained them legally.",true,styleCheck});
            const std::array<const wchar_t*,3> docs{L"DISCLAIMER.md",L"THIRD_PARTY_NOTICES.md",L"LICENSE"};
            for(int k=0;k<3;++k)b.push_back({121+k,{contentLeft+30+float(k)*260,856,240,40},docs[size_t(k)],true,styleNormal});
        }
        return b;
    }
    void shellControls(){
        for(int k=0;k<6;++k)controls.push_back({navIds[size_t(k)],navBox(k),navIds[size_t(k)]!=11||settingsEnabled()});
        const float w=layoutWidth();controls.push_back({12,{w-92,0,44,34},true});controls.push_back({13,{w-46,0,44,34},true});
    }
    void hitTargets(){
        // Input follows current state immediately, including multiple messages
        // delivered before the next GPU frame completes.
        controls.clear();
        if(finishing){const float w=layoutWidth();controls.push_back({12,{w-92,0,44,34},true});controls.push_back({13,{w-46,0,44,34},true});
            if(finishing==1){controls.push_back({finishControl,finishBox(false),true});controls.push_back({leaveControl,finishBox(true),true});}return;}
        if(artAsked){const float w=layoutWidth();controls.push_back({12,{w-92,0,44,34},true});controls.push_back({13,{w-46,0,44,34},true});
            controls.push_back({artConfirmControl,finishBox(false),artConfirmable()});controls.push_back({artCancelControl,finishBox(true),true});return;}
        if(!settings&&!details&&page==pagePlay){for(int i=0;i<gameCount;++i){auto r=positions[size_t(i)];controls.push_back({i+1,{r.x+cabinetShift(i),r.y+15,r.w,625},i<supportedGames&&!backend.running()});
                for(int k=0;k<quickCount;++k)controls.push_back({quickId(i,k),quickBox(i,k),quickEnabled(i,k)});}if(chosen>=0)controls.push_back({20,rightAligned({1256,888,244,52}),gameSelected()});}
        if(!settings&&page!=pagePlay)for(const auto& button:pageButtons())controls.push_back({button.id,button.box,button.enabled});
        if(settings)settingsControls();
        shellControls();
    }
    // Settings in the navigation: the launcher's own options (D4); a game's are under its cabinet (openGame).
    void openSettings(){
        if(!settingsEnabled())return;
        editingGame=false;category=launcherTab;draftLauncher=launcher;draftControls=backend.loadControls();
        capture=-1;pending=0;listOpen=-1;settings=true;details=false;focus=0;notice.clear();
        eventLog(backend.root(),"settings-open");
    }
    // GAME under the chosen cabinet: its settings in five sections, on the profile of the edition its switch shows (D5).
    void openGame(){
        if(!settingsEnabled()||!gameSelected()||!backend.selectGame(selected))return;
        backend.load();musicAvailable=backend.remasteredAvailable();fightersNote=backend.fightersNote();fighters=backend.fightersProgress();fightersDue=0;
        draft=backend.config;draftAdjustments=backend.adjustments;videoRemastered=selected==2?draft.mk3Engine==2:draft.remastered;
        editingGame=settings=true;category=0;capture=-1;pending=0;listOpen=-1;details=false;focus=0;notice.clear();
        eventLog(backend.root(),"game-settings-open "+std::to_string(selected));
    }
    void selectTab(int tab){
        if(!settings||!tabEnabled(tab))return;
        category=tab;pending=0;listOpen=-1;capture=-1;focus=0;
    }
    void closeSettings(){settings=editingGame=false;capture=-1;pending=0;listOpen=-1;draft=backend.config;focus=page==pagePlay&&chosen>=0?chosen:0;notice.clear();}
    void showPage(int next){
        if(settings)closeSettings();
        details=false;page=next;notice.clear();focus=page==pagePlay&&chosen>=0?chosen:0;
    }
    // PgUp / PgDn and the shoulder buttons walk the left navigation (Settings included).
    void cyclePage(int step){
        int k=settings&&!editingGame?4:page==pageOverview?0:page==pageRoms?1:page==pageBuild?2:page==pagePlay?3:5;
        for(int n=0;n<6;++n){k=(k+step+6)%6;if(navIds[size_t(k)]!=11||settingsEnabled())break;}
        act(navIds[size_t(k)]);
    }
    void close(){
        if(backend.installingRelease()){notice=L"Please wait for the update to finish.";return;}
        if(backend.installingTools()){notice=L"Wait for the portable tools to finish installing before closing.";return;}
        if(backend.running()){closing=true;ShowWindow(window,SW_MINIMIZE);}   // the game stays: the launcher leaves when it closes
        else if(backend.drawingFighters()&&!finishing){finishing=1;fightersNote=backend.fightersNote(true);invalidate();}
        else DestroyWindow(window);
    }
    Rect finishBox(bool leave)const{return {layoutWidth()/2+(leave?10:-330),560,320,54};}
    void borderless(bool on){
        if(on==fullscreen)return;
#ifdef _WIN32
        if(on){GetWindowRect(window,&placement);MONITORINFO m{};m.cbSize=sizeof(m);GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&m);SetWindowLongPtrW(window,GWL_STYLE,WS_POPUP|WS_VISIBLE);SetWindowPos(window,HWND_TOP,m.rcMonitor.left,m.rcMonitor.top,m.rcMonitor.right-m.rcMonitor.left,m.rcMonitor.bottom-m.rcMonitor.top,SWP_FRAMECHANGED);}
        else{SetWindowLongPtrW(window,GWL_STYLE,WS_POPUP|WS_THICKFRAME|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_SYSMENU|WS_VISIBLE);SetWindowPos(window,nullptr,placement.left,placement.top,placement.right-placement.left,placement.bottom-placement.top,SWP_FRAMECHANGED|SWP_NOZORDER);}
#else
        SDL_SetWindowFullscreen(posixwin::sdl(window),on);   // the display's desktop mode; SDL keeps the window's place
#endif
        fullscreen=on;stretched();
    }
    void stretched(){if(graphics)graphics->stretch(fullscreen&&launcher.stretch);}   // a window keeps the layout's proportions
    int hit(float x,float y)const{for(auto i=controls.rbegin();i!=controls.rend();++i)if(i->box.contains(x,y))return i->id;return -1;}
    void move(POINT point){if(!graphics)return;hitTargets();graphics->mouse(point,mx,my);int next=hit(mx,my);dragSlider();if(next!=hover){hover=next;auto c=std::find_if(controls.begin(),controls.end(),[&](const Control& v){return v.id==next;});SetCursor(LoadCursorW(nullptr,c!=controls.end()&&c->enabled?IDC_HAND:IDC_ARROW));awake();}receivedInput=true;if(pressed>=0)awake();}
    void dragSlider(){   // a pressed bar follows the pointer; it saves when let go (release)
        Row r{};if(!settings||!rowOf(pressed,r)||r.kind!=rowSlider||!r.enabled)return;
        const int grain=r.id==208?r.step:1;   // the pointer sets any percent; brightness is saved in tens (validVideoNumber)
        const Rect b=valueBox(r);set(r.id,std::clamp(r.low+int(std::lround((mx-b.x)/b.w*float(r.high-r.low)/float(grain)))*grain,r.low,r.high));
    }
    void release(int down){Row r{};if(settings&&rowOf(down,r)&&r.kind==rowSlider&&r.enabled)commit(down);}
    void changeAdjustment(int id,int step){
        if(!(id==263||id==264?backend.dipSwitchesAvailable():backend.adjustmentsAvailable()))return;
        if(id==261||id==262){draftAdjustments=effectiveAdjustments();draft.cmosCoinage=true;}
        if(id==260)draftAdjustments.difficulty=(draftAdjustments.difficulty-1+step+5)%5+1;
        if(id==261){const int n=std::max(1,backend.coinagePresets());draftAdjustments.coinage=(draftAdjustments.coinage-1+step+n)%n+1;draftAdjustments.customCoinage=false;}
        if(id==262)draftAdjustments.freePlay=!draftAdjustments.freePlay;
        if(id==263)draft.blood=!draft.blood;
        if(id==264)draft.violence=!draft.violence;
    }
    void act(int id){
        if(backend.installingRelease())return;
        if(backend.restartRequired())return;
        hitTargets();
        auto it=std::find_if(controls.begin(),controls.end(),[&](const Control& c){return c.id==id;});if(it!=controls.end()&&!it->enabled)return;
        invalidate();
        if(isQuick(id)){quick((id-quickBase)/10,(id-quickBase)%10);return;}
        if(id>=1&&id<=supportedGames){selectMachine(id-1);return;}
        if(id==40||id==41||id==42||id==43){showPage(id==40?pageOverview:id==41?pageRoms:id==42?pageBuild:pageLegal);return;}
        if(id==30){chooseFolder(-1);return;}
        if(id>=50&&id<50+supportedGames){chooseFolder(id-50);return;}
        if(id>=60&&id<60+supportedGames){setupFocus=reportGame=id-60;backend.queueSetup(id-60,true);notice=backend.status();return;}
        if(id>=70&&id<70+supportedGames){setupFocus=id-70;backend.queueSetup(id-70,false);notice=backend.status();return;}
        if(id==buildAllControl){for(int i=0;i<supportedGames;++i)if(canBuild(i))backend.queueSetup(i,false);notice=backend.status();return;}
        if(id>=80&&id<80+supportedGames){backend.cancelSetup();notice=backend.status();return;}
        if(id>=90&&id<90+supportedGames){openPath(backend.setupLog(id-90));return;}
        if(id>=95&&id<95+supportedGames){openPath(backend.setupOutput(id-95));return;}
        if(id>=100&&id<100+supportedGames){notice=copyText(backend.setupReport(id-100))?L"Report copied. Paste it in your message to the project.":L"Could not copy the report.";return;}
        if(id>=110&&id<110+supportedGames){if(chosen!=id-110)selectMachine(id-110);page=pagePlay;focus=supportedGames;return;}
        if(id==120){backend.acknowledgeRoms(!backend.romsAcknowledged());notice=backend.romsAcknowledged()?L"Confirmation saved. You can verify and build your games.":L"Confirmation withdrawn.";return;}
        if(id>=121&&id<=123){openPath(backend.root()/std::array<const wchar_t*,3>{L"DISCLAIMER.md",L"THIRD_PARTY_NOTICES.md",L"LICENSE"}[size_t(id-121)]);return;}
        if(id==127){
            autoChecked=true;
            const auto mode=backend.updateMode();
            const auto next=mode==Updates::Auto?Updates::Notify:mode==Updates::Notify?Updates::Off:Updates::Auto;
            notice=!backend.setUpdateMode(next)?L"Could not save the update preference.":
                next==Updates::Auto?L"At startup, TriUnit will install stable GitHub updates and restart automatically.":
                next==Updates::Notify?L"TriUnit will check at startup. You choose when to install.":L"Automatic checks off.";
            return;
        }
        if(id==128||id==129){autoChecked=true;startupCheck=false;backend.updateRelease(id==129);setupBusy=backend.updating();notice=backend.status();return;}
        if(id==124){backend.checkRequirements();notice=L"Checking Python and the compiler...";return;}
#ifdef _WIN32
        if(id==125){
            const auto folder=pickFolder(L"Select the MSYS2 root containing mingw64 or ucrt64 for this session");
            if(folder.empty())return;
            if(!SetEnvironmentVariableW(L"TRIUNIT_MSYS2",folder.c_str())){notice=L"Could not select the MSYS2 folder.";return;}
            backend.checkRequirements();notice=L"Checking MSYS2 for this session. TRIUNIT_CXX takes priority.";return;
        }
        if(id==126){
            if(MessageBoxW(window,L"Download missing tools from Python.org (Python 3.14.11) and GitHub (WinLibs GCC 16.1.0)?\n\n"
                 L"Up to 300 MB to download. Files are verified and installed in build\\native\\portable only. No system PATH changes. "
                 L"Keep this window open until setup finishes.",L"Install portable build tools",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES){
                backend.installTools();notice=backend.status();
            }
            return;
        }
#endif
        if(id>=130&&id<130+supportedGames){setupFocus=reportGame=id-130;return;}
        if(id==10){showPage(pagePlay);draft=backend.config;}
        if(id==11)openSettings();
        if(id==12)ShowWindow(window,SW_MINIMIZE);
        if(id==finishControl&&finishing==1){finishing=2;ShowWindow(window,SW_MINIMIZE);return;}
        if(id==leaveControl&&finishing){DestroyWindow(window);return;}
        if(id==fightersHoldControl){backend.holdFighters(!backend.fightersHeld());fighters=backend.fightersProgress();fightersNote=backend.fightersNote();return;}
        if(id==13)close();
        if(id==20&&!settings&&gameSelected()){
            if(menuMusic)menuMusic->pause();
            PlaySoundW(nullptr,nullptr,0);
            if(backend.launch()){notice=backend.status();eventLog(backend.root(),"game-start "+std::to_string(selected));}
            else{notice=backend.status();if(selected==2)mk3Available=false;eventLog(backend.root(),"game-start-error");backend.drawFighters();}   // the start ended the 8x run
        }
        if(id==21||id==230){auto logs=backend.root()/(id==230?L"logs":selected==2?L"logs/mk3-native":selected==1?L"build/native/mk2-native-v1/product/logs":L"logs/temporaria-8");rejectLinks(logs);fs::create_directories(logs);auto result=ShellExecuteW(window,L"open",logs.c_str(),nullptr,nullptr,SW_SHOWNORMAL);if(INT_PTR(result)<=32)notice=L"Could not open the logs folder.";}
        if(!settings)return;
        if(pending&&id!=272&&id!=273)pending=0;   // anything else answers the question with no
        if(id>=partBase){
            const int row=(id-partBase)/32,k=(id-partBase)%32;Row r{};
            if(k==29){if(rowOf(row,r)&&r.enabled){listOpen=listOpen==row?-1:row;listFocus=std::max(r.value,0);}}
            else if(k>=30)step(row,k==30?-1:1);else choose(row,k);
            return;
        }
        listOpen=-1;
        if(id==artControl&&backend.art().active){backend.cancelSetup();notice=backend.status();return;}   // stops the whole run (Job Object)
        if(id==artControl&&artPreparable()&&backend.describeArt()){artAsked=true;focus=1;return;}
        if(id==artConfirmControl&&artAsked&&artConfirmable()){artAsked=false;focus=0;if(!backend.prepareArt())notice=backend.status();return;}
        if(id==artCancelControl&&artAsked){artAsked=false;focus=0;if(backend.art().active)backend.cancelSetup();return;}
        if(id==212){closeSettings();return;}
        if(id>=220&&id<220+tabCount){selectTab(id-220);return;}
        // RESTORE DEFAULTS (the open section, in the open profile) and RESET RANKING are no longer undone by leaving: both ask (D3).
        if(id==211&&category!=supportTab){pending=211;focus=1;notice=L"Restore the "+sectionName()+L" defaults"+(category<2?L" of the "+std::wstring(videoRemastered?L"REMASTERED":L"ORIGINAL ARCADE")+L" profile":L"")+L"?";return;}
        if(id==271&&editingGame&&backend.rankingAvailable()){pending=271;focus=1;notice=L"Erase this game's saved ranking? This cannot be undone.";return;}
        if(id==272&&pending){confirm();return;}
        if(id==273){pending=0;focus=0;notice.clear();return;}
        if(category==controlsTab){
            const auto cells=controlCells();if(std::find(cells.begin(),cells.end(),id)!=cells.end()){
                capture=id;captureHeld=controllerHeld();const bool column=std::get<1>(cell(id))!=0;
                notice=std::wstring(L"Press ")+(column?L"a controller button":L"a key")+L" for "+bound(id)+L". Esc cancels.";
                return;
            }
        }
        Row r{};if(rowOf(id,r)){if(r.kind==rowSlider)commit(id);else step(id,1);}   // a bar was set while pressed (dragSlider)
    }
    std::vector<int> actions()const{
        if(artAsked){if(artConfirmable())return {artConfirmControl,artCancelControl};return {artCancelControl};}
        if(!settings){
            if(page==pagePlay){   // the cabinets, then PLAY (focus==supportedGames); the quick rows follow
                std::vector<int> a;for(int i=0;i<supportedGames;++i)a.push_back(i+1);
                a.insert(a.end(),{20,11});
                for(int i=0;i<supportedGames;++i)for(int k=0;k<quickCount;++k)a.push_back(quickId(i,k));
                return a;}
            std::vector<int> a;for(const auto& button:pageButtons())if(button.enabled)a.push_back(button.id);
            if(a.empty())a.push_back(navIds[size_t(page==pageOverview?0:page==pageRoms?1:page==pageBuild?2:5)]);
            return a;
        }
        if(pending)return {272,273};
        std::vector<int> a;
        if(category==controlsTab)a=controlCells();
        if(editingGame&&category<2)a.push_back(videoProfile);
        for(const auto& r:rows())if(r.kind!=rowHeader&&r.enabled)a.push_back(r.id);
        if(category==4&&fightersHoldable())a.push_back(fightersHoldControl);
        if(category!=supportTab)a.push_back(211);
        if(editingGame)a.push_back(212);
        return a;
    }
    void key(WPARAM key){
        invalidate();
        if(finishing){if(finishing==1&&(key==VK_RETURN||key==VK_SPACE))act(finishControl);else if(key==VK_ESCAPE)close();return;}
        if(artAsked){   // CONFIRM only by its own control: Enter on the focused one, Esc cancels
            const auto a=actions();focus=std::clamp(focus,0,int(a.size())-1);
            if(key==VK_LEFT||key==VK_RIGHT||key==VK_TAB||key==VK_UP||key==VK_DOWN)focus=(focus+1)%int(a.size());
            if(key==VK_RETURN||key==VK_SPACE)act(a[size_t(focus)]);
            if(key==VK_ESCAPE)act(artCancelControl);
            return;
        }
        if(capture>=0){ // the next key binds the cell, Esc cancels; a controller cell takes only Esc here
            const int column=std::get<1>(cell(capture)),id=capture;
            if(key==VK_ESCAPE)notice=L"Unchanged.";
            else if(column)return;
            else if(key==VK_F5||key==VK_F7){notice=L"F5/F7 save and load the game state.";return;}
            else{bind(id,uint32_t(key));capture=-1;commit(-1,bound(id)+L"  "+keyName(uint8_t(key)));return;}
            capture=-1;return;
        }
        if(key==VK_F11){borderless(!fullscreen);return;}
        if(key==VK_ESCAPE){if(listOpen>=0){listOpen=-1;return;}if(pending){act(273);return;}if(fullscreen){borderless(false);eventLog(backend.root(),"fullscreen-exit-escape");return;}if(details){details=false;notice.clear();}else if(settings)closeSettings();else close();return;}
        if(key==VK_PRIOR||key==VK_NEXT){cyclePage(key==VK_NEXT?1:-1);return;}
        if(key==VK_TAB){auto a=actions();focus=(focus+1)%int(a.size());return;}
        if(!settings&&!details&&page==pagePlay){
            const auto a=actions();focus=std::clamp(focus,0,int(a.size())-1);const int id=a[size_t(focus)];
            const auto at=[&](int target){focus=int(std::find(a.begin(),a.end(),target)-a.begin());};
            constexpr int play=supportedGames;   // focus: the cabinets, PLAY, Settings
            const auto edition=[&](int game){return quickId(game,cabinetRemastered(game)?1:0);};
            if(isQuick(id)){
                const int game=(id-quickBase)/10,k=(id-quickBase)%10;
                if(key==VK_LEFT||key==VK_RIGHT)at(quickId(game,k<2?1-k:2+(k-2+(key==VK_LEFT?4:1))%5));
                if(key==VK_DOWN)k<2?at(quickId(game,2)):at(20);
                if(key==VK_UP)k<2?at(game+1):at(edition(game));
            }else{
                if(key==VK_LEFT||key==VK_RIGHT){focus=focus<play?(focus+(key==VK_LEFT?play-1:1))%play:(focus==play?play+1:play);}
                if(key==VK_DOWN){if(focus<play&&ready(focus))at(edition(focus));else focus=focus==play?play+1:play;}
                if(key==VK_UP){if(focus>=play&&chosen>=0)at(quickId(chosen,2));else focus=focus>=play?0:play+1;}
            }
            if(key==VK_RETURN||key==VK_SPACE)act(id);
            if(key=='S'){openSettings();}
            if(key=='G'){const int game=isQuick(id)?(id-quickBase)/10:focus<play?focus:chosen;if(game>=0)act(quickId(game,6));}
            if(key=='L'){act(21);}
        }else if(!settings&&!details){
            auto a=actions();const int n=int(a.size());focus=std::clamp(focus,0,n-1);
            if(key==VK_UP||key==VK_LEFT)focus=(focus+n-1)%n;
            if(key==VK_DOWN||key==VK_RIGHT)focus=(focus+1)%n;
            if(key==VK_RETURN||key==VK_SPACE)act(a[size_t(focus)]);
            if(key=='S'||key=='G')openSettings();
        }else{
            const auto a=actions();const int n=int(a.size());focus=std::clamp(focus,0,n-1);const int id=a[size_t(focus)];Row r{};
            if(listOpen>=0&&rowOf(listOpen,r)){   // the open list: Up / Down walk it, Enter chooses, Esc closes
                const int m=int(r.options.size());
                if(key==VK_UP||key==VK_LEFT)listFocus=(listFocus+m-1)%m;
                if(key==VK_DOWN||key==VK_RIGHT)listFocus=(listFocus+1)%m;
                if(key==VK_RETURN||key==VK_SPACE)act(part(listOpen,listFocus));
                return;
            }
            if(key==VK_UP)focus=(focus+n-1)%n;
            if(key==VK_DOWN)focus=(focus+1)%n;
            if((key==VK_LEFT||key==VK_RIGHT)&&rowOf(id,r))step(id,key==VK_LEFT?-1:1);
            if(key==VK_RETURN||key==VK_SPACE){if(rowOf(id,r)&&r.kind==rowList&&r.enabled){listOpen=id;listFocus=std::max(r.value,0);}else act(id);}
            const int first=editingGame?0:launcherTab,count=editingGame?gameTabs:tabCount-launcherTab;
            if(key>='1'&&key<WPARAM('1'+count))selectTab(first+int(key-'1'));
        }
    }
    WORD padEdges(WORD buttons){
        if(!active){padReady=false;gamepadButtons=padDirections=0;return 0;}
        // A button held in the game or another app is not a new launcher action.
        if(!padReady){gamepadButtons=buttons;padDirections=0;padReady=buttons==0;return 0;}
        const WORD edge=buttons&~gamepadButtons;gamepadButtons=buttons;return edge;
    }
    void padActions(WORD edge){
        if(edge)awake();
        if(edge&XINPUT_GAMEPAD_B){if(finishing)close();else if(artAsked)act(artCancelControl);else if(listOpen>=0)listOpen=-1;else if(pending)act(273);else if(settings)closeSettings();else if(details){details=false;notice.clear();}return;}
        for(auto pair:{std::pair<WORD,int>{XINPUT_GAMEPAD_DPAD_LEFT,VK_LEFT},{XINPUT_GAMEPAD_DPAD_RIGHT,VK_RIGHT},{XINPUT_GAMEPAD_DPAD_UP,VK_UP},{XINPUT_GAMEPAD_DPAD_DOWN,VK_DOWN},{WORD(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_START),VK_RETURN},{XINPUT_GAMEPAD_Y,'G'}})if(edge&pair.first)key(WPARAM(pair.second));
        if(edge&(XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_RIGHT_SHOULDER)){const bool right=(edge&XINPUT_GAMEPAD_RIGHT_SHOULDER)!=0;if(settings){const int first=editingGame?0:launcherTab,n=editingGame?gameTabs:tabCount-launcherTab;selectTab(first+(category-first+(right?1:n-1))%n);}else cyclePage(right?1:-1);}
    }
    void pad(){
        if(!active){padReady=false;gamepadButtons=0;return;}
        const auto now=GetTickCount64();if(now<nextPad)return;nextPad=now+4;pads.poll();XINPUT_STATE state{};bool found=false;
        if(capture>=0&&std::get<1>(cell(capture))){ // binding a controller button: the first newly pressed one
            const uint32_t held=controllerHeld(),fresh=held&~captureHeld;captureHeld=held;
            if(fresh){const int id=capture;const uint32_t first=fresh&(~fresh+1);bind(id,first);
                capture=-1;gamepadButtons=0xffff;commit(-1,bound(id)+L"  "+padName(first));}
            return;
        }
        for(unsigned i=0;i<4;++i)if(pads.connected[i]){state=pads.states[i];found=true;break;}
        if(!found){padReady=false;gamepadButtons=0;padDirections=0;return;}
        WORD buttons=state.Gamepad.wButtons;if(state.Gamepad.sThumbLX<-18000)buttons|=XINPUT_GAMEPAD_DPAD_LEFT;if(state.Gamepad.sThumbLX>18000)buttons|=XINPUT_GAMEPAD_DPAD_RIGHT;if(state.Gamepad.sThumbLY>18000)buttons|=XINPUT_GAMEPAD_DPAD_UP;if(state.Gamepad.sThumbLY<-18000)buttons|=XINPUT_GAMEPAD_DPAD_DOWN;
        WORD edge=padEdges(buttons);if(!padReady)return;
        const WORD direction=buttons&0x000f;if(direction!=padDirections){padDirections=direction;nextPadRepeat=now+350;}else if(direction&&now>=nextPadRepeat){edge|=direction;nextPadRepeat=now+90;}
        padActions(edge);
    }
    bool askAutoUpdate(){
        const auto message=L"TriUnit "+widen(backend.releaseVersion())+
            L" is available on GitHub. Install it now and automatically install future stable releases at startup?\n\n"
            L"TriUnit restarts after installation. Choose No for notifications only. You can change this on Build.";
#ifdef _WIN32
        return MessageBoxW(window,message.c_str(),productName,MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES;
#else
        const SDL_MessageBoxButtonData choices[]={{SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT,0,"No"},{0,1,"Yes"}};
        const auto body=posixwin::utf8(message.c_str());
        const SDL_MessageBoxData box{SDL_MESSAGEBOX_INFORMATION,posixwin::sdl(window),"TriUnit",body.c_str(),2,choices,nullptr};
        int choice=0;return SDL_ShowMessageBox(&box,&choice)&&choice==1;
#endif
    }
    void pollUpdates(){
        if(backend.running()||closing||finishing){startupCheck=false;return;}
        if(setupBusy)return;
        if(requirementsAsked&&!autoChecked&&backend.setupRequirements().usablePython()){
            autoChecked=true;
            if(backend.updateMode()!=Updates::Off){
                backend.updateRelease(false);startupCheck=setupBusy=backend.updating();notice=backend.status();
            }
            return;
        }
        if(!startupCheck)return;
        startupCheck=false;
        if(backend.releaseVersion().empty()||settings||backend.drawingFighters())return;
        if(backend.updateMode()==Updates::Ask){
            const bool consent=askAutoUpdate();
            if(!backend.setUpdateMode(consent?Updates::Auto:Updates::Notify)){
                notice=L"Could not save update preference. Use Build to install manually.";return;
            }
        }
        if(backend.updateMode()==Updates::Auto){
            backend.updateRelease(true);setupBusy=backend.updating();notice=backend.status();
        }
    }
    void poll(){
        const auto now=GetTickCount64();
        if(now<nextPoll)return;
        nextPoll=now+200;bool was=backend.running();backend.poll();
        if((finishing||(settings&&editingGame&&category==4))&&now>=fightersDue){   // the 8x poses left, only while they are shown
            fightersDue=now+1000;backend.countFighters(false);fightersNote=backend.fightersNote(finishing);fighters=backend.fightersProgress();
        }
        if(finishing&&!backend.drawingFighters()){DestroyWindow(window);return;}
        // Setup queue: advance it, show its status, and re-check the games once a run ends.
        const bool busy=backend.setupRunning();if(busy||setupBusy||(!backend.running()&&now>=availabilityDue))refreshRecords();
        if(backend.status()!=seenStatus){seenStatus=backend.status();if(busy||setupBusy)notice=seenStatus;}
        if(setupBusy&&!busy)availabilityDue=0;
        setupBusy=busy;
        if(backend.restartRequired()){DestroyWindow(window);return;}
        pollUpdates();
        if(backend.installingRelease())return;
        if(availability.valid()&&availability.wait_for(std::chrono::seconds(0))==std::future_status::ready){
            const auto ready=availability.get();
            mk1Available=ready[0];mk2Available=ready[1];mk3Available=ready[2];
        }
        if(!backend.running()&&!availability.valid()&&now>=availabilityDue){
            // Native availability hashes the executable and ROMs.
            availability=std::async(std::launch::async,[root=backend.root()]{
                Backend probe(root);
                return std::array<bool,3>{probe.available(0),probe.available(1),probe.available(2)};
            });
            musicAvailable=backend.remasteredAvailable();
            availabilityDue=now+10000;
        }
        if(was&&!backend.running()){ShowWindow(window,SW_RESTORE);SetForegroundWindow(window);restoring=false;notice=backend.status();eventLog(backend.root(),"game-return exit="+std::to_string(backend.exitCode()));if(closing)DestroyWindow(window);}
        if(backend.running()&&backend.gameWindow()&&!restoring&&!closing){restoring=true;ShowWindow(window,SW_MINIMIZE);SetForegroundWindow(backend.gameWindow());}
    }
    // ---- Drawing helpers (all art is drawn in code; no image file is read) ----
    void center(const std::wstring& text,float x,float y,float size,Color color,float tracking=0){graphics->text(text,x-graphics->textWidth(text,size,tracking)/2,y,size,color,tracking);}
    std::wstring fit(const std::wstring& text,float size,float width,bool keepEnd=false)const{
        if(graphics->textWidth(text,size)<=width)return text;
        std::wstring out=text;
        while(!out.empty()&&graphics->textWidth(keepEnd?L"..."+out:out+L"...",size)>width){if(keepEnd)out.erase(0,1);else out.pop_back();}
        return keepEnd?L"..."+out:out+L"...";
    }
    std::vector<std::wstring> wrap(const std::wstring& text,float size,float width)const{
        std::vector<std::wstring> lines;std::wstring line,word;std::wistringstream words(text);
        while(words>>word){const auto next=line.empty()?word:line+L" "+word;if(!line.empty()&&graphics->textWidth(next,size)>width){lines.push_back(line);line=word;}else line=next;}
        if(!line.empty())lines.push_back(line);
        return lines;
    }
    float paragraph(const std::wstring& text,float x,float y,float size,float width,Color color){for(const auto& line:wrap(text,size,width)){graphics->text(line,x,y,size,color,.1f);y+=size*1.5f;}return y;}
    void panel(Rect r,float radius=10){graphics->rounded(r,radius,panelFill);graphics->rounded(r,radius,panelEdge,1.2f);}
    void control(int id,Rect box,const std::wstring& label,bool enabled=true,bool chosen=false,float size=18){controls.push_back({id,box,enabled});face(id,box,label,enabled,chosen,size);}
    void face(int id,Rect box,const std::wstring& label,bool enabled,bool chosen,float size){   // a button's look, without its hit target
        const bool over=hover==id,down=pressed==id,focused=drawnFocus==id;
        auto& g=*graphics;
        Color fill=chosen?Color{.62f,.05f,.06f,1}:Color{.085f,.082f,.092f,1};
        if(enabled&&(over||focused))fill=chosen?Color{.78f,.09f,.09f,1}:Color{.16f,.07f,.08f,1};
        if(enabled&&down)fill={.42f,.04f,.04f,1};
        if(!enabled)fill={.05f,.05f,.055f,1};
        g.rounded(box,7,fill);
        g.rounded(box,7,enabled&&(chosen||over||focused)?(focused||over?redHot:red):panelEdge,focused?2.2f:1.f);
        center(label,box.x+box.w/2,box.y+(box.h-size*1.15f)/2,size,enabled?white:muted,.4f);
    }
    void icon(int which,float x,float y,Color c){
        auto& g=*graphics;
        if(which==0){g.triangle(x,y+11,x+12,y,x+24,y+11,c);g.fill({x+4,y+10,16,14},c);g.fill({x+10,y+15,5,9},{.04f,.01f,.01f,1});}
        if(which==1){for(int i=0;i<8;++i){float a=float(i)*3.14159265f/4;g.line(x+12+std::cos(a)*6,y+12+std::sin(a)*6,x+12+std::cos(a)*12,y+12+std::sin(a)*12,5,c);}g.fill({x+5,y+5,14,14},c);g.fill({x+9,y+9,6,6},{.015f,.02f,.035f,1});}
        if(which==2){g.line(x+2,y+6,x+9,y+6,2,c);g.line(x+9,y+6,x+11,y+9,2,c);g.rounded({x+1,y+8,22,14},2,c,2);}
        if(which==3){g.rounded({x,y+6,24,13},6,c,2);g.line(x+4.5f,y+12.5f,x+10.5f,y+12.5f,2,c);g.line(x+7.5f,y+9.5f,x+7.5f,y+15.5f,2,c);g.rounded({x+15,y+9,3.5f,3.5f},1.7f,c);g.rounded({x+18,y+12.5f,3.5f,3.5f},1.7f,c);}
        if(which==4){g.line(x+12,y+2,x+12,y+21,2,c);g.line(x+5,y+22,x+19,y+22,2,c);g.line(x+3,y+6,x+21,y+6,2,c);
                     for(float p:{3.f,21.f}){g.line(x+p,y+6,x+p-4,y+14,1.5f,c);g.line(x+p,y+6,x+p+4,y+14,1.5f,c);g.line(x+p-4,y+14,x+p+4,y+14,1.5f,c);}}
        if(which==5){for(int k=0;k<3;++k){const float yy=y+5+float(k)*7;g.line(x+2,yy,x+22,yy,2,c);g.rounded({x+4+float((k*7)%3)*6,yy-3,6,6},3,c);}}
        if(which==6)g.triangle(x+6,y+4,x+20,y+12,x+6,y+20,c);
        if(which==7){g.rounded({x+1,y+3,22,14},2,c,2);g.line(x+12,y+17,x+12,y+21,2,c);g.line(x+7,y+21,x+17,y+21,2,c);}
        if(which==8){g.rounded({x+4,y+1,16,22},2,c,2);g.line(x+8,y+8,x+16,y+8,1.5f,c);g.line(x+8,y+12,x+16,y+12,1.5f,c);g.line(x+8,y+16,x+14,y+16,1.5f,c);}
        if(which==9){g.line(x+9,y+3,x+9,y+18,2,c);g.line(x+9,y+3,x+20,y+1,2,c);g.line(x+20,y+1,x+20,y+15,2,c);g.rounded({x+3,y+15,8,6},3,c);g.rounded({x+14,y+13,8,6},3,c);}
        if(which==10){g.rounded({x+4,y+1,16,22},2,c,2);g.fill({x+7,y+5,10,7},c);g.line(x+4,y+15,x+20,y+15,1.5f,c);}
    }
    // Generic arcade cabinet silhouette drawn in code (no marquee text, logo or artwork).
    void miniCabinet(Rect r,Color hue,float light){
        auto& g=*graphics;const float x=r.x,y=r.y,w=r.w,h=r.h;auto tone=[&](float k){return Color{hue.r*k*light,hue.g*k*light,hue.b*k*light,1};};
        g.quad(0,{x-w*.4f,y+h*.1f,w*1.8f,h*.9f},{0,0,1,1},{hue.r,hue.g,hue.b,.10f*light},5);
        g.fill({x+w*.10f,y+h*.04f,w*.80f,h*.94f},{.030f,.026f,.030f,1});
        g.fill({x+w*.04f,y,w*.08f,h},tone(.42f));g.fill({x+w*.88f,y,w*.08f,h},tone(.42f));
        g.fill({x+w*.12f,y+h*.04f,w*.76f,h*.11f},tone(.55f));
        const Rect screen{x+w*.18f,y+h*.20f,w*.64f,h*.25f};g.fill(screen,{.012f,.010f,.012f,1});g.quad(0,screen,{0,0,1,1},{hue.r,hue.g,hue.b,.35f*light},5);
        g.triangle(x+w*.06f,y+h*.60f,x+w*.18f,y+h*.50f,x+w*.82f,y+h*.50f,tone(.30f));g.triangle(x+w*.06f,y+h*.60f,x+w*.82f,y+h*.50f,x+w*.94f,y+h*.60f,tone(.30f));
        for(int b=0;b<3;++b)g.rounded({x+w*(.30f+.16f*float(b)),y+h*.535f,w*.07f,w*.07f},w*.035f,tone(.9f));
        g.fill({x+w*.12f,y+h*.60f,w*.76f,h*.38f},{.036f,.030f,.034f,1});
        g.fill({x+w*.40f,y+h*.70f,w*.20f,h*.07f},tone(.6f));
    }
    void titleBar(){
        auto& g=*graphics;const float w=layoutWidth();
        g.fill({0,0,w,34},{.018f,.017f,.020f,1});g.line(0,34,w,34,1,{.12f,.11f,.13f,1});
        g.rounded({12,7,20,20},4,red);center(L"T",22,9,13,white);
        g.text(std::wstring(productName)+L" Setup",42,9,14,white,.2f);
        g.line(w-77,17,w-63,17,1.5f,hover==12?white:muted);
        const Color cross=hover==13?redHot:muted;g.line(w-31,10,w-17,24,1.5f,cross);g.line(w-17,10,w-31,24,1.5f,cross);
    }
    void header(){
        auto& g=*graphics;const float w=layoutWidth();
        g.fill({0,34,w,90},{.030f,.026f,.030f,1});
        // Generic cabinet silhouettes and a red glow at the right of the header.
        g.quad(0,{w*.45f,20,w*.6f,140},{0,0,1,1},{.9f,.08f,.06f,.22f},5);
        for(int k=0;k<5;++k){const float x=w*.55f+float(k)*w*.085f;miniCabinet({x,44,38,78},red,.55f+.1f*float(k%2));}
        for(int k=0;k<3;++k){const float x=40+float(k)*20;g.triangle(x+16,52,x+25,52,x+9,106,red);g.triangle(x+9,106,x,106,x+16,52,red);}
        g.text(std::wstring(productName)+L" Setup",128,46,34,white,.6f);
        g.text(L"Visual setup for local static recompilation from your own ROM files",130,94,15,muted,.3f);
        g.line(0,headerBottom,w,headerBottom,1,{.30f,.05f,.06f,1});
    }
    void sidebar(){
        auto& g=*graphics;
        g.fill({0,headerBottom,210,footerTop-headerBottom},{.036f,.034f,.039f,1});g.line(210,headerBottom,210,footerTop,1,{.12f,.11f,.13f,1});
        for(int k=0;k<6;++k){
            const Rect box=navBox(k);const int id=navIds[size_t(k)];
            const bool current=k==4?settings&&!editingGame:(!settings||(editingGame&&k==3))&&page==(k==0?pageOverview:k==1?pageRoms:k==2?pageBuild:k==3?pagePlay:pageLegal);
            const bool enabled=id!=11||settingsEnabled(),focused=drawnFocus==id;
            controls.push_back({id,box,enabled});
            if(current){g.rounded(box,8,{.22f,.03f,.04f,1});g.rounded(box,8,red,1.6f);}
            else if(hover==id&&enabled)g.rounded(box,8,{.09f,.085f,.095f,1});
            if(focused)g.rounded(box,8,redHot,2);
            icon(navIcons[size_t(k)],box.x+14,box.y+12,current?white:enabled?Color{.80f,.80f,.84f,1}:muted);
            g.text(navLabels[size_t(k)],box.x+52,box.y+14,18,enabled?white:muted,.3f);
        }
        float y=footerTop-140;
        using Hints=std::array<const wchar_t*,5>;
        const Hints hints=settings?Hints{L"Up / Down: option",L"Left / Right: change value",L"LB RB / 1-5: section",L"Enter / A: select or open list",editingGame?L"Esc / B: back to Play":L"Esc / B: back"}
                                  :Hints{L"Arrows / D-pad: move",L"Enter / A: select",L"G / Y: game settings",L"PgUp PgDn / LB RB: pages",L"Esc / B: back"};
        for(const wchar_t* hint:hints){g.text(hint,22,y,11,muted,.2f);y+=22;}
    }
    void footer(){
        auto& g=*graphics;const float w=layoutWidth();const Rect f{16,footerTop,w-32,44};
        g.rounded(f,8,{.040f,.034f,.038f,1});g.rounded(f,8,{.38f,.05f,.06f,1},1);
        icon(4,f.x+16,f.y+10,white);g.text(L"Legal",f.x+50,f.y+13,16,white,.3f);g.line(f.x+108,f.y+10,f.x+108,f.y+34,1,{.35f,.33f,.36f,1});
        // Legal notice, always visible (launcher_legal.hpp).
        g.text(fit(std::wstring(legalNotice[0])+L" "+legalNotice[1],12,f.w-140),f.x+122,f.y+7,12,{.80f,.80f,.84f,1},.1f);
        g.text(fit(legalNotice[2],12,f.w-140),f.x+122,f.y+24,12,{.62f,.62f,.67f,1},.1f);
    }
    void noticeBar(){
        if(notice.empty())return;
        auto& g=*graphics;const Rect r{contentLeft,928,contentRight()-contentLeft,32};
        g.rounded(r,7,{.05f,.045f,.05f,.97f});g.rounded(r,7,{.45f,.30f,.10f,1},1);
        center(fit(notice,13,r.w-30),r.x+r.w/2,r.y+9,13,gold,.1f);
    }
    void drawButtons(){
        auto& g=*graphics;
        for(const auto& b:pageButtons()){
            if(b.style==styleHidden){controls.push_back({b.id,b.box,b.enabled});continue;}
            if(b.style==styleField){
                controls.push_back({b.id,b.box,b.enabled});const bool over=hover==b.id&&b.enabled,focused=drawnFocus==b.id;
                g.rounded(b.box,6,fieldFill);g.rounded(b.box,6,focused||over?redHot:panelEdge,focused?2.f:1.f);
                const bool empty=b.label.empty();const float size=b.box.h>30?14.f:13.f;
                g.text(fit(empty?L"Choose folder...":b.label,size,b.box.w-20,!empty),b.box.x+10,b.box.y+(b.box.h-size*1.15f)/2,size,empty?muted:white,.1f);
                continue;
            }
            if(b.style==styleCheck){
                controls.push_back({b.id,b.box,b.enabled});const bool on=backend.romsAcknowledged(),focused=drawnFocus==b.id||hover==b.id;
                g.rounded(b.box,8,on?Color{.16f,.03f,.04f,1}:fieldFill);g.rounded(b.box,8,focused?redHot:on?red:panelEdge,focused?2.f:1.2f);
                const Rect box{b.box.x+14,b.box.y+11,22,22};g.rounded(box,4,on?red:Color{.10f,.10f,.11f,1});g.rounded(box,4,on?redHot:muted,1.5f);
                if(on){g.line(box.x+5,box.y+11,box.x+9,box.y+16,2.5f,white);g.line(box.x+9,box.y+16,box.x+17,box.y+6,2.5f,white);}
                g.text(fit(b.label,16,b.box.w-70),b.box.x+50,b.box.y+13,16,white,.2f);continue;
            }
            const bool primary=b.style==stylePrimary;
            control(b.id,b.box,b.label,b.enabled,primary,b.box.h>=40?16.f:14.f);
            if(primary&&(b.id>=70&&b.id<70+gameCount)&&b.enabled)g.triangle(b.box.x+14,b.box.y+b.box.h/2-6,b.box.x+24,b.box.y+b.box.h/2,b.box.x+14,b.box.y+b.box.h/2+6,white);
        }
    }
    void stepper(Rect r,int current){
        auto& g=*graphics;panel(r,8);const float sw=r.w/6;
        for(int k=0;k<6;++k){
            const float sx=r.x+float(k)*sw;const bool done=k<current,now=k==current;
            if(now){const Color fill{.70f,.06f,.07f,1};g.rounded({sx+3,r.y+3,sw-14,r.h-6},6,fill);if(k<5)g.triangle(sx+sw-12,r.y+3,sx+sw+5,r.y+r.h/2,sx+sw-12,r.y+r.h-3,fill);}
            if(k<5&&!now){g.line(sx+sw-8,r.y+7,sx+sw+5,r.y+r.h/2,1.5f,panelEdge);g.line(sx+sw+5,r.y+r.h/2,sx+sw-8,r.y+r.h-7,1.5f,panelEdge);}
            const Rect ring{sx+14,r.y+r.h/2-14,28,28};g.rounded(ring,14,now?white:done?red:muted,2);
            center(std::to_wstring(k+1),ring.x+14,ring.y+6,15,now||done?white:muted);
            g.text(fit(stepLabels[size_t(k)],16,sw-64),sx+50,r.y+r.h/2-9,16,now||done?white:muted,.2f);
        }
    }
    void requirementLine(float x,float y,const std::wstring& text,int state,const std::wstring& note=L""){
        auto& g=*graphics;const Color dot=state==1?red:state==2?gold:muted;
        g.rounded({x,y+5,9,9},4.5f,dot);g.text(text,x+22,y,16,white,.2f);
        if(!note.empty())g.text(note,x+22,y+20,12,state==2?gold:muted,.1f);
    }
    void drawOverview(){
        auto& g=*graphics;const float x1=contentRight();
        stepper({contentLeft,140,x1-contentLeft,48},setupStep(stepGame()));
        icon(10,contentLeft+2,212,white);g.text(L"Supported Games",contentLeft+40,206,26,white,.5f);
        const std::wstring showing=L"Steps shown for: "+std::wstring(compatibleGames[size_t(stepGame())].title);
        g.text(showing,sidePanel().x-16-g.textWidth(showing,13,.1f),218,13,muted,.1f);
        for(int i=0;i<gameCount;++i)gameCard(i);
        // Requirements, output and receipt.
        const Rect s=sidePanel();panel(s);const auto& r=backend.setupRequirements();float y=s.y+18;const float x=s.x+22;
        icon(7,x,y+2,white);g.text(L"Requirements",x+38,y,22,white,.4f);y+=44;
#ifdef _WIN32
        requirementLine(x,y,L"Windows (10 or 11, 64-bit)",1);y+=30;
        requirementLine(x,y,L"DirectX 12 GPU",1);y+=30;
#else
        requirementLine(x,y,posixwin::systemName,1);y+=30;
        requirementLine(x,y,posixwin::gpuName,1);y+=30;
#endif
        const bool exact=!r.compiler.empty()&&r.compiler==r.validated;
#ifdef _WIN32
        requirementLine(x,y,L"MinGW-w64 g++ 16.1.0",!r.checked?0:exact?1:2,!r.checked?L"checking...":r.compiler.empty()?L"Build > Locate MSYS2 or Install tools":exact?L"":L"found "+widen(r.compiler)+L" (not the validated version)");y+=r.checked&&exact?30:46;
#else
        requirementLine(x,y,posixwin::compilerName,!r.checked?0:exact?1:2,!r.checked?L"checking...":r.compiler.empty()?posixwin::compilerMissing:exact?L"":L"found "+widen(r.compiler)+L" (not the validated version)");y+=r.checked&&exact?30:46;
#endif
        requirementLine(x,y,L"Python 3.12 or later",!r.checked?0:pythonMissing()?2:1,!r.checked?L"checking...":r.python.empty()?L"not found on PATH":L"found "+widen(r.python)+(r.pythonSupported?L"":L" (too old)"));y+=46;
        g.line(x,y,s.x+s.w-22,y,1,panelEdge);y+=14;
        icon(2,x,y+2,white);g.text(L"Output",x+38,y,22,white,.4f);y+=40;
        requirementLine(x,y,L"generated/<game>/<sha256>/",1);y+=28;requirementLine(x,y,L"roms/<game>/",1);y+=36;
        g.line(x,y,s.x+s.w-22,y,1,panelEdge);y+=14;
        icon(8,x,y+2,white);g.text(L"Receipt",x+38,y,22,white,.4f);y+=40;
        requirementLine(x,y,L"setup.json",1);y+=28;requirementLine(x,y,L"logs/setup-<game>.log",1);
        // Launcher modes and custom audio.
        const float half=(x1-contentLeft-16)/2;const Rect modes{contentLeft,684,half,236},audio{contentLeft+half+16,684,half,236};
        panel(modes);icon(3,modes.x+20,modes.y+20,white);g.text(L"Launcher Modes",modes.x+58,modes.y+16,22,white,.4f);
        const float col=(modes.w-60)/2;
        const std::array<std::pair<const wchar_t*,const wchar_t*>,2> mode{{
            {L"Arcade Original",L"The board's audio and image exactly as the arcade produces them. Video filters stay optional."},
            {L"Remastered",L"Scaling, CRT presets, ScaleFX, CAS, SMAA, bilateral filter, a TV frame drawn in code and your own music (T-Unit games)."}}};
        for(size_t k=0;k<2;++k){const float mx0=modes.x+24+float(k)*(col+20);g.fill({mx0,modes.y+68,3,30},red);g.text(mode[k].first,mx0+16,modes.y+68,20,white,.3f);paragraph(mode[k].second,mx0+16,modes.y+102,14,col-20,muted);}
        panel(audio);icon(9,audio.x+20,audio.y+18,white);g.text(L"Custom Audio & Tests",audio.x+58,audio.y+16,22,white,.4f);
        float ay=audio.y+62;
        for(const wchar_t* line:{L"Your music: custom_audio/<game>/music-NN.wav",L"WAV PCM 16-bit, 48000 Hz, mono or stereo",L"Check or import: python tools/setup/music.py mk1 (or mk2)"}){
            g.rounded({audio.x+26,ay+6,8,8},4,red);g.text(fit(line,15,audio.w-70),audio.x+46,ay,15,white,.1f);ay+=30;}
        g.rounded({audio.x+26,ay+6,8,8},4,red);g.text(L"Run tests:",audio.x+46,ay,15,white,.1f);
        const Rect code{audio.x+136,ay-6,std::min(audio.w-160,330.f),30};g.rounded(code,5,fieldFill);g.rounded(code,5,panelEdge,1);
        g.text(fit(L"python tools/quality/run.py fast",14,code.w-16),code.x+10,code.y+7,14,white,.1f);
    }
    void gameCard(int i){
        auto& g=*graphics;const Rect r=cardRect(i);
        const bool soon=i>=supportedGames;
        panel(r);miniCabinet({r.x+14,r.y+16,70,r.h-32},red,soon?.45f:1.f);
        g.line(r.x+92,r.y+14,r.x+92,r.y+r.h-14,1,panelEdge);
        const float tx=r.x+104;const auto label=badge(i);const float bw=g.textWidth(label,13,.2f)+26;
        const Rect bb{r.x+r.w-bw-14,r.y+16,bw,28};const bool readyBadge=label==L"Ready",failed=label==L"Failed";
        g.rounded(bb,6,readyBadge?Color{.70f,.06f,.07f,1}:Color{.18f,.03f,.04f,1});
        g.rounded(bb,6,failed?gold:red,1.2f);center(label,bb.x+bw/2,bb.y+7,13,failed?gold:white,.2f);
        const wchar_t* title=compatibleGames[size_t(i)].title;const float room=bb.x-tx-10,size=std::min(22.f,room/g.textWidth(title,1,.3f/22));   // a long name in smaller type, never cut
        g.text(title,tx,r.y+16+(22-size)*.6f,size,white,.3f*size/22);
        g.text(L"Revision:",tx,r.y+50,14,muted);g.text(compatibleGames[size_t(i)].revision,tx+82,r.y+50,14,white);
        g.text(L"Board:",tx,r.y+72,14,muted);g.text(compatibleGames[size_t(i)].board,tx+82,r.y+72,14,white);
        if(soon){paragraph(L"Not available yet. Planned editions: Original Arcade and Remastered.",tx,r.y+104,14,r.x+r.w-14-tx,muted);return;}
        icon(2,tx,r.y+101,muted);g.text(L"ROM Folder:",tx+30,r.y+104,13,muted);
        const Rect manifest{folderField(r).x,r.y+132,folderField(r).w,28};
        icon(8,tx,r.y+134,muted);g.text(L"Manifest:",tx+30,r.y+138,13,muted);
        g.rounded(manifest,6,fieldFill);g.rounded(manifest,6,panelEdge,1);g.text(fit(compatibleGames[size_t(i)].manifest,13,manifest.w-20),manifest.x+10,manifest.y+7,13,white,.1f);
        float cx=tx;const auto& s=backend.setupGame(i);const bool verified=s.verified||records[size_t(i)].finished;
        for(const auto& check:manifestChecks[size_t(i)]){
            const float cw=g.textWidth(check,12,.1f)+16;if(cx+cw>r.x+r.w-122)break;
            const Rect chip{cx,r.y+r.h-44,cw,28};g.rounded(chip,14,verified?Color{.16f,.03f,.04f,1}:fieldFill);g.rounded(chip,14,verified?red:panelEdge,1.2f);
            center(check,chip.x+cw/2,chip.y+8,12,verified?white:muted,.1f);cx+=cw+5;
        }
    }
    void drawRoms(){
        auto& g=*graphics;const float x1=contentRight();
        g.text(L"ROM Setup",contentLeft,140,28,white,.5f);
        paragraph(L"Choose the folder that holds the ROM files of your own board. Every file is checked against the game's manifest by size and digests; nothing is downloaded.",contentLeft,180,15,x1-contentLeft-360,muted);
        if(!backend.romsAcknowledged()){
            const Rect banner{contentLeft,232,x1-contentLeft,48};g.rounded(banner,8,{.10f,.07f,.03f,1});g.rounded(banner,8,gold,1.2f);
            g.text(L"Confirm on the Legal page that you own the original board / ROM files before verifying or building.",banner.x+18,banner.y+16,15,gold,.1f);
        }
        for(int i=0;i<gameCount;++i){
            const Rect r=romRow(i);const auto& s=backend.setupGame(i);panel(r);
            if(reportGame==i)g.rounded(r,10,red,1.6f);
            g.text(fit(compatibleGames[size_t(i)].title,20,280),r.x+20,r.y+12,20,i<supportedGames?white:muted,.3f);
            g.text(std::wstring(compatibleGames[size_t(i)].revision)+L"  /  "+compatibleGames[size_t(i)].board,r.x+20,r.y+42,13,muted,.1f);
            if(i>=supportedGames){g.text(L"Coming soon: the setup does not support this game yet.",r.x+320,r.y+30,13,muted,.1f);continue;}
            size_t ok=0;for(const auto& f:s.files)ok+=f.second=="ok";
            const std::wstring summary=s.active&&s.mode=="verify"?L"Checking the files...":s.files.empty()?(records[size_t(i)].finished?L"Verified by the last finished setup.":L"Not verified yet."):
                std::to_wstring(ok)+L" of "+std::to_wstring(s.files.size())+L" files OK  /  program image "+(s.program=="ok"?L"OK":s.program=="not checked"?L"not checked":L"differs");
            g.text(summary,r.x+320,r.y+50,13,s.files.empty()||s.verified?muted:gold,.1f);
        }
        const Rect report{contentLeft,614,x1-contentLeft,306};panel(report);
        const auto& s=backend.setupGame(reportGame);
        g.text(L"Verification report: "+std::wstring(compatibleGames[size_t(reportGame)].title),report.x+20,report.y+16,20,white,.3f);
        std::wstring checks=L"Checks: ";for(size_t k=0;k<manifestChecks[size_t(reportGame)].size();++k)checks+=(k?L", ":L"")+manifestChecks[size_t(reportGame)][k];
        g.text(checks,report.x+report.w-20-g.textWidth(checks,13,.1f),report.y+22,13,muted,.1f);
        if(s.files.empty()){paragraph(L"Run Verify to check each file of this game. The report lists every file of the manifest with its result; nothing is written.",report.x+20,report.y+70,15,report.w-40,muted);return;}
        const float colW=(report.w-40)/3;
        for(size_t k=0;k<s.files.size();++k){
            const float fx=report.x+20+float(k/9)*colW,fy=report.y+52+float(k%9)*24;const bool ok=s.files[k].second=="ok";
            g.rounded({fx,fy+5,9,9},4.5f,ok?red:gold);g.text(fit(widen(s.files[k].first),14,colW-110),fx+20,fy,14,white,.1f);
            const std::wstring status=ok?L"OK":s.files[k].second=="missing"?L"MISSING":s.files[k].second=="link"?L"LINK":checkLabel(s.files[k].second)+L" differs";
            g.text(status,fx+colW-100,fy,13,ok?muted:gold,.1f);
        }
        g.text(L"Program image: "+(s.program=="ok"?std::wstring(L"OK"):widen(s.program)),report.x+20,report.y+report.h-34,14,s.program=="ok"?white:gold,.1f);
    }
    void drawBuild(){
        auto& g=*graphics;const float x1=contentRight();const auto& req=backend.setupRequirements();
        g.text(L"Build",contentLeft,140,28,white,.5f);
        if(backend.updatesEnabled()){
            panel({contentLeft,831,x1-contentLeft,78});
            g.text(L"TriUnit updates",contentLeft+20,846,20,white,.3f);
            g.text(req.usablePython()?L"Restarts after installation":L"Requires Python 3.12+",contentLeft+20,875,14,muted,.1f);
        }
        paragraph(L"Generates each game's C++ from your ROM files and compiles it on this machine, one game at a time.",contentLeft,180,15,x1-contentLeft-440,muted);
        const std::wstring tools=backend.installingTools()?L"Installing portable tools... See logs/portable.log":!req.checked?L"Checking Python and the compiler...":
            (req.python.empty()?L"Python 3 not found on PATH":L"Python "+widen(req.python))+L"  /  "+
            (req.compiler.empty()?L"g++ not found":L"g++ "+widen(req.compiler)+(req.compiler==req.validated?L" (matches tested version)":L" (tested version: "+widen(req.validated)+L")"));
        g.text(tools,contentLeft,204,13,req.checked&&(req.python.empty()||req.compiler.empty())?gold:muted,.1f);
        const double t=launcher.reducedMotion?0:double(frameTicks()-started)/ticksPerSecond;
        for(int i=0;i<gameCount;++i){
            const Rect r=buildRow(i);const auto& s=backend.setupGame(i);const auto& rec=records[size_t(i)];panel(r);
            if(s.active)g.rounded(r,10,red,1.6f);
            g.text(fit(compatibleGames[size_t(i)].title,22,r.w-460),r.x+20,r.y+12,22,i<supportedGames?white:muted,.3f);
            const auto label=badge(i);const float bw=g.textWidth(label,13,.2f)+26;const Rect bb{r.x+20+g.textWidth(compatibleGames[size_t(i)].title,22,.3f)+16,r.y+13,bw,28};
            g.rounded(bb,6,label==L"Ready"?Color{.70f,.06f,.07f,1}:Color{.18f,.03f,.04f,1});g.rounded(bb,6,label==L"Failed"?gold:red,1.2f);center(label,bb.x+bw/2,bb.y+7,13,label==L"Failed"?gold:white,.2f);
            std::wstring line;Color lineColor=muted;float fraction=0;bool sweep=false;
            const int step=stepOf(s.step);
            if(i>=supportedGames)line=L"Coming soon: the setup does not support this game yet.";
            else if(s.active&&s.mode=="setup"){
                fraction=float(step-1)/4;if(step==4&&s.unitsTotal>0)fraction+=.25f*float(s.unitsDone)/float(s.unitsTotal)*.8f;fraction=std::max(fraction,.03f);
                line=L"Step: "+std::wstring(stepLabels[size_t(step)])+L" ("+widen(s.step)+L")";
                if(s.unitsTotal>0)line+=L"  /  units "+std::to_wstring(s.unitsDone)+L" of "+std::to_wstring(s.unitsTotal);
                line+=L"  /  elapsed "+clockText(s.elapsed);if(s.estimate>0)line+=L"  /  last run "+clockText(s.estimate);lineColor=white;
            }else if(s.active){sweep=true;line=L"Checking the ROM files...  /  elapsed "+clockText(s.elapsed);lineColor=white;}
            else if(s.queued)line=L"Queued: starts after the current game.";
            else if(s.state=="failed"){fraction=float(step-1)/4;line=L"Failed at "+std::wstring(stepLabels[size_t(step)])+L": "+backend.failureText(i);lineColor=gold;}
            else if(s.state=="cancelled")line=L"Cancelled. Build again to restart from the first step.";
            else if(rec.finished){fraction=1;line=std::wstring(ready(i)?L"Ready to play":L"Built; the launcher package for this build is not installed")+L"  /  executable SHA-256 "+widen(rec.executableSha256.substr(0,16))+L"...  /  setup time "+clockText(rec.seconds);}
            else if(rec.outdated)line=L"Built by an older version of TriUnit Recomp: build it again to update this game.";
            else line=s.folder.empty()?L"Choose the ROM folder on the ROM Setup page first.":L"Not built yet.";
            g.text(fit(line,15,r.w-240),r.x+20,r.y+46,15,lineColor,.1f);
            if(i>=supportedGames&&backend.updatesEnabled())continue;
            const Rect bar{r.x+20,r.y+70,r.w-240,12};g.rounded(bar,7,fieldFill);g.rounded(bar,7,panelEdge,1);
            if(sweep){const float p=float(std::fmod(t*.6,1.0));g.rounded({bar.x+(bar.w-bar.w*.25f)*p,bar.y,bar.w*.25f,bar.h},7,red);}
            else if(fraction>0)g.rounded({bar.x,bar.y,bar.w*std::min(fraction,1.f),bar.h},7,s.state=="failed"?gold:red);
            float sx=bar.x;
            for(int k=1;k<6;++k){
                const bool reached=rec.finished&&!s.active&&s.state!="failed"?true:s.active&&s.mode=="setup"?k<=step:false;
                const std::wstring name=stepLabels[size_t(k)];g.text(name,sx,r.y+87,13,reached?white:muted,.1f);sx+=g.textWidth(name,13,.1f)+12;
                if(k<5){g.text(L">",sx,r.y+87,13,muted);sx+=18;}
            }
            if(s.state=="failed"&&!s.active&&!s.queued)g.text(fit(backend.failureHint(i),14,r.w-240),r.x+20,r.y+104,14,white,.1f);
        }
    }
    void drawLegal(){
        auto& g=*graphics;const float x1=contentRight();
        g.text(L"Legal",contentLeft,140,28,white,.5f);
        const Rect p{contentLeft,186,x1-contentLeft,734};panel(p);
        float y=p.y+20;const float x=p.x+30,w=p.w-60;
        auto section=[&](const wchar_t* title,const std::wstring& text){g.text(title,x,y,19,white,.3f);y=paragraph(text,x,y+30,15,w,Color{.78f,.78f,.82f,1})+12;};
        g.text(L"Notice",x,y,19,white,.3f);y+=30;for(const auto* line:legalNotice){g.text(fit(line,15,w),x,y,15,Color{.78f,.78f,.82f,1},.1f);y+=22;}y+=12;
        section(L"Your ROM files",L"The setup needs ROM files of your own board, obtained legally. The project includes no game files and does not provide ROM files, links to them, or instructions for obtaining them. Whether a copy is lawful depends on how it was obtained and on the law where you live.");
        section(L"Method",L"Static recompilation done locally from your ROM: the setup reads your files on this machine, generates C++ with the project's generators and compiles it here. Generated code, game executables and CMOS seeds stay on this machine and are never distributed.");
        section(L"Licenses",L"TriUnit Recomp is released under the BSD 3-Clause license. Third-party components and their licenses are listed in THIRD_PARTY_NOTICES.md. Nothing in this application is legal advice.");
        if(!backend.romsAcknowledged())g.text(L"Verify and Build stay disabled until you confirm:",x,766,14,gold,.1f);
    }
    // Start-screen background drawn in code: night gradient, floor and perspective lines.
    void backdrop(float width){
        auto& g=*graphics;
        for(int n=0;n<32;++n){const float k=float(n)/31;g.fill({0,float(n)*32,width,33},{.010f+.020f*k,.013f+.002f*k,.030f-.008f*k,1});}
        g.fill({0,700,width,324},{.010f,.009f,.016f,1});g.line(0,700,width,700,1,{.30f,.07f,.09f,.8f});
        for(int n=-6;n<=18;++n){const float x=width*float(n)/12;g.line(width/2,560,x,1024,1,{.12f,.16f,.30f,.25f});}
        for(int n=0;n<6;++n){const float y=700+float(n*n)*9;g.line(0,y,width,y,1,{.10f,.13f,.24f,.22f});}
    }
    const wchar_t* missing(int game)const{return game>=supportedGames?L"COMING SOON":backend.setupFinished(game)?L"INSTALL PENDING":L"SETUP PENDING";}
    static Rect cabinetScreen(Rect r){return {r.x+r.w*.14f,r.y+168,r.w*.72f,152};}
    Rect quickBox(int game,int k)const{   // the switch, then HDR VRR WIDE HI-RES GAME, across the cabinet's width
        const Rect r=positions[size_t(game)];const float x=r.x+cabinetShift(game);
        if(k<2)return {x+float(k)*(r.w/2+3),796,r.w/2-3,32};
        constexpr std::array<float,5> left{0,52,104,162,228},width{46,46,52,60,72};
        return {x+left[size_t(k-2)],836,width[size_t(k-2)],32};
    }
    void quickRow(int game){
        auto& g=*graphics;
        for(int k=0;k<quickCount;++k){
            const int id=quickId(game,k);const Rect box=quickBox(game,k);const bool on=ready(game)&&quickOn(game,k),enabled=quickEnabled(game,k);
            control(id,box,k==0?L"ORIGINAL ARCADE":k==1?L"REMASTERED":k==6?L"":std::array<const wchar_t*,4>{L"HDR",L"VRR",L"WIDE",L"HI-RES"}[size_t(k-2)],enabled,on,12);
            if(k==6){const Color c=enabled?white:muted;icon(1,box.x+6,box.y+4,c);g.text(L"GAME",box.x+33,box.y+9,12,c,.2f);}
        }
    }
    // Arcade cabinet drawn in code: body, side trims, marquee with the board and revision, screen bezel, panel and base.
    void cabinet(int i,Rect r,Color hue,float shade){
        auto& g=*graphics;auto tone=[&](float v){return Color{v*shade,v*shade*1.03f,v*shade*1.15f,1};};
        const float cx=r.x+r.w/2;
        g.fill({r.x+r.w*.06f,r.y+40,r.w*.88f,r.h-82},tone(.060f));
        g.fill({r.x+r.w*.02f,r.y+40,r.w*.05f,r.h-82},tone(.095f));g.fill({r.x+r.w*.93f,r.y+40,r.w*.05f,r.h-82},tone(.095f));
        const Rect marquee{r.x+r.w*.08f,r.y+52,r.w*.84f,72};
        g.fill(marquee,{hue.r*.28f*shade,hue.g*.28f*shade,hue.b*.28f*shade,1});
        g.line(marquee.x,marquee.y+marquee.h,marquee.x+marquee.w,marquee.y+marquee.h,2,{hue.r,hue.g,hue.b,.85f});
        const std::wstring board=compatibleGames[size_t(i)].marquee;
        const float size=std::min(17.f,marquee.w*.9f/std::max(1.f,g.textWidth(board,1,.6f)));
        center(board,cx,marquee.y+(marquee.h-size*1.15f)/2,size,white,.6f);
        g.fill({r.x+r.w*.10f,r.y+150,r.w*.80f,188},tone(.022f));
        // The game's name only as plain compatibility text (nominative use), smaller than the marquee.
        const auto& game=compatibleGames[size_t(i)];
        center(i<supportedGames?L"COMPATIBLE WITH":L"PLANNED",cx,r.y+348,9,muted,1);
        center(fit(std::wstring(game.title)+L" (rev. "+game.revision+L")",11,r.w*.84f),cx,r.y+366,11,{.78f,.78f,.82f,1},.2f);
        const Rect panelRect{r.x+r.w*.03f,r.y+398,r.w*.94f,66};
        g.triangle(panelRect.x,panelRect.y+panelRect.h,panelRect.x+panelRect.w*.08f,panelRect.y,panelRect.x+panelRect.w*.92f,panelRect.y,tone(.11f));
        g.triangle(panelRect.x,panelRect.y+panelRect.h,panelRect.x+panelRect.w*.92f,panelRect.y,panelRect.x+panelRect.w,panelRect.y+panelRect.h,tone(.11f));
        for(int b=0;b<6;++b)g.fill({panelRect.x+panelRect.w*(.20f+.11f*float(b)),panelRect.y+28,10,10},{hue.r,hue.g,hue.b,.85f});
        g.fill({r.x+r.w*.08f,r.y+464,r.w*.84f,150},tone(.045f));
        g.fill({cx-26,r.y+512,52,34},tone(.018f));g.fill({cx-4,r.y+520,8,18},{hue.r*.6f,hue.g*.6f,hue.b*.6f,1});
        g.fill({r.x+r.w*.04f,r.y+614,r.w*.92f,18},tone(.03f));
    }
    // HI-RES ART, under its rows: the open game's poses alone, how far they are, and PAUSE / RESUME (poll refreshes it). READY is
    // said of nothing left; the cabinet's HI-RES opens with the first queue that ended (FighterShelf::locked).
    static constexpr float fightersTop=430;
    bool fightersHoldable()const{using P=Backend::FightersProgress;return fighters.state==P::held||(fighters.state==P::drawing&&backend.fighterShelf(selected).left);}
    Rect fightersHoldBox()const{return {valueRight()-150,fightersTop,150,38};}
    std::wstring fightersState()const{
        using P=Backend::FightersProgress;const auto& s=backend.fighterShelf(selected);
        if(!s.files)return L"FILES NEEDED";
        if(!s.left)return s.drawn?L"READY":L"NO POSES YET";
        return fighters.state==P::drawing?fighters.game==selected?L"BUILDING ON THIS PC":L"NEXT IN THE QUEUE":fighters.state==P::held?L"PAUSED":fighters.state==P::failed?L"STOPPED":L"WAITING";
    }
    void fightersPanel(){
        using P=Backend::FightersProgress;auto& g=*graphics;const float right=valueRight();const Color green{.45f,.85f,.55f,1};
        const auto& s=backend.fighterShelf(selected);const size_t all=s.left+s.drawn;
        const bool building=s.left&&fighters.state==P::drawing&&fighters.game==selected,failed=s.left&&fighters.state==P::failed,done=s.files&&all&&!s.left;
        g.text(fightersState(),515,fightersTop,16,building?gold:failed?redHot:done?green:white,.8f);
        const std::wstring line=!fightersNote.empty()?fightersNote:!all?L"Play the Remastered edition with HI-RES on: the poses you see are built here."
            :s.left?std::to_wstring(s.left)+L" poses left.":L"Every pose you played is built. One you see for the first time is built after the game closes.";
        g.text(fit(line,13,right-190-515),515,fightersTop+24,13,failed?gold:muted,.1f);
        if(fightersHoldable())face(fightersHoldControl,fightersHoldBox(),fighters.state==P::held?L"RESUME":L"PAUSE",true,fighters.state==P::held,13);
        if(!all)return;
        const Rect box{515,fightersTop+72,right-515,s.older?124.f:100.f},bar{box.x+18,box.y+48,box.w-36,10};
        g.rounded(box,8,fieldFill);g.rounded(box,8,building?red:panelEdge,1.2f);
        g.text(std::to_wstring(s.drawn)+L" poses built"+(s.left?L"  /  "+std::to_wstring(s.left)+L" left":L""),box.x+18,box.y+16,16,white,.3f);
        const std::wstring percent=std::to_wstring(s.drawn*100/all)+L"%";g.text(percent,box.x+box.w-18-g.textWidth(percent,18,.2f),box.y+14,18,white,.2f);   // 100 only with nothing left
        g.rounded(bar,5,{.012f,.012f,.016f,1});g.rounded(bar,5,panelEdge,1);
        if(s.drawn)g.rounded({bar.x,bar.y,std::max(bar.w*float(s.drawn)/float(all),10.f),bar.h},5,building?red:s.left?muted:green);
        g.text(fit(s.locked?L"HI-RES opens on this game's cabinet when these are built.":s.left?L"HI-RES is open on this game's cabinet: play now, the game draws the poses left by itself meanwhile."
            :L"HI-RES is open on this game's cabinet.",13,box.w-36),box.x+18,box.y+70,13,muted,.1f);
        if(s.older)g.text(fit(std::to_wstring(s.older)+L" are from before the refined look: each is built again after a game shows it.",13,box.w-36),box.x+18,box.y+94,13,muted,.1f);
    }
    void scene(float dt,bool deterministic){
        auto& g=*graphics;float t=deterministic||launcher.reducedMotion?0:float(frameTicks()-started)/ticksPerSecond;
        const float width=layoutWidth();
        backdrop(width);
        g.quad(0,{0,520,width,280},{0,0,1,1},{.17f,.18f,.45f,.18f},2);
        for(int i=0;i<gameCount;++i){const bool soon=i>=supportedGames;
            float target=!soon&&!settings&&!details&&(chosen==i||hover==i+1||focus==i)?1.f:0.f;glows[size_t(i)]+=std::clamp(dt*7,0.f,1.f)*(target-glows[size_t(i)]);float glow=deterministic?0:glows[size_t(i)];
            Rect r=positions[size_t(i)];const float shift=cabinetShift(i);r.x+=shift;float lift=launcher.reducedMotion?0:glow*3;r.y-=lift;
            Color hue=i<2?red:blue;if(soon)hue={hue.r*.45f,hue.g*.45f,hue.b*.45f,1};
            g.quad(0,{r.x-55,660,r.w+110,235},{0,0,1,1},{hue.r,hue.g,hue.b,.13f+glow*.12f},5);
            // Cabinet drawn in code (no image file): body, board marquee, compatibility line, screen, panel and base.
            float shade=soon?.45f:i==0?1.f:.71f;shade+=glow*.17f;cabinet(i,r,hue,shade);
            const Rect screen=cabinetScreen(r);g.fill(screen,{.012f,.018f,.03f,1});g.quad(0,screen,{0,0,1,1},{.5f,.7f,1,1},4);
            center(ready(i)?L"READY TO PLAY":missing(i),screen.x+screen.w/2,screen.y+screen.h/2-8,9,ready(i)?gold:muted,1.4f);
            if(glow>.01f){g.line(r.x+20,r.y+636,r.x+r.w-15,r.y+636,2,{hue.r,hue.g,hue.b,glow*.8f});}
            if(!settings&&!details){controls.push_back({i+1,{r.x,r.y+15,r.w,625},!soon&&!backend.running()});if(chosen==i)g.line(r.x+20,r.y+636,r.x+r.w-15,r.y+636,3,gold);quickRow(i);}
        }
        if(!deterministic&&!launcher.reducedMotion){float fade=1-t/.65f;if(fade>0&&!receivedInput)g.fill({0,headerBottom,width,footerTop-headerBottom},{0,0,0,std::clamp(fade,0.f,1.f)});}
        // Selected game, its edition and Play.
        const Rect bar{contentLeft,884,contentRight()-contentLeft,62};g.rounded(bar,10,{.03f,.03f,.04f,.92f});g.rounded(bar,10,panelEdge,1);
        const int about=isQuick(hover)?hover:isQuick(drawnFocus)?drawnFocus:-1;
        const std::wstring line=about>=0?quickText(about):hover>supportedGames&&hover<=gameCount?soonText(hover-1):notice;
        if(chosen<0&&line.empty())g.text(L"Select a cabinet, then press PLAY. Its switch picks the edition; GAME opens its settings.",bar.x+20,bar.y+22,15,muted,.1f);
        else if(chosen>=0){
            g.text(std::wstring(compatibleGames[size_t(chosen)].title)+L"  /  ",bar.x+20,bar.y+10,18,white,.3f);
            g.text(chosen==2?mk3Edition():backend.config.remastered?L"REMASTERED":L"ORIGINAL ARCADE",bar.x+28+g.textWidth(std::wstring(compatibleGames[size_t(chosen)].title)+L"  /  ",18,.3f),bar.y+12,15,gold,.8f);
            control(20,rightAligned({1256,888,244,52}),backend.running()?L"RUNNING":gameSelected()?L"PLAY":L"UNAVAILABLE",gameSelected(),true,20);
        }
        if(!line.empty())g.text(fit(line,13,bar.w-320),bar.x+20,chosen<0?bar.y+22:bar.y+38,13,gold,.1f);
    }
    // ---- Settings pages (F5..F7): a game's five sections and the launcher's three ----
    enum RowKind {rowHeader,rowCycle,rowList,rowSegments,rowToggle,rowSlider,rowButton};
    // One row of a section and its control: ‹ value › (cycle; a list opens on Enter or a click), segments, an on/off switch,
    // a bar (low..high by step) or a button. rows() builds a section once for drawing, hit-testing, focus and keys.
    struct Row{
        int id;std::wstring title,text;RowKind kind;std::vector<std::wstring> options;int value;bool enabled;int low,high,step;float y=0;
        Row(int i=0,std::wstring t={},std::wstring d={},RowKind k=rowHeader,std::vector<std::wstring> o={},int v=0,bool e=true,int lo=0,int hi=100,int st=5)
            :id(i),title(std::move(t)),text(std::move(d)),kind(k),options(std::move(o)),value(v),enabled(e),low(lo),high(hi),step(st){}
    };
    static constexpr int partBase=10000;
    static int part(int id,int k){return partBase+id*32+k;}   // of a row's control: k<29 an option, 29 opens the list, 30 previous, 31 next
    static std::vector<std::wstring> onOff(const wchar_t* on=L"ON",const wchar_t* off=L"OFF"){return {off,on};}
    static std::vector<int> withValue(std::vector<int> steps,int value){if(std::find(steps.begin(),steps.end(),value)==steps.end()){steps.push_back(value);std::sort(steps.begin(),steps.end());}return steps;}
    static int indexOf(const std::vector<int>& list,int value){return int(std::find(list.begin(),list.end(),value)-list.begin());}
    static std::vector<std::wstring> nits(const std::vector<int>& list){std::vector<std::wstring> s;for(int n:list)s.push_back(n?std::to_wstring(n)+L" NITS":std::wstring(L"AUTO"));return s;}
    static std::vector<int> crtIds(){std::vector<int> ids;for(int i=0;i<int(mk5video::presets.size());++i)if(mk5video::offered(i))ids.push_back(i);return ids;}
    std::vector<int> paperSteps()const{return withValue({0,80,120,160,200,240,280,320,400,480},video().hdrPaper);}
    std::vector<int> peakSteps()const{return withValue({0,400,600,800,1000,1500,2000,4000},video().hdrPeak);}
    std::vector<int> fpsSteps()const{return withValue({30,60,120,240},draftLauncher.fps);}
    static std::wstring shown(const Row& r){
        if(r.kind==rowSlider)return std::to_wstring(r.value)+L"%";
        if(r.kind==rowCycle||r.kind==rowButton)return r.options.empty()?std::wstring():r.options[0];
        return r.value>=0&&r.value<int(r.options.size())?r.options[size_t(r.value)]:std::wstring(L"-");
    }
    std::wstring sectionName(int tab=-1)const{return std::array<std::wstring,tabCount>{L"PICTURE",L"DISPLAY & HDR",L"AUDIO",L"ARCADE",artTitle(),L"GENERAL",L"CONTROLS",L"SUPPORT"}[size_t(tab<0?category:tab)];}
    Row profileRow()const{Row r{videoProfile,L"PROFILE",L"",rowSegments,{L"ORIGINAL ARCADE",L"REMASTERED"},videoRemastered,true};r.y=154;return r;}
    std::vector<Row> rows()const{
        std::vector<Row> r;const auto& v=video();
        if(category==0){
            r.push_back({videoScale,L"IMAGE SCALE",L"Integer uses the largest factor that fits.",rowList,{L"FIT 4:3",L"INTEGER / AUTO",L"INTEGER / 2X",L"INTEGER / 3X",L"INTEGER / 4X",L"INTEGER LINES 4:3"},v.scaleMode,true});
            std::vector<std::wstring> filters{L"SHARP PIXELS",L"BILINEAR",L"SHARP BILINEAR",L"BICUBIC"};
            r.push_back({201,L"UPSCALING FILTER",L"How the image is sampled to the output resolution.",rowList,filters,v.filter,true});
            const auto crt=crtIds();std::vector<std::wstring> crtText;for(int id:crt)crtText.push_back(mk5video::presets[size_t(id)].label);
            r.push_back({200,L"CRT AND SCANLINES",L"Beam, mask and lines of an arcade monitor.",rowList,crtText,indexOf(crt,v.scanlines),true});
            r.push_back({207,L"COLORS",L"ARCADE: the arcade monitor's curve and wider colour.",rowSegments,{L"ORIGINAL",L"ARCADE",L"WARM"},v.color,true});
            r.push_back({208,L"BRIGHTNESS",L"100% is the original output gain.",rowSlider,{},v.brightness,true,80,120,10});
            r.push_back({0,L"ADVANCED FILTERS"});
            r.push_back({255,L"SCALEFX",L"Edge reconstruction at 3x.",rowToggle,onOff(),v.scalefx,true});
            r.push_back({256,L"SCALEFX STRENGTH",L"How much of the reconstructed edges is shown.",rowSlider,{},v.scalefxAmount,scaleFxActive()});
            r.push_back({videoCas,L"CAS SHARPENING",L"Brings out detail in the game image.",rowSlider,{},v.cas,true});
            r.push_back({videoSmaa,L"SMAA 1X",L"Smooths diagonals and high-contrast edges.",rowToggle,onOff(),v.smaa,true});
            r.push_back({videoBilateral,L"BILATERAL FILTER",L"Smooths nearby colors, sprites included.",rowSlider,{},v.bilateral,true});
        }else if(category==1){
            std::vector<std::wstring> sync{L"V-SYNC",L"VRR",L"IMMEDIATE"};
            // A screen at 60 Hz or so cannot show the arcade's 54.7 frames evenly unless it follows the game (VRR).
            DEVMODEW screen{};screen.dmSize=sizeof(screen);
            const unsigned hz=EnumDisplaySettingsW(nullptr,ENUM_CURRENT_SETTINGS,&screen)&&screen.dmDisplayFrequency>1?unsigned(screen.dmDisplayFrequency):0;
            r.push_back({250,L"GAME SYNC",hz&&hz<=75?L"Screen at "+std::to_wstring(hz)+L" Hz: turn G-Sync / FreeSync on, or the game judders ~"
                                                     +std::to_wstring(std::max(1,int(std::lround(std::fabs(double(hz)-54.71)))))+L" times a second."
                                                   :L"VRR needs G-Sync / FreeSync on in the monitor and driver.",rowSegments,sync,v.sync,true});
            r.push_back({251,L"HIGH REFRESH",L"Shows the original frames again at the desktop rate.",rowToggle,onOff(),v.highRefresh,true});
            if(widescreenAvailable())r.push_back({209,L"SCREEN",L"Widescreen: the arena beyond 4:3, no TV frame. STRETCH fills any screen.",rowSegments,{L"TV FRAME",L"4:3",L"WIDE",L"STRETCH"},v.widescreen?(v.fill?3:2):v.bezel?0:1,true});
            else r.push_back({209,L"TV FRAME",L"Metal speaker panels with red neon around the game. Your own: custom_bezel/<game>/bezel.png.",rowToggle,onOff(),v.bezel,true});
            if(videoRemastered)r.push_back({videoArenas,L"ARENAS",L"Change the scenery only. Fighters and screen shape stay the same.",rowSegments,{L"ARCADE",L"REMASTERED"},v.paintedStages&&v.darkStages,true});
            r.push_back({videoFullscreen,L"GAME FULLSCREEN",L"Window mode when this edition starts.",rowToggle,onOff(L"ON",L"WINDOW"),v.fullscreen,true});
            r.push_back({0,L"HDR"});
            r.push_back({hdrMode,L"HDR",L"HDR10 when Windows HDR is on for this monitor; SDR otherwise.",rowToggle,onOff(L"AUTO"),v.hdr,true});
            const auto paper=paperSteps(),peak=peakSteps();
            r.push_back({hdrPaper,L"PAPER WHITE",L"Brightness of the game's white. Auto follows Windows.",rowList,nits(paper),indexOf(paper,v.hdrPaper),v.hdr!=0});
            r.push_back({hdrPeak,L"PEAK BRIGHTNESS",L"Brightest level of the highlights. Auto reads the monitor.",rowList,nits(peak),indexOf(peak,v.hdrPeak),v.hdr!=0});
            r.push_back({hdrHighlights,L"HDR HIGHLIGHTS",videoRemastered?L"Expands bright colors toward the peak; dark and mid tones stay.":L"Remastered profile only. The Original keeps the SDR image.",
                         rowSlider,{},v.hdrHighlights,v.hdr&&videoRemastered});
        }else if(category==2){
            r.push_back({270,L"GAME VOLUME",L"Software volume of this game's music, voices and effects.",rowSlider,{},draft.gameVolume,true});
            r.push_back({205,L"AUDIO QUEUE",L"Balanced: 60 ms, longer after an audio dropout. Safe: 140 ms.",rowSegments,{L"BALANCED",L"SAFE / 140 ms"},draft.audioLatency-1,true});
        }else if(category==3){
            const bool ready=backend.adjustmentsAvailable(),dips=backend.dipSwitchesAvailable();const auto effective=effectiveAdjustments();auto priced=effective;priced.freePlay=false;
            r.push_back({260,L"COMPUTER DIFFICULTY",L"The arcade's native AI level.",rowCycle,{std::array<const wchar_t*,5>{L"VERY EASY",L"EASY",L"MEDIUM",L"HARD",L"VERY HARD"}[size_t(std::clamp(draftAdjustments.difficulty,1,5)-1)]},0,ready});
            r.push_back({261,L"COINAGE",L"Preset / credits to start / continue. Original bonuses and minimums.",rowCycle,{backend.coinageLabel(priced)},0,ready});
            r.push_back({262,L"FREE PLAY",L"Start without coins through the game's own setting.",rowToggle,onOff(),effective.freePlay,ready});
            r.push_back({263,L"BLOOD",L"The cabinet's original blood DIP switch.",rowToggle,onOff(),draft.blood,dips});
            r.push_back({264,L"VIOLENCE",L"The cabinet's original violence DIP switch.",rowToggle,onOff(),draft.violence,dips});
            r.push_back({271,L"RESET HIGH SCORES",L"Resets the records through the original routine; keeps the adjustments.",rowButton,{L"RESET RANKING"},0,backend.rankingAvailable()});
        }else if(category==4){
            r.push_back({fightersControl,L"FIGHTERS AT 8X",backend.fighterShelf(selected).locked?L"Released when the files and this game's poses below are ready.":L"Remastered: the fighters from 8x pictures. Not the scenery.",
                         rowToggle,onOff(L"ON"),draft.video(true).fighters8x&&!backend.fighterShelf(selected).locked,!backend.fighterShelf(selected).locked});
            const bool prepared=backend.artReady()&&!backend.art().active;   // with its files in place the row says so, not PREPARE again
            r.push_back({artControl,prepared?artTitle()+L" FILES":L"PREPARE "+artTitle(),artLine(),rowButton,{backend.art().active?L"CANCEL":prepared?L"CHECK":L"PREPARE"},0,artPreparable()||backend.art().active});
        }else if(category==launcherTab){
            const auto& l=draftLauncher;const auto fps=fpsSteps();std::vector<std::wstring> fpsText;for(int n:fps)fpsText.push_back(std::to_wstring(n)+L" FPS");
            r.push_back({206,L"LAUNCHER WINDOW",L"How the launcher opens. Esc: window  /  F11: fullscreen.",rowSegments,{L"WINDOW",L"FULLSCREEN",L"STRETCHED"},!l.fullscreen?0:l.stretch?2:1,true});
            r.push_back({202,L"FRAME RATE LIMIT",L"While something moves. Standing still, unfocused or with a game open: 2 FPS. Minimized: none.",rowList,fpsText,indexOf(fps,l.fps),true});
            r.push_back({203,L"V-SYNC",L"Syncs the launcher with the monitor.",rowToggle,onOff(),l.vsync,true});
            r.push_back({204,L"REDUCE MOTION",L"Turns off the cabinets' lift and the opening fade.",rowToggle,onOff(),l.reducedMotion,true});
            r.push_back({0,L"MENU MUSIC"});
            r.push_back({menuVolume,L"MUSIC VOLUME",menuMusic?L"Only the launcher track (custom_audio/launcher/menu.wav).":L"NO TRACK: put a WAV of yours at custom_audio/launcher/menu.wav, then reopen.",rowSlider,{},l.musicVolume,true});
            r.push_back({menuMute,L"MUTE MUSIC",L"Keeps the volume for when you turn it back on.",rowToggle,onOff(),l.musicMuted,true});
        }else if(category==controlsTab){
            r.push_back({socdControl,L"OPPOSITE DIRECTIONS (SOCD)",L"An arcade lever cannot hold both: neutral is the original.",rowSegments,{L"NEUTRAL",L"LAST INPUT WINS"},draftControls.socd,true});
            r.push_back({runAheadControl,L"RUN-AHEAD",L"Shows the next frame: one frame less input lag. Off is the arcade.",rowToggle,onOff(L"1 FRAME"),draftControls.runAhead,true});
            r.push_back({394,L"SAVE STATE ON EXIT",L"Save automatically when you quit with ESC. Load with F7.",rowToggle,onOff(),draft.saveOnExit,true});
            r.push_back({trainingControl,L"TRAINING MODE",L"Shows each player's inputs and the game's hit boxes over the image.",rowToggle,onOff(),draftControls.training,true});
        }else r.push_back({230,L"LOGS",L"Opens the collection's logs folder: the launcher, the setup and every game.",rowButton,{L"OPEN LOGS"},0,true});
        // What the game's picture leaves without effect: said on its row, the value kept for where it acts.
        for(auto& row:r){
            if(videoRemastered&&(row.id==201||row.id==255||row.id==256||row.id==videoCas||row.id==videoSmaa||row.id==videoBilateral))
                row.text=L"ORIGINAL ARCADE only: here the art is already 4x / 8x.";
            else if(row.id==videoScale&&widescreenAvailable()&&v.widescreen){row.text=L"4:3 only: SCREEN is on WIDE or STRETCH, which fills the height.";row.enabled=false;}
            else if(row.id==209&&widescreenAvailable()&&v.widescreen&&v.fill&&v.scanlines==mk5video::phosphor_index)row.text=L"CRT / PHOSPHOR keeps its whole lines and its border: STRETCH waits for another CRT.";
        }
        // What the SDL game window does not draw yet (mk5_window_sdl.cpp): the sync modes (VRR), and HDR off macOS; on macOS
        // HDR is EDR, whose paper white and peak are the system's (the values here stay for Windows).
        if(!windowsGameWindow&&category<=1)for(auto& row:r){
            const bool hdrRow=row.id==hdrMode||row.id==hdrPaper||row.id==hdrPeak||row.id==hdrHighlights;
            if(row.id==250)row.text=L"WINDOWS ONLY FOR NOW: the macOS and Linux game window has V-Sync alone.";
            else if(hdrRow&&!hdrGameWindow)row.text=L"WINDOWS AND MACOS ONLY FOR NOW: the Linux game window does not draw it yet.";
            else if(row.id==hdrMode)row.text=L"HDR (EDR) when macOS High Dynamic Range is on for this display; SDR otherwise.";
            else if(row.id==hdrPaper)row.text=L"MACOS: the system's SDR white (its brightness). This value is for Windows.";
            else if(row.id==hdrPeak)row.text=L"MACOS: the display's HDR headroom now. This value is for Windows.";
        }
        float y=category==controlsTab?630.f:264.f;for(auto& row:r){row.y=y;y+=row.kind==rowHeader?40.f:58.f;}
        return r;
    }
    bool rowOf(int id,Row& out)const{
        if(id==videoProfile&&editingGame&&category<2){out=profileRow();return true;}
        for(auto& r:rows())if(r.id==id&&r.kind!=rowHeader){out=r;return true;}
        return false;
    }
    // Writes one value into the draft (game, launcher or controls); commit() saves it.
    void set(int id,int n){
        auto& v=video();auto& l=draftLauncher;
        switch(id){
        case videoProfile:videoRemastered=n!=0;pressed=-1;return;   // only which profile the page edits (PLAY starts the cabinet switch's edition); ends a drag
        case videoScale:v.scaleMode=n;break;
        case 201:v.filter=n;break;
        case 200:v.scanlines=crtIds()[size_t(n)];break;
        case 207:v.color=n;break;
        case 208:v.brightness=n;break;
        case 255:v.scalefx=n!=0;break;
        case 256:v.scalefxAmount=n;break;
        case videoCas:v.cas=n;break;
        case videoSmaa:v.smaa=n!=0;break;
        case videoBilateral:v.bilateral=n;break;
        case 250:v.sync=n;break;
        case 251:v.highRefresh=n!=0;break;
        case 209:if(widescreenAvailable()){v.bezel=n==0;v.widescreen=n>=2;v.fill=n==3;}else v.bezel=n!=0;break;
        case videoArenas:v.paintedStages=n!=0;if(v.paintedStages&&!v.darkStages)v.darkStages=VideoConfig{}.darkStages;break;
        case videoFullscreen:v.fullscreen=n!=0;break;
        case hdrMode:v.hdr=n;break;
        case hdrPaper:v.hdrPaper=paperSteps()[size_t(n)];break;
        case hdrPeak:v.hdrPeak=peakSteps()[size_t(n)];break;
        case hdrHighlights:v.hdrHighlights=n;break;
        case 270:draft.gameVolume=n;break;
        case 205:draft.audioLatency=n+1;break;
        case fightersControl:draft.video(true).fighters8x=n!=0;break;
        case 206:l.fullscreen=n>0;l.stretch=n==2;break;
        case 202:l.fps=fpsSteps()[size_t(n)];break;
        case 203:l.vsync=n!=0;break;
        case 204:l.reducedMotion=n!=0;break;
        case menuVolume:l.musicVolume=n;break;
        case menuMute:l.musicMuted=n!=0;break;
        case socdControl:draftControls.socd=n;break;
        case runAheadControl:draftControls.runAhead=n;break;
        case trainingControl:draftControls.training=n;break;
        case 394:draft.saveOnExit=n!=0;break;
        default:break;
        }
    }
    // Left / right, ‹ › and a click: the next value; ARCADE goes through changeAdjustment (coinage source, free play).
    void step(int id,int by){
        Row r{};if(!rowOf(id,r)||!r.enabled||r.kind==rowButton)return;
        if(id>=260&&id<=264)changeAdjustment(id,by);
        else if(r.kind==rowSlider)set(id,std::clamp(r.value+by*r.step,r.low,r.high));
        else if(!r.options.empty()&&r.kind!=rowCycle){const int n=int(r.options.size());set(id,((r.value+by)%n+n)%n);}
        else return;
        if(id!=videoProfile)commit(id);
    }
    void choose(int id,int k){   // a segment or a list item
        Row r{};if(!rowOf(id,r)||!r.enabled||k>=int(r.options.size())||(r.kind!=rowSegments&&r.kind!=rowList))return;
        listOpen=-1;set(id,k);if(id!=videoProfile)commit(id);
    }
    // Every change is saved at once (D3): the game's profile (ARCADE also writes the operator's CMOS), the launcher's
    // preferences or the controls of every game. A failed save puts back what is saved, so the page shows the truth.
    void commit(int id,std::wstring what={}){
        bool saved=true;
        if(category==controlsTab){saved=backend.saveControls(draftControls);if(!saved)draftControls=backend.loadControls();
            if(id==394){backend.config=draft;saved=backend.save()&&backend.saveSaveOnExitAll(draft.saveOnExit)&&saved;draft=backend.config;}}
        else if(category>=launcherTab){saved=backend.saveLauncherPreferences(draftLauncher);if(saved){launcher=draftLauncher;borderless(launcher.fullscreen);stretched();}else draftLauncher=launcher;}
        else if(editingGame){
            const auto before=backend.config;
            if(category==3)saved=backend.saveAll(draft,draftAdjustments);else{backend.config=draft;saved=backend.save();}
            if(!saved)backend.config=before;
            draft=backend.config;draftAdjustments=backend.adjustments;refreshCabinets();
        }else return;
        Row r{};if(what.empty()&&rowOf(id,r))what=r.title+L"  "+shown(r);
        notice=saved?L"Saved  /  "+what:category==controlsTab?std::wstring(L"Could not save the controls."):category>=launcherTab?std::wstring(L"Could not save the launcher preferences."):backend.status();
        eventLog(backend.root(),saved?"settings-saved "+std::to_string(category)+" "+std::to_string(id):std::string("settings-save-error"));
    }
    void confirm(){   // CONFIRM: RESET RANKING, or RESTORE DEFAULTS of the open section (in the open profile)
        const int what=pending;pending=0;focus=0;
        if(what==271){backend.resetHighScores();notice=backend.status();return;}
        auto& v=video();const VideoConfig d{};const Config c{};   // every edition of the three games restores the raw image
        if(category==0){v.scaleMode=d.scaleMode;v.filter=d.filter;v.scanlines=d.scanlines;v.color=d.color;v.brightness=d.brightness;v.scalefx=d.scalefx;v.scalefxAmount=d.scalefxAmount;v.cas=d.cas;v.smaa=d.smaa;v.bilateral=d.bilateral;}
        if(category==1){v.sync=d.sync;v.highRefresh=d.highRefresh;v.bezel=d.bezel;v.widescreen=d.widescreen;v.fill=d.fill;v.fullscreen=d.fullscreen;v.hdr=d.hdr;v.hdrPaper=d.hdrPaper;v.hdrPeak=d.hdrPeak;v.hdrHighlights=d.hdrHighlights;
            if(videoRemastered)set(videoArenas,d.paintedStages);}
        if(category==2){draft.gameVolume=c.gameVolume;draft.audioLatency=c.audioLatency;}
        if(category==3){if(backend.adjustmentsAvailable())draftAdjustments={};draft.blood=c.blood;draft.violence=c.violence;draft.cmosCoinage=c.cmosCoinage;}
        if(category==4)draft.video(true).fighters8x=false;
        if(category==launcherTab)draftLauncher={};
        if(category==controlsTab){draftControls={};capture=-1;}
        commit(0,sectionName()+L" defaults restored");
    }
    // Geometry of the settings pages (base layout 1536 wide; the value column follows the right edge).
    float valueRight()const{return contentRight()-26;}
    static Rect tabBox(int k){return {252,264+float(k)*58,236,50};}
    Rect restoreBox()const{return {valueRight()-248,894,248,42};}
    Rect confirmBox(bool cancel)const{return {valueRight()-248-(cancel?130.f:260.f),894,120,42};}
    Rect valueBox(const Row& r)const{
        const float right=valueRight();
        if(r.kind==rowToggle)return {right-150,r.y+7,150,42};
        if(r.kind==rowSlider)return {right-330,r.y+7,266,42};
        return {right-330,r.y+7,330,42};
    }
    Rect partBox(const Row& r,int k)const{
        const Rect b=valueBox(r);
        if(r.kind==rowSegments){const float w=b.w/float(r.options.size());return {b.x+w*float(k),b.y,w,b.h};}
        if(k==30)return {b.x,b.y,48,b.h};
        if(k==31)return {b.x+b.w-48,b.y,48,b.h};
        if(k==29)return {b.x+48,b.y,b.w-96,b.h};
        const float n=float(r.options.size()),top=b.y+b.h+2+n*38>950?b.y-2-n*38:b.y+b.h+2;   // the open list: below, or above near the bottom
        return {b.x,top+float(k)*38,b.w,38};
    }
    void settingsControls(){
        const int first=editingGame?0:launcherTab,count=editingGame?gameTabs:tabCount-launcherTab;
        for(int k=0;k<count;++k)controls.push_back({220+first+k,tabBox(k),true});
        if(editingGame){controls.push_back({212,{256,166,44,44},true});if(category<2)for(int k=0;k<2;++k)controls.push_back({part(videoProfile,k),partBox(profileRow(),k),true});}
        if(category==controlsTab)for(int id:controlCells())controls.push_back({id,cellBox(id),true});
        Row open{};
        for(const auto& r:rows()){
            if(r.kind==rowHeader)continue;
            if(r.kind==rowSegments)for(int k=0;k<int(r.options.size());++k)controls.push_back({part(r.id,k),partBox(r,k),r.enabled});
            else if(r.kind==rowCycle||r.kind==rowList){controls.push_back({part(r.id,30),partBox(r,30),r.enabled});controls.push_back({part(r.id,31),partBox(r,31),r.enabled});
                controls.push_back({r.kind==rowList?part(r.id,29):r.id,partBox(r,29),r.enabled});}
            else controls.push_back({r.id,valueBox(r),r.enabled});
            if(r.id==listOpen)open=r;
        }
        if(category==4&&fightersHoldable())controls.push_back({fightersHoldControl,fightersHoldBox(),true});
        if(category!=supportTab)controls.push_back({211,restoreBox(),true});
        if(pending){controls.push_back({272,confirmBox(false),true});controls.push_back({273,confirmBox(true),true});}
        if(open.id)for(int k=0;k<int(open.options.size());++k)controls.push_back({part(open.id,k),partBox(open,k),true});   // last: over the rows under it
    }
    void chevron(float x,float y,bool right,Color c){const float d=right?-4.f:4.f;graphics->line(x+d,y-5,x,y,1.8f,c);graphics->line(x,y,x+d,y+5,1.8f,c);}
    void valueFace(const Row& r){
        auto& g=*graphics;const Rect b=valueBox(r);const bool focused=drawnFocus==r.id,lit=r.enabled;const float right=valueRight();
        if(r.kind==rowButton){face(r.id,b,shown(r),lit,false,13);if(focused)g.rounded(b,7,gold,2);return;}
        if(r.kind==rowToggle){
            const bool on=r.value!=0;const Rect pill{b.x+b.w-64,b.y+8,64,26};
            g.rounded(pill,13,on&&lit?Color{.62f,.05f,.06f,1}:Color{.16f,.155f,.17f,1});
            if(focused||(hover==r.id&&lit))g.rounded(pill,13,focused?gold:redHot,focused?2.f:1.2f);
            g.rounded({on?pill.x+42:pill.x+4,pill.y+4,18,18},9,lit?(on?white:Color{.45f,.45f,.48f,1}):muted);
            const auto label=shown(r);g.text(label,pill.x-14-g.textWidth(label,12,1),b.y+14,12,on&&lit?white:muted,1);
            return;
        }
        if(r.kind==rowSlider){
            const float f=std::clamp(float(r.value-r.low)/float(std::max(1,r.high-r.low)),0.f,1.f),mid=b.y+b.h/2;
            g.rounded({b.x,mid-3,b.w,6},3,{.14f,.13f,.15f,1});if(f>0)g.rounded({b.x,mid-3,b.w*f,6},3,lit?red:muted);
            g.rounded({b.x+b.w*f-6,mid-11,12,22},5,lit?(focused||pressed==r.id?gold:white):muted);
            const auto value=shown(r);g.text(value,right-g.textWidth(value,15,.5f),b.y+12,15,lit?gold:muted,.5f);
            return;
        }
        if(r.kind==rowSegments){
            g.rounded(b,7,fieldFill);
            for(int k=0;k<int(r.options.size());++k){
                const Rect s=partBox(r,k);const bool on=k==r.value,over=hover==part(r.id,k)&&lit;
                if(on||over)g.fill({s.x+1,s.y+1,s.w-2,s.h-2},on?Color{.36f,.04f,.05f,1}:Color{.16f,.07f,.08f,1});
                if(on)g.fill({s.x+1,s.y+s.h-4,s.w-2,3},lit?red:muted);
                if(k)g.line(s.x,s.y+1,s.x,s.y+s.h-1,1,panelEdge);
                center(fit(r.options[size_t(k)],12,s.w-12),s.x+s.w/2,s.y+(s.h-13.8f)/2,12,on&&lit?white:muted,1);
            }
            g.rounded(b,7,focused?gold:panelEdge,focused?2.f:1.f);
            return;
        }
        const bool open=listOpen==r.id,over=lit&&(hover==r.id||hover==part(r.id,29)||hover==part(r.id,30)||hover==part(r.id,31));
        g.rounded(b,7,over?Color{.16f,.07f,.08f,1}:Color{.085f,.082f,.092f,1});
        g.rounded(b,7,focused||open?gold:over?redHot:panelEdge,focused||open?2.f:1.f);
        const Color c=lit?white:muted;
        if(open)g.triangle(b.x+18,b.y+18,b.x+28,b.y+18,b.x+23,b.y+25,gold);
        else{chevron(b.x+21,b.y+b.h/2,false,focused?gold:c);chevron(b.x+b.w-21,b.y+b.h/2,true,focused?gold:c);}
        center(fit(shown(r),14,b.w-110),b.x+b.w/2,b.y+(b.h-16.1f)/2,14,c,1);
    }
    void settingsPanel(){
        auto& g=*graphics;const float right=valueRight();const Color line{.13f,.12f,.14f,1},green{.45f,.85f,.55f,1};
        const Rect p{contentLeft+2,138,contentRight()-contentLeft-2,822};g.rounded(p,12,panelFill);g.rounded(p,12,panelEdge,1.2f);
        if(editingGame){
            const auto& game=compatibleGames[size_t(selected)];
            face(212,{256,166,44,44},L"",true,false,14);chevron(276,188,false,white);
            g.text(game.title,320,168,31,white,.6f);
            g.text(L"GAME SETTINGS  /  "+std::wstring(game.marquee),321,215,12,gold,1.5f);
            if(category<2){g.text(L"PROFILE",right-338-g.textWidth(L"PROFILE",11,1.5f)-12,175,11,muted,1.5f);valueFace(profileRow());}
            const std::wstring edition=(selected==2?backend.config.mk3Engine==2:backend.config.remastered)?L"REMASTERED":L"ORIGINAL ARCADE",tail=L"  /  switch on the cabinet";
            const float x=right-g.textWidth(L"Starts in "+edition+tail,12,.2f);
            g.text(L"Starts in ",x,category<2?210.f:180.f,12,muted,.2f);g.text(edition,x+g.textWidth(L"Starts in ",12,.2f),category<2?210.f:180.f,12,gold,.2f);
            g.text(tail,x+g.textWidth(L"Starts in "+edition,12,.2f),category<2?210.f:180.f,12,muted,.2f);
        }else{
            g.text(L"Settings",264,168,31,white,.6f);
            g.text(L"LAUNCHER  /  GAME OPTIONS ARE ON PLAY, UNDER EACH CABINET",265,215,12,gold,1.5f);
        }
        const int first=editingGame?0:launcherTab,count=editingGame?gameTabs:tabCount-launcherTab;
        constexpr std::array<int,tabCount> icons{7,1,9,10,8,5,3,8};
        for(int k=0;k<count;++k){
            const int tab=first+k;const Rect t=tabBox(k);const bool on=category==tab;
            if(on){g.rounded(t,8,{.16f,.03f,.04f,1});g.fill({t.x,t.y+6,3,t.h-12},red);}else if(hover==220+tab)g.rounded(t,8,{.09f,.085f,.095f,1});
            icon(icons[size_t(tab)],t.x+14,t.y+13,on?white:muted);
            const std::wstring tag=tab==4&&draft.video(true).fighters8x&&!backend.fighterShelf(selected).locked?L"ON":tab==controlsTab?L"ALL GAMES":L"";
            g.text(sectionName(tab),t.x+46,t.y+16,14,on?white:Color{.80f,.80f,.84f,1},1.2f);
            if(!tag.empty())g.text(tag,t.x+t.w-14-g.textWidth(tag,9,1),t.y+19,9,gold,1);
        }
        if(category==controlsTab){   // every game: keyboard keys and controller buttons per player; directions are the D-pad, stick or hat
            g.text(L"ACTION",515,270,11,muted,1);
            for(int k=0;k<4;++k)g.text(std::array<const wchar_t*,4>{L"P1 KEYBOARD",L"P1 CONTROLLER",L"P2 KEYBOARD",L"P2 CONTROLLER"}[size_t(k)],700+float(k)*196,270,11,muted,1);
            for(unsigned a=0;a<=mk5controls::Count;++a){
                const float y=290+float(a)*25;g.text(actionName(a),515,y+4,13,white,.4f);
                if(a==mk5controls::Count)g.text(L"BOTH PLAYERS, DURING A FIGHT",700+2*196+10,y+7,11,muted,.6f);
                if(a<mk5controls::HighPunch)for(int player:{0,1})g.text(L"D-PAD / STICK",700+float(player*2+1)*196+10,y+7,11,muted,.6f);
            }
            for(int id:controlCells()){const auto [player,column,action]=cell(id);
                const bool pause=action==mk5controls::Count;const auto& c=draftControls;
                face(id,cellBox(id),capture==id?L"PRESS...":column?padName(pause?mk5controls::pause_pad(c):c.pad[size_t(player)][action]):keyName(pause?mk5controls::pause_key(c):c.keys[size_t(player)][action]),true,capture==id,11);}
        }
        const auto all=rows();
        for(const auto& r:all){
            if(r.kind==rowHeader){g.text(r.title,511,r.y+14,11,gold,1.5f);g.line(511,r.y+39,right,r.y+39,1,line);continue;}
            g.text(r.title,515,r.y+8,16,r.enabled?white:muted,.6f);g.text(fit(r.text,12,valueBox(r).x-540),515,r.y+33,12,muted,.3f);
            g.line(511,r.y+57,right,r.y+57,1,line);
            valueFace(r);
        }
        if(category==4)fightersPanel();
        if(category==1)g.text(L"Arcade: 54.7069 frames per second  /  XInput: "+std::to_wstring(pads.count())+L" connected.",515,867,12,muted,.2f);
        if(category==2){g.text(L"The Windows volume still controls the game output.",515,400,13,muted,.2f);
            // D7: the MK3 Remastered edition has no remastered music; since 26/11/2026 it masters the arcade's own sound in stereo.
            if(selected==2)g.text(L"MK3 REMASTERED",515,430,13,gold,1),g.text(L"Remastered: the arcade's own sound, mastered in stereo.",650,430,13,muted,.2f);}
        if(category==3)g.text(backend.adjustmentsAvailable()?L"Changes apply the next time this game starts.":L"Adjustments unavailable: the game's CMOS and ROM files must be valid; build it again on the Build page.",515,867,12,muted,.2f);
        if(pending){
            g.text(fit(notice,13,confirmBox(false).x-530),515,906,13,gold,.1f);
            face(272,confirmBox(false),L"CONFIRM",true,true,12);face(273,confirmBox(true),L"CANCEL",true,false,12);
        }else{
            const bool ok=notice.empty()||notice.rfind(L"Saved",0)==0;
            if(ok){g.line(517,914,521,919,2,green);g.line(521,919,529,909,2,green);}
            g.text(fit(notice.empty()?std::wstring(L"Changes are saved as you make them"):notice,13,restoreBox().x-560),ok?535.f:515.f,906,13,ok?green:gold,.3f);
        }
        if(category!=supportTab)face(211,restoreBox(),fit(editingGame&&category!=2?L"RESTORE "+std::wstring(category==1?L"DISPLAY":sectionName())+L" DEFAULTS":L"RESTORE DEFAULTS",13,restoreBox().w-24),true,false,13);
        for(const auto& r:all)if(r.id==listOpen){   // the open list, over everything else
            const Rect top=partBox(r,0);const Rect box{top.x,top.y,top.w,float(r.options.size())*38};
            g.rounded(box,7,{.05f,.048f,.056f,1});
            for(int k=0;k<int(r.options.size());++k){
                const Rect s=partBox(r,k);const bool on=k==r.value,lit=k==listFocus||hover==part(r.id,k);
                if(on||lit)g.fill({s.x+1,s.y+1,s.w-2,s.h-2},on?Color{.36f,.04f,.05f,1}:Color{.16f,.07f,.08f,1});
                if(on)g.fill({s.x+1,s.y+1,3,s.h-2},red);
                if(k)g.line(s.x+1,s.y,s.x+s.w-1,s.y,1,panelEdge);
                g.text(r.options[size_t(k)],s.x+18,s.y+11,14,white,1);
                if(on)g.text(L"SELECTED",s.x+s.w-14-g.textWidth(L"SELECTED",10,1),s.y+14,10,muted,1);
            }
            g.rounded(box,7,gold,2);
        }
        settingsControls();
    }
    void draw(float dt,bool deterministic=false){
        const auto a=actions();
        drawnFocus=size_t(focus)<a.size()?a[size_t(focus)]:-1;
        auto& g=*graphics;const float width=layoutWidth();
        controls.clear();g.bezel(settings?video().bezel:backend.config.video().bezel);g.begin();
        g.fill({0,0,width,1024},ink);
        if(!settings&&page==pagePlay)scene(dt,deterministic);
        else{
            g.quad(0,{width*.2f,headerBottom,width,900},{0,0,1,1},{.6f,.04f,.05f,.06f},5);
            if(settings)settingsPanel();
            else{
                if(!requirementsAsked&&!deterministic){requirementsAsked=true;backend.checkRequirements();}
                if(page==pageOverview)drawOverview();else if(page==pageRoms)drawRoms();else if(page==pageBuild)drawBuild();else drawLegal();
                drawButtons();noticeBar();
            }
        }
        titleBar();header();sidebar();footer();
        controls.push_back({12,{width-92,0,44,34},true});controls.push_back({13,{width-46,0,44,34},true});
        if(closing){g.fill({0,headerBottom,width,footerTop-headerBottom},{0,0,0,.65f});center(L"THE GAME IS STILL OPEN: THE LAUNCHER CLOSES WHEN YOU CLOSE IT",width/2,480,22,white,1);}
        if(finishing){   // over everything but the title bar's two buttons
            controls.clear();controls.push_back({12,{width-92,0,44,34},true});controls.push_back({13,{width-46,0,44,34},true});
            g.fill({0,headerBottom,width,footerTop-headerBottom},{0,0,0,.8f});
            center(finishing==1?artTitle()+L" IS STILL BEING BUILT":L"FINISHING "+artTitle()+L", THEN CLOSING",width/2,440,22,white,1);
            center(fightersNote,width/2,490,15,muted,.2f);
            if(finishing==1){control(finishControl,finishBox(false),L"FINISH, THEN CLOSE",true,true,14);control(leaveControl,finishBox(true),L"CLOSE NOW",true,false,14);}
            else center(L"Close again to stop: the poses left are kept for the next time.",width/2,575,15,muted,.2f);
        }
        if(artAsked){   // what PREPARE fetches, in tools/remaster/provide.py's own words, before CONFIRM
            controls.clear();controls.push_back({12,{width-92,0,44,34},true});controls.push_back({13,{width-46,0,44,34},true});
            g.fill({0,headerBottom,width,footerTop-headerBottom},{0,0,0,.88f});
            const auto& a=backend.art();center(L"PREPARE "+artTitle(),width/2,250,22,white,1);
            float y=310;
            if(a.state=="failed")center(fit(backend.failureText(Backend::artJob),15,width-160),width/2,y,15,gold,.2f),center(fit(backend.failureHint(Backend::artJob),13,width-160),width/2,y+30,13,muted,.2f);
            else if(a.lines.empty())center(L"Reading what it needs...",width/2,y,15,muted,.2f);
            for(const auto& line:a.lines){const float indent=line.rfind("  ",0)==0?24.f:0.f;   // whole, never cut
                for(const auto& part:wrap(widen(line),13,width-160-indent)){g.text(part,80+indent,y,13,white,.1f);y+=22;}y+=6;}
            control(artConfirmControl,finishBox(false),L"CONFIRM",artConfirmable(),true,14);control(artCancelControl,finishBox(true),L"CANCEL",true,false,14);
        }
        g.end(launcher.vsync);
    }
#ifdef _WIN32
    static LRESULT CALLBACK procedure(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
        auto* self=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));if(msg==WM_NCCREATE){self=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);self->window=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
        if(!self)return DefWindowProcW(hwnd,msg,wp,lp);
        try{
            switch(msg){
            case WM_CLOSE:self->close();return 0;
            case WM_DESTROY:PostQuitMessage(0);return 0;
            case WM_ERASEBKGND:return 1;
            case WM_PAINT:{PAINTSTRUCT ps{};BeginPaint(hwnd,&ps);EndPaint(hwnd,&ps);return 0;}
            case WM_GETMINMAXINFO:{auto* m=reinterpret_cast<MINMAXINFO*>(lp);m->ptMinTrackSize={768,512};return 0;}
            case WM_ACTIVATEAPP:self->active=wp!=0;self->pressed=-1;self->gamepadButtons=0;self->padReady=false;return 0;
            case WM_CAPTURECHANGED:self->release(self->pressed);self->pressed=-1;return 0;
            case WM_KILLFOCUS:self->release(self->pressed);self->pressed=-1;self->gamepadButtons=0;self->padReady=false;return 0;
            case WM_DPICHANGED:{auto* r=reinterpret_cast<RECT*>(lp);SetWindowPos(hwnd,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);return 0;}
            case WM_NCCALCSIZE:return 0;
            case WM_NCHITTEST:{LRESULT hit=DefWindowProcW(hwnd,msg,wp,lp);if(hit!=HTCLIENT)return hit;POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(hwnd,&pt);if(!self->fullscreen){RECT r{};GetClientRect(hwnd,&r);int b=6;if(pt.x<b)return pt.y<b?HTTOPLEFT:(pt.y>=r.bottom-b?HTBOTTOMLEFT:HTLEFT);if(pt.x>=r.right-b)return pt.y<b?HTTOPRIGHT:(pt.y>=r.bottom-b?HTBOTTOMRIGHT:HTRIGHT);if(pt.y<b)return HTTOP;if(pt.y>=r.bottom-b)return HTBOTTOM;}
                if(self->graphics){float x=0,y=0;self->graphics->mouse(pt,x,y);if(y<headerBottom&&self->hit(x,y)<0)return HTCAPTION;}return HTCLIENT;}
            case WM_MOUSEMOVE:self->move({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;
            case WM_LBUTTONDOWN:self->move({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});self->pressed=self->hit(self->mx,self->my);self->dragSlider();SetCapture(hwnd);return 0;
            case WM_LBUTTONUP:{self->move({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});int action=self->hit(self->mx,self->my),down=self->pressed;self->pressed=-1;ReleaseCapture();if(action==down&&action>=0)self->act(action);else self->release(down);return 0;}
            case WM_KEYDOWN:if(!(lp&(1LL<<30)))self->key(wp);return 0;
            case WM_INPUT:mk5hid::shared().input(lp);break;
            case WM_INPUT_DEVICE_CHANGE:if(wp==GIDC_REMOVAL)mk5hid::shared().removed(reinterpret_cast<HANDLE>(lp));return 0;
            case WM_SYSCOMMAND:if((wp&0xfff0)==SC_KEYMENU)return 0;break;
            }
        }catch(const std::exception& e){self->notice=L"Error: "+widen(e.what());try{eventLog(self->backend.root(),"ui-error "+std::string(e.what()));}catch(...){}}
        return DefWindowProcW(hwnd,msg,wp,lp);
    }
#else
    // The SDL events of the launcher's window, as procedure() handles their Win32 messages on Windows.
    void event(const SDL_Event& e){
        try{
            const auto point=[&](float x,float y){const float d=SDL_GetWindowPixelDensity(posixwin::sdl(window));return POINT{long(x*d),long(y*d)};};
            switch(e.type){
            case SDL_EVENT_QUIT:case SDL_EVENT_WINDOW_CLOSE_REQUESTED:close();break;
            case SDL_EVENT_WINDOW_FOCUS_GAINED:active=true;pressed=-1;gamepadButtons=0;padReady=false;break;
            case SDL_EVENT_WINDOW_FOCUS_LOST:active=false;release(pressed);pressed=-1;gamepadButtons=0;padReady=false;break;
            case SDL_EVENT_MOUSE_MOTION:move(point(e.motion.x,e.motion.y));break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:if(e.button.button!=SDL_BUTTON_LEFT)break;move(point(e.button.x,e.button.y));pressed=hit(mx,my);dragSlider();SDL_CaptureMouse(true);break;
            case SDL_EVENT_MOUSE_BUTTON_UP:{if(e.button.button!=SDL_BUTTON_LEFT)break;move(point(e.button.x,e.button.y));int action=hit(mx,my),down=pressed;pressed=-1;SDL_CaptureMouse(false);if(action==down&&action>=0)act(action);else release(down);break;}
            case SDL_EVENT_KEY_DOWN:if(!e.key.repeat)if(const unsigned vk=mk5sdl::VirtualKey(e.key.scancode))key(WPARAM(vk));break;
            default:break;
            }
        }catch(const std::exception& x){notice=L"Error: "+widen(x.what());try{eventLog(backend.root(),"ui-error "+std::string(x.what()));}catch(...){}}
    }
    // WM_NCHITTEST on Windows: the edges resize the borderless window and the header's empty space drags it.
    static SDL_HitTestResult hitTest(SDL_Window* w,const SDL_Point* at,void* data){
        auto* self=static_cast<App*>(data);const float d=SDL_GetWindowPixelDensity(w);const POINT pt{long(at->x*d),long(at->y*d)};
        if(!self->fullscreen){int cw=0,ch=0;SDL_GetWindowSizeInPixels(w,&cw,&ch);const long b=6;
            if(pt.x<b)return pt.y<b?SDL_HITTEST_RESIZE_TOPLEFT:pt.y>=ch-b?SDL_HITTEST_RESIZE_BOTTOMLEFT:SDL_HITTEST_RESIZE_LEFT;
            if(pt.x>=cw-b)return pt.y<b?SDL_HITTEST_RESIZE_TOPRIGHT:pt.y>=ch-b?SDL_HITTEST_RESIZE_BOTTOMRIGHT:SDL_HITTEST_RESIZE_RIGHT;
            if(pt.y<b)return SDL_HITTEST_RESIZE_TOP;
            if(pt.y>=ch-b)return SDL_HITTEST_RESIZE_BOTTOM;}
        if(self->graphics){float x=0,y=0;self->graphics->mouse(pt,x,y);if(y<headerBottom&&self->hit(x,y)<0)return SDL_HITTEST_DRAGGABLE;}
        return SDL_HITTEST_NORMAL;
    }
#endif
};

// --prepare --roms <folder> [--confirm-roms]: the setup without a window, for other launchers (RecompLauncher). The same queue
// as the ROM Setup and Build pages: every game is verified against the folder, then the games it holds are built. Prints
// "progress <0..1> <text>" lines on stdout. --confirm-roms is the Legal page confirmation, ticked by the player there.
// Exit: 0 built, 1 a build failed (logs/setup-<game>.log), 2 no supported ROM set in the folder, 3 ownership not confirmed,
// 5 Python or the compiler not found, 6 the app is open.
int prepare(const fs::path& root,const std::vector<std::wstring>& args){
    fs::path roms;bool confirm=false;
    for(size_t i=1;i<args.size();++i){if(args[i]==L"--roms"&&i+1<args.size())roms=args[++i];else if(args[i]==L"--confirm-roms")confirm=true;else throw std::runtime_error("unknown prepare argument");}
    if(roms.empty())throw std::runtime_error("--prepare needs --roms <folder>");
    const HANDLE out=GetStdHandle(STD_OUTPUT_HANDLE);std::string last;
    const auto say=[&](double done,const std::wstring& text){
        char number[16];std::snprintf(number,sizeof(number),"%.3f",std::clamp(done,0.,1.));
        const int n=WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),nullptr,0,nullptr,nullptr);std::string utf8(size_t(std::max(n,0)),'\0');
        if(n>0)WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),utf8.data(),n,nullptr,nullptr);
        const auto line=std::string("progress ")+number+" "+utf8+"\n";if(line==last)return;last=line;
        DWORD written=0;if(out&&out!=INVALID_HANDLE_VALUE)WriteFile(out,line.data(),DWORD(line.size()),&written,nullptr);};
    // A failure also goes to stderr as plain text: RecompLauncher shows the step's last words, not its progress lines.
    const auto fail=[&](int code,double done,const std::wstring& text){say(done,text);const HANDLE err=GetStdHandle(STD_ERROR_HANDLE);
        const int n=WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),nullptr,0,nullptr,nullptr);std::string utf8(size_t(std::max(n,0)),'\0');
        if(n>0)WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),utf8.data(),n,nullptr,nullptr);
        utf8+="\n";
        DWORD written=0;
        if(code==2&&out&&out!=INVALID_HANDLE_VALUE){
            const auto line="wrong-input game "+utf8;
            WriteFile(out,line.data(),DWORD(line.size()),&written,nullptr);
        }
        if(err&&err!=INVALID_HANDLE_VALUE)WriteFile(err,utf8.data(),DWORD(utf8.size()),&written,nullptr);
        return code;};
    const HANDLE singleton=CreateMutexW(nullptr,TRUE,L"Local\\TriUnitRecompLauncher");if(!singleton)throw std::runtime_error("launcher mutex");
    const bool open=GetLastError()==ERROR_ALREADY_EXISTS;struct MutexGuard{HANDLE h;bool owned;~MutexGuard(){if(owned)ReleaseMutex(h);CloseHandle(h);}} guard{singleton,!open};
    if(open)return fail(6,0,L"Close the TriUnit Recomp window first, then run the setup again.");
    Backend backend(root);
    if(confirm&&!backend.romsAcknowledged()&&!backend.acknowledgeRoms(true))throw std::runtime_error("ROM ownership confirmation not saved");
    if(!backend.romsAcknowledged())return fail(3,0,L"Confirm that you own the original ROM files.");
    const auto wait=[&](const auto& report){while(backend.setupRunning()){report();Sleep(250);}report();};
    if(!backend.setPrepareComplete(false))return fail(1,0,L"Could not clear the previous setup receipt in generated.");
    say(0,L"Checking Python and the compiler");backend.checkRequirements();wait([]{});
    const auto& r=backend.setupRequirements();
    // One sentence per cause: what was found, what is missing and what to install (issues #9 and #13).
    if(r.python.empty())return fail(5,0,backend.status()==L"Python 3 was not found on PATH."?
#ifdef _WIN32
        L"Python 3.12 or later was not found (python.exe or the py launcher on PATH, or a python.org install). Install it from python.org and run the setup again (README, Requirements).":
#else
        posixwin::pythonSentence:
#endif
        L"The check of Python and the compiler could not run. "+backend.status());
    if(!r.pythonSupported)return fail(5,0,L"Python "+widen(r.python)+L" was found; the setup needs Python 3.12 or later (README, Requirements).");
#ifdef _WIN32
    if(r.compiler.empty())return fail(5,0,L"Python "+widen(r.python)+L" was found, but no MinGW-w64 g++. Install MSYS2 and, in its terminal, run: pacman -S mingw-w64-x86_64-gcc (README, Requirements).");
#else
    if(r.compiler.empty())return fail(5,0,L"Python "+widen(r.python)+L" was found, but "+posixwin::compilerSentence);
#endif
    std::array<fs::path,supportedGames> before;for(int i=0;i<supportedGames;++i)before[size_t(i)]=backend.setupGame(i).folder;
    for(int i=0;i<supportedGames;++i){if(!backend.setRomFolder(i,roms))return fail(2,0,L"This ROM folder can't be used.");backend.queueSetup(i,true);}
    wait([&]{say(.02,L"Checking your ROM files");});
    std::vector<int> found;
    for(int i=0;i<supportedGames;++i){if(backend.setupGame(i).state=="done")found.push_back(i);else if(!before[size_t(i)].empty())backend.setRomFolder(i,before[size_t(i)]);}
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
    if(!backend.setPrepareComplete(true))return fail(1,1,L"Could not save the setup receipt in generated.");
    say(1,L"Ready to play");return 0;
}
}

#ifdef _WIN32
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int){
#else
int launcherMain(){
#endif
    const uint64_t launched=frameTicks();   // start-to-first-frame in the UI log (launcher-ready)
    fs::path root;bool unattended=false;
    try{
        std::vector<wchar_t> filename(32768);DWORD n=GetModuleFileNameW(nullptr,filename.data(),DWORD(filename.size()));if(!n||n>=filename.size())throw std::runtime_error("launcher executable path");root=fs::path(filename.data()).parent_path();
        int count=0;auto raw=CommandLineToArgvW(GetCommandLineW(),&count);if(!raw)throw std::runtime_error("launcher arguments");std::vector<std::wstring> args;for(int i=1;i<count;++i)args.emplace_back(raw[i]);LocalFree(raw);
        fs::path capture;bool captureSettings=false;int captureTab=-1,capturePage=-1,captureGame=-1,play=-1;
        // --ui-capture <png> [overview|roms|build|play|legal] / --settings-capture <png> [general|controls|support] /
        // --game-capture <png> <0|1|2> [picture|display|audio|arcade|art]: one deterministic frame (layout checks); nothing is saved.
        const bool updated=args.size()==1&&args.front()==L"--updated";
        if(updated)args.clear();
        if(!args.empty()){unattended=true;if(args[0]==L"--prepare")return prepare(root,args);
            const bool shot=args[0]==L"--ui-capture"||args[0]==L"--settings-capture",gameShot=args[0]==L"--game-capture";
            if(args[0]==L"--play"){
                if(args.size()==2)for(int k=0;k<supportedGames;++k)if(args[1]==compatibleGames[size_t(k)].setupId)play=k;
                if(play<0)throw std::runtime_error("usage: --play mk1|mk2|mk3");
            }else if((shot&&(args.size()==2||args.size()==3))||(gameShot&&(args.size()==3||args.size()==4))){capture=args[1];captureSettings=args[0]==L"--settings-capture";rejectLinks(capture);
                if(gameShot){for(int k=0;k<supportedGames;++k)if(args[2]==std::to_wstring(k))captureGame=k;if(captureGame<0)throw std::runtime_error("unknown capture game");captureTab=0;}
                const std::array<const wchar_t*,tabCount> tabs{L"picture",L"display",L"audio",L"arcade",L"art",L"general",L"controls",L"support"};
                const std::array<const wchar_t*,5> pages{L"overview",L"roms",L"build",L"play",L"legal"};
                const size_t at=gameShot?3:2;
                if(args.size()>at){const auto& name=args[at];
                    if(gameShot||captureSettings){captureTab=-1;for(int k=gameShot?0:launcherTab;k<(gameShot?gameTabs:tabCount);++k)if(name==tabs[size_t(k)])captureTab=k;if(captureTab<0)throw std::runtime_error("unknown capture section");}
                    else{for(int k=0;k<5;++k)if(name==pages[size_t(k)])capturePage=k;if(capturePage<0)throw std::runtime_error("unknown capture page");}}}
            else throw std::runtime_error("unknown launcher argument");}
        fs::path restart;
        { // Release the single-instance lock and the renderer before starting the new version.
        HANDLE singleton=nullptr;if(capture.empty()){const auto name=launcherMutexName(root);singleton=CreateMutexW(nullptr,TRUE,name.c_str());if(!singleton)throw std::runtime_error("launcher mutex");if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(singleton);if(play>=0)return 6;auto existing=FindWindowW(L"MkArcadeCollection",nullptr);if(existing){ShowWindow(existing,SW_RESTORE);SetForegroundWindow(existing);}return 0;}}
        struct MutexGuard{HANDLE h;~MutexGuard(){if(h){ReleaseMutex(h);CloseHandle(h);}}} mutexGuard{singleton};
        if(play>=0)return playGame(root,play);
#ifdef _WIN32
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(com))throw std::runtime_error("launcher COM");struct ComGuard{~ComGuard(){CoUninitialize();}} comGuard;
        App app(root);WNDCLASSW cls{};cls.lpfnWndProc=App::procedure;cls.hInstance=instance;cls.lpszClassName=L"MkArcadeCollection";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hIcon=LoadIconW(nullptr,IDI_APPLICATION);if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("launcher class");
        RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);int w=capture.empty()?std::min(1382,int(work.right-work.left-60)):1536,h=capture.empty()?std::min(922,int(work.bottom-work.top-60)):1024;
        HWND window=CreateWindowExW(WS_EX_APPWINDOW,cls.lpszClassName,productName,WS_POPUP|WS_THICKFRAME|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_SYSMENU,(work.right-w)/2,(work.bottom-h)/2,w,h,nullptr,nullptr,instance,&app);if(!window)throw std::runtime_error("launcher window");mk5hid::shared().listen(window);
        struct WindowGuard{HWND h;~WindowGuard(){if(IsWindow(h))DestroyWindow(h);}} windowGuard{window};
#else
        SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE,"0");   // closing asks App::close first (a game or the 8x tool may run)
        if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD))throw std::runtime_error("launcher SDL: "+std::string(SDL_GetError()));
        struct SdlGuard{~SdlGuard(){SDL_Quit();}} sdlGuard;
        App app(root);
        SDL_Rect work{};if(!SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(),&work))work={0,0,1442,982};int w=capture.empty()?std::min(1382,int(work.w-60)):1536,h=capture.empty()?std::min(922,int(work.h-60)):1024;
        // A capture is 1536x1024 pixels; the window drawn for the player uses the display's pixel density (HiDPI on macOS).
        SDL_Window* window=SDL_CreateWindow(posixwin::utf8(productName).c_str(),w,h,SDL_WINDOW_BORDERLESS|SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIDDEN|(capture.empty()?SDL_WINDOW_HIGH_PIXEL_DENSITY:0));
        if(!window)throw std::runtime_error("launcher window: "+std::string(SDL_GetError()));
        app.window=window;SDL_SetWindowMinimumSize(window,768,512);SDL_SetWindowHitTest(window,App::hitTest,&app);
        struct WindowGuard{App& app;SDL_Window* h;~WindowGuard(){app.graphics.reset();SDL_DestroyWindow(h);}} windowGuard{app,window};
#endif
        if(updated){app.autoChecked=true;app.notice=L"TriUnit updated. Use Build to rebuild any games marked outdated.";}
        // A GPU reset (TDR) takes the device: build the renderer again, giving the driver a few seconds to come back. Issue #41
        // (GTX 1050): every device loss ended the launcher; Hi-Res Art drawing on the GPU is the likely trigger, not proven.
        const auto renew=[&]{app.graphics.reset();for(int t=0;;++t){try{app.graphics=std::make_unique<Renderer>(window);break;}catch(const DeviceLost&){if(t==9)throw;std::this_thread::sleep_for(std::chrono::milliseconds(500));}}app.stretched();};
        const uint64_t built=frameTicks();renew();const uint64_t rendered=frameTicks();// Art is drawn in code; the launcher reads no image file.
#ifndef _WIN32
        if(!app.graphics->fallback().empty())eventLog(root,"renderer-fallback plain drawing: "+app.graphics->fallback());
#endif
        if(!capture.empty()){
            SetWindowPos(window,nullptr,0,0,1536,1024,SWP_NOZORDER|SWP_NOACTIVATE);if(captureGame>=0){app.selected=app.chosen=captureGame;app.page=pagePlay;app.openGame();if(!app.settings)throw std::runtime_error("game capture: that game is not set up");app.category=captureTab;}else if(captureSettings){app.openSettings();if(captureTab>=0)app.category=captureTab;}app.launcher.reducedMotion=true;app.notice.clear();app.backend.countFighters(true);app.fighters=app.backend.fightersProgress();if(capturePage>=0)app.page=capturePage;app.draw(1,true);eventLog(root,"capture-ready ms="+std::to_string((frameTicks()-launched)/10000)+" app+window="+std::to_string((built-launched)/10000)+" renderer="+std::to_string((rendered-built)/10000));app.graphics->saveCapture(capture);return 0;
        }
#ifdef _WIN32
        eventLog(root,"launcher-start DX12");app.backend.drawFighters();app.borderless(app.launcher.fullscreen);ShowWindow(window,SW_SHOW);UpdateWindow(window);
#else
        eventLog(root,app.graphics->fallback().empty()?"launcher-start SDL_GPU":"launcher-start SDL_Renderer");app.backend.drawFighters();app.borderless(app.launcher.fullscreen);ShowWindow(window,SW_SHOW);UpdateWindow(window);
#endif
        try{
            const auto track=root/L"custom_audio/launcher/menu.wav";rejectLinks(track); // optional user file; silence without it
            app.menuMusic=std::make_unique<MenuMusic>(track);
        }catch(const std::exception& e){eventLog(root,"menu-music unavailable: "+std::string(e.what()));}
        FrameTimer frameTimer;
        mk5timing::Cadence cadence;
        bool quit=false,ready=false;uint64_t last=frameTicks();int gpuResets=0;
        while(!quit){
#ifdef _WIN32
            MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT){quit=true;break;}if(msg.message!=WM_INPUT&&msg.message!=WM_MOUSEMOVE)app.awake();TranslateMessage(&msg);DispatchMessageW(&msg);}if(quit)break;
#else
            SDL_Event event{};while(SDL_PollEvent(&event)){if(event.type!=SDL_EVENT_MOUSE_MOTION)app.awake();app.event(event);}
#endif
            app.poll();if(!IsWindow(window))break;app.pad();
            const bool minimized=IsIconic(window);
            const bool inLauncher=!app.backend.running()&&!app.closing&&!minimized&&GetForegroundWindow()==window;
            const bool fadingMusic=app.menuMusic&&app.menuMusic->update(inLauncher?app.menuMusicLevel():0);
            const auto now=frameTicks();
            if(minimized)cadence.next=0;
            else if(frameDue(cadence,now,app.active&&!app.backend.running()&&now<app.awakeUntil?app.launcher.fps:app.setupBusy?10:2)){   // nothing moves: 10 fps while a build shows progress, else 2
                try{app.draw(std::min(.1f,float(now-last)/ticksPerSecond));}
                catch(const DeviceLost& lost){
                    // Drawing Hi-Res Art in the background is held (PAUSE, kept across sessions) so it does not reset the GPU
                    // again at once; a reset with nothing of ours on the GPU is rebuilt a few times before giving up.
                    const bool art=app.backend.drawingFighters();
                    eventLog(root,"gpu-reset "+std::string(lost.what())+(art?" hi-res-art-held":""));
                    if(art){app.backend.holdFighters(true);app.notice=L"The graphics card reset while "+std::wstring(artName)+L" was drawing: drawing paused. GAME > HI-RES ART > RESUME tries again.";}
                    else if(++gpuResets>3)throw;
                    renew();
                }
                if(!ready){ready=true;eventLog(root,"launcher-ready ms="+std::to_string((frameTicks()-launched)/10000)+" app+window="+std::to_string((built-launched)/10000)+" renderer="+std::to_string((rendered-built)/10000));}
                last=now;
            }
            // Input may wake this wait without forcing another GPU frame.
            const auto after=frameTicks();
            if(!minimized){
                if(cadence.due(after))continue;
                frameTimer.arm(cadence.next-after);
            }
#ifdef _WIN32
            const DWORD delay=fadingMusic||(!minimized&&app.active)?4:(minimized?200:100);
            if(MsgWaitForMultipleObjectsEx(minimized?0:1,&frameTimer.handle,delay,QS_ALLINPUT,MWMO_INPUTAVAILABLE)==WAIT_FAILED)
                throw std::runtime_error("launcher message wait");
#else
            const DWORD delay=fadingMusic||(!minimized&&app.active)?4:(minimized?200:100);
            const uint64_t at=frameTicks(),left=frameTimer.due>at?frameTimer.due-at:0;
            SDL_WaitEventTimeout(nullptr,int(idleWaitMs(minimized,delay,left)));   // an event or the frame deadline
#endif
        }
        eventLog(root,"launcher-close frames="+std::to_string(app.graphics->frames()));
        if(!app.backend.restartRequired())return 0;
        restart=app.backend.verifiedRestartPath();
        }
        if(restart.empty())throw std::runtime_error("Updated launcher failed SHA-256 verification. Check the release files.");
#ifdef _WIN32
        STARTUPINFOW info{};info.cb=sizeof(info);PROCESS_INFORMATION process{};
        std::wstring command=L"\""+restart.wstring()+L"\" --updated";
        if(!CreateProcessW(restart.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,root.c_str(),&info,&process))
            throw std::runtime_error("Update installed. Reopen TriUnit manually.");
        CloseHandle(process.hThread);CloseHandle(process.hProcess);return 0;
#else
        execl(restart.c_str(),restart.c_str(),"--updated",static_cast<char*>(nullptr));
        throw std::runtime_error("Update installed. Reopen TriUnit manually.");
#endif
    }catch(const std::exception& e){try{if(!root.empty())eventLog(root,"fatal "+std::string(e.what()));}catch(...){}if(!unattended)MessageBoxW(nullptr,(L"The launcher could not start.\n\n"+widen(e.what())+L"\n\nKeep the EXE at the project root, next to native, build and roms.").c_str(),productName,MB_OK|MB_ICONERROR);return 4;}
}
#ifndef _WIN32
#ifndef TRIUNIT_LAUNCHER_TESTS   // the tests that include this file have their own main
int main(int argc,char** argv){
    for(int i=0;i<argc;++i)posixwin::commandLine().push_back(posixwin::wide(argv[i],std::strlen(argv[i])));
    return launcherMain();
}
#endif
#endif
