#pragma once
// The Remastered fighters at 8x. A fighter layer whose upscaled version exists is drawn from it, over the 4x picture; the
// others from StandIn, and what that leaves out stays 4x bicubic. The versions are made outside the game
// (tools/remaster/sprites.py).
#include "mk5_fighter_bicubic.hpp"
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <unordered_set>

namespace mk5presentation {
inline constexpr unsigned large_scale=8;
// A layer's 8x version: colour times coverage and coverage (BGRA), fighter_margin pixels of border on every side.
struct LargeFighter {unsigned width=0,height=0;std::vector<uint32_t> pixels;};
using LargeFighters=std::vector<std::shared_ptr<const LargeFighter>>;   // one per layer of a frame; empty: none
struct LargeBox {int left,top,right,bottom;};   // of the 8x frame
struct LargeTile {int x=0,y=0;unsigned width=0,height=0;std::vector<uint32_t> pixels;std::vector<LargeBox> drawn;std::vector<uint8_t> cells;};   // a rectangle of the 8x frame; drawn: the boxes that hold all its pixels (DrawnBoxes); cells: a byte for each kDrawnCell square, 0 where ComposeFighters8x put none
inline constexpr unsigned kDrawnCell=64;

// What names a layer's 8x version: its size and pixels (FNV-1a), wherever it is on the screen.
// shortcut: 64 bits and the pixels are not compared; a clash would draw another pose's picture, take a longer key if one is ever seen.
inline uint64_t LayerKey(unsigned width,unsigned height,const std::vector<uint32_t>& pixels){
    uint64_t hash=14695981039346656037ull;
    const auto mix=[&hash](uint32_t value){hash=(hash^value)*1099511628211ull;};
    mix(width);mix(height);
    if(width==55&&height==70)mix(2);   // MK2's select portraits: drawn by a rule of their own since 24/12/2026 (sprites.py's portrait); the pictures of before are not theirs
    for(const auto pixel:pixels)mix(pixel);
    return hash;
}
inline uint64_t LayerKey(const FighterLayer& layer){return LayerKey(layer.width,layer.height,layer.pixels);}
// A fighter who faces the other way is the same pose: one refined picture serves both, read turned for the other. The two keys'
// smaller one names what is left for the tool and its frames in seen.txt.
inline void Turn(std::vector<uint32_t>& pixels,unsigned width){for(size_t row=0;row+width<=pixels.size();row+=width)std::reverse(pixels.begin()+ptrdiff_t(row),pixels.begin()+ptrdiff_t(row+width));}
inline uint64_t TurnedKey(unsigned width,unsigned height,std::vector<uint32_t> pixels){Turn(pixels,width);return LayerKey(width,height,pixels);}
// A pose cut by a side of the picture (FighterLayer::cut) is another one at every step: a session left hundreds that no other asked
// for again. It is left for the tool once a session showed it for kCutFrames frames (a body lying at the edge); StandIn draws it until then.
inline constexpr uint64_t kCutFrames=60;

// The fighters of the three games (fighters_8x/mk1, mk2, mk3) are drawn refined since 27/12/2026: the game asks with "L8X2" and reads <key>-2.png; until the
// tool made it, the <key>.png of before stands in and the layer is asked for all the same (tools/remaster/sprites.py's FINE).
inline constexpr uint32_t kRefinedMagic=0x3258384c;
inline bool Refined(const std::filesystem::path& folder){const auto game=folder.filename();return game=="mk1"||game=="mk2"||game=="mk3";}

// Per place inside a pixel at 8x, four taps from the pixel two (the first half) or one before: Catmull-Rom, then a B-spline.
inline std::array<std::array<std::array<float,4>,2>,large_scale> Taps(){
    std::array<std::array<std::array<float,4>,2>,large_scale> taps;constexpr int scale=large_scale;
    for(int k=0;k<scale;++k){
        const float t=(k+.5f)/scale+(k<scale/2?.5f:-.5f),u=1-t,t2=t*t,t3=t2*t;
        taps[k]={{{(-t3+2*t2-t)/2,(3*t3-5*t2+2)/2,(-3*t3+4*t2+t)/2,(t3-t2)/2},{u*u*u/6,(3*t3-6*t2+4)/6,(-3*t3+3*t2+3*t+1)/6,t3/6}}};
    }
    return taps;
}

// The refined pictures (sprites.py's FINE) smooth along every edge, and a face is smaller than that reach: a scar, an eye went and
// skin was left all but white. Here, as a picture is read, each pixel of the arcade's gets its own colour back where the picture's
// mean is more than kKept away, spread by the cubic and never past the colours around it, the whites as FighterTones has them. On the
// store's thread, some 5 ms for a body. A portrait (no empty pixel) is left alone.
// A face is some 16 pixels wide: the networks draw it as a mask, two eyes one bar, a mouth one block. Among skin (kFaceReach pixels
// around) the picture stays close to the arcade's own pixels enlarged; clothes and metal keep its smooth edges.
inline constexpr float kKept=.05f*255;
inline constexpr int kFaceReach=4;
inline void KeepArcade(LargeFighter& art,const std::vector<uint32_t>& argb,unsigned width,unsigned height){
    constexpr int margin=fighter_margin,scale=large_scale,ring=2;
    const int w=int(width)+2*margin,h=int(height)+2*margin,W=w*scale,s=w+2*ring;
    if(argb.size()!=size_t(width)*height||int(art.width)!=W||int(art.height)!=h*scale||art.pixels.size()!=size_t(art.width)*art.height||
       std::none_of(argb.begin(),argb.end(),[](uint32_t p){return !(p>>24);}))return;
    using Colour=std::array<float,3>;const size_t area=size_t(s)*unsigned(h+2*ring);
    std::vector<Colour> own(area),wanted,seen(area),add(area),low(area),high(area);std::vector<uint8_t> in(area),kept(area);
    const auto at=[&](int x,int y){return size_t(y+ring)*unsigned(s)+unsigned(x+ring);};
    const auto body=[&](auto&& each){for(int y=margin;y<h-margin;++y)for(int x=margin;x<w-margin;++x)if(const size_t i=at(x,y);in[i])each(i,x,y);};
    for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x)if(const uint32_t p=argb[size_t(y)*width+x];p>>24){
        const size_t i=at(int(x)+margin,int(y)+margin);in[i]=1;own[i]={float(p>>16&255),float(p>>8&255),float(p&255)};}
    const auto apart=[](const Colour& a,const Colour& b){return std::max({std::abs(a[0]-b[0]),std::abs(a[1]-b[1]),std::abs(a[2]-b[2])});};
    // A chequer of two colours stands for the one between them (refined.py's checks).
    wanted=own;
    body([&](size_t i,int,int){
        const size_t side[4]={i-s,i+1,i+s,i-1},corner[4]={i-s-1,i-s+1,i+s+1,i+s-1};Colour middle{};bool like[4];
        for(const size_t j:side){if(!in[j])return;for(int c=0;c<3;++c)middle[c]+=own[j][c]/4;}
        for(const size_t j:side)if(apart(own[j],middle)>=15.3f)return;
        if(apart(middle,own[i])<=25.5f)return;
        for(int k=0;k<4;++k)like[k]=in[corner[k]]&&apart(own[corner[k]],own[i])<30.6f;
        for(int k=0;k<4;++k)if(like[k]&&like[(k+1)%4]){for(int c=0;c<3;++c)wanted[i][c]=(own[i][c]+middle[c])/2;return;}
    });
    ToneRepairs repairs;
    const auto warm=FighterTones(argb,width,height,&repairs);auto target=wanted;
    body([&](size_t i,int x,int y){const uint32_t p=warm[size_t(y-margin)*width+unsigned(x-margin)];for(int c=0;c<3;++c)target[i][c]+=float(p>>(16-8*c)&255)-own[i][c];});
    // What the picture shows of each pixel, where it covers more than half of it.
    body([&](size_t i,int x,int y){
        uint32_t sum[4]={};
        for(int v=0;v<scale;++v)for(int u=0;u<scale;++u){const uint32_t p=art.pixels[size_t(y*scale+v)*unsigned(W)+unsigned(x*scale+u)];for(int c=0;c<4;++c)sum[c]+=p>>(24-8*c)&255;}
        bool rim=false,alone=true;   // on the outline, a pixel like none beside it is a leftover of the studio's wall (refined.py's strays)
        for(int v=-1;v<=1;++v)for(int u=-1;u<=1;++u)if(const size_t j=at(x+u,y+v);!in[j])rim=true;else if(j!=i&&apart(own[i],own[j])<40.8f)alone=false;
        kept[i]=sum[0]>255*scale*scale/2&&!(rim&&alone);if(kept[i])for(int c=0;c<3;++c)seen[i][c]=sum[c+1]*255.f/sum[0]+target[i][c]-wanted[i][c];
        low[i]=high[i]=target[i];for(int v=-1;v<=1;++v)for(int u=-1;u<=1;++u)if(const size_t j=at(x+u,y+v);in[j])for(int c=0;c<3;++c){
            low[i][c]=std::min(low[i][c],target[j][c]);high[i][c]=std::max(high[i][c],target[j][c]);}
    });
    // 1: a skin tone, .5: a white, which light on skin is too. What is thick (a 3x3 block) is cloth, hair or metal: it and the plain skin
    // beside it keep the smooth edge; what is thin is an eye, a nostril, a scar. sure: red by three steps of the arcade's 32, which the greys of a
    // fan are not; paler ones and whites count in full only with a tenth of it around. Hot, bright and deep at once: fire or yellow cloth, never
    // skin, and a layer two fifths hot has no face (a fire has 48% or more, the reddest body seen 35%). face: how much of a face is around.
    std::vector<float> skin(area),face(area);std::vector<uint8_t> thick(area),sure(area);size_t hot=0,solid=0;
    body([&](size_t i,int,int){const auto& p=own[i];const float hi=p[0],lo=std::min(p[1],p[2]);++solid;if(hi>200&&lo<.45f*hi){++hot;return;}
        skin[i]=hi>100&&hi>=p[1]&&p[1]>=p[2]-8&&hi-lo>.05f*hi&&lo>.25f*hi&&p[1]>.45f*hi?1.f:std::min(hi,lo)>204?.5f:0.f;sure[i]=skin[i]==1&&hi-lo>20;});
    const auto around=[&](size_t i,auto&& is){int n=0;for(int v=-1;v<=1;++v)for(int u=-1;u<=1;++u)n+=is(size_t(ptrdiff_t(i)+v*s+u));return n;};
    body([&](size_t i,int,int){if(around(i,[&](size_t j){return in[j]&&!skin[j];})==9)around(i,[&](size_t j){thick[j]=1;return 0;});});
    if(hot*5<=solid*2)body([&](size_t i,int x,int y){
        if(thick[i]||(around(i,[&](size_t j){return thick[j];})&&!around(i,[&](size_t j){return in[j]&&!skin[j]&&!thick[j];})))return;
        float flesh=0,pale=0,n=0;
        for(int v=std::max(0,y-kFaceReach);v<=std::min(h-1,y+kFaceReach);++v)for(int u=std::max(0,x-kFaceReach);u<=std::min(w-1,x+kFaceReach);++u){const size_t j=at(u,v);(sure[j]?flesh:pale)+=skin[j];n+=in[j];}
        face[i]=std::clamp(((flesh+pale*std::min(1.f,flesh/(.1f*n)))/n-.15f)*5,0.f,1.f);});
    // What to add per pixel so that its mean at 8x comes within kKept: the cubic's own mean over a pixel and its neighbours.
    const auto taps=Taps();float mean[5]={};for(int k=0;k<scale;++k)for(int j=0;j<4;++j)mean[j+(k<scale/2?0:1)]+=taps[k][0][j]/scale;
    for(int round=0;round<4;++round){
        auto next=add;
        body([&](size_t i,int,int){if(!kept[i])return;
            for(int c=0;c<3;++c){float now=seen[i][c];for(int v=-2;v<=2;++v)for(int u=-2;u<=2;++u)now+=add[size_t(ptrdiff_t(i)+v*s+u)][c]*mean[v+2]*mean[u+2];
                const float off=target[i][c]-now;next[i][c]=add[i][c]+off-std::clamp(off,-kKept,kKept);}});
        add=std::move(next);
    }
    body([&](size_t i,int,int){for(int c=0;c<3;++c)add[i][c]+=target[i][c]-wanted[i][c];});
    // The cut-out's border goes with the pixels beside it.
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(const size_t i=at(x,y);!in[i]){
        float n=0;low[i]={255,255,255};
        for(int v=-1;v<=1;++v)for(int u=-1;u<=1;++u)if(const size_t j=size_t(ptrdiff_t(i)+v*s+u);in[j]){n+=1;for(int c=0;c<3;++c){add[i][c]+=add[j][c];low[i][c]=std::min(low[i][c],low[j][c]);high[i][c]=std::max(high[i][c],high[j][c]);}}
        if(n>0)for(int c=0;c<3;++c){add[i][c]/=n;target[i][c]=(low[i][c]+high[i][c])*.5f;}}
    // Suppress the cached outline of a filled shadow as well as its centre.
    std::vector<uint8_t> repaired(repairs.filled.empty()?0:area);
    for(size_t pixel:repairs.filled){
        const size_t i=at(int(pixel%width)+margin,int(pixel/width)+margin);
        for(int v=-1;v<=1;++v)for(int u=-1;u<=1;++u)repaired[size_t(ptrdiff_t(i)+v*s+u)]=1;
    }
    std::vector<Colour> row(s),guide(s);
    for(int y=0;y<h*scale;++y){
        const int from=y/scale-(y%scale<scale/2?2:1);
        for(int x=0;x<s;++x){
            Colour v{},g{};
            for(int k=0;k<4;++k){
                const size_t j=size_t(from+k+ring)*unsigned(s)+unsigned(x);const float t=taps[y%scale][0][k];
                for(int c=0;c<3;++c){v[c]+=add[j][c]*t;g[c]+=target[j][c]*t;}
            }
            row[x]=v;guide[x]=g;
        }
        for(int x=0;x<W;++x){
            auto& p=art.pixels[size_t(y)*unsigned(W)+unsigned(x)];const float alpha=float(p>>24)/255;if(alpha<=0)continue;
            const int left=x/scale-(x%scale<scale/2);
            const size_t i=at(x/scale,y/scale);uint32_t out=p&0xff000000u;
            // A correct mean can hide a displaced edge. Bound each interior texel against the original grid.
            const size_t j=at(left,from+1);
            const bool inside=in[j]&&in[j+1]&&in[j+s]&&in[j+s+1];
            const auto phase=[](int p){return ((p+scale/2)%scale+.5f)/scale;};
            const auto between=[&,u=phase(x),v=phase(y)](const auto& of){return (1-v)*((1-u)*of[j]+u*of[j+1])+v*((1-u)*of[j+s]+u*of[j+s+1]);};
            const float keep=repaired.empty()?1:1-between(repaired),near_skin=between(face);
            const Colour *a=&row[left+ring-1],*g=&guide[left+ring-1];
            const auto& t=taps[x%scale][0];
            const auto cubic=[&](const Colour* r,int c){return (r[0][c]*t[0]+r[1][c]*t[1]+r[2][c]*t[2]+r[3][c]*t[3])*alpha;};
            for(int c=0;c<3;++c){
                const float was=float(p>>(16-8*c)&255),more=cubic(a,c);
                float value=more<0?std::max(was+more,std::min(was,low[i][c]*alpha)):std::min(was+more,std::max(was,high[i][c]*alpha));
                if(inside||(!repaired.empty()&&repaired[i]&&in[i])){
                    const float ref=std::clamp(cubic(g,c),low[i][c]*alpha,high[i][c]*alpha);
                    const float reach=(16-14*near_skin+(.20f-.18f*near_skin)*(high[i][c]-low[i][c]))*alpha;
                    value=ref+keep*std::clamp(value-ref,-reach,reach);
                }
                out|=uint32_t(std::clamp(value,0.f,float(p>>24))+.5f)<<(16-8*c);}
            p=out;
        }
    }
    // The 8x matte can cut into a straight original edge at the grey pixel. Bridge only missing coverage.
    for(size_t pixel:repairs.edges){
        const size_t x=(pixel%width+margin)*scale,y=(pixel/width+margin)*scale;
        const unsigned startX=pixel%width==0||!(argb[pixel-1]>>24)?0:scale/2;
        for(unsigned u=startX;u<startX+scale/2;++u){
            const size_t start=(y-scale)*W+x+u;
            const auto a=art.pixels[start],b=art.pixels[start+2*scale*W];
            for(unsigned v=1;v<2*scale;++v){
                auto& p=art.pixels[start+v*W];
                const auto blend=[&](unsigned c){return ((a>>c&255)*(2*scale-v)+(b>>c&255)*v+scale)/(2*scale);};
                const unsigned alpha=blend(24);
                if((p>>24)<alpha)p=(alpha<<24)|(blend(16)<<16)|(blend(8)<<8)|blend(0);
            }
        }
    }
}

// The picture of a layer the tool has not drawn (a pose cut by the screen's edge has one more at every step, so there will always
// be some): the tool's recipe without its networks, in the layer's own size. Without it the layer went back to 4x, and with
// it every fighter it touched (LargeLayers): a hit flashed in low resolution.
// Palette steps are averaged as slopes (refined.py), the colours carried past the cut-out, both enlarged by a cubic
// B-spline or bicubic, and the cut-out's edge drawn where the smoothed one crosses the middle. Null for a portrait (no
// empty pixel) and past kStandInMost pixels. On the window's thread: some 1 ms for a body.
inline constexpr unsigned kStandInMost=32768;
typedef float Four __attribute__((vector_size(16)));typedef int32_t FourInts __attribute__((vector_size(16)));typedef uint8_t FourBytes __attribute__((vector_size(4)));   // a pixel at a time, on any processor
// A stand-in's memory, kept for the next once the file's picture took its place: new pages cost a fifth of the work.
inline std::shared_ptr<LargeFighter> Reused(size_t pixels){
    struct Spare{std::mutex mutex;std::vector<std::vector<uint32_t>> kept;};static Spare& spare=*new Spare;   // never destroyed: a picture may outlive the statics
    std::shared_ptr<LargeFighter> art(new LargeFighter,[](LargeFighter* a){
        {std::lock_guard<std::mutex> lock(spare.mutex);if(spare.kept.size()<4)spare.kept.push_back(std::move(a->pixels));}
        delete a;});
    {std::lock_guard<std::mutex> lock(spare.mutex);if(!spare.kept.empty()){art->pixels=std::move(spare.kept.back());spare.kept.pop_back();}}
    art->pixels.assign(pixels,0);return art;
}
inline std::shared_ptr<const LargeFighter> StandIn(const FighterLayer& layer){
    constexpr int margin=fighter_margin,scale=large_scale,ring=1;   // ring: the colours' own border, never read as "outside"
    const int w=int(layer.width)+2*margin,h=int(layer.height)+2*margin,W=w*scale,H=h*scale;
    if(!layer.width||!layer.height||layer.pixels.size()!=size_t(layer.width)*layer.height||layer.pixels.size()>kStandInMost)return nullptr;
    const int s=w+2*ring;const size_t area=size_t(s)*(h+2*ring);
    if(std::none_of(layer.pixels.begin(),layer.pixels.end(),[](uint32_t p){return !(p>>24);}))return nullptr;   // a portrait, not a body
    std::vector<Four> own(area),now,next;std::vector<uint8_t> in(area);   // blue, green, red, cut-out: a pixel's bytes
    const auto pixels=FighterTones(layer.pixels,layer.width,layer.height);
    for(unsigned y=0;y<layer.height;++y)for(unsigned x=0;x<layer.width;++x)if(const uint32_t p=pixels[size_t(y)*layer.width+x];p>>24){
        const size_t i=size_t(int(y)+margin+ring)*s+unsigned(int(x)+margin+ring);in[i]=1;
        own[i]=Four{float(p&255),float(p>>8&255),float(p>>16&255),255};}
    const int around[8]={-s,s,-1,1,-s-1,-s+1,s-1,s+1};
    // Neighbours a palette step apart are one slope: averaged, each kept within .42 of a step (25.5) of its own colour.
    std::vector<float> weight(area*8),total(area,1.f);
    const auto rows=[&](auto&& row){for(size_t i=0;i<area;++i)if(in[i])row(i);};   // on one thread: handing rows this short to others takes longer
    rows([&](size_t i){for(int k=0;k<8;++k)if(const size_t j=size_t(ptrdiff_t(i)+around[k]);in[j]){
        const Four d=own[i]-own[j];const float apart=std::max({std::abs(d[0]),std::abs(d[1]),std::abs(d[2])});
        total[i]+=weight[i*8+k]=std::max(0.f,1-apart/25.5f)*(k<4?1.f:.7f);}});
    now=own;next=own;
    for(int round=0;round<6;++round){
        rows([&](size_t i){
            Four sum=now[i];for(int k=0;k<8;++k)sum+=now[size_t(ptrdiff_t(i)+around[k])]*weight[i*8+k];
            sum/=total[i];const Four low=own[i]-10.7f,high=own[i]+10.7f;sum=sum<low?low:sum;next[i]=sum>high?high:sum;});
        std::swap(now,next);
    }
    // The colours three pixels past the cut-out, so that its edge mixes with none.
    for(int round=1;round<=3;++round)for(int y=ring;y<h+ring;++y)for(int x=ring;x<w+ring;++x){
        const size_t i=size_t(y)*s+unsigned(x);if(in[i])continue;
        Four sum{};float n=0;for(int k=0;k<8;++k)if(const size_t j=size_t(ptrdiff_t(i)+around[k]);in[j]&&in[j]<=round){n+=1;sum+=now[j];}
        if(n>0){in[i]=uint8_t(round+1);now[i]=sum/n;}
    }
    // The cut-out half smoothed before it is enlarged: its stairs go, a line one pixel wide stays. shown: where any of it can be seen.
    std::vector<uint8_t> shown(area);
    for(int y=ring;y<h+ring;++y)for(int x=ring;x<w+ring;++x){
        const size_t i=size_t(y)*s+unsigned(x);float sum=own[i][3]*4;
        for(int k=0;k<8;++k)sum+=own[size_t(ptrdiff_t(i)+around[k])][3]*(k<4?2.f:1.f);
        now[i][3]=(own[i][3]+sum/16)/2;
        if(sum>0)for(int v=std::max(0,y-2);v<=std::min(h+ring,y+2);++v)std::memset(&shown[size_t(v)*s+unsigned(std::max(0,x-2))],1,size_t(std::min(s-1,x+2)-std::max(0,x-2)+1));}
    // Per place inside a pixel, four taps: Catmull-Rom for the colours, a B-spline for the cut-out.
    std::array<std::array<Four,4>,scale> taps;const auto both=Taps();
    for(int k=0;k<scale;++k)for(int j=0;j<4;++j)taps[k][j]=Four{both[k][0][j],both[k][0][j],both[k][0][j],both[k][1][j]};
    const auto tap=[](int at,int size,int k){return std::clamp(at/scale-(at%scale<scale/2?2:1)+k,0,size-1);};
    static thread_local std::vector<Four> wide;wide.resize(std::max(wide.size(),size_t(W)*h));Four* const across=wide.data();   // kept: its pages cost as much as the work
    for(int y=0;y<h;++y){
        const Four* row=now.data()+size_t(y+ring)*s+ring;
        for(int x=0;x<w;++x)for(int half=0;half<2;++half){
            const int at=x*scale+half*scale/2;const Four a=row[tap(at,w,0)],b=row[tap(at,w,1)],c=row[tap(at,w,2)],d=row[tap(at,w,3)];
            for(int k=0;k<scale/2;++k){const auto& t=taps[half*scale/2+k];across[size_t(y)*W+unsigned(at+k)]=a*t[0]+b*t[1]+c*t[2]+d*t[3];}}
    }
    auto art=Reused(size_t(W)*H);art->width=unsigned(W);art->height=unsigned(H);
    mk5stage::ForRows(unsigned(H),[&](unsigned y){
        const Four* row[4];for(int k=0;k<4;++k)row[k]=across+size_t(tap(int(y),h,k))*W;
        const auto& t=taps[y%scale];uint32_t* to=art->pixels.data()+size_t(y)*W;const uint8_t* cells=shown.data()+size_t(int(y)/scale+ring)*s+ring;
        for(int x=0;x<W;++x){
            if(!cells[x/scale]){x+=scale-1;continue;}
            Four v=row[0][x]*t[0]+row[1][x]*t[1]+row[2][x]*t[2]+row[3][x]*t[3];const float edge=v[3];
            if(edge<.34f*255)continue;
            const float cover=edge>.54f*255?1.f:std::max(0.f,(edge/255-.44f)*5+.5f);
            v[3]=255;const Four none{},full=none+255;v=v<none?none:v;v=v>full?full:v;
            const FourBytes c=__builtin_convertvector(__builtin_convertvector(v*cover+.5f,FourInts),FourBytes);std::memcpy(&to[x],&c,4);
        }
    });
    return art;
}

// A frame's layers from a store. A knock-down brings two or three new ones at once: each on a thread, which takes hardly longer
// than one of them.
template<class Store> LargeFighters FindAll(Store& store,const std::vector<FighterLayer>& layers){
    LargeFighters large(layers.size());const unsigned count=unsigned(layers.size());unsigned fresh=0;
    const auto first=[&](unsigned i){if(!layers[i].mask.empty())for(unsigned j=0;j<i;++j)if(!layers[j].mask.empty()&&layers[j].pixels==layers[i].pixels)return j;return i;};   // a pose's pieces (JoinPieces) have one picture, asked for and counted once
    const auto find=[&](unsigned i){if(layers[i].smooth&&first(i)==i)large[i]=store.Find(layers[i],!layers[i].cut);};
    for(unsigned i=0;i<count;++i)fresh+=layers[i].smooth&&first(i)==i&&store.New(layers[i]);
    if(fresh>1)mk5stage::ForRows(count,find,1);
    for(unsigned i=0;i<count;++i)if(!large[i])find(i);   // the same picture twice: the other thread's was not ready
    for(unsigned i=0;i<count;++i)if(const unsigned j=first(i);j!=i)large[i]=large[j];
    return large;
}

// How many layers wait in <folder>/pending for the tool. It never draws one seen in fewer than kRareFrames frames (sprites.py,
// launcher_backend.hpp): those filled the folder up to `most` in the end, and no common pose was left any more. A folder
// half full loses them first; one shown again is left again, and drawn once its frames add up.
inline constexpr uint64_t kRareFrames=3;
inline unsigned PendingLayers(const std::filesystem::path& folder,unsigned most){
    std::error_code failed;std::vector<std::filesystem::path> layers;
    for(std::filesystem::directory_iterator file(folder/"pending",failed),end;!failed&&file!=end;file.increment(failed))
        if(file->path().extension()==".layer")layers.push_back(file->path());
    if(layers.size()<most/2)return unsigned(layers.size());
    std::unordered_set<std::string> rare;std::ifstream seen(folder/"seen.txt");std::string key;
    for(uint64_t frames=0;seen>>key>>frames;)if(frames<kRareFrames)rare.insert(key);
    unsigned left=0;
    for(const auto& path:layers)if(!rare.count(path.stem().string())||!std::filesystem::remove(path,failed))++left;
    return left;
}

// The layers drawn at 8x: the smooth ones with a version of their size, but for one that a later layer left at 4x
// overlaps (the 8x picture lies over the whole 4x one, so it would come out on top of that layer).
inline std::vector<uint8_t> LargeLayers(const std::vector<FighterLayer>& layers,const LargeFighters& large){
    std::vector<uint8_t> chosen(layers.size());
    if(large.size()!=layers.size())return chosen;
    constexpr int border=2*fighter_margin;
    for(size_t i=layers.size();i--;){
        const auto& a=layers[i];const auto* art=large[i].get();
        const unsigned w=(a.width+border)*large_scale,h=(a.height+border)*large_scale;
        chosen[i]=a.smooth&&art&&art->width==w&&art->height==h&&art->pixels.size()==size_t(w)*h;
        for(size_t j=i+1;chosen[i]&&j<layers.size();++j){
            const auto& b=layers[j];
            if(!chosen[j]&&a.x<b.x+int(b.width)+border&&b.x<a.x+int(a.width)+border&&
               a.y<b.y+int(b.height)+border&&b.y<a.y+int(a.height)+border)chosen[i]=0;
        }
    }
    return chosen;
}

// The arcade draws some poses in pieces cut from one picture, and one with something drawn in between (a knife, a bolt) came as
// a layer each: made larger alone, they met with a line across a face. Pieces touch along a cut and do not lie over each
// other, as two fighters do: here they are one layer again. With something lying over or under them in between (a blast on a big
// body, a bolt leaving the hands) each stays in its place, and all show their part (mask) of the whole pose's picture.
inline constexpr size_t kPiecesMost=32;   // of a frame's layers: Test Your Might has 18, the two actors' pieces in turns
inline void JoinPieces(FighterFrame& frame,unsigned width,unsigned height){
    auto& layers=frame.layers;auto& order=frame.opaque_order;if(layers.size()<2||layers.size()>kPiecesMost||order.size()!=size_t(width)*height)return;
    const auto solid=[](const FighterLayer& l,int x,int y){x-=l.x;y-=l.y;return x>=0&&y>=0&&x<int(l.width)&&y<int(l.height)&&l.pixels[size_t(y)*l.width+x]>>24;};
    // Pixels of both at one place, and those of one beside the other.
    const auto meet=[&](const FighterLayer& a,const FighterLayer& b){
        int over=0,beside=0;
        for(int y=std::max(a.y,b.y-1),down=std::min(a.y+int(a.height),b.y+int(b.height)+1);y<down;++y)
            for(int x=std::max(a.x,b.x-1),right=std::min(a.x+int(a.width),b.x+int(b.width)+1);x<right;++x)if(solid(a,x,y)){
                over+=solid(b,x,y);beside+=solid(b,x,y-1)+solid(b,x,y+1)+solid(b,x-1,y)+solid(b,x+1,y);}
        return std::make_pair(over,beside);
    };
    // A skull leaving its halo: its first piece came in the still halo's layer, and the next goes on from there, colour for colour across a
    // level cut. What only lies over a glow has an outline of its own there.
    const auto goes_on=[&](const FighterLayer& under,const FighterLayer& above){
        const auto at=[](const FighterLayer& l,int x,int y){return l.pixels[size_t(y-l.y)*l.width+unsigned(x-l.x)];};
        for(const int v:{-1,1}){int cut=0,near_by=0;
            for(int y=above.y;y<above.y+int(above.height);++y)for(int x=above.x;x<above.x+int(above.width);++x)if(solid(above,x,y)&&!solid(above,x,y+v)&&solid(under,x,y+v)){
                const uint32_t p=at(above,x,y),q=at(under,x,y+v);int far_off=0;for(int c=0;c<24;c+=8)far_off=std::max(far_off,std::abs(int(p>>c&255)-int(q>>c&255)));
                ++cut;near_by+=far_off<=40;}
            if(near_by>=8&&near_by*8>=cut*5)return true;}
        return false;
    };
    struct Pose{FighterLayer whole;std::vector<size_t> pieces;};std::vector<Pose> poses;   // whole: empty until there are two pieces
    for(size_t i=0;i<layers.size();++i)if(layers[i].smooth)poses.push_back({{},{i}});
    const auto picture=[&](const Pose& p)->const FighterLayer&{return p.pieces.size()>1?p.whole:layers[p.pieces[0]];};
    for(size_t i=0;i+1<poses.size();++i)for(size_t j=i+1;j<poses.size();++j){
        const auto& a=picture(poses[i]);const auto& b=picture(poses[j]);if(std::max(a.order,b.order)<std::min(a.order,b.order)+2)continue;   // one after the other: two actors
        const auto [over,beside]=meet(a,b);const bool same=a.owner&&a.owner==b.owner;
        const bool on=over&&same&&a.thrown&&b.thrown&&(a.order<b.order?goes_on(a,b):goes_on(b,a));
        if(a.thrown!=b.thrown||(a.thrown&&(!same||(over&&!on))))continue;   // what is thrown comes in pieces too (a blade); its glow and its trail lie over each other: they stay apart
        if(!on&&(beside<(same?1:8)||over*(same?4:16)>beside))continue;   // pieces of one picture have a pixel in common at most; told whose they are, a foot or a hand hangs by a few, and a trail of shadows still lies over itself
        FighterLayer whole;whole.x=std::min(a.x,b.x);whole.y=std::min(a.y,b.y);whole.smooth=true;whole.thrown=a.thrown;whole.light=a.light&&b.light;whole.owner=a.owner==b.owner?a.owner:uint8_t(0);whole.order=std::max(a.order,b.order);whole.cut=a.cut||b.cut;
        whole.width=unsigned(std::max(a.x+int(a.width),b.x+int(b.width))-whole.x);whole.height=unsigned(std::max(a.y+int(a.height),b.y+int(b.height))-whole.y);
        whole.pixels.assign(size_t(whole.width)*whole.height,0);
        for(const auto* l:{a.order<b.order?&a:&b,a.order<b.order?&b:&a})for(unsigned y=0;y<l->height;++y)for(unsigned x=0;x<l->width;++x)
            if(const uint32_t p=l->pixels[size_t(y)*l->width+x])whole.pixels[size_t(l->y-whole.y+int(y))*whole.width+unsigned(l->x-whole.x)+x]=p;
        auto& to=poses[i];to.whole=std::move(whole);to.pieces.insert(to.pieces.end(),poses[j].pieces.begin(),poses[j].pieces.end());std::sort(to.pieces.begin(),to.pieces.end());
        poses.erase(poses.begin()+ptrdiff_t(j));j=i;   // the larger pose against every other again
    }
    std::vector<uint8_t> gone(layers.size());std::vector<std::pair<size_t,FighterLayer>> joined;   // put in place at the end: the tests read the layers as they came
    for(const auto& pose:poses){
        const auto& pieces=pose.pieces;const auto& whole=pose.whole;if(pieces.size()<2)continue;
        bool between=false;
        for(size_t k=pieces.front()+1;k<pieces.back()&&!between;++k)
            between=!std::binary_search(pieces.begin(),pieces.end(),k)&&meet(whole,layers[k]).first;
        if(!between){
            for(size_t n=0;n+1<pieces.size();++n){const auto& a=layers[pieces[n]];
                for(int y=std::max(0,a.y-fighter_margin);y<std::min(int(height),a.y+int(a.height)+fighter_margin);++y)
                    for(int x=std::max(0,a.x-fighter_margin);x<std::min(int(width),a.x+int(a.width)+fighter_margin);++x)
                        if(auto& o=order[size_t(y)*width+x];o>=a.order&&o<whole.order&&std::none_of(pieces.begin()+ptrdiff_t(n)+1,pieces.end(),[&](size_t k){return layers[k].order>o&&solid(layers[k],x,y);}))o=whole.order;
                gone[pieces[n]]=1;}
            joined.emplace_back(pieces.back(),whole);continue;
        }
        if(!whole.owner&&std::any_of(pieces.begin(),pieces.end(),[&](size_t k){return layers[k].owner!=0;}))continue;   // told to be of two: a blow between two actors
        // Whose each pixel is: the piece's that has it, the last one's of two; outside the cut-out, the nearest piece's.
        const int w=int(whole.width)+2*fighter_margin,h=int(whole.height)+2*fighter_margin;std::vector<uint8_t> own(size_t(w)*unsigned(h)),next;
        for(size_t n=0;n<pieces.size();++n){const auto& l=layers[pieces[n]];
            for(unsigned y=0;y<l.height;++y)for(unsigned x=0;x<l.width;++x)if(l.pixels[size_t(y)*l.width+x]>>24)
                own[size_t(l.y-whole.y+fighter_margin+int(y))*unsigned(w)+unsigned(l.x-whole.x+fighter_margin)+x]=uint8_t(n+1);}
        for(int round=0;round<fighter_margin;++round){next=own;
            for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(auto& to=next[size_t(y)*unsigned(w)+unsigned(x)];!to)
                for(int v=std::max(0,y-1);v<=std::min(h-1,y+1);++v)for(int u=std::max(0,x-1);u<=std::min(w-1,x+1);++u)to=std::max(to,own[size_t(v)*unsigned(w)+unsigned(u)]);
            own.swap(next);}
        for(size_t n=0;n<pieces.size();++n){const auto& l=layers[pieces[n]];FighterLayer part=whole;part.order=l.order;part.light=l.light;part.mask.resize(own.size());
            for(size_t i=0;i<own.size();++i)part.mask[i]=own[i]==n+1;
            joined.emplace_back(pieces[n],std::move(part));}
    }
    for(auto& [at,layer]:joined)layers[at]=std::move(layer);
    for(size_t i=layers.size();i--;)if(gone[i])layers.erase(layers.begin()+ptrdiff_t(i));
}

// A layer without a dark pixel is a light, not a body (a thrown hat's trail, the emperor's flash; the lightest body has 6% of
// them): the light of a painted stage must not grey it, so the shader is told by its alpha (LightMark). guess: by that rule (MK2, MK3);
// MK1 knows what is thrown. True if there is one.
inline bool MarkLights(FighterFrame& frame,bool guess){
    bool any=false;
    for(auto& l:frame.layers){
        size_t solid=0,dark=0;for(const uint32_t p:l.pixels)if(p>>24){++solid;dark+=std::max({p>>16&255,p>>8&255,p&255})<90;}
        any|=l.light=l.smooth&&(l.thrown||(guess&&solid&&dark*50<solid));
    }
    return any;
}

// A mark that no layer passes (UINT64_MAX: a shadow of the stage's own, a wide pixel the arcade has no column for) must not cut
// the smooth outline either: free within the margin of a fighter's shown pixel. Not where a fighter has a pixel himself: that
// one is hidden, so something stands in front (the Dead Pool's chain).
inline void FreeOutline(FighterFrame& frame,unsigned width,unsigned height){
    auto& order=frame.opaque_order;if(order.size()!=size_t(width)*height)return;
    const int w=int(width),h=int(height);std::vector<size_t> free;   // freed at the end: a freed place is not a shown pixel
    const auto body=[&](int x,int y){return std::any_of(frame.layers.begin(),frame.layers.end(),[&](const FighterLayer& l){
        const int i=x-l.x,j=y-l.y;return i>=0&&j>=0&&i<int(l.width)&&j<int(l.height)&&l.pixels[size_t(j)*l.width+unsigned(i)]>>24;});};
    for(const auto& l:frame.layers){
        const int right=std::min(w,l.x+int(l.width)),down=std::min(h,l.y+int(l.height));
        const auto beside=[&](int x,int y){
            for(int j=std::max({0,l.y,y-fighter_margin});j<=std::min(down-1,y+fighter_margin);++j)for(int i=std::max({0,l.x,x-fighter_margin});i<=std::min(right-1,x+fighter_margin);++i)
                if(l.pixels[size_t(j-l.y)*l.width+unsigned(i-l.x)]>>24&&order[size_t(j)*width+unsigned(i)]<l.order)return true;
            return false;
        };
        for(int y=std::max(0,l.y-fighter_margin);y<std::min(h,down+fighter_margin);++y)for(int x=std::max(0,l.x-fighter_margin);x<std::min(w,right+fighter_margin);++x)
            if(order[size_t(y)*width+unsigned(x)]==UINT64_MAX&&beside(x,y)&&!body(x,y))free.push_back(size_t(y)*width+unsigned(x));
    }
    for(const size_t at:free)order[at]=0;
}

// The chosen layers' 8x picture: one tile per group of layers whose rectangles of the frame meet (merged until no two
// tiles meet), every layer of the group composed once in the layers' order, behind the scenery the game drew in front of
// each (opaque_order, per original pixel as at 4x); 0 where none reaches. A tile per layer with every layer that reached it
// composed again made a trail of shadows (MK1's Shadow Kick, 9 layers) cost 19 ms a frame: the user's report of 11/12.
inline void ComposeFighters8x(const FighterFrame& frame,unsigned width,unsigned height,const LargeFighters& large,
                              const std::vector<uint8_t>& chosen,std::vector<LargeTile>& tiles){
    constexpr int scale=large_scale,margin=fighter_margin;
    if(chosen.size()!=frame.layers.size()||large.size()!=frame.layers.size()||frame.opaque_order.size()!=size_t(width)*height)
        throw std::logic_error("MK5 8x fighter frame geometry");
    struct Box{int left,top,right,bottom;std::vector<size_t> layers;};
    std::vector<Box> boxes;
    for(size_t i=0;i<frame.layers.size();++i){
        if(!chosen[i])continue;
        const auto& own=frame.layers[i];
        Box b{std::max(0,(own.x-margin)*scale),std::max(0,(own.y-margin)*scale),std::min(int(width)*scale,(own.x+int(own.width)+margin)*scale),
              std::min(int(height)*scale,(own.y+int(own.height)+margin)*scale),{i}};
        if(b.left<b.right&&b.top<b.bottom)boxes.push_back(std::move(b));
    }
    for(bool merged=true;merged;){
        merged=false;
        for(size_t a=0;a<boxes.size();++a)for(size_t b=a+1;b<boxes.size();){
            auto& p=boxes[a];const auto& q=boxes[b];
            if(!(p.left<q.right&&q.left<p.right&&p.top<q.bottom&&q.top<p.bottom)){++b;continue;}
            p.left=std::min(p.left,q.left);p.top=std::min(p.top,q.top);p.right=std::max(p.right,q.right);p.bottom=std::max(p.bottom,q.bottom);
            p.layers.insert(p.layers.end(),q.layers.begin(),q.layers.end());boxes.erase(boxes.begin()+ptrdiff_t(b));merged=true;
        }
    }
    const bool lit=std::any_of(frame.layers.begin(),frame.layers.end(),[](const FighterLayer& l){return l.light;});
    tiles.resize(boxes.size());
    for(size_t count=0;count<boxes.size();++count){
        auto& box=boxes[count];std::sort(box.layers.begin(),box.layers.end());
        const int left=box.left,top=box.top,right=box.right,bottom=box.bottom;
        auto& tile=tiles[count];
        tile.x=left;tile.y=top;tile.width=unsigned(right-left);tile.height=unsigned(bottom-top);
        tile.pixels.resize(size_t(tile.width)*tile.height);
        constexpr int cell=kDrawnCell;const int across=(right-left+cell-1)/cell,down=(bottom-top+cell-1)/cell;tile.cells.assign(size_t(across)*unsigned(down),0);
        mk5stage::ForRows(unsigned(down),[&](unsigned band){for(int y=top+int(band)*cell,end=std::min(bottom,y+cell);y<end;++y){
            auto* dest=tile.pixels.data()+size_t(y-top)*tile.width;std::fill_n(dest,tile.width,0u);
            const auto* order=frame.opaque_order.data()+size_t(y/scale)*width;
            for(const size_t j:box.layers){
                const auto& layer=frame.layers[j];const auto& art=*large[j];
                const int x0=(layer.x-margin)*scale,y0=(layer.y-margin)*scale;if(y<y0||y>=y0+int(art.height))continue;
                const auto* source=art.pixels.data()+size_t(y-y0)*art.width;
                for(int x=std::max(left,x0),to=std::min(right,x0+int(art.width));x<to;x+=scale){   // an original pixel's width: all of them empty, solid or behind, most times
                    if(order[x/scale]>=layer.order)continue;
                    if(!layer.mask.empty()&&!layer.mask[size_t((y-y0)/scale)*(layer.width+2*margin)+unsigned((x-x0)/scale)])continue;
                    const auto* from=source+(x-x0);uint32_t any=0,all=~0u;for(int k=0;k<scale;++k){any|=from[k];all&=from[k];}
                    if(!any)continue;
                    tile.cells[size_t(band)*unsigned(across)+unsigned((x-left)/cell)]=1;auto* into=dest+(x-left);
                    if(all>>24==255&&!layer.light){std::memcpy(into,from,scale*sizeof(uint32_t));continue;}
                    for(int k=0;k<scale;++k){
                        const auto pixel=from[k];const auto alpha=pixel>>24;if(!alpha)continue;
                        auto& under=into[k];
                        const bool light=LightHere(layer,alpha,under);
                        if(alpha==255||!under){under=lit?LightMark(pixel,light):pixel;continue;}
                        uint32_t result=0;
                        for(unsigned shift=0;shift<32;shift+=8)
                            result|=std::min(255u,((pixel>>shift)&255)+(((under>>shift)&255)*(255-alpha)+127)/255)<<shift;
                        under=lit?LightMark(result,light):result;
                    }
                }
            }
        }},2);
    }
}

// The parts of a tile with a pixel: runs of cells of 64, a run the row above has too made one box with it. An ice burst's
// tile is 4 million pixels, nearly all empty; sent whole it took the memory from the game's thread (20/12/2026: 18.4 ms a
// frame against 15.3 without the 8x fighters). maybe: a byte a cell, 0 for one known to be empty; none: every cell is looked at.
inline void DrawnBoxes(LargeTile& tile,const std::vector<uint8_t>& maybe){
    constexpr unsigned cell=kDrawnCell;const unsigned across=(tile.width+cell-1)/cell;
    tile.drawn.clear();
    for(unsigned top=0;top<tile.height;top+=cell){
        const unsigned bottom=std::min(top+cell,tile.height);
        const auto before=tile.drawn.size();int from=-1;
        for(unsigned left=0;left<tile.width+cell;left+=cell){
            uint32_t any=0;
            if(left<tile.width&&(maybe.empty()||maybe[size_t(top/cell)*across+left/cell]))for(unsigned y=top;y<bottom&&!any;++y){
                const auto* p=tile.pixels.data()+size_t(y)*tile.width;
                for(unsigned x=left,end=std::min(left+cell,tile.width);x<end;++x)any|=p[x];
            }
            if(any){if(from<0)from=int(left);continue;}
            if(from<0)continue;
            const LargeBox run{tile.x+from,tile.y+int(top),tile.x+int(std::min(left,tile.width)),tile.y+int(bottom)};from=-1;
            const auto above=std::find_if(tile.drawn.begin(),tile.drawn.begin()+ptrdiff_t(before),[&](const LargeBox& b){return b.left==run.left&&b.right==run.right&&b.bottom==run.top;});
            if(above!=tile.drawn.begin()+ptrdiff_t(before))above->bottom=run.bottom;else tile.drawn.push_back(run);
        }
    }
}

inline void DrawnBoxes(LargeTile& tile){DrawnBoxes(tile,tile.cells);}

// SceneBase4x and the fighters over it, into a tile kept from frame to frame: only the cells drawn last time are emptied and only
// those with something in them written and looked at (the whole 4x frame is 8.7 MB, nearly all of it empty).
inline void SceneOver4x(const mk5stage::StagePass& stage,const std::vector<uint32_t>& colours,unsigned width,unsigned height,const FighterFrame* fighters,const std::vector<uint8_t>& large,LargeTile& tile){
    constexpr unsigned scale=mk5stage::scale,step=kDrawnCell/scale;if(stage.kinds.size()!=size_t(width)*height||colours.size()!=stage.kinds.size())throw std::logic_error("MK5 stage pass geometry");
    if(tile.width!=width*scale||tile.height!=height*scale||tile.pixels.size()!=stage.kinds.size()*scale*scale){tile.width=width*scale;tile.height=height*scale;tile.pixels.assign(stage.kinds.size()*scale*scale,0);}
    else for(const auto& b:tile.drawn)for(int y=b.top;y<b.bottom;++y)std::fill_n(tile.pixels.data()+size_t(y)*tile.width+b.left,b.right-b.left,0u);
    const unsigned across=(width+step-1)/step,down=(height+step-1)/step;std::vector<uint8_t> maybe(size_t(across)*down,0);
    for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){
        const size_t i=size_t(y)*width+x;if(!(stage.kinds[i]&mk5stage::kStageFront))continue;
        maybe[size_t(y/step)*across+x/step]=1;for(unsigned row=0;row<scale;++row)std::fill_n(tile.pixels.data()+(size_t(y)*scale+row)*tile.width+x*scale,scale,0x01000000u|(colours[i]&0xffffff));
    }
    if(fighters){
        for(size_t k=0;k<fighters->layers.size();++k)if(k>=large.size()||!large[k]){
            const auto& l=fighters->layers[k];const int m=l.smooth?fighter_margin:0,right=std::min(int(width),l.x+int(l.width)+m),bottom=std::min(int(height),l.y+int(l.height)+m);
            for(int y=std::max(0,l.y-m)/int(step);y*int(step)<bottom;++y)for(int x=std::max(0,l.x-m)/int(step);x*int(step)<right;++x)maybe[size_t(y)*across+unsigned(x)]=1;
        }
        ComposeFighters4x(tile.pixels,width,height,fighters->layers,fighters->opaque_order,large,true);
    }
    DrawnBoxes(tile,maybe);
}

// Brings a picture of the 8x frame that holds the boxes `shown` and nothing else to these tiles. row(x,y): its pixel's
// address. copies: gains every box written.
template<class Row> void WriteLarge(const std::vector<LargeTile>& tiles,std::vector<LargeBox>& shown,std::vector<LargeBox>& copies,Row&& row){
    std::vector<LargeBox> stale=std::move(shown),rest;shown.clear();
    for(const auto& tile:tiles)for(const auto& b:tile.drawn){
        for(int y=b.top;y<b.bottom;++y)std::memcpy(row(b.left,y),tile.pixels.data()+size_t(y-tile.y)*tile.width+(b.left-tile.x),size_t(b.right-b.left)*4);
        shown.push_back(b);copies.push_back(b);
        rest.clear();   // what was shown, less this box
        for(const auto& s:stale){
            const LargeBox in{std::max(s.left,b.left),std::max(s.top,b.top),std::min(s.right,b.right),std::min(s.bottom,b.bottom)};
            if(in.left>=in.right||in.top>=in.bottom){rest.push_back(s);continue;}
            if(s.top<in.top)rest.push_back({s.left,s.top,s.right,in.top});
            if(in.bottom<s.bottom)rest.push_back({s.left,in.bottom,s.right,s.bottom});
            if(s.left<in.left)rest.push_back({s.left,in.top,in.left,in.bottom});
            if(in.right<s.right)rest.push_back({in.right,in.top,s.right,in.bottom});
        }
        stale.swap(rest);
    }
    for(const auto& s:stale){
        for(int y=s.top;y<s.bottom;++y)std::memset(row(s.left,y),0,size_t(s.right-s.left)*4);
        copies.push_back(s);
    }
}

// The tiles' pixel at a place of the 8x frame, 0 where no tile reaches (the window's reference and the tests).
inline uint32_t LargePixel(const std::vector<LargeTile>& tiles,int x,int y){
    for(const auto& tile:tiles)
        if(x>=tile.x&&y>=tile.y&&x<tile.x+int(tile.width)&&y<tile.y+int(tile.height))
            return tile.pixels[size_t(y-tile.y)*tile.width+unsigned(x-tile.x)];
    return 0;
}
}
