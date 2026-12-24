#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include "mk5_color.hpp"
// HDR10 output: the SDR frame (sRGB, as Windows shows SDR content) at paper white, optional highlight expansion up to the
// peak, BT.709 -> BT.2020, PQ (SMPTE ST 2084). With highlights 0 the HDR image is the SDR image at paper white.
// ARCADE (decode > 0, game picture only): the arcade curve instead of the piecewise sRGB, chroma up to Display P3
// (mk5color::wide) and a roll-off by the largest channel that leaves everything up to paper white as it is.
// Emissives (fase 4b, ARCADE only): a pixel whose frame pixel shows an emissive pen (mk5look23::kEmit*, a 1x mask beside
// the frame) gains up to peak*1.15/paper, weighed by smoothstep((max channel - .12)/.5) of its wide colour (the sheets'
// VARIANTE, folhas.py emis(by_max=True)); the roll-off then keeps it under the peak. A stage painted on the GPU has no
// such pens: how much of each pixel is light comes in the scene's alpha, and it rises to twice the white at most
// (23/12/2026, on the LG C1: at the display's peak a sun or a flame loses its drawing).
namespace mk5hdr {
struct Settings {float paper=203,peak=1000,highlights=0,decode=0;};
// The display's own HDR data (EDID, CTA-861 HDR static metadata): whether it is there, whether it takes HLG (broadcast: a
// TV) and whether it states its peak.
struct Display {bool found=false,hlg=false,peak=false;};
inline Display display(const uint8_t* edid,size_t size){
 Display r;
 for(size_t block=128;block+128<=size;block+=128){
  if(edid[block]!=2)continue;
  const size_t end=block+std::min<size_t>(edid[block+2],127);
  for(size_t at=block+4;at<end;){
   const size_t length=edid[at]&31;
   if(edid[at]>>5==7&&length>=2&&at+length<end&&edid[at+1]==6){r.found=true;r.hlg=(edid[at+2]&8)!=0;r.peak=length>=4&&edid[at+4]!=0;return r;}
   at+=length+1;
  }
 }
 return r;
}
// Windows' stand-in for a display that states no peak. It comes and goes on one monitor (a Samsung G7: the SDR white after
// some starts, this after HDR is switched on again), and there it sends lights and whites far past what the panel shows.
constexpr float stand_in=1499;
// The peak of "auto": Windows' number, but paper white where it is only the stand-in on a PC monitor. A TV keeps it: it maps
// what it cannot show, and the emissives were approved on one.
inline float auto_peak(float windows,float paper,const Display& d){
 return std::abs(windows-stand_in)<1&&d.found&&!d.peak&&!d.hlg?paper:windows;
}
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
// The emissive gain at the wide colour's largest channel m (1 off the mask).
inline float emissive_gain(float m,const Settings& s){
 const float t=std::clamp((m-.12f)/.5f,0.f,1.f);
 return 1+std::max(0.f,s.peak*1.15f/s.paper-1)*t*t*(3-2*t);
}
// CPU reference of the shader in nits (BT.2020); `arcade` for a pixel of the game picture when the decode is set,
// `emissive` for one of them over an emissive pen.
inline mk5color::Rgb nits(uint32_t rgb,const Settings& s,bool arcade=false,bool emissive=false){
 const mk5color::Rgb e{float((rgb>>16)&255)/255,float((rgb>>8)&255)/255,float(rgb&255)/255};
 mk5color::Rgb c;
 if(arcade&&s.decode>0){for(int i=0;i<3;++i)c[i]=std::pow(e[i],s.decode);c=mk5color::wide(c,mk5color::p3_gamut);}
 else for(int i=0;i<3;++i)c[i]=srgb_linear(e[i]);
 const float m=std::max({c[0],c[1],c[2]}),gain=s.paper*expansion(m,s)*(arcade&&emissive&&s.decode>0?emissive_gain(m,s):1);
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
inline uint32_t encode(uint32_t rgb,const Settings& s,bool arcade=false,bool emissive=false){return pack(nits(rgb,s,arcade,emissive));}
constexpr char shader[]=R"HLSL(
Texture2D scene : register(t0);
cbuffer Hdr : register(b0) {float paper, peak, highlights, decode; float4 picture; float framed, curvature, frame_width, frame_height; float4 view;};
float srgbLinear(float c){return c<=.04045?c/12.92:pow((c+.055)/1.055,2.4);}
float3 pq(float3 nits){float3 y=pow(clamp(nits,0,10000)/10000,.1593017578125);return pow((.8359375+18.8515625*y)/(1+18.6875*y),78.84375);}
static const float3x3 bt2020=float3x3(.6274040,.3292820,.0433136,.0690970,.9195400,.0113612,.0163916,.0880132,.8955950);
#if MK5_ARCADE==2
Texture2D frame : register(t1);   // the TV frame or the user's PNG, drawn over the picture's corners
Texture2D emissive : register(t2);   // per frame pixel, not 0 over an emissive pen (frame_width 0: no mask)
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
        float e=0,room=max(0,peak*1.15/paper-1);
        if(frame_width>0){   // the frame pixel the main pass shows here: its uv, through the CRT's curvature
            precise float2 uv=(position.xy-view.xy)/view.zw;
            if(curvature>0){precise float2 xy=uv*2-1;uv=(xy*(1+curvature*xy.yx*xy.yx)+1)*.5;}
            if(all(uv>=0)&&all(uv<1)){float t=saturate((m-.12)/.5);e=emissive.Load(int3(int2(uv*float2(frame_width,frame_height)),0)).r>0?room*t*t*(3-2*t):0;}
        }
#ifdef MK5_STAGE
        {float t=saturate((m-.12)/.5);e=max(e,min(room,1)*(1-scene.Load(int3(p,0)).a)*t*t*(3-2*t));}   // the painted stage's own light (mk5_crt_shader.hpp unlit)
#endif
        float3 nits=mul(bt2020,c)*paper*(1+highlights*max(0,peak/paper-1)*m*m*m*m)*(1+e);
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
