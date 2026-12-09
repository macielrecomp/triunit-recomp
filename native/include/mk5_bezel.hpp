#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace mk5bezel {
// Game frame: two brushed-metal speaker panels with red neon trims beside a dark screen channel, drawn in code after a
// reference picture chosen by the user (the picture is not read or shipped). Units below are the reference's 2000x1125
// pixels, the right half the mirror of the left; the glass is the game's exact 4:3 opening, 1097 units high (97.5% of the
// screen height), centred.
struct Tv {int width=0,height=0,left=0,top=0,right=0,bottom=0;float scale=1,ox=0,oy=0,radius=0;};
constexpr float kWidth=2000,kHeight=1125,kGlassHeight=1097,kGlassRadius=5;
inline Tv tv_layout(int width,int height){
 Tv t;t.width=width;t.height=height;t.scale=std::min(float(height)/kHeight,float(width)/kWidth);
 t.ox=float(width)*.5f-kWidth*.5f*t.scale;t.oy=float(height)*.5f-kHeight*.5f*t.scale;
 const int h=std::max(3,int(std::lround(kGlassHeight*t.scale))),w=int(std::lround(float(h)*4/3));
 t.left=(width-w)/2;t.right=t.left+w;t.top=(height-h)/2;t.bottom=t.top+h;
 t.radius=kGlassRadius*t.scale;return t;
}
// Signed distance to a rounded rectangle (negative inside).
inline float rounded(float x,float y,float l,float t,float r,float b,float radius){
 const float qx=std::max(l+radius-x,x-(r-radius)),qy=std::max(t+radius-y,y-(b-radius));
 return std::hypot(std::max(qx,0.f),std::max(qy,0.f))+std::min(std::max(qx,qy),0.f)-radius;
}
// The game shows through the glass: the pixel centre inside the rounded opening.
inline bool glass(const Tv& t,int x,int y){
 return rounded(float(x)+.5f,float(y)+.5f,float(t.left),float(t.top),float(t.right),float(t.bottom),t.radius)<0;
}
namespace detail {
using Rgb=std::array<float,3>;
constexpr Rgb hex(uint32_t c){return {float(c>>16&255)/255,float(c>>8&255)/255,float(c&255)/255};}
inline Rgb mix(Rgb a,Rgb b,float k){k=std::clamp(k,0.f,1.f);return {a[0]+(b[0]-a[0])*k,a[1]+(b[1]-a[1])*k,a[2]+(b[2]-a[2])*k};}
inline Rgb scale(Rgb a,float k){return {a[0]*k,a[1]*k,a[2]*k};}
inline Rgb add(Rgb a,Rgb b,float k){return {a[0]+b[0]*k,a[1]+b[1]*k,a[2]+b[2]*k};}
inline float smooth(float a,float b,float x){x=std::clamp((x-a)/(b-a),0.f,1.f);return x*x*(3-2*x);}
inline float hash(int x,int y){uint32_t h=uint32_t(x)*0x8da6b343u^uint32_t(y)*0xd8163841u;h=(h^(h>>13))*0x5bd1e995u;return float((h^(h>>15))&0xffffff)/16777216.f;}
inline float noise(float x,float y){
 const int ix=int(std::floor(x)),iy=int(std::floor(y));const float fx=x-float(ix),fy=y-float(iy);
 const float sx=fx*fx*(3-2*fx),sy=fy*fy*(3-2*fy);
 const float a=hash(ix,iy)+(hash(ix+1,iy)-hash(ix,iy))*sx,b=hash(ix,iy+1)+(hash(ix+1,iy+1)-hash(ix,iy+1))*sx;
 return a+(b-a)*sy;
}
// Distance from the point (along, across) to the segment from..to of the axis it runs along.
inline float capsule(float along,float across,float from,float to){return std::hypot(across,along-std::clamp(along,from,to));}
// Brushed metal of a panel by height (lit around its middle), slightly brighter towards the glass.
inline Rgb metal(float x,float y){
 constexpr float at[]={40,300,440,540,700,900,1110};
 constexpr uint32_t c[]={0x2b2f37,0x2a2d33,0x30343b,0x2d2f36,0x202329,0x1c1d23,0x181a1e};
 size_t k=0;while(k+2<std::size(at)&&y>at[k+1])++k;
 Rgb m=mix(hex(c[k]),hex(c[k+1]),(y-at[k])/(at[k+1]-at[k]));
 return scale(m,(.96f+.12f*smooth(14,251,x))*(.9f+.2f*noise(x*.9f,y*.004f+x*.37f)));
}
// The left half at reference point (x,y); gl, gt, gb: the glass's left, top and bottom; px: reference units per pixel.
inline Rgb half(float x,float y,float gl,float gt,float gb,float px){
 const float aa=std::max(px,1.f)*.5f;
 Rgb c=mix(hex(0x16171b),hex(0x07090a),smooth(0,kHeight,y));
 // The channel around the glass: lit outer lip above and beside it, a faint inner ring, darker under the glass.
 const float ch=rounded(x,y,gl-11,gt-11,kWidth-gl+11,gb+10,16);
 if(ch<aa){
  Rgb s=mix(hex(0x0c0e12),hex(0x050508),smooth(gb-2,gb+2,y));
  s=mix(s,hex(0x282a2e),.9f*std::exp(-std::abs(ch+.6f)/.7f)*(y<gt?1.f:y>gb?0.f:.6f));
  s=mix(s,hex(0x181a1c),.6f*std::exp(-std::abs(rounded(x,y,gl,gt,kWidth-gl,gb,kGlassRadius)-2.5f)/.6f));
  c=mix(c,s,smooth(aa,-aa,ch));
 }
 const float panel=rounded(x,y,14,14,251.5f,1111,11);
 if(panel>0)c=scale(c,1-.45f*std::exp(-panel/4));   // its shadow on the wall
 if(panel<aa){
  Rgb m=metal(x,y);
  const float grille=rounded(x,y,31,442,234.5f,901,12);
  if(grille<1.5f){
   if(grille<0)m=scale(m,.96f);
   m=mix(m,hex(0x22262c),std::exp(-std::abs(grille+.5f)/.7f));
   const int row=int(std::lround((y-457)/11.52f));
   if(grille<-3&&row>=0&&row<=37){
    const float shift=row&1?6.65f:0;const int col=int(std::lround((x-45.5f-shift)/13.3f));
    if(col>=0&&col<=(row&1?12:13)){
     const float hx=45.5f+shift+float(col)*13.3f,hy=457+float(row)*11.52f,d=std::hypot(x-hx,y-hy);
     m=mix(m,mix(hex(0x07080b),hex(0x1a1c22),smooth(-4,4,y-hy)*.6f),smooth(4.1f+aa,4.1f-aa,d));
    }
   }
  }
  for(const float sx:{40.5f,225.f})for(const float sy:{39.5f,1084.f}){
   const float r=std::hypot(x-sx,y-sy);if(r>8)continue;
   Rgb s=mix(hex(0x40434b),hex(0x30333a),smooth(-7,7,y-sy));
   s=mix(s,hex(0x20232b),smooth(5.8f,7,r));
   s=mix(s,hex(0x090c13),smooth(3.2f+aa,3.2f-aa,r));
   m=mix(m,s,smooth(7+aa,7-aa,r));
  }
  m=mix(m,hex(0x6e6f76),std::exp(-std::abs(panel+.7f)/.8f)*(.85f-.55f*y/kHeight));   // the lit rim
  const float dash=capsule(x,y-947.75f,81,184.5f)-2.9f;
  m=add(m,hex(0x500a0c),std::exp(-std::max(dash,0.f)/3.5f));
  m=mix(m,mix(hex(0xfa5258),hex(0xc04a50),smooth(-2.9f,0,dash)),smooth(aa,-aa,dash));
  c=mix(c,m,smooth(aa,-aa,panel));
 }
 // The neon trim between the panel and the glass, glowing on both.
 const float neon=capsule(y,x-248.6f,110,1015);
 c=add(c,hex(0xa01e22),std::exp(-neon/7));
 return mix(c,hex(0xffd4e0),smooth(2.4f,1.f,neon));
}
}
// The frame at output pixel (x,y), 0xAARRGGBB: alpha 0 on the glass (the game), 255 elsewhere.
inline uint32_t tv_pixel(const Tv& t,int x,int y){
 if(glass(t,x,y))return 0;
 const float pixel=1/t.scale,rx=(float(x)+.5f-t.ox)*pixel,ry=(float(y)+.5f-t.oy)*pixel;
 const detail::Rgb c=detail::half(std::min(rx,kWidth-rx),ry,(float(t.left)-t.ox)*pixel,(float(t.top)-t.oy)*pixel,(float(t.bottom)-t.oy)*pixel,pixel);
 uint32_t out=0xff000000u;
 for(int i=0;i<3;++i)out|=uint32_t(std::lround(std::clamp(c[size_t(i)],0.f,1.f)*255))<<(16-8*i);
 return out;
}
// Launcher window sides (not the game frame): procedural metal/ruby/gold frame, rendered only outside the content rectangle.
// Emit accepts (left, top, right, bottom, red, green, blue). No assets or I/O.
template<class Emit> void draw(int width,int height,int left,int top,int right,int bottom,Emit emit){
 auto rect=[&](int l,int t,int r,int b,float red,float green,float blue){
  l=std::max(0,l);t=std::max(0,t);r=std::min(width,r);b=std::min(height,b);if(l>=r||t>=b)return;
  auto part=[&](int x,int y,int z,int w){if(x<z&&y<w)emit(x,y,z,w,red,green,blue);};
  part(l,t,r,std::min(b,top));part(l,std::max(t,bottom),r,b);
  const int y=std::max(t,top),end=std::min(b,bottom);part(l,y,std::min(r,left),end);part(std::max(l,right),y,r,end);
 };
 rect(0,0,width,height,.018f,.022f,.03f);
 const int unit=std::max(1,height/720);
 for(int y=0;y<height;y+=24*unit){
  rect(0,y,width,y+unit,.026f,.031f,.042f);
  const int reach=std::max(8*unit,left/2);const int step=(y/(24*unit))%5;
  rect(std::max(0,left-reach)+step*unit,y,left-9*unit,y+3*unit,.22f,.025f,.018f);
  rect(right+9*unit,y,std::min(width,right+reach)-step*unit,y+3*unit,.22f,.025f,.018f);
 }
 for(int side:{left-6*unit,right+3*unit})rect(side,0,side+3*unit,height,.46f,.23f,.065f);
 for(int side:{left-2*unit,right})rect(side,top,side+2*unit,bottom,.09f,.008f,.005f);
 rect(left-6*unit,top-4*unit,right+6*unit,top,.46f,.23f,.065f);
 rect(left-6*unit,bottom,right+6*unit,bottom+4*unit,.46f,.23f,.065f);
}
}
