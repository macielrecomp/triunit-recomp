#include "mk5_stage_bicubic.hpp"
#include <iostream>
#include <stdexcept>

int main(){try{
    constexpr unsigned width=9,height=7;
    std::vector<uint32_t> original,backdrop;
    for(unsigned i=0;i<width*height;++i){
        const uint32_t rgb=(((i*173+33)&255)<<16)|(((i*i*19+97)&255)<<8)|((i*53+9)&255);
        const bool scenery=(i%width+3*(i/width))%5!=2;
        original.push_back(0xff000000|(scenery?rgb:0x12cf34));
        backdrop.push_back(rgb|(scenery?mk5stage::scenery:0));
    }
    const auto composed=mk5stage::Bicubic4x(original,backdrop,width,height);
    if(composed.size()!=width*height*16)throw std::runtime_error("4x output geometry");
    uint64_t hash=14695981039346656037ull;
    for(unsigned y=0;y<height*4;++y)for(unsigned x=0;x<width*4;++x){
        const auto rgb=composed[y*width*4+x];
        const auto source=y/4*width+x/4;
        if(!(backdrop[source]&mk5stage::scenery) && rgb!=(original[source]&0xffffff))
            throw std::runtime_error("foreground texel changed");
        if((rgb&mk5stage::scenery)!=(backdrop[source]&mk5stage::scenery))
            throw std::runtime_error("scenery ownership changed");
        hash=(hash^(rgb&0xffffff))*1099511628211ull;
    }
    // Pillow BICUBIC RGB reference with the original foreground pasted at 4x.
    if(hash!=0x0715f4364935f689ull)throw std::runtime_error("bicubic reference mismatch");
    {   // a stage's rain and sconces at 4x: none, nothing changes; else the scenery's pixels alone, and only some
        constexpr unsigned w=60,h=60;std::vector<uint32_t> image(size_t(w)*h*16);
        for(size_t i=0;i<image.size();++i)image[i]=0x00203040u|((i/7)%3?mk5stage::scenery:0);
        const auto drawn=[&](const mk5stage::Dressing& d){
            auto out=image;mk5stage::DrawDressing4x(out,w,h,d);size_t changed=0;
            for(size_t i=0;i<out.size();++i)if(out[i]!=image[i]){++changed;if(!(image[i]&mk5stage::scenery)||(out[i]^image[i])>>24)throw std::runtime_error("the dressing left the scenery");}
            return changed;};
        mk5stage::Dressing d;d.rain={0,9,40,14,.2f,6,{90,100,120}};
        if(drawn(d))throw std::runtime_error("no rain drew something");
        d.rain.count=80;if(const auto n=drawn(d);!n||n>image.size()/4)throw std::runtime_error("rain coverage");
        d.rain.count=0;mk5stage::Sconce s;s.x=-6;s.y=8;d.sconces={s};
        if(drawn(d))throw std::runtime_error("a sconce drew off the wall");
        d.sconces[0].wall.fill(1);if(!drawn(d))throw std::runtime_error("a sconce on the wall is missing");
    }
    std::cout<<"PASS bicubic scenery, edge taps and foreground ownership\n";
    return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
