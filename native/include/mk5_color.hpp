#pragma once
#include <array>
#include <algorithm>
#include <cmath>
namespace mk5color {
using Rgb=std::array<float,3>;
inline Rgb mul(const float m[3][3],const Rgb& v){return {m[0][0]*v[0]+m[0][1]*v[1]+m[0][2]*v[2],m[1][0]*v[0]+m[1][1]*v[1]+m[1][2]*v[2],m[2][0]*v[0]+m[2][1]*v[1]+m[2][2]*v[2]};}
constexpr float to_lms[3][3]={{.4122214708f,.5363325363f,.0514459929f},{.2119034982f,.6806995451f,.1073969566f},{.0883024619f,.2817188376f,.6299787005f}};
constexpr float lms_to_lab[3][3]={{.2104542553f,.7936177850f,-.0040720468f},{1.9779984951f,-2.4285922050f,.4505937099f},{.0259040371f,.7827717662f,-.8086757660f}};
constexpr float lab_to_lms[3][3]={{1,.3963377774f,.2158037573f},{1,-.1055613458f,-.0638541728f},{1,-.0894841775f,-1.2914855480f}};
constexpr float lms_to_linear[3][3]={{4.0767416621f,-3.3077115913f,.2309699292f},{-1.2684380046f,2.6097574011f,-.3413193965f},{-.0041960863f,-.7034186147f,1.7076147010f}};
constexpr float srgb_gamut[3][3]={{1,0,0},{0,1,0},{0,0,1}};
constexpr float p3_gamut[3][3]={{.8224621f,.1775380f,0},{.0331941f,.9668058f,0},{.0170827f,.0723974f,.9105199f}};
inline Rgb oklab(Rgb linear){auto l=mul(to_lms,linear);for(auto& c:l)c=std::pow(c,1.f/3);return mul(lms_to_lab,l);}
inline Rgb from_oklab(const Rgb& lab){auto l=mul(lab_to_lms,lab);for(auto& c:l)c=c*c*c;return mul(lms_to_linear,l);}
// ARCADE (painel 5, 08/12; build/native/cores-modernas-20261208/hdr.py `wide`): chroma in Oklab x1.15 at most, 90% of the
// gain that keeps the colour inside `gamut` (the full gain when it and the first midpoint fit, else an 8-step search; 7 RGB555 blues fail only in between), shadows (L < .12) untouched. Linear BT.709 in and out.
inline Rgb wide(Rgb linear,const float gamut[3][3]){
 for(auto& c:linear)c=std::clamp(c,0.f,1.f);
 const Rgb o=oklab(linear);
 if(o[0]<=.12f)return linear;
 const auto fits=[&](float s){const Rgb g=mul(gamut,from_oklab({o[0],o[1]*s,o[2]*s}));
  return std::min({g[0],g[1],g[2]})>=-1e-4f&&std::max({g[0],g[1],g[2]})<=1+1e-4f;};
 float lo=1,hi=1.15f;
 if(fits(hi)&&fits((lo+hi)/2))lo=hi;   // most of a frame: no search; the midpoint too, since a few blues leave the gamut and come back
 else for(int i=0;i<8;++i){const float mid=(lo+hi)/2;(fits(mid)?lo:hi)=mid;}
 const float s=1+.9f*(lo-1)*std::clamp((o[0]-.12f)/.18f,0.f,1.f);
 return from_oklab({o[0],o[1]*s,o[2]*s});
}
// The same in HLSL, after a `static const float3x3 gamut` (mk5_crt_shader.hpp sRGB, mk5_hdr.hpp P3).
#define MK5_OKLAB_HLSL R"HLSL(
static const float3x3 toLms=float3x3(.4122214708,.5363325363,.0514459929,.2119034982,.6806995451,.1073969566,.0883024619,.2817188376,.6299787005);
static const float3x3 lmsToLab=float3x3(.2104542553,.7936177850,-.0040720468,1.9779984951,-2.4285922050,.4505937099,.0259040371,.7827717662,-.8086757660);
static const float3x3 labToLms=float3x3(1,.3963377774,.2158037573,1,-.1055613458,-.0638541728,1,-.0894841775,-1.2914855480);
static const float3x3 lmsToLinear=float3x3(4.0767416621,-3.3077115913,.2309699292,-1.2684380046,2.6097574011,-.3413193965,-.0041960863,-.7034186147,1.7076147010);
float3 fromOklab(float3 o){float3 l=mul(labToLms,o);return mul(lmsToLinear,l*l*l);}
bool fits(float3 o,float s){float3 g=mul(gamut,fromOklab(float3(o.x,o.yz*s)));return min(g.r,min(g.g,g.b))>=-1e-4&&max(g.r,max(g.g,g.b))<=1+1e-4;}
float3 wide(float3 lin){
 lin=saturate(lin);
 float3 o=mul(lmsToLab,pow(mul(toLms,lin),1.0/3));
 if(o.x<=.12)return lin;
 float lo=1,hi=1.15;
 if(fits(o,hi)&&fits(o,(lo+hi)/2))lo=hi;
 else [unroll]for(int i=0;i<8;++i){float mid=(lo+hi)/2;if(fits(o,mid))lo=mid;else hi=mid;}
 float s=1+.9*(lo-1)*saturate((o.x-.12)/.18);
 return fromOklab(float3(o.x,o.yz*s));
}
)HLSL"
// Validation slack of ARCADE, linear: the search's last step (.15/256) x .9 times a channel's largest |d/ds| (1.74 over the
// 32768 colours) is 9.2e-4; near black the 2.2 encoding and PQ turn it into several codes.
constexpr float search_slack=1e-3f;
// Display exponent of the ARCADE curve: the CRT presets bvm/pvm (modes 1-2) already turn 2.4 into 2.2.
inline float arcade_decode(float crt_mode){return crt_mode==1||crt_mode==2?2.2f:2.4f;}
// The shader's color(): mode 1 ARCADE (SDR: the arcade curve and chroma inside sRGB), 2 WARM; then the brightness.
inline Rgb apply(Rgb rgb,int mode,float brightness,float decode=2.4f){
 if(mode==1){
  for(auto& c:rgb)c=std::pow(std::clamp(c,0.f,1.f),decode);
  rgb=wide(rgb,srgb_gamut);
  for(auto& c:rgb)c=std::pow(std::clamp(c,0.f,1.f),1/2.2f);
 }
 if(mode==2){rgb[0]*=1.025f;rgb[2]*=.94f;}
 for(auto& c:rgb)c=std::clamp(c*brightness,0.f,1.f);
 return rgb;
}
}
