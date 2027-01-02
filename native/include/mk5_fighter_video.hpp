#pragma once
#include "mk5_fighter_frame.hpp"
#include <map>
#include <utility>
#include <type_traits>

namespace mk5presentation {
// The save-state archives (native/mk2/mk2_state_io.hpp): Size, Raw and snapshot.
template<class A,class=void> constexpr bool kStateArchive=false;
template<class A> constexpr bool kStateArchive<A,std::void_t<decltype(std::declval<A&>().Size(uint64_t{})),decltype(std::declval<A&>().snapshot)>> =true;
class FighterSlots {
    uint64_t next_=0;
    std::map<uint32_t,uint64_t> live_;
    template<class A> friend void Fields(A& a,FighterSlots& s){a(s.next_,s.live_);}
public:
    void Bind(uint32_t slot){
        if(live_.try_emplace(slot,next_+1).second)++next_;
    }
    void Forget(uint32_t slot){live_.erase(slot);}
    void Clear(){live_.clear();}
    uint64_t Generation(uint32_t slot)const{
        const auto found=live_.find(slot);
        return found==live_.end()?0:found->second;
    }
    const auto& Live()const{return live_;}
};

// Each pixel only needs its latest opaque writer to test which fighter layers
// can contribute. Fighter texels behind that writer still feed neighboring taps.
class FighterSurface {
    friend class FighterCapture;
    static constexpr unsigned stride=512;
    static constexpr size_t row_limit=stride*16;
    struct Texel { uint64_t order; uint16_t x,pen;
        template<class A> friend void Fields(A& a,Texel& t){a(t.order,t.x,t.pen);} };
    struct Row { std::vector<Texel> texels; bool overflow=false;
        template<class A> friend void Fields(A& a,Row& r){a(r.texels,r.overflow);} };
    // Per pixel, its latest opaque writer: the draw's order, the floor blood it covered and its pen (one column each).
    std::vector<uint64_t> opaque_order_;std::vector<uint32_t> opaque_blood_;std::vector<uint16_t> opaque_pen_;
    std::vector<Row> rows_;
    uint64_t order_=0,owner_=0;
    // Save-state value fields (native/mk2/mk2_save_state.hpp); presence (enabled) is part of the state. A file keeps each
    // pixel's order, blood and pen in a row (the layout of the former per-pixel struct); a run-ahead snapshot the columns.
    template<class A> void OpaqueFields(A& a){
        if constexpr(kStateArchive<A>){
            const auto size=size_t(a.Size(opaque_order_.size()));
            if constexpr(A::reading){opaque_order_.resize(size);opaque_blood_.resize(size);opaque_pen_.resize(size);}
            if(a.snapshot){if(size){a.Raw(opaque_order_.data(),size*8);a.Raw(opaque_blood_.data(),size*4);a.Raw(opaque_pen_.data(),size*2);}return;}
            for(size_t i=0;i<size;++i){a.Raw(&opaque_order_[i],8);a.Raw(&opaque_blood_[i],4);a.Raw(&opaque_pen_[i],2);}
        }else a(opaque_order_,opaque_blood_,opaque_pen_);
    }
    template<class A> friend void Fields(A& a,FighterSurface& s){s.OpaqueFields(a);a(s.rows_,s.order_,s.owner_);}
public:
    struct DrawToken { uint64_t owner,order=0; };
    explicit FighterSurface(size_t pixels=0):opaque_order_(pixels),opaque_blood_(pixels),opaque_pen_(pixels),rows_(pixels/stride){}
    bool enabled() const {return !rows_.empty();}
    DrawToken Draw(uint64_t owner) const {return {owner};}
    // The floor blood an actor draw covered at `pixel` (its underlay where a texel covers it), 0 = none.
    uint32_t Blood(size_t pixel) const {return enabled()?opaque_blood_[pixel]:0;}
    // The pen an actor draw covered at `pixel` (bit 15: scenery).
    uint16_t Under(size_t pixel) const {return enabled()?opaque_pen_[pixel]:0;}

    // Opaque pens use bit 15 for scenery; actor pens use the native palette index.
    // side: a texel beyond the picture's left or right side. The columns nobody shows are fewer than both sides' together,
    // so the column alone does not tell them apart.
    // kThrown: of an owner past 32 bits, what a fighter throws (FighterLayer::thrown).
    static constexpr uint16_t kLeft=stride,kRight=2*stride,kThrown=4*stride;
    // Above them, whose the texel is: four bits of the owner, enough to tell a frame's few actors apart (JoinPieces).
    static constexpr uint16_t Tag(uint64_t owner){return uint16_t(((uint32_t(owner)*2654435761u>>4)*15u>>28)+1)<<12;}   // 1 to 15: 0 is not told
    void Write(DrawToken& draw,size_t pixel,uint16_t pen,uint32_t covered_blood=0,uint16_t side=0){
        if(!enabled())return;
        if(!draw.order){
            if(!order_ || owner_!=draw.owner)++order_;
            owner_=draw.owner;
            draw.order=order_;
        }
        if(!draw.owner){
            opaque_order_[pixel]=draw.order;opaque_blood_[pixel]=0;opaque_pen_[pixel]=pen;
            return;
        }
        if(covered_blood)opaque_blood_[pixel]=covered_blood;
        auto& row=rows_[pixel/stride];
        if(row.texels.size()==row_limit)row.overflow=true;
        if(!row.overflow)row.texels.push_back({draw.order,uint16_t(pixel%stride|side|(draw.owner>>32?kThrown:0)|Tag(draw.owner)),uint16_t(pen&0x7fff)});
    }

    // Write for `count` pixels side by side of a draw without an actor: their pens' low 15 bits | flag.
    void WriteRun(DrawToken& draw,size_t pixel,const uint16_t* pens,size_t count,uint16_t flag){
        if(!enabled()||!count)return;
        Write(draw,pixel,uint16_t((pens[0]&0x7fff)|flag));
        std::fill_n(opaque_order_.begin()+ptrdiff_t(pixel),count,draw.order);std::fill_n(opaque_blood_.begin()+ptrdiff_t(pixel),count,0u);
        uint16_t* const to=opaque_pen_.data()+pixel;for(size_t k=0;k<count;++k)to[k]=uint16_t((pens[k]&0x7fff)|flag);
    }

    template<class Pen>
    void ClearWith(size_t begin,size_t count,Pen pen){
        if(!enabled() || !count)return;
        ++order_;owner_=0;
        for(size_t first=begin;first<begin+count;){
            const size_t last=std::min((first/stride+1)*stride,begin+count);
            auto& row=rows_[first/stride];
            const auto from=first%stride,to=from+last-first;
            if(from==0 && to==stride){
                row.texels.clear();
                row.overflow=false;
            }else{
                auto& texels=row.texels;
                texels.erase(std::remove_if(texels.begin(),texels.end(),
                    [from,to](const Texel& p){const auto x=p.x%stride;return x>=from && x<to;}),texels.end());
            }
            std::fill(opaque_order_.begin()+first,opaque_order_.begin()+last,order_);
            std::fill(opaque_blood_.begin()+first,opaque_blood_.begin()+last,0u);
            for(size_t i=first;i<last;++i)opaque_pen_[i]=pen(i-begin);
            first=last;
        }
    }
    void Clear(size_t begin,size_t count,uint16_t pen){
        ClearWith(begin,count,[pen](size_t){return pen;});
    }
};

class FighterCapture {
    struct Sample {int x;unsigned y;uint32_t rgb;};
    struct Layer {
        int left,right;
        unsigned top,bottom;
        std::vector<Sample> samples;
        bool thrown=false;uint8_t owner=0;
        template<class A> friend void Fields(A& a,Layer& l){a(l.left,l.right,l.top,l.bottom,l.samples);if constexpr(kStateArchive<A>)if(a.snapshot)a(l.thrown,l.owner);}   // a file keeps its layout: one frame without it
    };
    unsigned width_=0,height_=0,rows_=0;
    int reach_=fighter_margin;   // of the last line (not state)
    bool valid_=false;
    FighterFrame frame_; // After Complete it holds the swapped-out frame, whose buffers the next Begin reuses.
    std::map<uint64_t,Layer> layers_;
    // The buffers of the frames before, for the next (not state): a burst of 37 layers made and freed them all each frame,
    // beside the 8x pictures' threads doing the same.
    std::vector<std::vector<uint32_t>> spare_pixels_;std::vector<std::vector<Sample>> spare_samples_;
    template<class T> static std::vector<T> Take(std::vector<std::vector<T>>& spare){
        if(spare.empty())return {};
        auto taken=std::move(spare.back());spare.pop_back();return taken;
    }
    template<class A> friend void Fields(A& a,FighterCapture& c){a(c.width_,c.height_,c.rows_,c.valid_,c.frame_,c.layers_);}

    bool CanContribute(const Layer& layer,uint64_t order)const{
        const int left=std::max(0,layer.left-fighter_margin);
        const int right=std::min(int(width_),layer.right+fighter_margin);
        if(left>=right)return true;   // wholly beyond a side: only the wide margins show it
        const int top=std::max(0,int(layer.top)-fighter_margin);
        const int bottom=std::min(int(height_),int(layer.bottom)+fighter_margin);
        for(int y=top;y<bottom;++y){
            const auto* row=frame_.opaque_order.data()+size_t(y)*width_;
            if(std::any_of(row+left,row+right,[order](uint64_t opaque){return opaque<order;}))
                return true;
        }
        return false;
    }
public:
    void Begin(unsigned width,unsigned height){
        width_=width;height_=height;rows_=0;valid_=true;
        const auto area=size_t(width)*height;
        for(auto& layer:frame_.layers)spare_pixels_.push_back(std::move(layer.pixels));
        frame_.layers.clear();
        frame_.underlay.resize(area);
        frame_.backdrop.resize(area);
        frame_.opaque_order.resize(area);
        frame_.covered.assign(area,0);
        for(auto& [order,layer]:layers_){layer.samples.clear();spare_samples_.push_back(std::move(layer.samples));}
        layers_.clear();
    }

    template<class Palette>
    void Line(const FighterSurface& surface,unsigned y,size_t row,unsigned column,
              const uint32_t* presented,const uint32_t* backdrop,Palette rgb,bool enabled=true,int reach=fighter_margin){   // reach: columns beyond the picture's sides a layer may keep
        if(!valid_)return;
        reach_=reach;
        constexpr unsigned stride=FighterSurface::stride;
        if(y!=rows_ || y>=height_ || row%stride || width_>stride || row/stride>=surface.rows_.size()){
            valid_=false;
            return;
        }
        ++rows_;
        const auto& layer_row=surface.rows_[row/stride];
        if(enabled && layer_row.overflow){valid_=false;return;}
        const size_t dest=size_t(y)*width_;
        column%=stride;
        for(unsigned x=0;x<width_;++x){
            const auto index=row+(column+x)%stride;
            frame_.underlay[dest+x]=presented[x]&0xffffff;
            frame_.backdrop[dest+x]=backdrop?backdrop[x]:0;
            frame_.opaque_order[dest+x]=enabled?surface.opaque_order_[index]:UINT64_MAX;
        }
        if(!enabled)return;
        Layer* last=nullptr;uint64_t of=0;   // a draw's texels come one after another
        for(const auto& texel:layer_row.texels){
            const unsigned at_column=texel.x%stride;const auto side=(texel.x-at_column)&(FighterSurface::kLeft|FighterSurface::kRight);
            int x=int((at_column+stride-column)%stride);
            if(side?side==FighterSurface::kLeft:x>=int(stride)-reach)x-=int(stride);
            if(!side&&x>=int(width_)+reach)continue;
            if(!last||of!=texel.order){
                const auto [at,fresh]=layers_.try_emplace(of=texel.order);last=&at->second;
                if(fresh)*last={x,x+1,y,y+1,Take(spare_samples_),(texel.x&FighterSurface::kThrown)!=0,uint8_t(texel.x>>12)};
            }
            auto& layer=*last;
            layer.left=std::min(layer.left,x);layer.right=std::max(layer.right,x+1);
            layer.bottom=y+1;
            layer.samples.push_back({x,y,0xff000000|(rgb(texel.pen)&0xffffff)});
            if(x<0 || x>=int(width_))continue;
            if(texel.order<=frame_.opaque_order[dest+x] || frame_.covered[dest+x])continue;
            const uint32_t blood=surface.opaque_blood_[row+at_column];const uint16_t pen=surface.opaque_pen_[row+at_column];
            const auto color=blood?blood:rgb(pen&0x7fff);
            frame_.covered[dest+x]=1;
            frame_.underlay[dest+x]=color&0xffffff;
            if(blood)frame_.backdrop[dest+x]&=~mk5stage::scenery;
            else if(pen&0x8000)frame_.backdrop[dest+x]=(color&0xffffff)|mk5stage::scenery;
        }
    }

    // A captured line's pixels a fighter covers: f(x, underlay, backdrop) may restyle the scenery under it (a look by place).
    template<class F> void Covered(unsigned y,F&& f){
        if(!valid_ || frame_.covered.empty())return;
        const size_t d=size_t(y)*width_;
        for(unsigned x=0;x<width_;++x)if(frame_.covered[d+x])f(x,frame_.underlay[d+x],frame_.backdrop[d+x]);
    }
    void Complete(uint64_t serial,FighterFrame& output){
        if(!valid_ || rows_!=height_ || layers_.empty()){
            output.serial=0;
            output.layers.clear();
            return;
        }
        frame_.serial=serial;
        for(const auto& [order,layer]:layers_){
            if(!CanContribute(layer,order))continue;
            const unsigned width=unsigned(layer.right-layer.left),height=layer.bottom-layer.top;
            FighterLayer pose{layer.left,int(layer.top),width,height,true,Take(spare_pixels_),order};pose.thrown=layer.thrown;pose.owner=layer.owner;
            // Cut at what the capture keeps, or at the picture's own sides (MK2's board draws nothing past them).
            pose.cut=layer.left<=-reach_||layer.left==0||layer.right==int(width_)||layer.right>=int(width_)+reach_||layer.top==0||layer.bottom>=height_;
            pose.pixels.assign(size_t(width)*height,0);
            for(const auto& p:layer.samples)
                pose.pixels[size_t(p.y-layer.top)*width+unsigned(p.x-layer.left)]=p.rgb;
            frame_.layers.push_back(std::move(pose));
        }
        if(frame_.layers.empty()){
            output.serial=0;
            output.layers.clear();
            return;
        }
        if(std::none_of(frame_.backdrop.begin(),frame_.backdrop.end(),
                        [](uint32_t pixel){return pixel&mk5stage::scenery;}))
            frame_.backdrop.clear();
        std::swap(frame_,output);
    }
};
}
