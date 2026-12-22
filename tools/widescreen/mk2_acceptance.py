"""MK2 part of the widescreen acceptance (tools/widescreen/acceptance.py): the replay harness of tools/mk2/replay.py with
the wide layer and its diagnostics (TRIUNIT_WIDE_DEBUG) when TRIUNIT_WIDE is set. Per shown frame it logs the VRAM and
palette hash, the shown frame's hash, the centre against the arcade frame, the margin audit, the parallax comparison and
the measured scenery layers and the floor's lines between builds whose arcade camera moved under a wide camera standing
on its limit; per live chunk (about 17 frames) the RAM, CPU registers and cycles, and the arena's camera
limits. The same replay without and with the layer must log the same game; the criteria are checked here."""
import hashlib,json,os,subprocess,sys
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT))
from tools.quality import run as q

REPLAYS=os.environ.get('ACCEPT_REPLAYS','finisher_replays/case00,finisher_replays/case05,finisher_replays/natural-f01-stage-a,walk-red-sky,lost-left,tower,select').split(',')
ALL=['flow_replays/campaign-f10-very-easy-ending-return']
# The mode word's fight values: 2 the fight, 6 the round's start, 7 (shifts with the fight), 3 the finisher, 5 the round's end,
# 9 a stage's finishing move (the Pit's fall). Under the game's screen limits (SCREEN: the Battle Plan tower, in mode 7) no
# frame is a fight's.
FIGHT_MODES={2,3,5,6,7,9};SCREEN=(-1280,1280)

HEADER=r'''#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include "mk5_draw_census.hpp"
#include <set>
#include <unordered_map>
'''
FRAME=r'''
            if(scanout.frames()!=before){
                const auto fnv=[](uint64_t h,const auto& v){for(auto x:v)h=(h^uint64_t(x))*0x100000001b3ull;return h;};
                const uint64_t basis=14695981039346656037ull;
                const unsigned W=mk2::Scanout::kWideWidth,X=scanout.width(),H=scanout.height(),margin=(W-X)/2;
                uint64_t centre=0;
                // On a screen with soft sides, a line's black end within kSoftSkip columns of the arcade's edge is where the
                // soft side starts (mk5wide::SoftMargins, join): not the centre's.
                if(accept_wide&&!scanout.wide_whole()){const auto& w=scanout.wide_pixels();const unsigned skip=unsigned(mk5wide::kSoftSkip);
                    for(unsigned y=0;y<H;++y)for(unsigned x=0;x<X;++x){const uint32_t arcade=scanout.pixels()[y*X+x];
                        if(scanout.wide_soft()&&!(arcade&0xffffff)&&(x<skip||x>=X-skip))continue;
                        centre+=w[y*W+margin+x]!=arcade;}}
                if(accept_wide){static mk5wide::Flash flash;   // advisory: the frame before, when its margins flash alone
                    if(const unsigned n=flash.Feed(scanout.wide_pixels(),W,H))std::cerr<<"FLASH "<<scanout.frames()-1<<" "<<n<<char(10);}
                if(accept_wide&&std::getenv("ACCEPT_TRACE")){static int flags=-1;const auto& l=video.wide;const int now=int(l.fight)|int(l.scene)<<1|int(l.arena)<<2|int(l.whole)<<3;
                    if(now!=flags){flags=now;std::cerr<<"OUT state frame "<<scanout.frames()<<" fight "<<l.fight<<" scene "<<l.scene<<" arena "<<l.arena<<" whole "<<l.whole<<" limits "<<l.limits[0]<<".."<<l.limits[1]<<"/"<<l.limits[2]<<" held "<<l.held[0]<<","<<l.held[1]<<char(10);}}
                if(accept_wide&&std::getenv("ACCEPT_TRACE")){static unsigned seen=0,quiet=0;const auto& l=video.wide;   // display frames without a build (Layer::Paused)
                    if(l.builds==seen)++quiet;else{if(quiet>=3)std::cerr<<"OUT gap frame "<<scanout.frames()<<" frames without a build "<<quiet<<" shift "<<l.shift<<char(10);quiet=0;seen=l.builds;}}
                if(centre&&std::getenv("ACCEPT_TRACE")){static int traced=0;if(traced++<60)std::cerr<<"OUT centre frame "<<scanout.frames()<<" differ "<<centre<<" shift "<<scanout.wide_shift()<<char(10);}
                if(accept_wide&&std::getenv("ACCEPT_DUMP_FRAMES")&&(","+std::string(std::getenv("ACCEPT_DUMP_FRAMES"))+",").find(","+std::to_string(scanout.frames())+",")!=std::string::npos){   // diagnostics
                    std::ofstream dump(std::filesystem::path(std::getenv("ACCEPT_DUMP_DIR"))/("mk2-"+std::to_string(scanout.frames())+".ppm"),std::ios::binary);
                    dump<<"P6"<<char(10)<<W<<" "<<H<<char(10)<<255<<char(10);for(auto rgb:scanout.wide_pixels()){dump.put(char(rgb>>16));dump.put(char(rgb>>8));dump.put(char(rgb));}
                    std::ofstream narrow(std::filesystem::path(std::getenv("ACCEPT_DUMP_DIR"))/("arcade-"+std::to_string(scanout.frames())+".ppm"),std::ios::binary);
                    narrow<<"P6"<<char(10)<<X<<" "<<H<<char(10)<<255<<char(10);for(auto rgb:scanout.pixels()){narrow.put(char(rgb>>16));narrow.put(char(rgb>>8));narrow.put(char(rgb));}
                    std::ofstream raw(std::filesystem::path(std::getenv("ACCEPT_DUMP_DIR"))/("vram-"+std::to_string(scanout.frames())+".bin"),std::ios::binary);   // both pages' pens, then the palette
                    raw.write(reinterpret_cast<const char*>(video.vram.data()),std::streamsize(512*512*2));raw.write(reinterpret_cast<const char*>(video.palette_ram.data()),std::streamsize(video.palette_ram.size()*2));
                }
                if(accept_wide&&std::getenv("ACCEPT_DRAWS_FRAMES")&&(","+std::string(std::getenv("ACCEPT_DRAWS_FRAMES"))+",").find(","+std::to_string(scanout.frames())+",")!=std::string::npos){   // diagnostics
                    std::ofstream draws(std::getenv("ACCEPT_DRAWS_FILE")?std::getenv("ACCEPT_DRAWS_FILE"):"NUL",std::ios::app);
                    for(const auto& d:video.wide.placed_done)draws<<"draw "<<scanout.frames()<<" L"<<d.layer<<(d.fixed?" F":" W")<<" src "<<std::hex<<d.source<<" ctl "<<d.control<<std::dec<<" x "<<d.lo<<".."<<d.hi<<" y "<<d.row<<"+"<<d.rows<<char(10);}
                if(accept_wide&&std::getenv("ACCEPT_PAGE_FRAMES")&&(","+std::string(std::getenv("ACCEPT_PAGE_FRAMES"))+",").find(","+std::to_string(scanout.frames())+",")!=std::string::npos){   // diagnostics: each page's build and who wrote its pixels (centre/margins by kind)
                    const auto& l=video.wide;
                    for(unsigned p=0;p<2;++p){unsigned kinds[2][7]={};
                        for(size_t row=size_t(p)*256;row<size_t(p)*256+254;++row)for(int L=0;L<mk5wide::kLayerWidth;++L){const size_t at=row*mk5wide::kLayerWidth+size_t(L);
                            ++kinds[l.Arcade(L)?0:1][l.written[at]>l.page_start[p]?size_t(l.origin[at].kind):0];}
                        std::cerr<<"OUT page frame "<<scanout.frames()<<" page "<<p<<(p==l.page?"*":"")<<" builds "<<l.builds<<" dropped "<<l.dropped<<" whole "<<l.page_whole[p]<<" start "<<l.page_start[p]<<" cleared_at "<<l.page_cleared_at[p]<<" serial "<<l.serial<<" cleared "<<l.cleared[p]<<" soft "<<l.page_soft[p]<<" idle "<<l.idle<<" centre";
                        for(unsigned k=0;k<14;++k)std::cerr<<(k==7?" margins ":" ")<<kinds[k/7][k%7];
                        std::cerr<<char(10);}}
                if(accept_wide&&std::getenv("ACCEPT_ROW_FRAMES")&&(","+std::string(std::getenv("ACCEPT_ROW_FRAMES"))+",").find(","+std::to_string(scanout.frames())+",")!=std::string::npos){   // diagnostics: who wrote a line's pixels
                    const auto& l=video.wide;std::string rows=std::getenv("ACCEPT_ROWS")?std::getenv("ACCEPT_ROWS"):"100";
                    for(size_t at=0;at<rows.size();at=rows.find(',',at)==std::string::npos?rows.size():rows.find(',',at)+1)for(unsigned p=0;p<2;++p){
                        const size_t row=(size_t(p)*256+size_t(std::atoi(rows.c_str()+at)))*mk5wide::kLayerWidth;
                        std::cerr<<"OUT row frame "<<scanout.frames()<<" page "<<p<<(p==l.page?"*":"")<<" y "<<std::atoi(rows.c_str()+at)<<" start "<<l.page_start[p]<<":";
                        for(int L=0,from=0;L<=mk5wide::kLayerWidth;++L){const auto& o=l.origin[row+size_t(from)];
                            if(L==mk5wide::kLayerWidth||l.origin[row+size_t(L)].kind!=o.kind||l.origin[row+size_t(L)].lo!=o.lo||(l.written[row+size_t(L)]>l.page_start[p])!=(l.written[row+size_t(from)]>l.page_start[p])||(l.fixed[row+size_t(L)]&l.kMask)!=(l.fixed[row+size_t(from)]&l.kMask)){
                                std::cerr<<" ["<<from<<".."<<L<<" k"<<int(o.kind)<<" "<<o.lo<<".."<<o.hi<<(l.written[row+size_t(from)]>l.page_start[p]?" new":" old")<<(l.fixed[row+size_t(from)]&l.kMask?" mask":"")<<"]";from=L;}}
                        std::cerr<<char(10);}}
                if(accept_wide&&std::getenv("ACCEPT_TRACE")){static int last=1<<20;if(scanout.wide_shift()!=last){last=scanout.wide_shift();std::cerr<<"OUT shift frame "<<scanout.frames()<<" d "<<last<<char(10);}}
                if(accept_wide&&std::getenv("ACCEPT_TRACE")){static uint64_t flown=0;if(video.wide_flown!=flown){flown=video.wide_flown;std::cerr<<"OUT flown frame "<<scanout.frames()<<" draws "<<flown<<char(10);}}   // a parked far object's flight continued (BootVideo::WideMove)
                if(accept_wide&&std::getenv("ACCEPT_TRACE")){static int streamer=-1;if(int(video.margin_streamer)!=streamer){streamer=video.margin_streamer;   // 0: the object pool was reset (the planes are gone)
                    std::cerr<<"OUT pool frame "<<scanout.frames()<<" streamer "<<streamer<<" fight "<<video.wide.fight<<" shift "<<video.wide.shift<<char(10);}}
                const auto& a=scanout.wide_audit();const auto& layer=video.wide;
                uint64_t checked=0,differ=0,floor_pairs=0,floor=0,flight_cut=0,flights=0;
                if(accept_wide&&layer.builds!=accept_builds){accept_builds=layer.builds;
                    // 15: a far object's flight (BootVideo::WideMove) starts and ends off the wide picture: none shows up
                    // with more than kEdge columns inside it unless the game started it in view (id bit 0), and none is
                    // gone so unless the game ended it in view (its object on the arcade's own screen: s[2]). Only where it shows
                    // (s[3]): a margin pixel of its build's page still holds its own draw (Layer::origin: the shadow's draw with its
                    // columns). A far object behind an opaque nearer plane, the clouds of the arena with the round window, is unseen.
                    {static std::map<uint32_t,std::array<int,4>> was;static bool was_fight=false;static int was_page=-1;constexpr int kEdge=12;
                     // wide_seen_done is the last build's: its page is the one the last check saw built, whole unless this build took it.
                     const int p=was_page;const bool known=p>=0&&unsigned(p)!=layer.page;
                     const auto shows=[&](int lo,int hi){if(!known)return true;const int first=mk5wide::kWideMargin-layer.page_shift[size_t(p)];
                         for(int L=std::max(lo,0);L<std::min(hi,mk5wide::kLayerWidth);++L)if(L<first||L>=first+mk5wide::kVisible)
                             for(size_t row=size_t(p)*256;row<size_t(p)*256+254;++row){const size_t at=row*mk5wide::kLayerWidth+size_t(L);const auto& o=layer.origin[at];
                                 if(layer.written[at]>layer.page_start[size_t(p)]&&o.kind==mk5wide::Kind::shadow&&o.lo==lo&&o.hi==hi)return true;}
                         return false;};
                     std::map<uint32_t,std::array<int,4>> now;for(const auto& s:video.wide_seen_done)now[s.id]={s.lo,s.hi,int(s.on_arcade),int(shows(s.lo,s.hi))};
                     const auto inside=[&](const std::array<int,4>& s){return s[1]>kEdge&&s[0]<mk5wide::kLayerWidth-kEdge;};
                     const auto cut=[&](const char* what,uint32_t id,const std::array<int,4>& s){flight_cut+=s[3];
                         if(std::getenv("ACCEPT_TRACE"))std::cerr<<"OUT flight frame "<<scanout.frames()<<" "<<what<<(s[3]?" inside the picture":" unseen")<<": id "<<id<<" columns "<<s[0]<<".."<<s[1]<<char(10);};
                     if(layer.fight&&was_fight){
                         for(const auto& [id,s]:now)if(!was.count(id)&&!(id&1)&&inside(s))cut("starts",id,s);
                         for(const auto& [id,s]:was)if(!now.count(id)&&!s[2]&&inside(s))cut("ends",id,s);
                     }
                     flights=now.size();was=std::move(now);was_fight=layer.fight;was_page=int(layer.page);}
                    // 13: the floor (its producer's lines, each as wide as the layer: line, image source, column) is the same in
                    // two builds between which the arcade's camera moved under a wide camera standing on its limit (the
                    // offset changed, same side, no further than the margin), when both drew the same lines.
                    {static int floor_d=0;static std::vector<std::array<int,3>> floor_was;std::vector<std::array<int,3>> floor_now;
                     for(const auto& k:layer.notes_done)if(k.hi-k.lo==mk5wide::kLayerWidth)floor_now.push_back({int(k.row),int(k.source),int(k.lo)});
                     const int d=layer.shift_done;
                     if(d&&floor_d&&d!=floor_d&&(d<0)==(floor_d<0)&&std::abs(d)<=mk5wide::kWideMargin&&std::abs(floor_d)<=mk5wide::kWideMargin&&
                        !floor_now.empty()&&floor_now.size()==floor_was.size()&&
                        std::equal(floor_now.begin(),floor_now.end(),floor_was.begin(),[](const auto& p,const auto& r){return p[0]==r[0];})){
                         ++floor_pairs;floor+=floor_now!=floor_was;
                         if(floor_now!=floor_was&&std::getenv("ACCEPT_TRACE")){static int traced=0;if(traced++<20){size_t i=0;while(floor_now[i]==floor_was[i])++i;
                             std::cerr<<"OUT floor frame "<<scanout.frames()<<" d "<<floor_d<<" > "<<d<<" lines "<<floor_now.size()<<" first "<<i<<" line "<<floor_now[i][0]<<std::hex<<" source "<<floor_was[i][1]<<" > "<<floor_now[i][1]<<std::dec<<" column "<<floor_was[i][2]<<" > "<<floor_now[i][2]
                                      <<" last source "<<std::hex<<floor_was.back()[1]<<" > "<<floor_now.back()[1]<<std::dec<<char(10);}}}
                     floor_was=std::move(floor_now);floor_d=d;}
                    std::map<std::tuple<uint16_t,uint32_t,uint16_t>,std::array<std::vector<const mk5wide::Note*>,2>> runs;
                    for(const auto& k:accept_previous)runs[{k.layer,k.source,k.row}][0].push_back(&k);
                    for(const auto& k:layer.notes_done)runs[{k.layer,k.source,k.row}][1].push_back(&k);
                    std::map<uint16_t,std::array<std::map<int,int>,2>> moves;
                    for(auto& [key,two]:runs){
                        if(two[0].size()!=two[1].size())continue;
                        for(auto& v:two)std::sort(v.begin(),v.end(),[](const mk5wide::Note* p,const mk5wide::Note* r){return p->lo<r->lo;});
                        for(size_t i=0;i<two[1].size();++i){const auto& k=*two[1][i];
                            const bool in_margin=(k.hi<=mk5wide::kWideMargin||k.lo>=mk5wide::kWideMargin+mk5wide::kVisible)&&k.hi>0&&k.lo<mk5wide::kLayerWidth;   // shown in a margin
                            const bool in_centre=k.lo>=mk5wide::kWideMargin&&k.hi<=mk5wide::kWideMargin+mk5wide::kVisible;
                            if(in_margin||in_centre)++moves[k.layer][in_margin?1:0][k.lo-two[0][i]->lo];}
                    }
                    const auto mode_of=[](const std::map<int,int>& c){int best=0,most=0;for(const auto& [m,n]:c)if(n>most){most=n;best=m;}return std::make_pair(best,most);};
                    std::map<uint16_t,int> camera_move;{std::map<uint16_t,int> was;for(const auto& k:accept_previous)was[k.layer]=k.camera;
                        for(const auto& k:layer.notes_done)if(was.count(k.layer))camera_move[k.layer]=was[k.layer]-k.camera;}
                    for(const auto& [l,both]:moves)if(!both[0].empty()&&!both[1].empty()&&camera_move.count(l)&&camera_move[l]&&mode_of(both[0]).first==camera_move[l]){const auto c=mode_of(both[0]),g=mode_of(both[1]);
                        if(c.second>=3&&g.second>=3){++checked;differ+=c.first!=g.first;
                            if(c.first!=g.first&&std::getenv("ACCEPT_TRACE"))std::cerr<<"OUT parallax frame "<<scanout.frames()<<" layer "<<l<<" centre "<<c.first<<"x"<<c.second<<" margin "<<g.first<<"x"<<g.second<<"\n";}}
                    accept_previous=layer.notes_done;
                }
                accept_log<<"F\t"<<scanout.frames()<<"\t"<<fnv(fnv(basis,video.vram),video.palette_ram)<<"\t"<<fnv(basis,scanout.pixels())<<"\t"<<centre
                          <<"\t"<<a.shown<<"\t"<<a.sentinel<<"\t"<<a.masked<<"\t"<<a.outside<<"/"<<a.outside_real<<"\t"<<a.generated<<"\t"<<a.stale
                          <<"\t"<<checked<<"\t"<<differ<<"\t"<<video.margin_faults<<"\t"<<floor<<"\t"<<scanout.wide_shift()<<"/"<<int(accept_wide&&layer.limits[2]&&mk2::wide::Screen(layer.limits[0],layer.limits[1]))<<"\t"<<floor_pairs<<"\t"<<video.wide_flown<<"\t"<<flight_cut<<"\t"<<flights<<"\t"<<scanout.wide_soft()<<"\t"<<(accept_wide?layer.bands_done.size():0);
                if(accept_wide)for(const auto& b:layer.bands_done){int left=mk5wide::kWideMargin,right=mk5wide::kWideMargin;
                    for(const auto& r:b.rows){left=std::min(left,std::max(0,mk5wide::kWideMargin-std::max<int>(r.left,0)));
                        right=std::min(right,std::max(0,std::min<int>(r.right,mk5wide::kLayerWidth)-(mk5wide::kWideMargin+mk5wide::kVisible)));}
                    accept_log<<"\t"<<b.layer<<":"<<left<<":"<<right;}
                accept_log<<"\n";
                if(accept_wide){   // the wide frame's hash and its draw record (WIDE_DRAW_RECORD), rebuilt at 1x as MK1's Rebuild
                    // (native/tests/mk5_widescreen_tests.cpp): each draw's art decoded from its key alone and placed where the record
                    // says (layer columns, or VRAM ones moved by dx), with the layer's booked mark, against the pen shown at every
                    // pixel the draw is the last writer of; unplaced: drawn pixels the record cannot place.
                    const auto& f=scanout.draw_frame();const bool record=f.serial==scanout.frames();uint64_t differ=0,unplaced=0;
                    if(record){
                        mk5draw::HashLine(f,scanout.frames());   // WIDE_RECORD_HASHES
                        std::vector<int> line(512,-1);for(size_t y=0;y<f.row.size();++y)line[f.row[y]]=int(y);
                        std::vector<uint32_t> canvas(f.writer.size(),~0u);std::map<std::tuple<uint32_t,uint32_t,uint16_t,uint16_t,uint16_t>,mk5draw::Piece> pieces;
                        for(size_t k=0;k<f.draws.size();++k){
                            const auto& d=f.draws[k];const uint32_t me=uint32_t(mk5draw::kFirst+k);
                            auto [it,fresh]=pieces.try_emplace({d.art.source,d.art.palette,d.art.width,d.art.height,d.art.command});
                            if(fresh)it->second=mk5draw::Decode(d.art,program.graphics);
                            const bool placed=mk5draw::Place(d,it->second,d.layer?mk5wide::kLayerWidth:512,[&](size_t index,uint16_t pen){
                                const size_t row=d.layer?index/mk5wide::kLayerWidth:index>>9;const int col=d.layer?int(index%mk5wide::kLayerWidth):int(index&511)+d.dx;
                                if(row>=512||line[row]<0||col<0||col>=int(W))return;
                                const size_t at=size_t(line[row])*W+size_t(col);
                                if(f.writer[at]==me)canvas[at]=uint32_t(pen|(d.booked?mk5wide::Layer<uint16_t>::kBooked:0));});
                            if(!placed)for(size_t i=0;i<f.writer.size();++i)unplaced+=f.writer[i]==me;
                        }
                        for(size_t i=0;i<f.writer.size();++i)if(f.writer[i]>=mk5draw::kFirst)differ+=canvas[i]!=f.pen[i];
                    }
                    if(record&&std::getenv("WIDE_DRAW_PIECES")){   // F2: the scenery blocks' census and placement (as MK1's, mk5_widescreen_tests.cpp)
                        // key: drawn pixels by their key's colour (match, faded, still, keyless, booked, beyond); fight: shown pixels
                        // in a fight by what draws them (block handed, block not handed, scenery without a key, floor line, fill,
                        // fighter, shadow, other); placed: [layer, vram] checked, differ; own/border: contexts whose own pixels or only
                        // border changed under a key.
                        struct Own{uint16_t width=0,height=0;std::vector<uint32_t> rgb;};
                        static std::unordered_map<uint64_t,Own> own;static std::map<uint64_t,std::set<uint64_t>> seen;static std::map<int,std::set<uint64_t>> lists,walkers;static std::map<int,std::map<std::tuple<uint32_t,uint16_t,uint16_t>,std::pair<std::set<int>,std::set<int>>>> places;   // per list, per still art: its worlds, its rows
                        static std::array<uint64_t,6> key{};static std::array<uint64_t,8> fight{};static std::array<uint64_t,4> placed{};static uint64_t own_changed=0,border_changed=0,handed_px=0;
                        const auto word=[&](uint32_t bit)->unsigned{const size_t at=(bit-0xff800000u)/8;return at+1<program.bytes.size()?unsigned(program.bytes[at]|program.bytes[at+1]<<8):0x10000u;};
                        for(const auto& c:f.contexts){lists[c.list].insert(c.key);if(c.world==-1)walkers[c.list].insert(c.key);else{auto& pl=places[c.list][{c.art.source,c.art.width,c.art.height}];pl.first.insert(c.world);
                                if(pl.second.insert(c.row).second&&pl.second.size()>1)if(static unsigned told=0;std::getenv("WIDE_ROWS_DEBUG")&&told<80){++told;   // diagnostics: a still art at another row
                                    std::cerr<<"OUT row frame "<<scanout.frames()<<" list "<<c.list<<" art "<<std::hex<<c.art.source<<std::dec<<" "<<c.art.width<<"x"<<c.art.height<<" world "<<c.world<<" row "<<c.row<<" rows";
                                    for(int r:pl.second){std::cerr<<" "<<r;}
                                    std::cerr<<" worlds "<<pl.first.size()<<char(10);}}
                            const bool fresh=seen[c.key].insert(fnv(fnv(basis,std::array<uint16_t,2>{c.width,c.height}),c.argb)).second;if(seen[c.key].size()==1&&fresh)handed_px+=c.argb.size();
                            constexpr unsigned b=mk5draw::kBorder;Own o{uint16_t(c.width-2*b),uint16_t(c.height-2*b),{}};o.rgb.resize(size_t(o.width)*o.height);
                            for(unsigned y=0;y<o.height;++y)for(unsigned x=0;x<o.width;++x){const uint32_t p=c.argb[size_t(y+b)*c.width+x+b];o.rgb[size_t(y)*o.width+x]=p>>24==255?p:0;}
                            const auto [at,first]=own.try_emplace(c.key,o);
                            if(!first&&fresh){if(at->second.rgb!=o.rgb){++own_changed;
                                if(static unsigned told=0;std::getenv("WIDE_PLACED_DEBUG")&&told<24){++told;int lo=-1,hi=-1;unsigned n=0;   // diagnostics: rows whose own pixels changed
                                    for(unsigned k=0;k<o.rgb.size();++k)if(o.rgb[k]!=at->second.rgb[k]){++n;const int y=int(k/o.width);if(lo<0)lo=y;hi=y;}
                                    std::cerr<<"OUT own frame "<<scanout.frames()<<" list "<<c.list<<" art "<<std::hex<<c.art.source<<std::dec<<" "<<c.art.width<<"x"<<c.art.height<<" world "<<c.world<<" differ "<<n<<" rows "<<lo<<".."<<hi
                                             <<" was_empty "<<std::count(at->second.rgb.begin(),at->second.rgb.end(),0u)<<" now_empty "<<std::count(o.rgb.begin(),o.rgb.end(),0u)<<char(10);}}
                                else ++border_changed;}}
                        for(size_t i=0;i<f.writer.size();++i){
                            if(f.writer[i]<mk5draw::kFirst){if(video.wide.fight)++fight[7];continue;}
                            const auto& d=f.draws[f.writer[i]-mk5draw::kFirst];const uint16_t pen=f.pen[i];const unsigned slot=(pen>>8)&0x7f;
                            const int kind=!d.art.palette||d.art.palette<0xff800000u?3:pen&mk5wide::Layer<uint16_t>::kBooked?4:
                                (pen&0xff)>=std::min(word(d.art.palette),256u)?5:word(d.art.palette+16+16*(pen&0xff))==video.palette_ram[pen&0x7fff]?0:f.fade[slot]<256?1:2;
                            ++key[size_t(kind)];
                            const auto o=own.find(d.piece);
                            if(video.wide.fight)++fight[d.cls==mk5draw::Class::scenery?(d.floor.row!=-1||(d.art.height==1&&d.art.width>=400)?3:d.piece?(o!=own.end()?0:1):2):
                                                       d.cls==mk5draw::Class::fill?4:d.cls==mk5draw::Class::fighter?5:d.cls==mk5draw::Class::shadow?6:7];
                            // A pen past its ROM palette's colours (the board shows the palette RAM there) is not in the picture:
                            // the window keeps the 4x frame's pixel (mk5wide::Layer::Pieces leaves it out of the context).
                            if(!d.piece||d.floor.row!=-1||o==own.end()||(pen&mk5wide::Layer<uint16_t>::kBooked)||f.exact[slot]!=d.art.palette||(pen&0xff)>=std::min(word(d.art.palette),256u))continue;
                            const auto [column,top]=mk5draw::ArtCorner(d.command,d.x,d.y,d.art,d.lrskip);
                            const int tx=int(i%W)-(column+(d.layer?0:d.dx)),ty=int((f.row[i/W]-unsigned(top))&511);
                            const bool inside=tx>=0&&ty>=0&&tx<o->second.width&&ty<o->second.height;
                            const uint32_t want=inside?o->second.rgb[size_t(ty)*o->second.width+tx]:0,shown=0xff000000u|(scanout.wide_pixels()[i]&0xffffff);
                            ++placed[size_t(!d.layer)*2];if(want!=shown){++placed[size_t(!d.layer)*2+1];
                                if(static unsigned told=0;std::getenv("WIDE_PLACED_DEBUG")&&told<24){++told;
                                    std::cerr<<"OUT misplaced frame "<<scanout.frames()<<" col "<<i%W<<" line "<<i/W<<" x "<<d.x<<" y "<<d.y<<" cmd "<<std::hex<<d.command<<" skip "<<d.lrskip<<std::dec<<" art "<<d.art.width<<"x"<<d.art.height<<" layer "<<d.layer<<" tx "<<tx<<" ty "<<ty<<std::hex<<" want "<<want<<" shown "<<shown<<" pen "<<pen<<" count "<<word(d.art.palette)<<std::dec<<char(10);}}
                        }
                        // The floor (F2): every pixel a floor line wrote against its picture's pen at (row, column) from the ROM bits;
                        // floor: pixels, wrong, column outside the picture, row outside it, row not the line's count in the frame,
                        // pixels of a floor line the board drew itself (mirrored, no place in the picture).
                        static std::array<uint64_t,6> floor{};
                        {std::vector<uint32_t> lines;for(uint32_t k=0;k<f.draws.size();++k)if(f.draws[k].floor.row!=-1)lines.push_back(k);
                         std::sort(lines.begin(),lines.end(),[&](uint32_t a,uint32_t b){return f.draws[a].order<f.draws[b].order;});
                         std::vector<int> count(f.draws.size(),-1);for(size_t n=0;n<lines.size();++n)count[lines[n]]=int(n);
                         for(size_t i=0;i<f.writer.size();++i){
                             if(f.writer[i]<mk5draw::kFirst)continue;
                             const uint32_t k=f.writer[i]-mk5draw::kFirst;const auto& d=f.draws[k];
                             if(d.floor.row==-1){if(!d.layer&&d.art.width==400&&d.art.height==1&&(d.command&0xf00f)==0xe002)++floor[5];continue;}
                             ++floor[0];
                             if(d.floor.row<0||d.floor.row>=int(d.floor.height)){++floor[3];continue;}
                             floor[4]+=count[k]!=d.floor.row;
                             const int column=d.floor.column+int(i%W)-int(d.x&0x3ff);
                             if(column<0||column>=int(d.floor.width)){++floor[2];continue;}
                             const unsigned v=mk5draw::Bits(program.graphics,uint64_t(d.floor.base)+(uint64_t(d.floor.row)*d.floor.width+unsigned(column))*6,63);
                             if(v!=(f.pen[i]&0xffu)){++floor[1];
                                 if(static unsigned told=0;std::getenv("WIDE_PLACED_DEBUG")&&told<12){++told;
                                     std::cerr<<"OUT floor frame "<<scanout.frames()<<" col "<<i%W<<" line "<<i/W<<" row "<<d.floor.row<<" column "<<column<<" x "<<d.x<<" want "<<v<<" pen "<<(f.pen[i]&0xff)<<char(10);}}
                         }}
                        accept_log<<"P\t"<<scanout.frames()<<"\t"<<own.size()<<"\t"<<own_changed<<"\t"<<border_changed<<"\t"<<handed_px;
                        for(auto v:key)accept_log<<"\t"<<v;
                        for(auto v:fight)accept_log<<"\t"<<v;
                        for(auto v:placed)accept_log<<"\t"<<v;
                        accept_log<<"\t";for(const auto& [l,k]:lists){size_t worlds=0,rows=0;for(const auto& [a,pl]:places[l]){worlds+=pl.first.size();rows+=pl.second.size();}
                            accept_log<<l<<":"<<k.size()<<"/"<<walkers[l].size()<<"/"<<places[l].size()<<"/"<<worlds<<"/"<<rows<<",";}   // keys / walkers / still arts / their worlds / their rows (summed)
                        for(auto v:floor)accept_log<<"\t"<<v;
                        accept_log<<"\n";
                    }
                    if(const char* to=std::getenv("WIDE_SCREEN_ROWS");record&&to){static mk5draw::ScreenRows rows(to);   // F5: every shown frame's row
                        rows.Frame(f,scanout.frames(),video.wide.fight,-1,int(scanout.fighter_frame().layers.size()));}
                    if(record&&video.wide.fight&&std::getenv("WIDE_HUD_CENSUS")){   // F3: the HUD's draws in a fight (mk5draw::HudCensus), told at exit
                        static struct Told{mk5draw::HudCensus c;~Told(){std::cerr<<"HUD "<<c.Json()<<char(10);}}hud;hud.c.Frame(f,W,scanout.frames());
                        if(std::getenv("WIDE_REST_CENSUS")){static struct Rest{mk5draw::RestCensus c;~Rest(){std::cerr<<"REST "<<c.Json()<<char(10);}}rest;rest.c.Frame(f,scanout.frames());}   // F4
                        static bool hud_dumped=false;
                        if(const char* at=std::getenv("WIDE_HUD_DUMP");at&&!hud_dumped&&std::strchr(at,'|')&&scanout.frames()>=uint64_t(std::atoll(at))){hud_dumped=true;   // the first fight frame from N on
                            // diagnostics: per pixel 0 other, 1 fill, 2+k the fixed draw k, FFFFFFFFh a generated pixel (a floor stain, a soft margin) (uint32); then its draws: k w h command x y order
                            const std::string to=std::strchr(at,'|')+1;std::ofstream map(to+".map",std::ios::binary),list(to+".draws");
                            for(size_t i=0;i<f.writer.size();++i){uint32_t v=f.writer[i]==mk5draw::kGenerated?0xffffffffu:0u;if(f.writer[i]>=mk5draw::kFirst){const uint32_t k=f.writer[i]-mk5draw::kFirst;const auto& d=f.draws[k];
                                v=d.cls==mk5draw::Class::fill?1u:(d.fixed||d.cls==mk5draw::Class::fixed)?k+2:0u;}map.write(reinterpret_cast<const char*>(&v),4);}
                            for(size_t k=0;k<f.draws.size();++k){const auto& d=f.draws[k];if(!(d.fixed||d.cls==mk5draw::Class::fixed||d.cls==mk5draw::Class::fill))continue;
                                const auto [c,t]=mk5draw::ArtCorner(d.command,d.x,d.y,d.art,d.lrskip);
                                list<<k+2<<" "<<d.art.width<<" "<<d.art.height<<" "<<std::hex<<d.art.command<<std::dec<<" "<<c+(d.layer?0:d.dx)<<" "<<t<<" "<<d.order<<" "<<int(d.cls)<<char(10);}
                            std::ofstream rgb(to+".ppm",std::ios::binary);rgb<<"P6"<<char(10)<<W<<" "<<H<<char(10)<<255<<char(10);
                            for(auto p:scanout.wide_pixels()){rgb.put(char(p>>16));rgb.put(char(p>>8));rgb.put(char(p));}}}
                    accept_log<<"R\t"<<scanout.frames()<<"\t"<<fnv(basis,scanout.wide_pixels())<<"\t"<<record<<"\t"<<(record?f.draws.size():0)<<"\t"<<differ<<"\t"<<unplaced;
                    for(size_t k=0;k<f.count.size();++k)accept_log<<"\t"<<(record?f.count[k]:0);
                    accept_log<<"\n";
                }
                if(accept_wide&&a.outside&&std::getenv("ACCEPT_TRACE")&&accept_traced<40){
                    for(size_t i=0;i<mk5wide::kLayerSize&&accept_traced<40;++i){const int L=int(i%mk5wide::kLayerWidth);const auto& o=layer.origin[i];
                        if(!layer.Arcade(L)&&layer.Shown(i)&&(o.kind==mk5wide::Kind::real||o.kind==mk5wide::Kind::shadow)&&!o.Covers(L)){
                            ++accept_traced;std::cerr<<"OUT frame "<<scanout.frames()<<" row "<<i/mk5wide::kLayerWidth<<" col "<<L<<" lo "<<o.lo<<" hi "<<o.hi<<" kind "<<int(o.kind)<<"\n";i+=mk5wide::kLayerWidth-L;}}}
            }'''
CHUNK=r'''
            {const auto& st=current.State();const auto& rs=st.ready;const auto fnv=[](uint64_t h,const auto& v){for(auto x:v)h=(h^uint64_t(x))*0x100000001b3ull;return h;};
             const auto word=[&](uint32_t bit){return int16_t(st.main_ram[(bit-0x01000000)/16]);};
             if(std::getenv("ACCEPT_TRACE")){static uint64_t was=0;const auto ram_long=[&](uint32_t bit){return uint32_t(uint16_t(word(bit)))|uint32_t(uint16_t(word(bit+16)))<<16;};   // the floor producer's velocity pointer and routine
                 if(const uint64_t now=uint64_t(ram_long(mk2::wide::kFloorVelocity))<<32|ram_long(mk2::wide::kFloorRoutine);now!=was){was=now;
                     std::cerr<<"OUT floorptr frame "<<scanout.frames()<<std::hex<<" velocity "<<(now>>32)<<" routine "<<uint32_t(now)<<std::dec<<" limits "<<word(mk2::wide::kCameraMin)<<".."<<word(mk2::wide::kCameraMax)<<" mode "<<word(mk2::wide::kMode)<<char(10);}}
             accept_log<<"C\t"<<scanout.frames()<<"\t"<<fnv(fnv(fnv(14695981039346656037ull,st.main_ram),rs.a),rs.b)<<"\t"<<rs.cycles<<"\t"<<rs.status
                       <<"\t"<<word(mk2::wide::kCameraX)<<"\t"<<word(mk2::wide::kCameraMin)<<"\t"<<word(mk2::wide::kCameraMax)<<"\t"<<word(mk2::wide::kMode)<<"\n";}'''


def source():
    from tools.mk2 import replay
    s=replay.recovery_source()
    def sub(a,b):
        nonlocal s
        assert s.count(a)==1,a
        s=s.replace(a,b)
    s=HEADER+s
    sub('mk2::Scanout scanout;','const bool accept_wide=std::getenv("TRIUNIT_WIDE")!=nullptr;mk2::Scanout scanout;if(accept_wide)scanout.EnableWide();'
        'std::ofstream accept_log(output/"accept.tsv");unsigned accept_builds=0;std::vector<mk5wide::Note> accept_previous;unsigned accept_traced=0;')
    sub('mk2::GeneratedBoot generated(program,*machine,&image,0xfc7d);',
        'mk2::GeneratedBoot generated(program,*machine,&image,0xfc7d);if(accept_wide)generated.OnVideoReady([](mk2::BootVideo& v){v.EnableWide();});')
    sub('const auto before=scanout.frames();scanout.Line(edge,video);','const auto before=scanout.frames();scanout.Line(edge,video);'+FRAME)
    marker='            current=mk2::ResumeValidLiveHost('
    assert s.count(marker)==1
    i=s.index(marker);j=s.index('\n',i)+1
    s=s[:j]+CHUNK+'\n'+s[j:]
    return s


def play(exe,tape,out,wide):
    from tools.mk2 import replay
    cap=replay.read_capture(tape.read_bytes().decode('utf8'))
    out.mkdir(parents=True,exist_ok=True)
    (out/'inputs.txt').write_text(''.join(f'{t} {v}\n' for t,v in cap['inputs']));(out/'cmos.bin').write_bytes(cap['cmos'])
    env={**os.environ,'PATH':str(q.DEFAULT_CC.parent)+os.pathsep+os.environ['PATH']}
    if wide:env.update(TRIUNIT_WIDE='1',TRIUNIT_WIDE_DEBUG='1')
    if wide and os.environ.get('WIDE_DRAW_RECORD'):env['TRIUNIT_DRAW_RECORD']='1'   # the draw record (mk5_draw_record.hpp): rebuilt and counted
    if wide and os.environ.get('WIDE_DRAW_PIECES'):env.update(TRIUNIT_DRAW_RECORD='1',TRIUNIT_DRAW_PIECES_EVERY='1')   # F2: every block's context each build
    r=subprocess.run([str(exe),str(ROOT/'roms/mk2'),'--smoke',str(cap.get('end_cycles')),'replay',str(out),'2000000',str(out/'inputs.txt'),
                      str(out/'cmos.bin'),cap['cmos_sha256']],cwd=str(ROOT),env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,timeout=14400)
    rows=[l.split('\t') for l in (out/'accept.tsv').read_text().splitlines()]
    return r,rows


def run(all_replays,table):
    from tools.mk2 import package_native as package
    from tools.setup import mk2
    from tools.widescreen import mk2_tapes
    mk2.inc_dir()
    failures=[];flown=0;measured=0   # fight frames with a scenery layer's edge in a margin (the mask at work), all replays
    with q.scratch_tree() as (scratch,cleanup):
        (scratch/'accept.cpp').write_text(source())
        exe=scratch/'accept.exe';env={'PATH':str(q.DEFAULT_CC.parent)+os.pathsep+os.environ['PATH']}
        b=q.command([q.DEFAULT_CC,*package.FLAGS,scratch/'accept.cpp',*[ROOT/p for p in package.SOURCES if p!='native/mk2/mk2_native_check.cpp'],
                     *package.LIBRARIES,'-o',exe],scratch,cwd=ROOT,env=env,timeout=3600)
        if not b['passed']:
            return ['MK2 build: '+' '.join(u.get('output_tail','')[-1500:] for u in b.get('build_units',[]) if not u['passed'])]
        def pair(name):
            tape=ROOT/'tools/mk2'/f'{name}.json'
            if name in mk2_tapes.MADE:   # a generated replay (tools/widescreen/mk2_tapes.py)
                tape=scratch/f'{name}.json';tape.write_text(json.dumps(mk2_tapes.MADE[name]()))
            own=scratch/name.replace('/','-')
            both=ThreadPoolExecutor(2);plain,wide=both.submit(play,exe,tape,own/'plain',False),both.submit(play,exe,tape,own/'wide',True)
            return name,plain.result(),wide.result()
        pool=ThreadPoolExecutor(max(1,(os.cpu_count() or 2)//2))   # the replays are independent: side by side
        for name,(r0,plain),(r1,wide) in pool.map(pair,REPLAYS+(ALL if all_replays else [])):
            bad=[]
            flashes=[tuple(map(int,l.split()[1:3])) for l in r1.stderr.splitlines() if l.startswith('FLASH ')]   # advisory (mk5wide::Flash)
            for l in r1.stderr.splitlines():
                if l.startswith(('HUD ','REST ')):print(f'MK2 {name}:',l.split()[0].lower(),l.split(' ',1)[1])   # F3 census (WIDE_HUD_CENSUS)
            if flashes:print(f'MK2 {name}: margins flash alone at (frame, pixels)',flashes[:40],len(flashes))
            if os.environ.get('ACCEPT_TRACE'):print(r1.stderr[-int(os.environ.get('ACCEPT_TRACE_TAIL','4000')):])
            if r0.returncode or r1.returncode:bad.append(f'exit {r0.returncode}/{r1.returncode}: {(r1.stderr or r0.stderr)[-600:]}')
            fp=[x for x in plain if x[0]=='F'];fw=[x for x in wide if x[0]=='F'];cp=[x for x in plain if x[0]=='C'];cw=[x for x in wide if x[0]=='C']
            if len(fp)!=len(fw) or any(a[1:4]!=b[1:4] for a,b in zip(fp,fw)):bad.append('1: widescreen changed VRAM, palette or a shown frame')
            if len(cp)!=len(cw) or any(a[1:6]!=b[1:6] for a,b in zip(cp,cw)):bad.append('1: widescreen changed RAM, CPU or cycles')
            if r0.stdout.splitlines()[-1:]!=r1.stdout.splitlines()[-1:]:bad.append('1: the replay ends differently')
            # Each frame takes its live chunk's camera, limits and mode; a fight frame (FIGHT_MODES) is an arena's.
            limits=[(int(c[1]),int(c[6]),int(c[7]),int(c[5]),int(c[8])) for c in cw]
            if os.environ.get('ACCEPT_TRACE'):   # diagnostics: where the mode or the camera limits change
                for (f,low,high,camera,mode),before in zip(limits,[None]+limits):
                    if before is None or (mode,low,high)!=(before[4],before[1],before[2]):print(f'  chunk frame {f}: mode {mode} limits {low}..{high} camera {camera}')
            def chunk(frames):
                k=0
                for x in frames:
                    while limits and k<len(limits)-1 and limits[k][0]<int(x[1]):k+=1
                    yield x,(limits[k] if limits else None)
            total=defaultdict(int);arena=defaultdict(int);before={c[0]:b for b,c in zip(limits,limits[1:])}
            for x,c in chunk(fw):
                outside,outside_real=x[8].split('/');x=x[:8]+[outside]+x[9:];total['outside_real']+=int(outside_real)
                shift,built=x[15].split('/');x=x[:15]+[shift]+x[16:]   # built: the layer's last limits are SCREEN (the picture is the screen's)
                fight=c is not None and c[4] in FIGHT_MODES and (c[1],c[2])!=SCREEN
                # inside: the chunks before and after the frame are both under SCREEN (a frame takes the next chunk's state),
                # and its picture was built under them: the game sets the tower's limits frames before it stops showing the
                # arena it leaves (the campaign's 45668: the arena's last picture, its window offset as the arena's).
                inside=c is not None and (c[1],c[2])==SCREEN and (before.get(c[0]) or c)[1:3]==SCREEN
                total['screen_shifted']+=inside and built=='1' and int(x[15])!=0;total['screen_unbuilt']+=inside and built!='1'
                if inside and built!='1' and os.environ.get('ACCEPT_TRACE'):print(f'  unbuilt frame {x[1]}: shift {x[15]} chunk {c[1:]}')
                # The selection (mode 4, both neighbouring chunks): no fight, so its window is never offset.
                total['select_shifted']+=c is not None and c[4]==4 and (before.get(c[0]) or c)[4]==4 and int(x[15])!=0
                # Soft sides (x[20]): never in a stage's finishing move (mode 9); the tower (mode 7 under SCREEN) has them.
                tower=inside and c[4]==7
                total['stage_frames']+=c is not None and c[4]==9;total['stage_soft']+=c is not None and c[4]==9 and x[20]=='1'
                total['tower_frames']+=tower;total['tower_soft']+=tower and x[20]=='1'
                arena['frames']+=fight;arena['measured']+=fight and int(x[21])>0;arena['flight_cut']+=int(x[18]) if c is not None and c[4]==2 else 0;arena['flights']+=int(x[19])>0;total['floor']+=int(x[14]);total['shifted']+=int(x[15])!=0;total['floor_pairs']+=int(x[16])
                for k,v in zip(('centre','shown','sentinel','masked','outside','generated','stale','checked','differ'),x[4:13]):
                    total[k]+=int(v)
                    if fight:arena[k]+=int(v)
            faults=int(fw[-1][13]) if fw else 0
            if total['centre']:bad.append(f"2: the centre differs from the arcade frame ({total['centre']} pixels)")
            if arena['sentinel']:bad.append(f"3: a fight frame shows {arena['sentinel']} margin pixels no draw wrote")
            if total['outside'] or total['generated'] or arena['stale']:bad.append('4: a margin pixel does not belong to a draw meant to cover its column')
            if total['differ'] or not total['checked']:bad.append(f"5: parallax checked {total['checked']}, differ {total['differ']}")
            if total['screen_shifted']:bad.append(f"a frame under the screen limits has an offset window ({total['screen_shifted']})")
            if total['select_shifted']:bad.append(f"a frame of the selection (mode 4) has an offset window ({total['select_shifted']})")
            if total['stage_soft']:bad.append(f"a stage's finishing move (mode 9) has soft sides ({total['stage_soft']} of {total['stage_frames']} frames)")
            if total['tower_soft']*2<total['tower_frames']:bad.append(f"the tower (mode 7 under the screen limits) has soft sides in {total['tower_soft']} of {total['tower_frames']} frames")
            if faults:bad.append(f'the shadow pass faulted {faults} times')
            if arena['flight_cut']:bad.append(f"15: a far object's flight started or ended inside the wide picture ({arena['flight_cut']} times)")
            if total['floor']:bad.append(f"13: the floor moved under a wide camera standing on its limit ({total['floor']} of {total['floor_pairs']} builds)")
            # The edge coverage table: each frame takes the arena (camera limits) of its live chunk.
            coverage={}
            for x,c in chunk(fw):
                if c is None:break
                _,low,high,camera,mode=c
                for band in x[22:]:
                    layer,left,right=map(int,band.split(':'))
                    c=coverage.setdefault((low,high,layer),[low,high,layer,0,camera,camera,67,67])
                    c[3]+=1;c[4]=min(c[4],camera);c[5]=max(c[5],camera);c[6]=min(c[6],left);c[7]=min(c[7],right)
            # The draw record (WIDE_DRAW_RECORD): every wide frame with one rebuilt from it alone; wide_hash: every wide frame
            # (the record must not change it). WIDE_DRAW_FRAMES: frames whose record line is printed (and the first that differs).
            rows=[x for x in wide if x[0]=='R'];rec=[x for x in rows if x[3]=='1']
            names=('unknown','clear','cpu','generated','hidden','draw')   # mk5draw::kWriterNames
            record={'wide_hash':hashlib.sha256('/'.join(x[2] for x in rows).encode()).hexdigest()[:16]}
            if os.environ.get('WIDE_DRAW_RECORD'):
                record.update(record_frames=len(rec),record_differ=sum(int(x[5]) for x in rec),record_unplaced=sum(int(x[6]) for x in rec),
                              record_pixels={n:sum(int(x[7+k]) for x in rec) for k,n in enumerate(names)},
                              record_missing=[x[1] for x in rows if x[3]=='0'][:8],   # wide frames without a record (begun before a load, the first)
                              unknown_frames=[int(x[1]) for x in rec if int(x[7])][:1]+[int(x[1]) for x in rec if int(x[7])][-1:]+[sum(1 for x in rec if int(x[7]))])   # first, last, count
                wanted=os.environ.get('WIDE_DRAW_FRAMES','').split(',');first=next((x for x in rec if int(x[5])),None)
                for x in rec:
                    if x[1] in wanted or x is first:print(f'   record frame {x[1]} draws {x[4]} differ {x[5]} unplaced {x[6]}',' '.join(f'{n} {v}' for n,v in zip(names,x[7:13])))
                if not rec or record['record_differ']:bad.append(f"the draw record does not rebuild the shown wide frame ({len(rec)} frames, {record['record_differ']} pixels differ)")
            pieces=[x for x in wide if x[0]=='P']
            if os.environ.get('WIDE_DRAW_PIECES') and pieces:   # F2: the last row holds the replay's totals
                p=pieces[-1];n=list(map(int,p[2:24]))
                record.update(piece_keys=n[0],piece_own_changed=n[1],piece_border_changed=n[2],piece_handed_pixels=n[3],
                              key_pixels=dict(zip(('match','faded','still','keyless','booked','beyond'),n[4:10])),
                              fight_pixels=dict(zip(('handed','not_handed','keyless_scenery','floor','fill','fighter','shadow','other'),n[10:18])),
                              placed_layer=n[18:20],placed_vram=n[20:22],piece_lists=p[24],piece_growth=[(int(x[1]),int(x[2])) for x in pieces[::500]],
                              floor_pixels=dict(zip(('pixels','wrong','outside_column','outside_row','row_not_count','board_drawn'),map(int,p[25:31]))))   # keys so far, every 500 frames
                if int(p[26]) or int(p[28]):bad.append(f"F2: floor pixels differ from their picture ({p[26]}) or name a row outside it ({p[28]})")
                if n[19] or n[21] or n[1]:bad.append(f"F2: a block's own pixels are not where its draw shows them ({n[19]}+{n[21]}) or change under one key ({n[1]})")
            if bad:   # where: the first frames with a margin fault, with their live chunk's camera, limits and mode
                shown=0
                for x,c in chunk(fw):
                    if c is not None and c[4] in FIGHT_MODES and (c[1],c[2])!=SCREEN and (int(x[6]) or int(x[10])) and shown<12:
                        shown+=1;print(f'  frame {x[1]}: sentinel {x[6]} stale {x[10]} layers {x[22:]} chunk {c[1:]}')
            print(f'MK2 {name}:','FAIL' if bad else 'PASS',{'frames':len(fw),'faults':faults,**total,'fight_frames':arena['frames'],'fight_measured':arena['measured'],
                   'fight_sentinel':arena['sentinel'],'fight_stale':arena['stale'],'flown':int(fw[-1][17]) if fw else 0,'flight_frames':arena['flights'],'flight_cut':arena['flight_cut'],**record})
            if coverage:table(f'MK2 {name}: edge coverage (camera from the live chunk)',list(coverage.values()))
            failures+=[f'MK2 {name}: {m}' for m in bad];measured+=arena['measured'];flown+=int(fw[-1][17]) if fw else 0
    assert not cleanup['exists_after']
    if not measured:failures.append('MK2: 3: no fight frame met the edge of a scenery layer (the mask was never exercised)')
    if not flown:failures.append("MK2: 14: no far object's flight went on in a margin after the game parked it (the red-sky arena's dragons were never reached)")
    return failures
