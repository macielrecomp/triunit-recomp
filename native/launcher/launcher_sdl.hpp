#pragma once
// Linux and macOS (plan 2026-12-14, unit 7): the Win32 window, input and shell subset that launcher_main.cpp calls, written
// over SDL3, so its Windows text stays as it is. HWND is the launcher's one SDL_Window (launcher_posix.hpp); its events
// reach App::event from the launcher's loop, on the main thread.
#include "launcher_posix.hpp"
#include <SDL3/SDL.h>
#include "../include/mk5_sdl_input.hpp"
#include <array>
#include <cmath>
#include <filesystem>
#include <stdexcept>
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

// Shell, sound and controllers (unit 7d).
inline HINSTANCE ShellExecuteW(HWND,const wchar_t*,posixwin::Text,const wchar_t*,const wchar_t*,int){return nullptr;}
inline BOOL PlaySoundW(LPCWSTR,HINSTANCE,DWORD){return FALSE;}
namespace mk5pad {
inline uint32_t buttons(const XINPUT_GAMEPAD& p){return mk5sdl::buttons({p.wButtons,p.bLeftTrigger,p.bRightTrigger,p.sThumbLX,p.sThumbLY});}
class Devices {
public:
 std::array<XINPUT_STATE,4> states{};std::array<bool,4> connected{};
 void poll(){}
 unsigned count()const{unsigned n=0;for(bool c:connected)n+=c;return n;}
};
}
namespace mk5hid {   // Raw Input HID pads on Windows; SDL opens them as gamepads here (mk5pad::Devices)
struct Pad{uint32_t buttons=0;};
struct Listener{std::vector<Pad> pads()const{return {};}};
inline Listener& shared(){static Listener value;return value;}
}
namespace mklauncher {
class MenuMusic {
public:
 explicit MenuMusic(const std::filesystem::path&){throw std::runtime_error("menu music: not on this system yet");}
 void duck()noexcept{}
 void pause()noexcept{}
 bool update(int)noexcept{return false;}
};
}
