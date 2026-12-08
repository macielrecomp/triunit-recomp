#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "mk5_color.hpp"
// HDR10 output: the SDR frame (sRGB, as Windows shows SDR content) at paper white, optional highlight expansion up to the
// peak, BT.709 -> BT.2020, PQ (SMPTE ST 2084). With highlights 0 the HDR image is the SDR image at paper white.
// ARCADE (decode > 0, game picture only): the arcade curve instead of the piecewise sRGB, chroma up to Display P3
// (mk5color::wide) and a roll-off by the largest channel that leaves everything up to paper white as it is.
namespace mk5hdr {
struct Settings {float paper=203,peak=1000,highlights=0,decode=0;};
inline float srgb_linear(float c){return c<=.04045f?c/12.92f:std::pow((c+.055f)/1.055f,2.4f);}
inline float pq(float nits){
 const float y=std::pow(std::clamp(nits,0.f,10000.f)/10000,.1593017578125f);
 return std::pow((.8359375f+18.8515625f*y)/(1+18.6875f*y),78.84375f);
}
constexpr float bt2020[3][3]={{.6274040f,.3292820f,.0433136f},{.0690970f,.9195400f,.0113612f},{.0163916f,.0880132f,.8955950f}};
// Highlight gain: 1 for dark and mid tones, rising with the brightest channel until SDR white reaches the peak.
inline float expansion(float maximum,const Settings& s){
 return 1+s.highlights*std::max(0.f,s.peak/s.paper-1)*maximum*maximum*maximum*maximum;
}
// hdr.py `rolloff` (BT.2390 style, hue kept), with its knee never below paper white.
inline mk5color::Rgb rolloff(mk5color::Rgb nits,const Settings& s){
 const float top=std::max(s.peak,s.paper),knee=std::max(.75f*top,s.paper),m=std::max({nits[0],nits[1],nits[2]});
 if(m<=knee)return nits;
 const float x=(m-knee)/std::max(top-knee,1e-6f),to=top>knee?knee+(top-knee)*x/(1+x):top;
 for(auto& c:nits)c*=to/m;
 return nits;
}
// CPU reference of the shader in nits (BT.2020); `arcade` for a pixel of the game picture when the decode is set.
inline mk5color::Rgb nits(uint32_t rgb,const Settings& s,bool arcade=false){
 const mk5color::Rgb e{float((rgb>>16)&255)/255,float((rgb>>8)&255)/255,float(rgb&255)/255};
 mk5color::Rgb c;
 if(arcade&&s.decode>0){for(int i=0;i<3;++i)c[i]=std::pow(e[i],s.decode);c=mk5color::wide(c,mk5color::p3_gamut);}
 else for(int i=0;i<3;++i)c[i]=srgb_linear(e[i]);
 const float gain=s.paper*expansion(std::max({c[0],c[1],c[2]}),s);
 auto nits=mk5color::mul(bt2020,c);for(auto& n:nits)n*=gain;
 if(arcade&&s.decode>0)nits=rolloff(nits,s);
 else for(auto& n:nits)n=std::min(n,std::max(s.peak,s.paper));
 return nits;
}
// -> R10G10B10A2 (red in the low bits, as DXGI lays it out).
inline uint32_t pack(const mk5color::Rgb& nits){
 uint32_t out=3u<<30;
 for(int i=0;i<3;++i)out|=uint32_t(std::lround(pq(nits[i])*1023))<<(10*i);
 return out;
}
inline uint32_t encode(uint32_t rgb,const Settings& s,bool arcade=false){return pack(nits(rgb,s,arcade));}
constexpr char shader[]=R"HLSL(
Texture2D scene : register(t0);
cbuffer Hdr : register(b0) {float paper, peak, highlights, decode; float4 picture; float framed;};
float srgbLinear(float c){return c<=.04045?c/12.92:pow((c+.055)/1.055,2.4);}
float3 pq(float3 nits){float3 y=pow(clamp(nits,0,10000)/10000,.1593017578125);return pow((.8359375+18.8515625*y)/(1+18.6875*y),78.84375);}
static const float3x3 bt2020=float3x3(.6274040,.3292820,.0433136,.0690970,.9195400,.0113612,.0163916,.0880132,.8955950);
#if MK5_ARCADE==2
Texture2D frame : register(t1);   // the TV frame or the user's PNG, drawn over the picture's corners
static const float3x3 gamut=float3x3(.8224621,.1775380,0,.0331941,.9668058,0,.0170827,.0723974,.9105199);
)HLSL" MK5_OKLAB_HLSL R"HLSL(
#endif
float4 ps(float4 position:SV_Position):SV_Target {
    float3 rgb=scene.Load(int3(position.xy,0)).rgb;
#if MK5_ARCADE==2
    int2 p=int2(position.xy);
    if(all(p>=int2(picture.xy))&&all(p<int2(picture.zw))&&(framed==0||frame.Load(int3(p,0)).a==0)){
        float3 c=wide(pow(rgb,decode));
        float m=max(c.r,max(c.g,c.b));
        float3 nits=mul(bt2020,c)*paper*(1+highlights*max(0,peak/paper-1)*m*m*m*m);
        float top=max(peak,paper),knee=max(.75*top,paper),n=max(nits.r,max(nits.g,nits.b));
        if(n>knee){float x=(n-knee)/max(top-knee,1e-6);nits*=(top>knee?knee+(top-knee)*x/(1+x):top)/n;}
        return float4(pq(nits),1);
    }
#endif
    float3 c=float3(srgbLinear(rgb.r),srgbLinear(rgb.g),srgbLinear(rgb.b));
    float m=max(c.r,max(c.g,c.b));
    float gain=paper*(1+highlights*max(0,peak/paper-1)*m*m*m*m);
    return float4(pq(min(mul(bt2020,c)*gain,max(peak,paper))),1);
}
)HLSL";
}
