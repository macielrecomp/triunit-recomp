#pragma once
#include <array>
namespace mk5video {
struct Preset{const wchar_t* label;const wchar_t* crt;};
// The index is the number profiles save (scanlines=N): never reorder, append new entries. 1..3 were the plain
// scanline levels, removed on 06/12/2026 (no label); a profile that saved one loads as 0, OFF.
inline constexpr int phosphor_index=9;
inline constexpr std::array<Preset,10> presets{{
 {L"OFF",L"off"},{nullptr,L"off"},{nullptr,L"off"},{nullptr,L"off"},
 {L"BVM / 1080p",L"bvm-1080"},{L"BVM / 4K",L"bvm-4k"},
 {L"BVM / SOFT",L"bvm-soft"},{L"CRT / ENERGY",L"energy"},
 {L"PVM / SOFT",L"pvm"},
 {L"CRT / PHOSPHOR",L"phosphor"}
}};
constexpr bool offered(int id){return id>=0&&id<int(presets.size())&&presets[size_t(id)].label;}
// The next offered preset after id (step -1: before it), wrapping around.
constexpr int step(int id,int by=1){const int n=int(presets.size());do id=((id+by)%n+n)%n;while(!offered(id));return id;}
}
