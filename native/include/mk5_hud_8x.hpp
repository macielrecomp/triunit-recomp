#pragma once
// The HUD and text at 8x (plan 2026-11-30 "8x em tudo", F3; the user's choice D): in a fight frame each screen-fixed
// draw's pixels, as the frame shows them where that draw is the last writer, scaled by Scale2x three times. The scaler
// only moves the draw's own colours (an empty pixel is a colour of its own); a sub-pixel of the draw's own pixel that it
// leaves empty keeps that pixel's colour. A screen-fixed fill (an energy bar) is its pixels repeated 8x, above the others:
// nothing spills onto it. Only where the draw's slot holds its ROM palette, or it faded (F6: the colours are the shown
// ones, faded already); not a cycle. Made on the window's
// thread, kept by content, placed and composed as the scenery blocks (mk5_pieces_8x.hpp: PiecesOver, the shader).
#include "mk5_pieces_8x.hpp"
#include "mk5_hud_pens.hpp"
#include "mk5_stage_bicubic.hpp"
#include <list>
#include <unordered_map>

namespace mk5presentation {
// One Scale2x step over w x h colours (0: empty): each pixel becomes 2x2; past the edge is the edge's pixel.
inline std::vector<uint32_t> Scale2x(const std::vector<uint32_t>& a,unsigned w,unsigned h){
    std::vector<uint32_t> out(size_t(w)*h*4);
    const auto at=[&](int x,int y){return a[size_t(std::clamp(y,0,int(h)-1))*w+size_t(std::clamp(x,0,int(w)-1))];};
    for(int y=0;y<int(h);++y)for(int x=0;x<int(w);++x){
        const uint32_t A=at(x,y-1),B=at(x+1,y),C=at(x-1,y),D=at(x,y+1),E=at(x,y);
        uint32_t* o=&out[size_t(2*y)*2*w+size_t(2*x)];
        o[0]=C==A&&C!=D&&A!=B?A:E;o[1]=A==B&&A!=C&&B!=D?B:E;
        o[2*w]=D==C&&D!=B&&C!=A?C:E;o[2*w+1]=B==D&&B!=A&&D!=C?D:E;
    }
    return out;
}
// A box's picture at 8x: source, w x h, 0xff000000 | RGB on the draw's own pixels, 0 elsewhere. Scale2x three times
// (fill: repeated), then the own pixels' empty sub-pixels take their pixel's colour.
inline std::shared_ptr<const LargeFighter> HudPicture(const std::vector<uint32_t>& source,unsigned w,unsigned h,bool fill){
    constexpr unsigned s=large_scale;
    auto art=std::make_shared<LargeFighter>();art->width=w*s;art->height=h*s;
    if(fill)art->pixels.assign(size_t(art->width)*art->height,0);
    else{art->pixels=source;for(unsigned k=1;k<s;k*=2)art->pixels=Scale2x(art->pixels,w*k,h*k);}
    for(unsigned y=0;y<art->height;++y)for(unsigned x=0;x<art->width;++x){
        auto& p=art->pixels[size_t(y)*art->width+x];
        if(!p)p=source[size_t(y/s)*w+x/s];
    }
    return art;
}
// The pictures made, by content (the box's colours or kinds, size, how: fill, or the HUD's style); the least recently
// used leave past the budget. make(source, w, h): the picture.
struct HudPictures {
    static constexpr size_t kBudget=size_t(64)<<20;
    struct Entry{std::vector<uint32_t> source;unsigned width=0,height=0;uint64_t how=0;std::shared_ptr<const LargeFighter> art;std::list<uint64_t>::iterator use;};
    std::unordered_map<uint64_t,Entry> known;std::list<uint64_t> uses;size_t bytes=0;uint64_t made=0,got=0;   // got: Get's last key
    std::unordered_map<uint64_t,uint64_t> recent;   // PlaceHudMask: a glyph's place (size, how, corner) to its last picture's key
    // The picture made from source last at place (same size and how), or null: HudGlyphOver's base.
    const Entry* Near(uint64_t place,const std::vector<uint32_t>& source,unsigned w,unsigned h,uint64_t how)const{
        const auto n=recent.find(place);if(n==recent.end())return nullptr;
        const auto e=known.find(n->second);
        return e!=known.end()&&e->second.width==w&&e->second.height==h&&e->second.how==how&&e->second.source.size()==source.size()?&e->second:nullptr;
    }
    // PlaceHudMask's last frame (fresh): what its output reads over the HUD's rows (the mask's bits 1..7, MK2's faces'
    // colours) and its output (places; own: the HUD's pixels and writers, pairs).
    // The last two (a name that blinks every frame: MK2); turn: the older.
    struct Last{uint8_t game=0;unsigned width=0,height=0,rows=0;uint64_t placed=0;std::vector<uint8_t> mask;std::vector<uint32_t> shown,own;std::vector<PiecePlace> places;} last[2];unsigned turn=0;
    std::shared_ptr<const LargeFighter> Get(std::vector<uint32_t>&& source,unsigned w,unsigned h,bool fill){
        return Get(std::move(source),w,h,fill,[fill](const std::vector<uint32_t>& s,unsigned sw,unsigned sh){return HudPicture(s,sw,sh,fill);});
    }
    static uint64_t Key(const std::vector<uint32_t>& source,unsigned w,unsigned h,uint64_t how){
        uint64_t key=14695981039346656037ull;
        const auto mix=[&](uint64_t v){for(unsigned b=0;b<64;b+=8)key=(key^((v>>b)&255))*1099511628211ull;};
        mix(uint64_t(w)<<32|h);mix(how);for(const uint32_t p:source)mix(p);
        return key;
    }
    bool Has(const std::vector<uint32_t>& source,unsigned w,unsigned h,uint64_t how)const{
        for(uint64_t key=Key(source,w,h,how);;++key){const auto at=known.find(key);if(at==known.end())return false;
            const auto& e=at->second;if(e.width==w&&e.height==h&&e.how==how&&e.source==source)return true;}
    }
    template<class Make> std::shared_ptr<const LargeFighter> Get(std::vector<uint32_t>&& source,unsigned w,unsigned h,uint64_t how,Make&& make){
        uint64_t key=Key(source,w,h,how);
        for(;;++key){   // a different box under the same key takes the next one
            const auto at=known.find(key);
            if(at==known.end())break;
            auto& e=at->second;
            if(e.width==w&&e.height==h&&e.how==how&&e.source==source){uses.splice(uses.end(),uses,e.use);got=key;return e.art;}
        }
        auto art=make(source,w,h);++made;got=key;
        bytes+=art->pixels.size()*4;
        auto& e=known[key];e={std::move(source),w,h,how,art,uses.insert(uses.end(),key)};
        while(bytes>kBudget&&uses.size()>1){
            const auto old=known.find(uses.front());
            bytes-=old->second.art->pixels.size()*4;uses.pop_front();known.erase(old);
        }
        return art;
    }
};
// F5: outside a fight a draw (screen-fixed, or of no class) is text when its art is a glyph's size (kGlyph rows or fewer,
// twice that in columns: the three games draw a glyph a draw), else a picture (a portrait, a title, a strip of one): the
// text is drawn by Scale2x, a picture by the networks (PlaceScreen).
inline constexpr unsigned kGlyph=16;
inline bool ScreenText(const mk5draw::Draw& d){return d.art.height<=kGlyph&&d.art.width<=2*kGlyph;}
// The frame's screen-fixed draws placed at 8x, after PlacePieces (out: its places and writers; shown: the frame's 1x
// colours): in a fight all of them, outside one the text (ScreenText). A pixel no block may cover (rank kPieceTop) is left
// out. Returns the pixels given a picture.
inline uint64_t PlaceHud(const mk5draw::Frame& f,unsigned width,unsigned height,const std::vector<uint32_t>& shown,HudPictures& store,PieceFrame& out){
    const size_t area=size_t(width)*height;
    if(!f.serial||f.writer.size()!=area||out.writers.size()!=area||shown.size()!=area)return 0;
    struct Box{int left=1<<30,top=1<<30,right=-1,bottom=-1;bool fill=false;};
    std::unordered_map<uint32_t,Box> boxes;   // by draw
    const auto taken=[&](size_t i)->const mk5draw::Draw*{
        const uint32_t w=f.writer[i];
        if(w<mk5draw::kFirst||(out.writers[i]>>16)==kPieceTop||(out.writers[i]&0xffff))return nullptr;
        const auto& d=f.draws[w-mk5draw::kFirst];
        const bool fill=d.cls==mk5draw::Class::fill;
        if(f.fight?!(fill?d.fixed:d.fixed||d.cls==mk5draw::Class::fixed)
                  :!(fill?d.fixed:(d.fixed||d.cls==mk5draw::Class::fixed||d.cls==mk5draw::Class::none)&&ScreenText(d)))return nullptr;
        if(f.Shade(d)==mk5draw::kNoFade)return nullptr;
        return &d;
    };
    for(size_t i=0;i<area;++i)if(const auto* d=taken(i)){
        auto& b=boxes[f.writer[i]];const int x=int(i%width),y=int(i/width);
        b.left=std::min(b.left,x);b.right=std::max(b.right,x);b.top=std::min(b.top,y);b.bottom=std::max(b.bottom,y);b.fill=d->cls==mk5draw::Class::fill;
    }
    constexpr int s=int(large_scale);uint64_t placed=0;
    for(auto& [writer,b]:boxes){
        if(!b.fill){b.left=std::max(b.left-1,0);b.top=std::max(b.top-1,0);b.right=std::min(b.right+1,int(width)-1);b.bottom=std::min(b.bottom+1,int(height)-1);}
        const unsigned w=unsigned(b.right-b.left+1),h=unsigned(b.bottom-b.top+1);
        std::vector<uint32_t> source(size_t(w)*h,0);std::vector<size_t> own;
        for(int y=b.top;y<=b.bottom;++y)for(int x=b.left;x<=b.right;++x){
            const size_t i=size_t(y)*width+size_t(x);
            if(f.writer[i]==writer&&taken(i)){source[size_t(y-b.top)*w+size_t(x-b.left)]=0xff000000u|(shown[i]&0xffffff);own.push_back(i);}
        }
        auto art=store.Get(std::move(source),w,h,b.fill);
        const uint32_t rank=b.fill?kPieceTop-1:out.writers[own.front()]>>16;
        out.places.push_back({b.left*s,b.top*s,art->width,art->height,rank,std::move(art)});out.places.back().hud=true;
        const uint32_t index=uint32_t(out.places.size());
        for(const size_t i:own)out.writers[i]=rank<<16|index;
        placed+=own.size();
    }
    return placed;
}

// The HUD "A refinado" (the user's sheets of 10/12/2026; plan 2026-12-10): a fight frame's HUD pixel is known by its pen
// (mk5look23::HudFrame: the mask's bits 1..3 its kind, 4..7 its slot's fade), with no record. The game's shapes keep their
// place and size and take the panel A's style, made at full light (the fade is the place's dim: one picture per shape).
// Bars (life, lost, run): a kind's 4-connected patch repeated 8x with a vertical gradient over its rows (life: a gloss on
// its top 45%), under the rest. Glyphs (frame, face, timer and the game's own outline and shadow, "kept"): an 8-connected
// patch with a 1 px margin, Scale2x three times over the kinds, every sub-pixel of a face's or timer's own pixel theirs
// (no letter loses a pixel); then the frame's gradient, and the face's and timer's shadow, outline (a square dilation,
// outside them only) and gradient. A kept sub-pixel stays clear (the 4x picture shows the game's colour) where no outline
// or shadow covers it. The margin cuts what reaches further (the panel's shadows: 6 to 8 sub-pixels past the outline).
struct HudStop{float t;uint8_t r,g,b;};
struct HudStyle{uint8_t n;HudStop stop[3];uint32_t outline;int8_t radius,sx,sy;};   // radius 0: no outline; sx, sy 0: no shadow
// Per game, per mk5look23::HudKind (the panel's colours: hud.py, draw(..., 'A')); MK2's face: a name, white, yellow.
inline constexpr HudStyle kHudStyle[3][8]={
    {{},{},{3,{{0,255,248,170},{.5f,250,210,40},{1,170,110,0}},0,0,0,0},{3,{{0,140,255,120},{.5f,20,200,30},{1,0,110,10}},0,0,0,0},
     {2,{{0,190,25,10},{1,90,0,0}},0,0,0,0},{},{3,{{0,255,248,170},{.5f,250,210,40},{1,170,110,0}},0x281900,2,0,0},
     {3,{{0,255,150,110},{.5f,240,30,10},{1,140,0,0}},0x190000,7,6,8}},
    {{},{},{3,{{0,235,230,228},{.5f,150,144,142},{1,70,64,62}},0,0,0,0},{3,{{0,150,255,140},{.45f,20,215,20},{1,0,120,0}},0,0,0,0},
     {2,{{0,200,20,15},{1,95,0,0}},0,0,0,0},{},{3,{{0,255,245,150},{.55f,255,175,30},{1,210,80,0}},0x1e0a00,6,5,6},
     {3,{{0,255,170,120},{.5f,245,35,10},{1,130,0,0}},0x190000,7,6,8}},
    {{},{},{2,{{0,255,245,170},{1,180,150,50}},0,0,0,0},{3,{{0,150,175,255},{.45f,30,60,245},{1,0,0,140}},0,0,0,0},
     {2,{{0,190,20,20},{1,90,0,0}},0,0,0,0},{2,{{0,160,255,130},{1,0,150,30}},0,0,0,0},{2,{{0,255,255,255},{1,190,215,255}},0x00001e,3,0,0},
     {3,{{0,255,255,200},{.5f,240,205,80},{1,150,110,20}},0,7,6,8}},
};
inline constexpr HudStyle kHudFaces2[3]={kHudStyle[1][mk5look23::kHudFace],
    {3,{{0,255,255,255},{.5f,255,255,255},{1,178,178,178}},0x140a00,6,6,8},{3,{{0,255,255,255},{.5f,255,236,80},{1,178,165,56}},0x140a00,6,6,8}};
// A gradient's rows (1x, from the picture's top; n 0: the kind's own rows in the picture): a kind's rows in the frame (a
// bar's) or in its line of text (a glyph's), so a pocket of a bar between letters or a hyphen keeps the line's ramp.
struct HudSpan{int top=0;unsigned n=0;};
// A style's colour at t (0 the top row, 1 the bottom), RGB.
inline uint32_t HudRamp(const HudStyle& s,float t){
    unsigned k=0;while(k+2<s.n&&t>s.stop[k+1].t)++k;
    const HudStop& a=s.stop[k];const HudStop& b=s.stop[s.n>1?k+1:k];
    const float u=b.t>a.t?std::clamp((t-a.t)/(b.t-a.t),0.f,1.f):0.f;
    const auto mix=[&](uint8_t p,uint8_t q){return uint32_t(float(p)+(float(q)-float(p))*u);};
    return mix(a.r,b.r)<<16|mix(a.g,b.g)<<8|mix(a.b,b.b);
}
// A bar's picture: own (w x h, not 0 on the patch's pixels) repeated 8x, the gradient over its rows; gloss: white from 90
// to 0 of 255 over the top 45%.
inline std::shared_ptr<const LargeFighter> HudBar(const std::vector<uint32_t>& own,unsigned w,unsigned h,const HudStyle& st,bool gloss,HudSpan span={}){
    constexpr unsigned s=large_scale;
    auto art=std::make_shared<LargeFighter>();art->width=w*s;art->height=h*s;art->pixels.assign(size_t(art->width)*art->height,0);
    if(!span.n)span={0,h};
    const unsigned n=span.n*s,lit=unsigned(float(n)*.45f);
    for(unsigned y=0;y<art->height;++y){
        const float g0=float(int(y)-span.top*int(s));
        uint32_t c=HudRamp(st,n>1?std::clamp(g0/float(n-1),0.f,1.f):0.f);
        if(gloss&&g0>=0&&g0<float(lit)){
            const unsigned a=unsigned(90.f*(lit>1?1.f-g0/float(lit-1):1.f));uint32_t g=0;
            for(unsigned b=0;b<24;b+=8){const unsigned v=c>>b&255;g|=(v+(255-v)*a/255)<<b;}
            c=g;
        }
        for(unsigned x=0;x<art->width;++x)if(own[size_t(y/s)*w+x/s])art->pixels[size_t(y)*art->width+x]=0xff000000u|c;
    }
    return art;
}
// A square dilation of m (w x h) by r.
inline std::vector<uint8_t> HudDilate(const std::vector<uint8_t>& m,unsigned w,unsigned h,int r){
    std::vector<uint8_t> a(m.size(),0),b(m.size(),0);
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)if(m[size_t(y)*w+x])
        for(int d=std::max(0,int(x)-r);d<=std::min(int(w)-1,int(x)+r);++d)a[size_t(y)*w+unsigned(d)]=1;
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)if(a[size_t(y)*w+x])
        for(int d=std::max(0,int(y)-r);d<=std::min(int(h)-1,int(y)+r);++d)b[size_t(d)*w+x]=1;
    return b;
}
// A glyph's picture: kinds (w x h, mk5look23::HudKind, 0 outside the patch) to premultiplied ARGB at 8x.
inline std::shared_ptr<const LargeFighter> HudGlyph(const std::vector<uint32_t>& kinds,unsigned w,unsigned h,const HudStyle (&styles)[8],const HudStyle& face,
                                                     const HudSpan (&spans)[8]={}){
    constexpr unsigned s=large_scale;using namespace mk5look23;
    std::vector<uint32_t> k8=kinds;for(unsigned m=1;m<s;m*=2)k8=Scale2x(k8,w*m,h*m);
    const unsigned W=w*s,H=h*s;
    for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){
        auto& v=k8[size_t(y)*W+x];const uint32_t own=kinds[size_t(y/s)*w+x/s];
        if(!v||own==kHudFace||own==kHudTimer)v=own?own:v;
    }
    auto art=std::make_shared<LargeFighter>();art->width=W;art->height=H;art->pixels.assign(size_t(W)*H,0);
    auto& p=art->pixels;
    // A kind's gradient: over the 8x rows of its 1x rows in the patch.
    const auto rows=[&](uint32_t k){if(spans[k].n)return std::make_pair(spans[k].top*int(s),spans[k].n*s);
        unsigned top=h,bottom=0;
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)if(kinds[size_t(y)*w+x]==k){top=std::min(top,y);bottom=std::max(bottom,y);}
        return std::make_pair(int(top*s),top<=bottom?(bottom-top+1)*s:0u);};
    const auto paint=[&](uint32_t k,const HudStyle& st){
        const auto [top,n]=rows(k);
        for(unsigned y=0;y<H;++y){
            const uint32_t c=0xff000000u|HudRamp(st,n>1?std::clamp((float(y)-float(top))/float(n-1),0.f,1.f):0.f);
            for(unsigned x=0;x<W;++x)if(k8[size_t(y)*W+x]==k)p[size_t(y)*W+x]=c;
        }
    };
    paint(kHudFrame,styles[kHudFrame]);
    for(const uint32_t k:{uint32_t(kHudFace),uint32_t(kHudTimer)}){
        const HudStyle& st=k==kHudFace?face:styles[kHudTimer];
        std::vector<uint8_t> m(k8.size());bool any=false;
        for(size_t i=0;i<k8.size();++i)any|=(m[i]=k8[i]==k)!=0;
        if(!any)continue;
        const auto d=st.radius?HudDilate(m,W,H,st.radius):m;
        if(st.sx||st.sy)for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){   // black at 150 of 255 over what is there
            const int fx=int(x)-st.sx,fy=int(y)-st.sy;
            if(fx<0||fy<0||fx>=int(W)||fy>=int(H)||!d[size_t(fy)*W+unsigned(fx)])continue;
            auto& q=p[size_t(y)*W+x];uint32_t o=150u<<24;
            for(unsigned b=0;b<32;b+=8)o+=((q>>b&255)*105/255)<<b;
            q=o;
        }
        if(st.radius)for(size_t i=0;i<m.size();++i)if(d[i]&&!m[i])p[i]=0xff000000u|st.outline;
        paint(k,st);
    }
    return art;
}
// HudGlyph(kinds, ...) from base = HudGlyph(was, ...) (same size, styles and spans): only a box around the kinds that
// changed is made again, over a sub-patch with context. Equal by construction: a sub-pixel depends on the kinds within
// kReach 1x pixels (Scale2x three times 3, outline 7 and shadow 8 sub-pixels 2), and a sub-patch's edge is the patch's or
// kReach past the box; a gradient computed from the patch's rows (n 0) is passed explicitly and has to match the base's.
inline std::shared_ptr<const LargeFighter> HudGlyphOver(const std::vector<uint32_t>& was,const LargeFighter& base,const std::vector<uint32_t>& kinds,
                                                         unsigned w,unsigned h,const HudStyle (&styles)[8],const HudStyle& face,const HudSpan (&spans)[8]={}){
    constexpr unsigned s=large_scale;constexpr int kReach=6;using namespace mk5look23;
    int l=int(w),t=int(h),r=-1,b=-1;
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)if(was[size_t(y)*w+x]!=kinds[size_t(y)*w+x]){
        l=std::min(l,int(x));r=std::max(r,int(x));t=std::min(t,int(y));b=std::max(b,int(y));}
    HudSpan sp[8];std::copy(spans,spans+8,sp);
    for(const unsigned k:{unsigned(kHudFrame),unsigned(kHudFace),unsigned(kHudTimer)})if(!sp[k].n){
        int lo[2]={int(h),int(h)},hi[2]={-1,-1};
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
            if(was[size_t(y)*w+x]==k){lo[0]=std::min(lo[0],int(y));hi[0]=std::max(hi[0],int(y));}
            if(kinds[size_t(y)*w+x]==k){lo[1]=std::min(lo[1],int(y));hi[1]=std::max(hi[1],int(y));}}
        if(lo[0]!=lo[1]||hi[0]!=hi[1])return HudGlyph(kinds,w,h,styles,face,spans);
        if(hi[1]>=0)sp[k]={lo[1],unsigned(hi[1]-lo[1]+1)};
    }
    if(r<0||base.width!=w*s||base.height!=h*s)return r<0?std::make_shared<LargeFighter>(base):HudGlyph(kinds,w,h,styles,face,spans);
    const int al=std::max(l-kReach,0),at=std::max(t-kReach,0),ar=std::min(r+kReach,int(w)-1),ab=std::min(b+kReach,int(h)-1);
    const int sl=std::max(al-kReach,0),st=std::max(at-kReach,0),sr=std::min(ar+kReach,int(w)-1),sb=std::min(ab+kReach,int(h)-1);
    const unsigned sw=unsigned(sr-sl+1),sh=unsigned(sb-st+1);
    if(size_t(sw)*sh*2>size_t(w)*h)return HudGlyph(kinds,w,h,styles,face,spans);   // most of it: the whole is no dearer
    std::vector<uint32_t> sub(size_t(sw)*sh);
    for(unsigned y=0;y<sh;++y)std::copy_n(&kinds[size_t(st+int(y))*w+unsigned(sl)],sw,&sub[size_t(y)*sw]);
    for(auto& q:sp)if(q.n)q.top-=st;
    const auto part=HudGlyph(sub,sw,sh,styles,face,sp);
    auto art=std::make_shared<LargeFighter>(base);
    for(unsigned y=unsigned(at)*s;y<unsigned(ab+1)*s;++y)
        std::copy_n(&part->pixels[size_t(y-unsigned(st)*s)*part->width+unsigned(al-sl)*s],unsigned(ar-al+1)*s,&art->pixels[size_t(y)*art->width+unsigned(al)*s]);
    return art;
}
// A fight frame's HUD placed by its mask (above; out: its places and writers; game: mk5look23::hud_game; shown: the
// frame's 1x colours, for MK2's faces: a name has a pixel with green under 3/4 of red, white text blue over half of red on
// average, else yellow; for MK3's: a face pixel under 60% of its patch's brightest is the font's edge, kept). fresh: no
// other piece is placed (the scenery at 8x off): the writers start empty and a fighter's pixels down to the HUD's last
// line take kPieceTop (no outline over a fighter drawn at 4x). A patch of kept pixels alone,
// or of a slot faded to black, keeps the 4x picture. Returns the pixels given a picture.
inline uint64_t PlaceHudMask(const std::vector<uint8_t>& mask,unsigned width,unsigned height,const std::vector<uint32_t>& shown,
                             const FighterFrame& fighters,uint8_t game,HudPictures& store,PieceFrame& out,bool fresh){
    using namespace mk5look23;
    const size_t area=size_t(width)*height;
    if(game<1||game>3||mask.size()!=area||shown.size()!=area||(!fresh&&out.writers.size()!=area))return 0;
    size_t end=0;for(size_t i=0;i<area;++i)if(mask[i]&0x0e)end=i+1;   // a chosen screen's marks have none of these bits (PlaceScreenText)
    if(!end)return 0;
    const unsigned rows=unsigned((end-1)/width)+1;
    if(fresh){
        out.writers.assign(area,0);out.shadow.clear();
        for(const auto& l:fighters.layers)for(unsigned y=0;y<l.height&&l.y+int(y)<=int(rows);++y){
            const int fy=l.y+int(y);if(fy<0||fy>=int(height))continue;
            for(unsigned x=0;x<l.width;++x){const int fx=l.x+int(x);
                if((l.pixels[size_t(y)*l.width+x]>>24)&&fx>=0&&fx<int(width))out.writers[size_t(fy)*width+unsigned(fx)]=kPieceTop<<16;}
        }
    }
    // The frame before's output when what it reads did not change (most frames: the HUD moves only on a hit or a tick): its
    // places, and its pixels' writers over this frame's fighters' marks (the patches never read the marks).
    const size_t band=size_t(rows)*width;
    const bool colours=game>=2;   // MK2's face variant and MK3's font edges read a face's shown colours
    const auto face_colour=[&](size_t i){return (mask[i]>>1&7)==kHudFace?shown[i]:0u;};
    if(fresh)for(unsigned j=0;j<2;++j){const auto& m=store.last[j];
        if(m.game==game&&m.width==width&&m.height==height&&m.rows==rows&&[&]{
               for(size_t i=0;i<band;++i)if(uint8_t(mask[i]&0xfe)!=m.mask[i]||(colours&&face_colour(i)!=m.shown[i]))return false;
               return true;}()){
            store.turn=j^1;out.places=m.places;for(size_t k=0;k<m.own.size();k+=2)out.writers[m.own[k]]=m.own[k+1];return m.placed;
        }
    }
    auto& m=store.last[store.turn];if(fresh)store.turn^=1;
    if(fresh){m.game=game;m.width=width;m.height=height;m.rows=rows;m.mask.resize(band);m.shown.assign(colours?band:0,0);m.own.clear();
        for(size_t i=0;i<band;++i){m.mask[i]=mask[i]&0xfe;if(colours)m.shown[i]=face_colour(i);}}
    // MK2's frame art has notches of 1 to 3 px in its top and bottom rows (the scenery shows through); styled, their edges
    // round into drops. The Remastered bar is whole (the user's report of 11/12): such a gap, frame on both sides in its row
    // and above or below each pixel, is the frame's. Its lost bar's art has darker pixels in its top row (a kept pen; the
    // game's 520000 row with 420000 specks, hidden by the life above them) that stayed 4x in the bright gradient (the
    // user's report of 13/12): a kept pixel under the frame with a bar right below it is that bar's (a name's outline has
    // a letter below).
    std::vector<uint8_t> notch;   // a pixel's kind in place of its mask's, 0: the mask's
    if(game==2){notch.assign(band,0);
        const auto frame=[&](size_t i){return (mask[i]>>1&7)==kHudFrame;};
        for(unsigned y=0;y<rows;++y)for(unsigned a=1,b;a+1<width;a=b+1){
            const size_t r=size_t(y)*width;b=a;
            if(mask[r+a]&0x0e||!frame(r+a-1))continue;
            while(b<width&&!(mask[r+b]&0x0e))++b;
            if(b-a>3||b>=width||!frame(r+b))continue;
            bool held=true;for(unsigned x=a;x<b;++x)held&=(y>0&&frame(r-width+x))||(y+1<rows&&frame(r+width+x));
            if(held)std::fill(notch.begin()+ptrdiff_t(r+a),notch.begin()+ptrdiff_t(r+b),uint8_t(kHudFrame));
        }
        for(size_t i=width;i+width<band;++i){const unsigned below=mask[i+width]>>1&7;
            if((mask[i]>>1&7)==kHudKept&&frame(i-width)&&(below==kHudLife||below==kHudLost||below==kHudRun))notch[i]=uint8_t(below);}}
    const auto kind=[&](size_t i){return !notch.empty()&&notch[i]?unsigned(notch[i]):unsigned(mask[i]>>1&7);};
    const auto bar=[](unsigned k){return k==kHudLife||k==kHudLost||k==kHudRun;};
    // The patches (pass 1), each kind's rows in them; then the gradients' rows: a bar kind's in the frame, a face's or
    // timer's over the patches whose same kind shares a row with it (its line of text); then the pictures (pass 2).
    struct Patch{std::vector<size_t> own;int left,top,right,bottom;unsigned k0,fade;int lo[8],hi[8];};
    std::vector<Patch> patches;std::vector<uint8_t> seen(size_t(rows)*width,0);std::vector<size_t> stack;
    int lo[8],hi[8];std::fill(lo,lo+8,INT32_MAX);std::fill(hi,hi+8,-1);
    constexpr int s=int(large_scale);uint64_t placed=0;
    for(size_t i0=0;i0<seen.size();++i0){
        const unsigned k0=kind(i0);
        if(!k0||seen[i0])continue;
        const bool b0=bar(k0);seen[i0]=1;stack.assign(1,i0);
        Patch c{{},int(width),int(rows),-1,-1,k0,0,{},{}};std::fill(c.lo,c.lo+8,INT32_MAX);std::fill(c.hi,c.hi+8,-1);bool styled=false;
        while(!stack.empty()){
            const size_t at=stack.back();stack.pop_back();c.own.push_back(at);
            const int x=int(at%width),y=int(at/width);const unsigned k=kind(at);
            c.left=std::min(c.left,x);c.right=std::max(c.right,x);c.top=std::min(c.top,y);c.bottom=std::max(c.bottom,y);
            c.lo[k]=std::min(c.lo[k],y);c.hi[k]=std::max(c.hi[k],y);
            c.fade=std::max(c.fade,unsigned(mask[at]>>4));styled|=k!=kHudKept;
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                if(!(dx||dy)||(b0&&dx&&dy))continue;
                const int nx=x+dx,ny=y+dy;
                if(nx<0||ny<0||nx>=int(width)||ny>=int(rows))continue;
                const size_t n=size_t(ny)*width+unsigned(nx);const unsigned kn=kind(n);
                if(!kn||seen[n]||(b0?kn!=k0:bar(kn)))continue;
                seen[n]=1;stack.push_back(n);
            }
        }
        if(!styled||!c.fade)continue;
        if(game==2&&k0==kHudLost&&c.left==c.right&&std::all_of(c.own.begin(),c.own.end(),[&](size_t at){const size_t x=at%width;   // MK2's 1 px of lost red at a full bar's end, beside the frame:
               return (x>0&&kind(at-1)==kHudFrame)||(x+1<width&&kind(at+1)==kHudFrame);}))continue;   // the game's edge, as the 4x (styled, a red sliver: the user's report of 11/12)
        if(b0){lo[k0]=std::min(lo[k0],c.lo[k0]);hi[k0]=std::max(hi[k0],c.hi[k0]);}
        else{c.left=std::max(c.left-1,0);c.top=std::max(c.top-1,0);c.right=std::min(c.right+1,int(width)-1);c.bottom=std::min(c.bottom+1,int(height)-1);}
        patches.push_back(std::move(c));
    }
    for(auto& c:patches){
        const unsigned k0=c.k0;const bool b0=bar(k0);
        const unsigned w=unsigned(c.right-c.left+1),h=unsigned(c.bottom-c.top+1);
        HudSpan spans[8]{};uint64_t how=0;
        if(b0){spans[k0]={lo[k0]-c.top,unsigned(hi[k0]-lo[k0]+1)};how=uint64_t(uint32_t(spans[k0].top+256))<<32|uint64_t(spans[k0].n)<<48;}
        else for(const unsigned k:{unsigned(kHudFace),unsigned(kHudTimer)}){
            if(c.hi[k]<0)continue;
            int a=c.lo[k],z=c.hi[k];
            for(const auto& d:patches)if(!bar(d.k0)&&d.hi[k]>=0&&d.lo[k]<=c.hi[k]&&d.hi[k]>=c.lo[k]){a=std::min(a,d.lo[k]);z=std::max(z,d.hi[k]);}
            spans[k]={a-c.top,unsigned(z-a+1)};how|=(uint64_t(uint32_t(spans[k].top+256)&0x3ff)|uint64_t(spans[k].n)<<10)<<(k==kHudFace?32:52);
        }
        std::vector<uint32_t> source(size_t(w)*h,0);bool name=false;float blue=0;unsigned faces=0;
        // MK3's font is antialiased: its grey edge pixels (under 60% of the patch's brightest face pixel, a ratio a fade
        // keeps) stay the game's (kept), so the letters keep their width inside the bar (the user's report of 11/12).
        const auto lum=[&](size_t i){const uint32_t q=shown[i];return float((q>>16&255)+(q>>8&255)+(q&255));};
        float top=0;if(game==3&&!b0)for(const size_t at:c.own)if(kind(at)==kHudFace)top=std::max(top,lum(at));
        for(const size_t at:c.own){
            const unsigned k=kind(at);
            source[size_t(int(at/width)-c.top)*w+size_t(int(at%width)-c.left)]=b0?1:k==kHudFace&&lum(at)<.6f*top?unsigned(kHudKept):k;
            if(game==2&&k==kHudFace){const uint32_t col=shown[at];const float r=float(col>>16&255);
                if(r>0){name|=float(col>>8&255)<.75f*r;blue+=float(col&255)/r;++faces;}}
        }
        const unsigned face=name||!faces?0:blue>.5f*float(faces)?1:2;
        const HudStyle (&styles)[8]=kHudStyle[game-1];const uint64_t how2=how|uint32_t(game)<<8|(b0?k0:8|face);
        uint64_t place=14695981039346656037ull;
        for(const uint64_t v:{uint64_t(w)<<32|h,how2,uint64_t(uint32_t(c.left))<<32|uint32_t(c.top)})place=(place^v)*1099511628211ull;
        auto art=store.Get(std::move(source),w,h,how2,[&](const std::vector<uint32_t>& src,unsigned sw,unsigned sh){
            if(b0)return HudBar(src,sw,sh,styles[k0],k0==kHudLife,spans[k0]);
            const HudStyle& st=game==2?kHudFaces2[face]:styles[kHudFace];
            const auto* base=store.Near(place,src,sw,sh,how2);
            return base?HudGlyphOver(base->source,*base->art,src,sw,sh,styles,st,spans):HudGlyph(src,sw,sh,styles,st,spans);});
        if(!b0){store.recent[place]=store.got;if(store.recent.size()>4096)store.recent.clear();}
        const uint32_t rank=b0?kPieceTop-2:kPieceTop-1;
        out.places.push_back({c.left*s,c.top*s,art->width,art->height,rank,std::move(art)});
        out.places.back().hud=true;out.places.back().dim=uint16_t(c.fade*256/15);
        const uint32_t index=uint32_t(out.places.size());
        for(const size_t at:c.own){out.writers[at]=rank<<16|index;if(fresh){m.own.push_back(uint32_t(at));m.own.push_back(rank<<16|index);}}
        placed+=c.own.size();
    }
    if(fresh){m.placed=placed;m.places=out.places;}
    return placed;
}

// The chosen screens' text off the HUD, "A refinado" (the user's choices of 11/12/2026 on the sheets, column A: MK1's
// sheets.py restyle 'A', MK2/MK3's restyle23.py; plans 2026-12-11-mk1-fontes and -mk23-fontes): the scanout's mask marks
// a screen's text and the game's kept shadow or contour (mk5look23::ScreenMark). An 8-connected patch with a 1 px margin,
// Scale2x three times over its colours (the kept one of them), every sub-pixel of a text pixel its own; the text's
// sub-pixels take a gradient by hue down its line (a line: the text widened 3 px each side, 4-connected), an outline outside
// them (2 sub-pixels; MK3's font has its own black contour: 1, and its own light per pixel over the gradient), the kept
// pixels dark. Made at full light (a fade keeps the picture), dimmed by the fade.
struct ScreenRgb{uint8_t r,g,b;};
inline constexpr ScreenRgb kScreenStops[5][3]={   // top, middle, bottom: yellow, green, red, blue, white (sheets.py STOPS)
    {{255,250,190},{255,222,40},{185,115,0}},{{175,255,150},{25,225,45},{0,105,20}},{{255,155,115},{240,32,12},{125,0,0}},
    {{160,195,255},{45,85,255},{10,10,135}},{{255,255,255},{236,236,242},{150,162,185}}};
inline constexpr uint32_t kScreenOutline=0x1c1206,kScreenShadow=0x0e0c0a;
// A text colour at t (0 the line's top row, 1 its bottom), RGB: its hue's stops, else its own colour lit and darkened.
inline uint32_t ScreenRamp(uint32_t c,float t){
    const float r=float(c>>16&255),g=float(c>>8&255),b=float(c&255);
    const int hue=r>170&&g>170&&b<130?0:g>120&&r<110?1:r>140&&g<110?2:b>140&&r<110?3:std::min({r,g,b})>130?4:-1;
    float s[3][3];
    for(unsigned k=0;k<3;++k){const ScreenRgb q=hue<0?ScreenRgb{}:kScreenStops[hue][k];
        for(unsigned j=0;j<3;++j){const float own=j==0?r:j==1?g:b;
            s[k][j]=hue>=0?float(j==0?q.r:j==1?q.g:q.b):k==0?own+(255-own)*.45f:k==1?own:own*.45f;}}
    uint32_t out=0;
    for(unsigned j=0;j<3;++j)out|=uint32_t(t<.5f?s[0][j]+(s[1][j]-s[0][j])*(t/.5f):s[1][j]+(s[2][j]-s[1][j])*((t-.5f)/.5f))<<(16-8*j);
    return out;
}
// A patch's picture: in = w x h codes (0 empty, 1 the kept, else (line + 1) << 24 | the colour), then each line's top
// (from the patch's) << 16 | rows. game 3: a 1 sub-pixel outline and a letter's own sub-pixels lit by its colour's
// brightest channel (restyle23.py bevel, .35..1). shortcut: a line rides in its pixels' codes, so Scale2x tells two lines
// that only touch at a corner apart where the sheets did not; never seen on these screens.
inline std::shared_ptr<const LargeFighter> ScreenGlyph(const std::vector<uint32_t>& in,unsigned w,unsigned h,uint8_t game){
    constexpr unsigned s=large_scale;const unsigned W=w*s,H=h*s;const size_t n=size_t(w)*h;
    std::vector<uint32_t> k8(in.begin(),in.begin()+ptrdiff_t(n));for(unsigned m=1;m<s;m*=2)k8=Scale2x(k8,w*m,h*m);
    std::vector<uint8_t> text(k8.size()),own(k8.size());
    for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){
        auto& v=k8[size_t(y)*W+x];const uint32_t o=in[size_t(y/s)*w+x/s];
        if(o>1)v=o;   // no letter loses a sub-pixel
        text[size_t(y)*W+x]=v>1;own[size_t(y)*W+x]=o>1;
    }
    const auto ring=HudDilate(text,W,H,game==3?1:2);
    auto art=std::make_shared<LargeFighter>();art->width=W;art->height=H;art->pixels.assign(size_t(W)*H,0);
    for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){
        const size_t i=size_t(y)*W+x;const uint32_t v=k8[i];auto& p=art->pixels[i];
        if(text[i]){const uint32_t span=in[n+(v>>24)-1];const int top=int16_t(span>>16)*int(s),rows=int(span&0xffff)*int(s);
            uint32_t c=ScreenRamp(v&0xffffff,std::clamp((float(y)-float(top))/float(std::max(rows-1,1)),0.f,1.f));
            if(game==3&&own[i]){const float lit=std::clamp(float(std::max({v>>16&255,v>>8&255,v&255}))/255.f,.35f,1.f);
                uint32_t d=0;for(unsigned b=0;b<24;b+=8)d|=uint32_t(float(c>>b&255)*lit)<<b;c=d;}
            p=0xff000000u|c;}
        else if(ring[i])p=0xff000000u|kScreenOutline;
        else if(v==1)p=0xff000000u|kScreenShadow;
    }
    return art;
}
// A chosen screen's text placed by its mask (above; shown: the frame's 1x colours), after the HUD's (PlaceHudMask: its
// places and writers stay, the text's are added). False when the frame shows no such text: nothing is done.
inline bool PlaceScreenText(const std::vector<uint8_t>& mask,unsigned width,unsigned height,const std::vector<uint32_t>& shown,uint8_t game,
                            HudPictures& store,PieceFrame& out){
    using namespace mk5look23;
    const size_t area=size_t(width)*height;
    if(game<1||game>3||mask.size()!=area||shown.size()!=area||std::none_of(mask.begin(),mask.end(),ScreenLetter))return false;
    if(out.writers.size()!=area){out.writers.assign(area,0);out.shadow.clear();}
    const uint32_t base=uint32_t(out.places.size());
    const auto marked=[&](size_t i){return ScreenMarked(mask[i]);};
    // The frame before's output when what it reads (the text's marks and colours) did not change; the last two.
    const auto mark=[&](size_t i){return marked(i)?mask[i]:uint8_t(0);};
    const auto colour=[&](size_t i){return ScreenLetter(mask[i])?shown[i]:0u;};
    const auto replay=[&](const HudPictures::Last& m){
        out.places.insert(out.places.end(),m.places.begin(),m.places.end());
        for(size_t k=0;k<m.own.size();k+=2)out.writers[m.own[k]]=m.own[k+1]+base;};
    for(unsigned j=0;j<2;++j){const auto& m=store.last[j];
        if(m.game==game&&m.width==width&&m.height==height&&[&]{
               for(size_t i=0;i<area;++i)if(mark(i)!=m.mask[i]||colour(i)!=m.shown[i])return false;
               return true;}()){store.turn=j^1;replay(m);return true;}
    }
    auto& m=store.last[store.turn];store.turn^=1;
    m.game=game;m.width=width;m.height=height;m.placed=0;m.mask.resize(area);m.shown.resize(area);m.own.clear();m.places.clear();
    for(size_t i=0;i<area;++i){m.mask[i]=mark(i);m.shown[i]=colour(i);}
    // The lines: the text widened 3 px each side, 4-connected; each one's rows.
    std::vector<uint32_t> line(area,0);std::vector<std::pair<int,int>> rows;std::vector<size_t> stack;
    std::vector<uint8_t> wide(area,0);
    for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x)if(ScreenLetter(mask[size_t(y)*width+x]))
        for(unsigned d=x>3?x-3:0;d<=std::min(x+3,width-1);++d)wide[size_t(y)*width+d]=1;
    for(size_t i0=0;i0<area;++i0){
        if(!wide[i0]||line[i0])continue;
        rows.push_back({int(i0/width),int(i0/width)});const uint32_t id=uint32_t(rows.size());line[i0]=id;stack.assign(1,i0);
        while(!stack.empty()){
            const size_t at=stack.back();stack.pop_back();const unsigned x=unsigned(at%width),y=unsigned(at/width);
            rows.back().first=std::min(rows.back().first,int(y));rows.back().second=std::max(rows.back().second,int(y));
            for(const size_t q:{x?at-1:area,x+1<width?at+1:area,y?at-width:area,y+1<height?at+width:area})
                if(q<area&&wide[q]&&!line[q]){line[q]=id;stack.push_back(q);}
        }
    }
    // The patches (text and kept, 8-connected); a patch with no text keeps the 4x picture.
    struct Patch{std::vector<uint32_t> source;unsigned w,h;int left,top;unsigned fade;std::vector<size_t> own;};std::vector<Patch> patches;
    std::vector<uint8_t> seen(area,0);constexpr int s=int(large_scale);const uint64_t how=0x5343524545ull+game;   // "SCREE"
    for(size_t i0=0;i0<area;++i0){
        if(seen[i0]||!marked(i0))continue;
        std::vector<size_t> own;int left=int(width),top=int(height),right=-1,bottom=-1;unsigned fade=0;
        seen[i0]=1;stack.assign(1,i0);
        while(!stack.empty()){
            const size_t at=stack.back();stack.pop_back();own.push_back(at);
            const int x=int(at%width),y=int(at/width);
            left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);
            if(ScreenLetter(mask[at]))fade=std::max(fade,unsigned(mask[at]>>4));
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                const int nx=x+dx,ny=y+dy;if(!(dx||dy)||nx<0||ny<0||nx>=int(width)||ny>=int(height))continue;
                const size_t q=size_t(ny)*width+unsigned(nx);
                if(!seen[q]&&marked(q)){seen[q]=1;stack.push_back(q);}
            }
        }
        if(!fade)continue;
        left=std::max(left-1,0);top=std::max(top-1,0);right=std::min(right+1,int(width)-1);bottom=std::min(bottom+1,int(height)-1);
        const unsigned w=unsigned(right-left+1),h=unsigned(bottom-top+1);
        std::vector<uint32_t> source(size_t(w)*h,0),lines;   // lines: the frame's line ids met, in order
        for(const size_t at:own){
            uint32_t& v=source[size_t(int(at/width)-top)*w+size_t(int(at%width)-left)];
            if(!ScreenLetter(mask[at])){v=1;continue;}
            // Full light: MK1 each colour's brightest channel at 255 (its fonts are hues); MK2/MK3 the colour over its fade
            // (their fonts' greys and chrome are levels).
            const uint32_t c=shown[at],f=mask[at]>>4,most=game==1?std::max({c>>16&255,c>>8&255,c&255}):255*f/15;
            const auto lit=[&](unsigned b){return most?std::min(((c>>b&255)*255+most/2)/most,255u):0u;};
            auto k=std::find(lines.begin(),lines.end(),line[at]);if(k==lines.end()){lines.push_back(line[at]);k=lines.end()-1;}
            v=uint32_t(std::min<ptrdiff_t>(k-lines.begin(),253)+1)<<24|lit(16)<<16|lit(8)<<8|lit(0);   // shortcut: past 254 lines in a patch they share the last
        }
        for(const uint32_t id:lines)source.push_back(uint32_t(uint16_t(rows[id-1].first-top))<<16|uint32_t(rows[id-1].second-rows[id-1].first+1));
        patches.push_back({std::move(source),w,h,left,top,fade,std::move(own)});
    }
    // The pictures the store lacks, made side by side (mk5stage::RowWorkers): a whole screen's new words in one frame took
    // 20..35 ms on one thread (11/12). Each picture is its source's alone: the same pixels as made one by one.
    std::vector<std::shared_ptr<const LargeFighter>> made(patches.size());std::vector<size_t> missing;
    for(size_t k=0;k<patches.size();++k)if(!store.Has(patches[k].source,patches[k].w,patches[k].h,how))missing.push_back(k);
    if(missing.size()>1&&!mk5stage::RowWorkers::inside()){
        const unsigned bands=unsigned(std::min<size_t>({mk5stage::kBands,std::max(1u,std::thread::hardware_concurrency()),missing.size()}));
        const auto run=[&](unsigned band){for(size_t j=band;j<missing.size();j+=bands){const auto& p=patches[missing[j]];made[missing[j]]=ScreenGlyph(p.source,p.w,p.h,game);}};
        mk5stage::RowWorkers::Get().Run(bands,[](void* with,unsigned band){(*static_cast<decltype(run)*>(with))(band);},const_cast<void*>(static_cast<const void*>(&run)));
    }
    for(size_t k=0;k<patches.size();++k){
        auto& p=patches[k];
        auto art=store.Get(std::move(p.source),p.w,p.h,how,[&](const std::vector<uint32_t>& src,unsigned sw,unsigned sh){return made[k]?made[k]:ScreenGlyph(src,sw,sh,game);});
        const uint32_t rank=kPieceTop-1;
        out.places.push_back({p.left*s,p.top*s,art->width,art->height,rank,std::move(art)});
        out.places.back().hud=true;out.places.back().dim=uint16_t(p.fade*256/15);m.places.push_back(out.places.back());
        const uint32_t index=uint32_t(m.places.size());
        for(const size_t at:p.own){out.writers[at]=rank<<16|(base+index);m.own.push_back(uint32_t(at));m.own.push_back(rank<<16|index);}
        m.placed+=p.own.size();
    }
    return true;
}

// F5 (the user's choice B): outside a fight, a picture with no block picture (a draw of no class, a screen-fixed picture,
// scenery without a key, the CPU's own writing) drawn by the networks with what the screen shows around it, as the
// fight's blocks are. One picture per draw (its own pixels' box), or per patch of CPU-written pixels (kPatch or more); its
// key is what the frame shows in the box and kBorder around (the context the tool reads: alpha 255 its own pixels, 128
// the others shown, 0 past the frame or hidden). find(key, w, h): the picture, or null (asked for); offer(context): left
// for the tool, once the key has been shown kSteady times (a picture still moving or fading mints a key per frame: those
// stay at 4x). Placed after PlaceHud, ranked as its draw (CPU patches just below the fills). Returns the
// pixels given a picture.
struct ScreenPictures {
    // kSteady: frames a key is shown before it is offered, none more than kGap frames after the one before (a blinking
    // cursor beside a picture brings its key back; a moving picture's key does not come back).
    static constexpr unsigned kSteady=8,kGap=30,kPatch=64;
    std::unordered_map<uint64_t,std::pair<uint64_t,unsigned>> runs;   // key: the last frame shown, frames counted
    uint64_t frame=0,offered=0;
};
template<class Find,class Offer>
uint64_t PlaceScreen(const mk5draw::Frame& f,unsigned width,unsigned height,const std::vector<uint32_t>& shown,ScreenPictures& store,
                     Find&& find,Offer&& offer,PieceFrame& out){
    const size_t area=size_t(width)*height;
    if(!f.serial||f.fight||f.writer.size()!=area||out.writers.size()!=area||shown.size()!=area)return 0;
    ++store.frame;
    // Each pixel's picture: the draw's writer id, or kCpu + a patch's number << 8 (0: none).
    const auto wanted=[&](size_t i)->bool{
        const uint32_t w=f.writer[i];
        if(w==mk5draw::kCpu)return true;
        if(w<mk5draw::kFirst||(out.writers[i]&0xffff)||(out.writers[i]>>16)==kPieceTop)return false;
        const auto& d=f.draws[w-mk5draw::kFirst];
        using C=mk5draw::Class;
        if(d.cls==C::fill||d.cls==C::fighter||d.cls==C::shadow)return false;
        if(d.fixed||d.cls==C::fixed||d.cls==C::none)return !ScreenText(d);
        return d.cls==C::scenery&&!d.piece;
    };
    std::vector<uint32_t> group(area,0);
    struct Box{int left=1<<30,top=1<<30,right=-1,bottom=-1;size_t count=0;uint32_t rank=0;};
    std::unordered_map<uint32_t,Box> boxes;
    uint32_t patches=0;std::vector<size_t> stack;
    for(size_t i=0;i<area;++i){
        if(group[i]||!wanted(i))continue;
        uint32_t g=f.writer[i];
        if(g==mk5draw::kCpu){   // the patch of CPU pixels around (4-connected)
            g=mk5draw::kCpu|(++patches<<8);stack.assign(1,i);group[i]=g;
            while(!stack.empty()){
                const size_t at=stack.back();stack.pop_back();const unsigned x=unsigned(at%width),y=unsigned(at/width);
                for(const size_t n:{x?at-1:area,x+1<width?at+1:area,y?at-width:area,y+1<height?at+width:area})
                    if(n<area&&!group[n]&&f.writer[n]==mk5draw::kCpu){group[n]=g;stack.push_back(n);}
            }
        }else group[i]=g;
    }
    for(size_t i=0;i<area;++i)if(group[i]){
        auto& b=boxes[group[i]];const int x=int(i%width),y=int(i/width);
        b.left=std::min(b.left,x);b.right=std::max(b.right,x);b.top=std::min(b.top,y);b.bottom=std::max(b.bottom,y);++b.count;
        b.rank=(group[i]&0xff)==mk5draw::kCpu?kPieceTop-2:out.writers[i]>>16;
    }
    constexpr int s=int(large_scale),keep=fighter_margin,border=int(mk5draw::kBorder);uint64_t placed=0;
    for(auto& [g,b]:boxes){
        if((g&0xff)==mk5draw::kCpu&&b.count<ScreenPictures::kPatch)continue;
        const unsigned w=unsigned(b.right-b.left+1),h=unsigned(b.bottom-b.top+1);
        mk5draw::Context ctx;ctx.width=uint16_t(w+2*border);ctx.height=uint16_t(h+2*border);ctx.argb.assign(size_t(ctx.width)*ctx.height,0);
        uint64_t key=14695981039346656037ull^0x46355343u^0x5049u;   // "F5SC" "PI": apart from the blocks' keys
        for(int y=0;y<ctx.height;++y)for(int x=0;x<ctx.width;++x){
            const int fx=b.left-border+x,fy=b.top-border+y;
            if(fx<0||fy<0||fx>=int(width)||fy>=int(height))continue;
            const size_t i=size_t(fy)*width+size_t(fx);
            if(f.writer[i]==mk5draw::kHidden)continue;
            ctx.argb[size_t(y)*ctx.width+x]=(group[i]==g?0xff000000u:0x80000000u)|(shown[i]&0xffffff);
        }
        key=(key^(uint64_t(ctx.width)<<16|ctx.height))*1099511628211ull;
        for(const uint32_t p:ctx.argb)key=(key^p)*1099511628211ull;
        key=key?key:1;
        auto& run=store.runs[key];
        if(run.first!=store.frame){run.second=run.first&&run.first+ScreenPictures::kGap>=store.frame?run.second+1:1;run.first=store.frame;}
        if(run.second<2)continue;   // shown once: not asked for
        auto art=find(key,w,h);
        if(!art){
            if(run.second==ScreenPictures::kSteady){ctx.key=key;ctx.world=-5;offer(std::move(ctx));++store.offered;}
            continue;
        }
        out.places.push_back({(b.left-keep)*s,(b.top-keep)*s,art->width,art->height,b.rank,std::move(art)});
        const uint32_t index=uint32_t(out.places.size());
        for(int y=b.top;y<=b.bottom;++y)for(int x=b.left;x<=b.right;++x){
            const size_t i=size_t(y)*width+size_t(x);
            if(group[i]==g){out.writers[i]=b.rank<<16|index;++placed;}
        }
    }
    if(store.runs.size()>16384)for(auto it=store.runs.begin();it!=store.runs.end();)it=it->second.first+ScreenPictures::kGap<store.frame?store.runs.erase(it):std::next(it);
    return placed;
}
}
