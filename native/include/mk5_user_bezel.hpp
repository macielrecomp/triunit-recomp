#pragma once
// The user's own TV frame (custom_bezel/<game>/bezel.png, never shipped) at the output size, for the SDL game window:
// mk5_window.cpp's load_user_bezel without WIC. The picture (0xAARRGGBB words, as read) is premultiplied, scaled to fit
// the output keeping its shape by the area each output pixel covers (WIC's Fant interpolation, which mk5_window.cpp uses,
// averages areas too; the results may differ by rounding), centred, opaque over black where its coverage is half or more
// and transparent elsewhere. The game takes the largest centred 4:3 rectangle inside the transparent area: `tv` receives
// that rectangle (radius 0: the user's frame has its own corners).
#include "mk5_bezel.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace mk5bezel {
// The source pixels each of `out` pixels covers when `in` are spread over them, with their shares (summing to 1).
struct AreaTap {unsigned first=0;std::vector<float> weight;};
inline std::vector<AreaTap> AreaAxis(unsigned in,unsigned out){
    std::vector<AreaTap> taps(out);
    const double step=double(in)/double(out);
    for(unsigned i=0;i<out;++i){
        const double start=i*step,end=(i+1)*step;
        auto& tap=taps[i];tap.first=unsigned(std::floor(start));
        for(unsigned j=tap.first;j<in&&double(j)<end;++j)
            tap.weight.push_back(float((std::min(end,double(j+1))-std::max(start,double(j)))/step));
    }
    return taps;
}
inline std::vector<uint32_t> UserBezel(const std::vector<uint32_t>& argb,unsigned iw,unsigned ih,Tv& tv){
    if(!iw||!ih||iw>16384||ih>16384||argb.size()!=size_t(iw)*ih)throw std::runtime_error("custom frame image must be 1 to 16384 pixels per side");
    if(tv.width<=0||tv.height<=0)throw std::runtime_error("custom frame output size");
    const double s=std::min(double(tv.width)/iw,double(tv.height)/ih);
    const unsigned sw=std::max(1u,unsigned(std::lround(iw*s))),sh=std::max(1u,unsigned(std::lround(ih*s)));
    // Premultiplied channels (B, G, R, A) as floats, scaled across, then down.
    std::vector<float> source(size_t(iw)*ih*4);
    for(size_t i=0;i<argb.size();++i){
        const uint32_t p=argb[i];const float a=float(p>>24);
        for(unsigned c=0;c<3;++c)source[i*4+c]=float((p>>(8*c))&255)*a/255.f;
        source[i*4+3]=a;
    }
    const auto across=AreaAxis(iw,sw),down=AreaAxis(ih,sh);
    std::vector<float> wide(size_t(sw)*ih*4,0.f);
    for(unsigned y=0;y<ih;++y)for(unsigned x=0;x<sw;++x){
        const auto& t=across[x];float* out=&wide[(size_t(y)*sw+x)*4];
        for(size_t k=0;k<t.weight.size();++k){const float* in=&source[(size_t(y)*iw+t.first+k)*4];for(unsigned c=0;c<4;++c)out[c]+=in[c]*t.weight[k];}
    }
    std::vector<uint32_t> pixels(size_t(tv.width)*size_t(tv.height),0xff000000u);
    const int ox=(tv.width-int(sw))/2,oy=(tv.height-int(sh))/2;int l=tv.width,t=tv.height,r=0,b=0;
    for(unsigned y=0;y<sh;++y){
        const auto& tap=down[y];
        for(unsigned x=0;x<sw;++x){
            float v[4]{};
            for(size_t k=0;k<tap.weight.size();++k){const float* in=&wide[(size_t(tap.first+k)*sw+x)*4];for(unsigned c=0;c<4;++c)v[c]+=in[c]*tap.weight[k];}
            const auto byte=[](float f){return uint32_t(std::clamp(std::lround(f),0L,255L));};
            auto& out=pixels[size_t(oy+int(y))*size_t(tv.width)+size_t(ox+int(x))];
            if(byte(v[3])<128){out=0;l=std::min(l,ox+int(x));t=std::min(t,oy+int(y));r=std::max(r,ox+int(x)+1);b=std::max(b,oy+int(y)+1);}
            else out=0xff000000u|byte(v[2])<<16|byte(v[1])<<8|byte(v[0]);   // premultiplied: the frame over black
        }
    }
    if(r<=l||b<=t)throw std::runtime_error("custom frame image has no transparent screen area");
    const int h=std::min(b-t,(r-l)*3/4),w=h*4/3;
    tv.left=l+(r-l-w)/2;tv.right=tv.left+w;tv.top=t+(b-t-h)/2;tv.bottom=tv.top+h;tv.radius=0;
    return pixels;
}
}
