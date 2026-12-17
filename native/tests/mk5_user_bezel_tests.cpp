// mk5_user_bezel.hpp: the user's own TV frame for the SDL game window (no PNG, no GPU).
#include "mk5_user_bezel.hpp"
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
void verify(bool value,const char* why){if(!value)throw std::runtime_error(why);}
std::vector<uint32_t> framed(unsigned w,unsigned h,uint32_t frame,unsigned l,unsigned t,unsigned r,unsigned b){
    std::vector<uint32_t> p(size_t(w)*h,frame);
    for(unsigned y=t;y<b;++y)for(unsigned x=l;x<r;++x)p[size_t(y)*w+x]=0;
    return p;
}
}

int main(){
    using namespace mk5bezel;
    try{
        {   // 400 x 300 with a 4:3 hole, on an 800 x 600 output: twice the size, the hole becomes the game's rectangle
            Tv tv;tv.width=800;tv.height=600;
            const auto out=UserBezel(framed(400,300,0xffff0000u,100,75,300,225),400,300,tv);
            verify(out.size()==800u*600u,"the output's size");
            verify(tv.left==200&&tv.top==150&&tv.right==600&&tv.bottom==450&&tv.radius==0,"the game takes the hole, scaled");
            verify(out[0]==0xffff0000u&&out[size_t(300)*800+400]==0,"opaque frame, transparent screen");
        }
        {   // coverage of half or more is the frame, premultiplied over black; less is the screen
            Tv tv;tv.width=4;tv.height=3;
            std::vector<uint32_t> p(12,0x80ff8000u);p[5]=0x7fffffffu;
            const auto out=UserBezel(p,4,3,tv);
            verify(out[0]==0xff804000u,"0x80 coverage: colour times coverage over black");
            verify(out[5]==0,"0x7f coverage: screen");
        }
        {   // half the size: each output pixel is the average of the 2 x 2 it covers
            Tv tv;tv.width=2;tv.height=2;
            const std::vector<uint32_t> p{0xff000000u,0xffff0000u,0,0,  0xff000000u,0xffff0000u,0,0,
                                          0,0,0,0, 0,0,0,0};
            const auto out=UserBezel(p,4,4,tv);
            verify(out[0]==0xff800000u,"two black and two red: dark red");
            verify(out[1]==0&&out[2]==0&&out[3]==0,"the rest is the screen");
        }
        {   // a picture narrower than the output is centred: black, not screen, beside it
            Tv tv;tv.width=16;tv.height=6;
            const auto out=UserBezel(framed(8,6,0xff00ff00u,2,1,6,5),8,6,tv);
            verify(out[0]==0xff000000u&&out[4]==0xff00ff00u,"black bars beside the centred frame");
            verify(tv.left>=4&&tv.right<=12,"the game stays inside the hole");
        }
        {
            Tv tv;tv.width=10;tv.height=10;bool refused=false;
            try{UserBezel(std::vector<uint32_t>(16,0xffffffffu),4,4,tv);}catch(const std::runtime_error&){refused=true;}
            verify(refused,"a frame with no transparent area is refused");
            refused=false;try{UserBezel({},0,0,tv);}catch(const std::runtime_error&){refused=true;}
            verify(refused,"an empty picture is refused");
        }
        const auto axis=AreaAxis(3,2);
        verify(axis.size()==2&&axis[0].first==0&&axis[0].weight.size()==2&&std::abs(axis[0].weight[0]-2.f/3)<1e-6f&&std::abs(axis[1].weight[1]-2.f/3)<1e-6f,
               "3 pixels over 2: one and a half each");
    }catch(const std::exception& error){std::cerr<<"user-bezel: "<<error.what()<<"\n";return 1;}
    std::cout<<"user-bezel: ok\n";return 0;
}
