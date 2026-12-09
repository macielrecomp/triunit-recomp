#pragma once
#include "mk5_look23.hpp"
// The projectiles' emissives (chosen by the user on an HDR sheet, 08/12/2026; docs: the plan of 2026-12-08, phase 4c):
// fireballs, ice, rings, lasers, energy blades, explosions rise above paper white in the HDR ARCADE pass, Original and
// Remastered, as the scenery's (mk5look23::Emissive, anywhere). Each projectile has a ROM palette of its own in the three
// games (never its fighter's), so a rule is that palette alone, in every arena, no key. Address-only facts of MK1, MK2
// L3.1 and MK3 1.0, recovered locally from the user's ROM by the projectile probes; no colour of the ROM is kept here.
// Each palette was checked over whole runs: it paints its projectile and nothing else (no HUD, menu or fighter).
// Left out (whole runs, 09/12): MK3's arrow and bow and its fire in the hand: the same palettes and indices paint the
// flames held on the fighter select and on the attract's cast screens.
// MK2's ice blast: its frame on the sheet showed the blast under a stale pointer (another palette's colours in the slot);
// the pointer's own palette paints nothing else, so it is out. MK2 lights a slot only while it holds its palette's colours.
namespace mk5look23 {
inline constexpr Rule kProjectiles1[] = {
    {Look::any, 0xffe9c3a0, kEmit, 0},   // ice
    {Look::any, 0xffe9f460, kEmit, 0},   // rings
    {Look::any, 0xffe9b770, kEmit, 0},   // fireball
};
inline constexpr Rule kProjectiles2[] = {
    {Look::any, 0xffae6740, kEmit, 0},   // white energy blade
    {Look::any, 0xffadccc0, kEmit, 0},   // fire skulls
    {Look::any, 0xffadf5f0, kEmit, 0},   // ice crystals
    {Look::any, 0xffb00b80, kEmit, 0},   // explosion
    {Look::any, 0xffae6220, kEmit, 0},   // green bolt
    {Look::any, 0xffae5430, kEmit, 0},   // light sphere
    {Look::any, 0xffae5640, kEmit, 0},   // pink laser
    {Look::any, 0xffae0840, kEmit, 0},   // flaming skull
    {Look::any, 0xffae6d60, kEmit, 0},   // fireball
};
inline constexpr Rule kProjectiles3[] = {
    {Look::any, 0xffc96600, kEmit, 0},   // energy blades
    {Look::any, 0xffc9f2c0, kEmit, 0},   // blue energy in the hand
    {Look::any, 0xffc9fbe0, kEmit, 0},   // fireball
    {Look::any, 0xffc9d6f0, kEmit, 0},   // blue rings
    {Look::any, 0xffc9d5e0, kEmit, 0},   // blue rings
    {Look::any, 0xffa6b640, kEmit, 0},   // green flame
    {Look::any, 0xffcd6860, kEmit, 0},   // fireballs (burst)
    {Look::any, 0xffc97df0, kEmit, 0},   // missile
    {Look::any, 0xffc973c0, kEmit, 0},   // pink bolts
    {Look::any, 0xffc99350, kEmit, 0},   // ice
    {Look::any, 0xffca4f10, kEmit, 0},   // green star
    {Look::any, 0xffcd6650, kEmit, 0},   // explosion
};
}
