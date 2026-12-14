#pragma once
// Linux/macOS (SDL3): the keyboard as Windows virtual keys and the gamepads in the XInput layout, so the Windows maps
// (Mk5KeyboardInputs, mk5controls, mk3host) are used as they are. The game's thread only: it owns the SDL window and pumps
// its events (Mk5Window::Pump in mk5_window_sdl.cpp, which also opens the gamepads as they arrive).
#include <SDL3/SDL.h>
#include <array>
#include <cstdint>
#include <vector>
#include "mk5_controls.hpp"

namespace mk5sdl {
// The winuser.h / xinput.h values the maps name.
namespace winapi {
constexpr unsigned VK_BACK=0x08,VK_F2=0x71,VK_OEM_PLUS=0xbb,VK_OEM_MINUS=0xbd;
constexpr uint16_t XINPUT_GAMEPAD_DPAD_UP=0x1,XINPUT_GAMEPAD_DPAD_DOWN=0x2,XINPUT_GAMEPAD_DPAD_LEFT=0x4,XINPUT_GAMEPAD_DPAD_RIGHT=0x8,
    XINPUT_GAMEPAD_START=0x10,XINPUT_GAMEPAD_BACK=0x20,XINPUT_GAMEPAD_LEFT_THUMB=0x40,XINPUT_GAMEPAD_RIGHT_THUMB=0x80,
    XINPUT_GAMEPAD_LEFT_SHOULDER=0x100,XINPUT_GAMEPAD_RIGHT_SHOULDER=0x200,XINPUT_GAMEPAD_A=0x1000,XINPUT_GAMEPAD_B=0x2000,
    XINPUT_GAMEPAD_X=0x4000,XINPUT_GAMEPAD_Y=0x8000;
}
// Scancode -> virtual key (0: none). Modifiers give the left/right key; Keys() also sets the generic one, as Windows does.
constexpr unsigned VirtualKey(SDL_Scancode s){
    if(s>=SDL_SCANCODE_A&&s<=SDL_SCANCODE_Z)return 'A'+unsigned(s-SDL_SCANCODE_A);
    if(s>=SDL_SCANCODE_1&&s<=SDL_SCANCODE_9)return '1'+unsigned(s-SDL_SCANCODE_1);
    if(s>=SDL_SCANCODE_F1&&s<=SDL_SCANCODE_F12)return 0x70+unsigned(s-SDL_SCANCODE_F1);
    if(s>=SDL_SCANCODE_KP_1&&s<=SDL_SCANCODE_KP_9)return 0x61+unsigned(s-SDL_SCANCODE_KP_1);
    switch(s){
    case SDL_SCANCODE_0:return '0';case SDL_SCANCODE_KP_0:return 0x60;case SDL_SCANCODE_RETURN:return 0x0d;case SDL_SCANCODE_ESCAPE:return 0x1b;
    case SDL_SCANCODE_BACKSPACE:return 0x08;case SDL_SCANCODE_TAB:return 0x09;case SDL_SCANCODE_SPACE:return 0x20;
    case SDL_SCANCODE_MINUS:return 0xbd;case SDL_SCANCODE_EQUALS:return 0xbb;case SDL_SCANCODE_LEFTBRACKET:return 0xdb;
    case SDL_SCANCODE_RIGHTBRACKET:return 0xdd;case SDL_SCANCODE_BACKSLASH:return 0xdc;case SDL_SCANCODE_SEMICOLON:return 0xba;
    case SDL_SCANCODE_APOSTROPHE:return 0xde;case SDL_SCANCODE_GRAVE:return 0xc0;case SDL_SCANCODE_COMMA:return 0xbc;
    case SDL_SCANCODE_PERIOD:return 0xbe;case SDL_SCANCODE_SLASH:return 0xbf;case SDL_SCANCODE_INSERT:return 0x2d;
    case SDL_SCANCODE_HOME:return 0x24;case SDL_SCANCODE_PAGEUP:return 0x21;case SDL_SCANCODE_DELETE:return 0x2e;
    case SDL_SCANCODE_END:return 0x23;case SDL_SCANCODE_PAGEDOWN:return 0x22;case SDL_SCANCODE_RIGHT:return 0x27;
    case SDL_SCANCODE_LEFT:return 0x25;case SDL_SCANCODE_DOWN:return 0x28;case SDL_SCANCODE_UP:return 0x26;
    case SDL_SCANCODE_LSHIFT:return 0xa0;case SDL_SCANCODE_RSHIFT:return 0xa1;case SDL_SCANCODE_LCTRL:return 0xa2;
    case SDL_SCANCODE_RCTRL:return 0xa3;case SDL_SCANCODE_LALT:return 0xa4;case SDL_SCANCODE_RALT:return 0xa5;
    default:return 0;
    }
}
// The held keys while an SDL window of this process has the keyboard focus; all released otherwise.
inline std::array<bool,256> Keys(){
    std::array<bool,256> keys{};if(!SDL_GetKeyboardFocus())return keys;
    int count=0;const bool* state=SDL_GetKeyboardState(&count);
    for(int s=0;s<count;++s)if(state[s])if(const unsigned vk=VirtualKey(SDL_Scancode(s))){keys[vk]=true;if(vk>=0xa0&&vk<=0xa5)keys[0x10+(vk-0xa0)/2]=true;}
    return keys;
}
// An XInput-like reading (mk3host::Pad's fields) and its mk5controls masks, as mk5pad::buttons / mk5pad::directions.
struct XInputPad {uint16_t buttons=0;uint8_t left_trigger=0,right_trigger=0;int16_t lx=0,ly=0;};
inline uint32_t buttons(const XInputPad& p){return p.buttons|(p.left_trigger>=128?mk5controls::LT:0)|(p.right_trigger>=128?mk5controls::RT:0);}
inline unsigned directions(const XInputPad& p){
    const auto b=p.buttons;
    return unsigned((b&winapi::XINPUT_GAMEPAD_DPAD_UP)||p.ly>16000)|unsigned((b&winapi::XINPUT_GAMEPAD_DPAD_DOWN)||p.ly<-16000)<<1|
           unsigned((b&winapi::XINPUT_GAMEPAD_DPAD_LEFT)||p.lx<-16000)<<2|unsigned((b&winapi::XINPUT_GAMEPAD_DPAD_RIGHT)||p.lx>16000)<<3;
}
inline XInputPad Read(SDL_Gamepad* g){
    using namespace winapi;
    static constexpr struct {SDL_GamepadButton button;uint16_t bit;} map[]={{SDL_GAMEPAD_BUTTON_DPAD_UP,XINPUT_GAMEPAD_DPAD_UP},
        {SDL_GAMEPAD_BUTTON_DPAD_DOWN,XINPUT_GAMEPAD_DPAD_DOWN},{SDL_GAMEPAD_BUTTON_DPAD_LEFT,XINPUT_GAMEPAD_DPAD_LEFT},
        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT,XINPUT_GAMEPAD_DPAD_RIGHT},{SDL_GAMEPAD_BUTTON_START,XINPUT_GAMEPAD_START},
        {SDL_GAMEPAD_BUTTON_BACK,XINPUT_GAMEPAD_BACK},{SDL_GAMEPAD_BUTTON_LEFT_STICK,XINPUT_GAMEPAD_LEFT_THUMB},
        {SDL_GAMEPAD_BUTTON_RIGHT_STICK,XINPUT_GAMEPAD_RIGHT_THUMB},{SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,XINPUT_GAMEPAD_LEFT_SHOULDER},
        {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,XINPUT_GAMEPAD_RIGHT_SHOULDER},{SDL_GAMEPAD_BUTTON_SOUTH,XINPUT_GAMEPAD_A},
        {SDL_GAMEPAD_BUTTON_EAST,XINPUT_GAMEPAD_B},{SDL_GAMEPAD_BUTTON_WEST,XINPUT_GAMEPAD_X},{SDL_GAMEPAD_BUTTON_NORTH,XINPUT_GAMEPAD_Y}};
    XInputPad p;for(const auto& m:map)if(SDL_GetGamepadButton(g,m.button))p.buttons|=m.bit;
    const auto trigger=[&](SDL_GamepadAxis a){return uint8_t(std::max(0,int(SDL_GetGamepadAxis(g,a)))*255/32767);};
    p.left_trigger=trigger(SDL_GAMEPAD_AXIS_LEFT_TRIGGER);p.right_trigger=trigger(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
    p.lx=SDL_GetGamepadAxis(g,SDL_GAMEPAD_AXIS_LEFTX);
    p.ly=int16_t(std::min(32767,-int(SDL_GetGamepadAxis(g,SDL_GAMEPAD_AXIS_LEFTY))));   // SDL's Y grows down, XInput's up
    return p;
}
// The opened gamepads in arrival order (players 1 and 2 take the first two), none while no window has the focus.
struct Pad {uint32_t buttons=0;unsigned directions=0;};
inline std::vector<Pad> Pads(){
    std::vector<Pad> out;if(!SDL_GetKeyboardFocus())return out;
    int count=0;SDL_JoystickID* ids=SDL_GetGamepads(&count);
    for(int i=0;ids&&i<count;++i)if(SDL_Gamepad* g=SDL_GetGamepadFromID(ids[i])){const auto p=Read(g);out.push_back({buttons(p),directions(p)});}
    SDL_free(ids);return out;
}
}
