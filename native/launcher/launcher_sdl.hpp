#pragma once
// Linux and macOS (plan 2026-12-14, unit 7): the Win32 window, input and shell subset that launcher_main.cpp calls, written
// over SDL3, so its Windows text stays as it is. HWND is the launcher's one SDL_Window (launcher_posix.hpp); its events
// reach App::event from the launcher's loop, on the main thread.
#include "launcher_posix.hpp"
#include <SDL3/SDL.h>
#include "../include/mk5_sdl_input.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#include <sys/file.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

using WORD=uint16_t;using BYTE=uint8_t;using SHORT=int16_t;using LONG=long;using LONGLONG=long long;using INT_PTR=intptr_t;
using HINSTANCE=void*;using LPCWSTR=const wchar_t*;
#define WINAPI
using namespace mk5sdl::winapi;   // the XINPUT_GAMEPAD_* bits and the VK_* the game maps name
constexpr unsigned VK_TAB=0x09,VK_RETURN=0x0d,VK_ESCAPE=0x1b,VK_SPACE=0x20,VK_PRIOR=0x21,VK_NEXT=0x22,VK_LEFT=0x25,VK_UP=0x26,
 VK_RIGHT=0x27,VK_DOWN=0x28,VK_INSERT=0x2d,VK_DELETE=0x2e,VK_DIVIDE=0x6f,VK_F5=0x74,VK_F7=0x76,VK_F11=0x7a,VK_NUMLOCK=0x90,
 VK_RCONTROL=0xa3,VK_RMENU=0xa5,MAPVK_VK_TO_VSC=0;
constexpr int SW_SHOWNORMAL=1,SW_SHOW=5,SW_MINIMIZE=6,SW_RESTORE=9,IDC_ARROW=0,IDC_HAND=1;
constexpr UINT SWP_NOZORDER=0x4,SWP_NOACTIVATE=0x10,MB_OK=0,MB_ICONERROR=0x10,SND_ASYNC=0x1,SND_NODEFAULT=0x2,SND_MEMORY=0x4;
constexpr DWORD ERROR_ALREADY_EXISTS=183,STD_OUTPUT_HANDLE=DWORD(-11),STD_ERROR_HANDLE=DWORD(-12);
struct RECT{long left,top,right,bottom;};
struct DEVMODEW{DWORD dmSize,dmDisplayFrequency;};
constexpr DWORD ENUM_CURRENT_SETTINGS=DWORD(-1);
struct XINPUT_GAMEPAD{WORD wButtons;BYTE bLeftTrigger,bRightTrigger;SHORT sThumbLX,sThumbLY,sThumbRX,sThumbRY;};
struct XINPUT_STATE{DWORD dwPacketNumber;XINPUT_GAMEPAD Gamepad;};

namespace posixwin {
inline SDL_Window* sdl(HWND h){return static_cast<SDL_Window*>(h);}
inline bool& destroyed(){static bool value=false;return value;}   // DestroyWindow on the launcher's window: the loop ends
inline std::vector<std::wstring>& commandLine(){static std::vector<std::wstring> args;return args;}
inline std::filesystem::path executable(){
#ifdef __APPLE__
 uint32_t size=0;_NSGetExecutablePath(nullptr,&size);std::string path(size,'\0');
 if(_NSGetExecutablePath(path.data(),&size)!=0)throw std::runtime_error("launcher executable path");
 return std::filesystem::canonical(path.c_str());
#else
 return std::filesystem::canonical("/proc/self/exe");
#endif
}
// The texts of this system on the Build page's requirements and in --prepare's answers.
#ifdef __APPLE__
constexpr const wchar_t *systemName=L"macOS (Apple silicon)",*gpuName=L"Metal GPU",*compilerName=L"Apple clang 17.0.0",
 *compilerMissing=L"not found (xcode-select --install)",
 *compilerSentence=L"no C++ compiler. In a terminal, run: xcode-select --install (README, Requirements).";
#else
constexpr const wchar_t *systemName=L"Linux (x86-64)",*gpuName=L"Vulkan GPU",*compilerName=L"g++ 13.3.0",
 *compilerMissing=L"not found (sudo apt install g++)",
 *compilerSentence=L"no g++. Install it with your system's packages, for example: sudo apt install g++ (README, Requirements).";
#endif
constexpr const wchar_t* pythonSentence=L"Python 3.12 or later was not found on PATH (python3). Install it and run the setup again (README, Requirements).";
}

// Window.
inline BOOL ShowWindow(HWND h,int command){
 if(!h)return FALSE;
 if(command==SW_MINIMIZE)SDL_MinimizeWindow(posixwin::sdl(h));else if(command==SW_RESTORE)SDL_RestoreWindow(posixwin::sdl(h));else SDL_ShowWindow(posixwin::sdl(h));
 return TRUE;
}
inline BOOL DestroyWindow(HWND h){if(!h)return FALSE;SDL_HideWindow(posixwin::sdl(h));posixwin::destroyed()=true;return TRUE;}
inline BOOL IsWindow(HWND h){return h&&!posixwin::destroyed();}
inline BOOL IsIconic(HWND h){return h&&(SDL_GetWindowFlags(posixwin::sdl(h))&SDL_WINDOW_MINIMIZED);}
inline HWND GetForegroundWindow(){return SDL_GetKeyboardFocus();}
inline BOOL SetForegroundWindow(HWND h){return h&&SDL_RaiseWindow(posixwin::sdl(h));}
inline BOOL UpdateWindow(HWND){return TRUE;}
inline HWND FindWindowW(const wchar_t*,const wchar_t*){return nullptr;}
inline BOOL SetWindowPos(HWND h,HWND,int,int,int width,int height,UINT){   // the capture's size; position stays the system's
 return h&&SDL_SetWindowSize(posixwin::sdl(h),width,height)&&SDL_SyncWindow(posixwin::sdl(h));
}
inline SDL_Cursor* LoadCursorW(HINSTANCE,int id){
 static std::array<SDL_Cursor*,2> cursors{};auto& c=cursors[size_t(id)];
 if(!c)c=SDL_CreateSystemCursor(id==IDC_HAND?SDL_SYSTEM_CURSOR_POINTER:SDL_SYSTEM_CURSOR_DEFAULT);
 return c;
}
inline void SetCursor(SDL_Cursor* c){if(c)SDL_SetCursor(c);}
inline int MessageBoxW(HWND,const wchar_t* text,const wchar_t* caption,UINT){
 return SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,posixwin::utf8(caption).c_str(),posixwin::utf8(text).c_str(),nullptr)?1:0;
}
// Keyboard names of the CONTROLS tab: the SDL scancode that gives this virtual key (mk5sdl::VirtualKey).
// The refresh rate of the main display (the GAME SYNC hint), 0 when unknown.
inline BOOL EnumDisplaySettingsW(const wchar_t*,DWORD,DEVMODEW* mode){
 const SDL_DisplayMode* m=SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());if(!m)return FALSE;
 mode->dmDisplayFrequency=DWORD(std::lround(m->refresh_rate));return TRUE;
}
inline UINT MapVirtualKeyW(UINT vk,UINT){return vk;}
inline int GetKeyNameTextW(LONG key,wchar_t* name,int room){
 const unsigned vk=unsigned(key>>16)&0xff;
 for(int s=0;s<SDL_SCANCODE_COUNT;++s)if(mk5sdl::VirtualKey(SDL_Scancode(s))==vk){
  const char* text=SDL_GetScancodeName(SDL_Scancode(s));const auto w=posixwin::wide(text,strlen(text));
  if(w.empty()||int(w.size())>=room)return 0;
  std::copy(w.begin(),w.end(),name);name[w.size()]=0;return int(w.size());}
 return 0;
}

// Process: the program's own path and arguments (main stores them), its standard streams and the single-instance lock.
inline DWORD GetModuleFileNameW(HINSTANCE,wchar_t* out,DWORD room){
 const auto text=posixwin::executable().wstring();if(text.size()>=room)return room;
 std::copy(text.begin(),text.end(),out);out[text.size()]=0;return DWORD(text.size());
}
inline const wchar_t* GetCommandLineW(){return L"";}
inline wchar_t** CommandLineToArgvW(const wchar_t*,int* count){
 static std::vector<wchar_t*> rows;rows.clear();for(auto& a:posixwin::commandLine())rows.push_back(a.data());
 *count=int(rows.size());rows.push_back(nullptr);return rows.data();
}
inline void* LocalFree(void*){return nullptr;}
inline HANDLE GetStdHandle(DWORD which){
 static posixwin::Object out{posixwin::Object::file,1},err{posixwin::Object::file,2};return which==STD_ERROR_HANDLE?&err:&out;
}
// The launcher mutex is a flock on build/native/launcher-profile/launcher.lock beside the executable (the project root):
// the file stays, the lock ends with the process. Already held: ERROR_ALREADY_EXISTS, as for an open mutex.
inline HANDLE CreateMutexW(void*,BOOL,const wchar_t*){
 const auto path=posixwin::executable().parent_path()/"build/native/launcher-profile/launcher.lock";
 std::filesystem::create_directories(path.parent_path());
 const int fd=open(path.c_str(),O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0644);if(fd<0){posixwin::failed();return nullptr;}
 posixwin::lastError()=flock(fd,LOCK_EX|LOCK_NB)==0?ERROR_SUCCESS:ERROR_ALREADY_EXISTS;
 return new posixwin::Object{posixwin::Object::file,fd};
}
inline BOOL ReleaseMutex(HANDLE h){auto* o=posixwin::object(h);return o&&flock(o->fd,LOCK_UN)==0;}

// Shell: the system's file manager or viewer (xdg-open, Finder) by a file:// URL; above 32 is success, as on Windows.
inline HINSTANCE ShellExecuteW(HWND,const wchar_t*,posixwin::Text file,const wchar_t*,const wchar_t*,int){
 static constexpr char hex[]="0123456789ABCDEF";std::string url="file://";
 for(const unsigned char c:file.value){
  if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='/'||c=='-'||c=='.'||c=='_'||c=='~')url+=char(c);
  else{url+='%';url+=hex[c>>4];url+=hex[c&15];}
 }
 return SDL_OpenURL(url.c_str())?reinterpret_cast<HINSTANCE>(intptr_t(33)):nullptr;
}
// The coin sound: a WAV in memory (SND_MEMORY), played without waiting; nullptr stops it and closes the device.
inline BOOL PlaySoundW(LPCWSTR sound,HINSTANCE,DWORD){
 static SDL_AudioStream* stream=nullptr;
 if(!sound){if(stream){SDL_DestroyAudioStream(stream);stream=nullptr;SDL_QuitSubSystem(SDL_INIT_AUDIO);}return TRUE;}
 const auto* bytes=reinterpret_cast<const Uint8*>(sound);uint32_t riff=0;std::memcpy(&riff,bytes+4,4);
 SDL_AudioSpec spec{};Uint8* pcm=nullptr;Uint32 size=0;
 if(!SDL_LoadWAV_IO(SDL_IOFromConstMem(bytes,size_t(riff)+8),true,&spec,&pcm,&size))return FALSE;
 struct Free{Uint8* p;~Free(){SDL_free(p);}} free{pcm};
 if(!stream){
  if(!SDL_InitSubSystem(SDL_INIT_AUDIO))return FALSE;
  stream=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
  if(!stream){SDL_QuitSubSystem(SDL_INIT_AUDIO);return FALSE;}
 }
 return SDL_ClearAudioStream(stream)&&SDL_SetAudioStreamFormat(stream,&spec,nullptr)&&SDL_PutAudioStreamData(stream,pcm,int(size))&&
        SDL_ResumeAudioStreamDevice(stream);
}
namespace mk5pad {
inline uint32_t buttons(const XINPUT_GAMEPAD& p){return mk5sdl::buttons({p.wButtons,p.bLeftTrigger,p.bRightTrigger,p.sThumbLX,p.sThumbLY});}
// XInput's four slots over SDL gamepads: a pad keeps its slot while connected, a new one takes the first free slot.
class Devices {
 std::array<SDL_Gamepad*,4> pads{};ULONGLONG next=0;
public:
 std::array<XINPUT_STATE,4> states{};std::array<bool,4> connected{};
 Devices()=default;Devices(const Devices&)=delete;Devices& operator=(const Devices&)=delete;
 ~Devices(){for(auto* p:pads)if(p)SDL_CloseGamepad(p);}
 void poll(){const auto now=GetTickCount64();if(now<next)return;next=now+4;
  for(auto& p:pads)if(p&&!SDL_GamepadConnected(p)){SDL_CloseGamepad(p);p=nullptr;}
  int count=0;SDL_JoystickID* ids=SDL_GetGamepads(&count);
  for(int i=0;ids&&i<count;++i){
   bool open=false;for(auto* p:pads)open=open||(p&&SDL_GetGamepadID(p)==ids[i]);
   if(!open)for(auto& p:pads)if(!p){p=SDL_OpenGamepad(ids[i]);break;}
  }
  SDL_free(ids);
  for(unsigned i=0;i<4;++i){
   states[i]={};connected[i]=pads[i]!=nullptr;
   if(pads[i]){const auto r=mk5sdl::Read(pads[i]);states[i].Gamepad={r.buttons,r.left_trigger,r.right_trigger,r.lx,r.ly,0,0};}
  }
 }
 unsigned count()const{unsigned n=0;for(bool c:connected)n+=c;return n;}
};
}
namespace mk5hid {   // Raw Input HID pads on Windows; SDL opens them as gamepads here (mk5pad::Devices)
struct Pad{uint32_t buttons=0;};
struct Listener{std::vector<Pad> pads()const{return {};}};
inline Listener& shared(){static Listener value;return value;}
}
namespace mklauncher {
// launcher_music.hpp over an SDL audio stream: the same loop (the intro once, then the tail with the crossfaded seam),
// fade, duck and gain. The WAV is read by SDL and converted to 16-bit PCM (Windows decodes it by Media Foundation).
class MenuMusic {
public:
 explicit MenuMusic(const std::filesystem::path& path){
  if(!audio_.on)fail("audio");
  SDL_AudioSpec spec{};Uint8* raw=nullptr;Uint32 bytes=0;
  if(!SDL_LoadWAV(path.c_str(),&spec,&raw,&bytes))fail("open WAV");
  struct Free{Uint8* p;~Free(){SDL_free(p);}} freeRaw{raw};
  if(spec.channels<1||spec.channels>2||spec.freq<8000||spec.freq>48000)throw std::runtime_error("unsupported WAV format");
  const SDL_AudioSpec format{SDL_AUDIO_S16,spec.channels,spec.freq};
  Uint8* pcm=nullptr;int size=0;
  if(!SDL_ConvertAudioSamples(&spec,raw,int(bytes),&format,&pcm,&size))fail("decode WAV");
  struct FreePcm{Uint8* p;~FreePcm(){SDL_free(p);}} freePcm{pcm};
  if(size_t(size)>64u*1024*1024)throw std::runtime_error("oversized WAV");
  pcm_.resize(size_t(size)/sizeof(int16_t));std::memcpy(pcm_.data(),pcm,pcm_.size()*sizeof(int16_t));
  channels_=unsigned(spec.channels);
  if(pcm_.size()<channels_)throw std::runtime_error("empty WAV");
  const auto frames=unsigned(pcm_.size()/channels_);pcm_.resize(size_t(frames)*channels_);
  loopBegin_=std::min(8*unsigned(spec.freq),frames/4);
  crossfade(frames,loopBegin_);
  stream_.reset(SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&format,feed,this));
  if(!stream_)fail("output device");
  if(!SDL_SetAudioStreamGain(stream_.get(),0))fail("initial gain");
 }

 void duck() noexcept {if(playing_)duckUntil_=GetTickCount64()+320;}

 void pause() noexcept {
  if(!playing_)return;
  SDL_SetAudioStreamGain(stream_.get(),0);SDL_PauseAudioStreamDevice(stream_.get());
  playing_=false;fade_=volume_=0;duckGain_=1;duckUntil_=0;
 }

 bool update(int level) noexcept {
  if(!stream_)return false;
  const float target=float(level)/100.f;
  const auto now=GetTickCount64();
  auto elapsed=float(now-updated_);
  updated_=now;
  if(!playing_){
   if(target==0)return false;
   if(!SDL_ResumeAudioStreamDevice(stream_.get())){stream_.reset();return false;}
   playing_=true;elapsed=0;
  }
  fade_+=std::clamp(target-fade_,-elapsed/160.f,elapsed/440.f);
  if(target==0&&fade_==0){pause();return false;}
  duckGain_=std::clamp(duckGain_+elapsed/(now<duckUntil_?-65.f:550.f),.60f,1.f);
  const float gain=1.386f*fade_*duckGain_;   // the same loudness as Windows (launcher_music.hpp)
  if(gain!=volume_){SDL_SetAudioStreamGain(stream_.get(),gain);volume_=gain;}
  return target==0;
 }

private:
 struct Audio{bool on=SDL_InitSubSystem(SDL_INIT_AUDIO);~Audio(){if(on)SDL_QuitSubSystem(SDL_INIT_AUDIO);}} audio_;   // before the stream: closed after it
 struct DestroyStream{void operator()(SDL_AudioStream* s)const noexcept{SDL_DestroyAudioStream(s);}};
 std::vector<int16_t> pcm_;unsigned channels_=1,loopBegin_=0;size_t position_=0;   // position_: the audio thread's
 std::unique_ptr<SDL_AudioStream,DestroyStream> stream_;
 ULONGLONG updated_=GetTickCount64(),duckUntil_=0;
 bool playing_=false;
 float fade_=0,volume_=0,duckGain_=1;

 [[noreturn]] static void fail(const char* step){throw std::runtime_error(std::string(step)+": "+SDL_GetError());}

 // SDL asks for more on its audio thread: the frames from the play position, back to the loop start at the end.
 static void SDLCALL feed(void* self,SDL_AudioStream* stream,int need,int){
  auto& m=*static_cast<MenuMusic*>(self);const size_t frameBytes=m.channels_*sizeof(int16_t),total=m.pcm_.size()/m.channels_;
  for(size_t frames=(size_t(need)+frameBytes-1)/frameBytes;frames;){
   const size_t n=std::min(frames,total-m.position_);
   SDL_PutAudioStreamData(stream,m.pcm_.data()+m.position_*m.channels_,int(n*frameBytes));
   m.position_+=n;frames-=n;if(m.position_==total)m.position_=m.loopBegin_;
  }
 }

 void crossfade(unsigned frames,unsigned overlap){
  const auto tail=size_t(frames-overlap)*channels_;
  for(unsigned frame=0;frame<overlap;++frame){
   const float angle=1.570796327f*float(frame)/float(overlap);
   const float out=std::cos(angle),in=std::sin(angle);
   for(unsigned channel=0;channel<channels_;++channel){
    const auto i=size_t(frame)*channels_+channel;
    pcm_[tail+i]=int16_t(std::clamp(out*pcm_[tail+i]+in*pcm_[i],-32768.f,32767.f));
   }
  }
 }
};
}
