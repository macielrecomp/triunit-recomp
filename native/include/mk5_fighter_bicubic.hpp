#pragma once
#include "mk5_fighter_frame.hpp"

namespace mk5presentation {
struct ToneRepairs {std::vector<size_t> filled,edges;};
// Balance thin shadows and clustered highlights at native resolution, before either enlargement.
inline std::vector<uint32_t> FighterTones(const std::vector<uint32_t>& own,unsigned width,unsigned height,
                                          ToneRepairs* repairs=nullptr){
    auto argb=own;
    enum{None,Dark,White,Skin,Other};std::vector<uint8_t> kind(argb.size());
    for(size_t i=0;i<argb.size();++i)if(const uint32_t p=argb[i];p>>24){
        const float r=float(p>>16&255),g=float(p>>8&255),b=float(p&255),hi=std::max({r,g,b}),lo=std::min({r,g,b});
        kind[i]=lo>204&&hi-lo<30.6f?White:r>115&&r>g&&g>=b&&hi-lo>.1f*hi&&lo>.33f*hi&&g>.5f*r?Skin:hi>76.5f?Other:Dark;}
    constexpr int reach=3;
    for(int y=0;y<int(height);++y)for(int x=0;x<int(width);++x){
        const size_t i=size_t(y)*width+unsigned(x);
        // A dark fringe ending in a grey matte pixel beside a skin highlight looks like a notch at 8x.
        // Taper the fringe into the adjacent skin without extending the cut-out into the background.
        if(kind[i]==Other && y>=3 && y+1<int(height) && kind[i+width]==Skin &&
           kind[i-width]==Dark && kind[i-2*width]==Dark){
            const int step=(x==0||!kind[i-1])?1:-1;
            const auto inner=[&](size_t j){return size_t(ptrdiff_t(j)+step);};
            const auto edge=[&](size_t j){return x==0||x+1==int(width)||!kind[size_t(ptrdiff_t(j)-step)];};
            const auto r=own[i]>>16&255,g=own[i]>>8&255,b=own[i]&255;
            if(x+step>=0&&x+step<int(width)&&std::max({r,g,b})-std::min({r,g,b})<24&&
               edge(i)&&kind[inner(i)]==White&&edge(i-width)&&edge(i-2*width)&&
               kind[inner(i-width)]==Skin&&kind[inner(i-2*width)]==Skin){
                if(repairs&&edge(i+width))repairs->edges.push_back(i);
                for(unsigned k=0;k<=3;++k){
                    const size_t j=i-k*width;
                    if(k==3&&(!edge(j)||kind[j]!=Dark||kind[inner(j)]!=Skin))break;
                    uint32_t pixel=own[j]&0xff000000u;
                    for(unsigned c=0;c<24;c+=8){
                        const unsigned cheek=own[i+width]>>c&255,adjacent=own[inner(j)]>>c&255;
                        pixel|=(((2*cheek+adjacent)*(15-k*k)+22)/45)<<c;
                    }
                    argb[j]=pixel;
                    if(repairs)repairs->filled.push_back(j);
                }
                // Soften the hard diagonal below the highlight, keeping the jaw and mouth untouched.
                for(int v=1;v<=4&&y+v<int(height);++v)for(int u=0;u<=2;++u){
                    if(x+step*u<0||x+step*u>=int(width))break;
                    const size_t j=size_t(y+v)*width+unsigned(x+step*u);
                    const unsigned red=own[j]>>16&255,green=own[j]>>8&255,blue=own[j]&255;
                    if(kind[j]!=Skin&&!(kind[j]==Other&&red>green&&green>blue&&blue>red/8))continue;
                    const int weight=(5-v)*(4-u);
                    uint32_t pixel=own[j]&0xff000000u;
                    for(unsigned c=0;c<24;c+=8){
                        const int base=int(own[j]>>c&255),lit=int(own[inner(i-width)]>>c&255);
                        pixel|=uint32_t(base+std::max(0,lit-base)*weight/16)<<c;
                    }
                    argb[j]=pixel;
                    if(repairs)repairs->filled.push_back(j);
                }
            }
        }
        // A thin shadow between skin tones needs some reflected light to keep its shape at large scales, and no more: an eye, a nostril is one.
        const auto pale=[&](size_t j){return kind[j]==Skin||kind[j]==White;};
        float shadow=0;
        if(kind[i]==Dark){
            const auto across=[&](unsigned at,unsigned size,unsigned step){
                if(!at||at+1>=size)return 0.f;
                if(pale(i-step)&&pale(i+step))return .20f;
                if(at>1&&at+2<size&&kind[i-step]&&kind[i+step]&&pale(i-2*step)&&pale(i+2*step))return .10f;
                return 0.f;
            };
            shadow=std::max(across(unsigned(x),width,1),across(unsigned(y),height,width));
        }
        if(!shadow && kind[i]!=White && !(kind[i]==Skin && (own[i]>>16&255)>231))continue;
        float count[5]={},skin[3]={};
        for(int v=std::max(0,y-reach);v<=std::min(int(height)-1,y+reach);++v)for(int u=std::max(0,x-reach);u<=std::min(int(width)-1,x+reach);++u){
            const size_t j=size_t(v)*width+unsigned(u);count[kind[j]]+=1;if(kind[j]==Skin)for(int c=0;c<3;++c)skin[c]+=float(own[j]>>(16-8*c)&255);}
        if(count[Skin]<4||count[Skin]<=count[Other])continue;
        const float share=std::min(1.f,2*(count[Skin]-count[Other])/count[Skin]);
        const float peak=std::clamp((count[White]-1)*.5f,0.f,1.f)*share;
        const float tint=kind[i]==White?.68f*share:0;
        uint32_t to=own[i]&0xff000000u;
        for(int c=0;c<3;++c){
            const float value=float(own[i]>>(16-8*c)&255);
            const float out=shadow?value+shadow*share*(skin[c]/count[Skin]-value):
                value*(1-.075f*peak)*(1-tint*(1-skin[c]/skin[0]));
            to|=uint32_t(out+.5f)<<(16-8*c);
        }
        argb[i]=to;
    }
    return argb;
}

inline std::vector<uint32_t> ScaleFighter4x(const FighterLayer& pose){
    if(!pose.width || !pose.height || pose.pixels.size()!=size_t(pose.width)*pose.height)
        throw std::logic_error("MK5 fighter pose geometry");
    constexpr unsigned scale=mk5stage::scale;
    // Only an opaque cut-out is a digitized pose. Leave portraits, lights and translucent layers alone.
    const bool body=!pose.light&&!pose.thrown&&
        std::any_of(pose.pixels.begin(),pose.pixels.end(),[](uint32_t p){return !(p>>24);})&&
        std::all_of(pose.pixels.begin(),pose.pixels.end(),[](uint32_t p){return !(p>>24)||(p>>24)==255;});
    const auto toned=body?FighterTones(pose.pixels,pose.width,pose.height):std::vector<uint32_t>{};
    const auto& pixels=body?toned:pose.pixels;
    const auto w=pose.width+2*fighter_margin,h=pose.height+2*fighter_margin;
    const auto stride=w*scale;
    const auto xtaps=mk5stage::BicubicAxis(w),ytaps=mk5stage::BicubicAxis(h);
    std::vector<uint32_t> horizontal(size_t(stride)*h);
    std::vector<uint32_t> row(w);
    for(unsigned y=0;y<pose.height;++y){
        for(unsigned x=0;x<pose.width;++x){
            const auto pixel=pixels[size_t(y)*pose.width+x];
            const auto alpha=pixel>>24;
            if(alpha==0 || alpha==255){
                row[x+fighter_margin]=alpha?pixel:0;
                continue;
            }
            uint32_t premultiplied=alpha<<24;
            for(unsigned shift=0;shift<24;shift+=8)
                premultiplied|=((((pixel>>shift)&255)*alpha+127)/255)<<shift;
            row[x+fighter_margin]=premultiplied;
        }
        auto* output=horizontal.data()+size_t(y+fighter_margin)*stride;
        for(unsigned x=0;x<stride;++x){
            const auto& t=xtaps[x];
            output[x]=mk5stage::BicubicPixel<4>(row[t.index[0]],row[t.index[1]],
                                               row[t.index[2]],row[t.index[3]],t);
        }
    }
    std::vector<uint32_t> result(size_t(stride)*h*scale);
    mk5stage::ForRows(h*scale,[&](unsigned y){
        const auto& t=ytaps[y];
        const auto* a=horizontal.data()+size_t(t.index[0])*stride;
        const auto* b=horizontal.data()+size_t(t.index[1])*stride;
        const auto* c=horizontal.data()+size_t(t.index[2])*stride;
        const auto* d=horizontal.data()+size_t(t.index[3])*stride;
        auto* output=result.data()+size_t(y)*stride;
        for(unsigned x=0;x<stride;x+=scale)
#ifdef MK5_BICUBIC_SSE2
            _mm_storeu_si128(reinterpret_cast<__m128i*>(output+x),mk5stage::BicubicTile<4>(a+x,b+x,c+x,d+x,t));
#else
            mk5stage::BicubicTile<4>(output+x,a+x,b+x,c+x,d+x,t);
#endif
        for(unsigned x=0;x<stride;++x){
            const auto pixel=output[x];
            const auto alpha=pixel>>24;
            if(alpha && alpha!=255){
                uint32_t straight=alpha<<24;
                for(unsigned shift=0;shift<24;shift+=8)
                    straight|=std::min(255u,255*((pixel>>shift)&255)/alpha)<<shift;
                output[x]=straight;
            }
        }
    });
    return result;
}

// `large`: per layer, not zero where it is drawn at 8x instead (mk5_fighter_8x.hpp) and left out here.
// In a frame with a light, 254 is the alpha of its whole pixels and 255 of all others'. What covers half a pixel decides.
inline bool LightHere(const FighterLayer& layer,uint32_t alpha,uint32_t under){return alpha>=128?layer.light:under>>24==254;}
inline uint32_t LightMark(uint32_t pixel,bool light){return pixel>>24<254?pixel:(pixel&0xffffff)|(light?254u:255u)<<24;}
inline void ComposeFighters4x(std::vector<uint32_t>& image,unsigned width,unsigned height,
                              const std::vector<FighterLayer>& layers,
                              const std::vector<uint64_t>& opaque_order={},const std::vector<uint8_t>& large={},bool scene=false){
    constexpr int scale=mk5stage::scale;
    const int w=int(width)*scale,h=int(height)*scale;
    if(!width || !height || image.size()!=size_t(w)*h ||
       (!opaque_order.empty() && opaque_order.size()!=size_t(width)*height))
        throw std::logic_error("MK5 fighter frame geometry");
    const bool lit=scene&&std::any_of(layers.begin(),layers.end(),[](const FighterLayer& l){return l.light;});
    for(const auto& layer:layers){
        if(!layer.width || !layer.height || layer.pixels.size()!=size_t(layer.width)*layer.height)
            throw std::logic_error("MK5 fighter layer geometry");
        if(const size_t at=size_t(&layer-layers.data());at<large.size()&&large[at])continue;
        const int margin=layer.smooth?fighter_margin:0;
        const int left=(layer.x-margin)*scale,top=(layer.y-margin)*scale;
        const int stride=(int(layer.width)+2*margin)*scale;
        const int bottom=top+(int(layer.height)+2*margin)*scale;
        const auto scaled=layer.smooth?ScaleFighter4x(layer):std::vector<uint32_t>{};
        const int first=std::max(0,top),last=std::min(h,bottom);
        if(first<last)mk5stage::ForRows(unsigned(last-first),[&](unsigned row){const int y=first+int(row);
            for(int x=std::max(0,left);x<std::min(w,left+stride);++x){
                if(!layer.mask.empty()&&!layer.mask[size_t((y-top)/scale)*(layer.width+2*fighter_margin)+unsigned((x-left)/scale)])continue;
                const auto source=layer.smooth?scaled[size_t(y-top)*stride+x-left]:
                    layer.pixels[size_t((y-top)/scale)*layer.width+(x-left)/scale];
                const auto alpha=source>>24;
                if(!alpha)continue;
                if(!opaque_order.empty() && opaque_order[size_t(y/scale)*width+x/scale]>=layer.order)
                    continue;
                auto& dest=image[size_t(y)*w+x];
                const bool light=LightHere(layer,alpha,dest);
                if(alpha==255){dest=lit?LightMark(source,light):source;continue;}
                // Over the GPU's scene (SceneBase4x) the coverage adds up in the alpha; over a pixel of its own (1/255) it is whole.
                const uint32_t under=dest>>24;uint32_t result=scene&&under!=1?std::max(2u,alpha+(under*(255-alpha)+127)/255)<<24:0xff000000;
                for(unsigned shift=0;shift<24;shift+=8){
                    const auto from=(source>>shift)&255,over=(dest>>shift)&255;
                    result|=((from*alpha+over*(255-alpha)+127)/255)<<shift;
                }
                dest=lit?LightMark(result,light):result;
            }
        });
    }
}

// What lies over a stage painted on the GPU, before the fighters: nothing on the scenery, each other pixel its colour with
// alpha 1/255 (the shader shows the source image there).
inline void SceneBase4x(const mk5stage::StagePass& stage,const std::vector<uint32_t>& colours,unsigned width,unsigned height,std::vector<uint32_t>& result){
    constexpr unsigned scale=mk5stage::scale;if(stage.kinds.size()!=size_t(width)*height||colours.size()!=stage.kinds.size())throw std::logic_error("MK5 stage pass geometry");
    result.resize(stage.kinds.size()*scale*scale);
    mk5stage::ForRows(height*scale,[&](unsigned y){for(unsigned x=0;x<width;++x){const size_t i=size_t(y/scale)*width+x;
        std::fill_n(result.data()+size_t(y)*width*scale+x*scale,scale,stage.kinds[i]&mk5stage::kStageFront?0x01000000u|(colours[i]&0xffffff):0u);}});
}
// The arcade's scenery beside what lies over a painted stage takes that one's colour: the filters read across a pixel's edge, and
// the hidden scenery showed there as a line of light.
inline void HideBeside(const mk5stage::StagePass& stage,std::vector<uint32_t>& colours,unsigned width){
    const size_t n=std::min(stage.kinds.size(),colours.size());const auto front=[&](size_t i){return (stage.kinds[i]&mk5stage::kStageFront)!=0;};
    // A read that rounds goes right or down: the pixel on the left is the one meant, then the one above.
    for(size_t i=0;i<n;++i)if(!front(i)){const unsigned x=unsigned(i%width);
        if(x&&front(i-1))colours[i]=colours[i-1];else if(i>=width&&front(i-width))colours[i]=colours[i-width];
        else if(x+1<width&&i+1<n&&front(i+1))colours[i]=colours[i+1];else if(i+width<n&&front(i+width))colours[i]=colours[i+width];}
}
// Into result (every pixel written; mk5stage::Bicubic4x keeps a same-sized result's memory).
inline void ComposeFighterFrame4x(const FighterFrame& frame,unsigned width,unsigned height,std::vector<uint32_t>& result,
                                  const std::vector<uint8_t>& large={}){
    constexpr unsigned scale=mk5stage::scale;
    const size_t area=size_t(width)*height;
    if(!frame.serial || frame.underlay.size()!=area || frame.covered.size()!=area ||
       frame.opaque_order.size()!=area || frame.layers.empty())
        throw std::logic_error("MK5 incomplete fighter frame");
    if(frame.backdrop.empty())result.resize(area*scale*scale);
    else mk5stage::Bicubic4x(frame.underlay,frame.backdrop,width,height,result);
    mk5stage::ForRows(height*scale,[&](unsigned y){
        for(unsigned x=0;x<width;++x){
            const auto pixel=size_t(y/scale)*width+x;
            auto* tile=result.data()+size_t(y)*width*scale+x*scale;
            if(frame.backdrop.empty())std::fill_n(tile,scale,frame.underlay[pixel]&0xffffff);
            if(frame.covered[pixel])
                for(unsigned dx=0;dx<scale;++dx)tile[dx]|=0xff000000;
        }
    });
    mk5stage::DrawDressing4x(result,width,height,frame.dressing);
    ComposeFighters4x(result,width,height,frame.layers,frame.opaque_order,large);
}
inline std::vector<uint32_t> ComposeFighterFrame4x(const FighterFrame& frame,unsigned width,unsigned height){
    std::vector<uint32_t> result;ComposeFighterFrame4x(frame,width,height,result);return result;
}
}
