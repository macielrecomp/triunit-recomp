#pragma once
// The HLSL of the MK1 stages (and MK2's Wasteland, Dead Pool, Tomb, Tower, Forest, Armory, Portal, Kahn's Arena and the Lair, 23/12/2026) painted on the GPU (mk5_stage_gpu.hpp; the user's sheets of 22/12/2026).
namespace mk5stagegpu {
inline constexpr char kLib[] = R"HLSL(
cbuffer U:register(b0){float2 res;float cam;float tim;float uWall;float uLight;float uFade;float uActors;uint2 uKinds;uint uLarge;float uHome;float4 uMore;float2 uFloor;float2 uSize;float uOff;float uLess;float uGore;float uGround;}   // uLess: log2 of the ladder's rung, 0 at the full size: a level of a smaller picture is that much finer
#define SMP(t,u,l) t.SampleLevel(S,u,(l)+uLess)
Texture2D tAlb:register(t0);Texture2D tFront:register(t1);Texture2D tM0:register(t2);Texture2D tM1:register(t3);Texture2D tM2:register(t4);Texture2D tFig:register(t5);
Texture2D tA:register(t6);Texture2D tB:register(t7);SamplerState S:register(s0);Texture2D<float> tN:register(t8);SamplerState SWr:register(s1);
#define SZ uSize   // the frame: 534 columns, or the 4:3 one's 400 from column uOff of those
static const float AS=1.18,PI=3.14159265;     // a native pixel is 1.18 taller than wide on the screen
float4 VS(uint i:SV_VertexID):SV_Position{return float4(i==1?3.:-1.,i==2?-3.:1.,0,1);}
#define sat saturate
float2 UV(float2 p){return (p+float2(-uOff,uMore.w))/SZ;}          // p: the frame at rest (uMore.w: its fall or shake)
float3 lin(float3 c){return pow(max(c,0),2.2);}
float3 rgb(float r,float g,float b){return lin(float3(r,g,b)/255.);}
float lum(float3 c){return dot(c,float3(.2126,.7152,.0722));}
float px(){return SZ.y/res.y;}
float aa(float d){return sat(.5-d/px());}                          // coverage of a signed distance in native pixels
float h11(float n){return frac(sin(n*127.1)*43758.5453);}
float h21(float2 p){float3 q=frac(p.xyx*.1031);q+=dot(q,q.yzx+33.33);return frac((q.x+q.y)*q.z);}
float2 h22(float2 p){float3 q=frac(p.xyx*float3(.1031,.1030,.0973));q+=dot(q,q.yzx+33.33);return frac((q.xx+q.yz)*q.zy);}
float4 Lattice(float4 sp:SV_Position):SV_Target{return h21(floor(sp.xy)-256);}
float vn(float2 p){float2 i=floor(p),f=p-i;f=f*f*f*(f*(f*6-15)+10);float4 g=tN.Gather(SWr,(i+257)/1024);float2 a=lerp(g.wx,g.zy,f.x);return lerp(a.x,a.y,f.y);}
static const float2x2 RO=float2x2(.8,.6,-.6,.8);
float fbm(float2 p,int o){float s=0,a=.5,t=0;[loop]for(int i=0;i<o;++i){s+=a*vn(p);t+=a;p=mul(RO,p)*2.03+17.3;a*=.5;}return s/t;}
float ridge(float2 p,int o){float s=0,a=.5,t=0;[loop]for(int i=0;i<o;++i){s+=a*(1-abs(vn(p)*2-1));t+=a;p=mul(RO,p)*2.07+9.1;a*=.5;}return s/t;}
float2 voro(float2 p){float2 i=floor(p),f=p-i;float a=9,b=9;[loop]for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){float2 g=float2(x,y),r=g+h22(i+g)*.8+.1-f;float d=dot(r,r);if(d<a){b=a;a=d;}else if(d<b)b=d;}return float2(sqrt(a),sqrt(b)-sqrt(a));}
float box(float2 p,float2 b){float2 d=abs(p)-b;return length(max(d,0))+min(max(d.x,d.y),0);}
float sm(float a,float b,float x){return smoothstep(a,b,x);}
float3 over(float3 c,float4 o){return c*(1-o.a)+o.rgb;}              // o premultiplied
struct M{float sky,far,trees,temple,flr,flags,cloud,moon,sp1,sp2,solid,shadow;};
M masks(float2 p,float l){float2 u=UV(p);float4 a=SMP(tM0,u,l),b=SMP(tM1,u,l),c=SMP(tM2,u,l);M m;m.sky=a.x;m.far=a.y;m.trees=a.z;m.temple=a.w;m.flr=b.x;m.flags=b.y;m.cloud=b.z;m.moon=b.w;m.sp1=c.x;m.shadow=c.y;m.sp2=SMP(tAlb,u,l).a;
    m.solid=sat(1-dot(a,1)-dot(b,1)-c.x-m.sp2);return m;}
float3 alb(float2 p,float l){return lin(SMP(tAlb,UV(p),l).rgb);}
float al(float2 p,float l){return dot(SMP(tAlb,UV(p),l).rgb,float3(.3,.59,.11));}
// The digitized art's own shading as a surface: two scales, plus a stone grain finer than the arcade's pixels.
float3 bump(float2 p,float k,float grain,float2 w){
    float2 e=float2(.45,0),E=float2(1.6,0);float2 g=float2(al(p+e.xy,1)-al(p-e.xy,1),al(p+e.yx,1)-al(p-e.yx,1))*1.3+float2(al(p+E.xy,3)-al(p-E.xy,3),al(p+E.yx,3)-al(p-E.yx,3));
    float2 q=w*1.7;float n=fbm(q,3);g+=grain*float2(fbm(q+float2(.25,0),3)-n,fbm(q+float2(0,.25),3)-n);return normalize(float3(-g*k,1));}
float halo(float2 p,float2 c,float r){float d=length((p-c)*float2(1,AS))/r;return 1/(1+d*d*d*.6+d*d*2);}
float3 aces(float3 x){return sat((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14));}
float3 enc(float3 c){return pow(max(c,0),1/2.2);}

// ---- shapes
// Karst peaks (Guilin / Zhangjiajie): height above the base line at column x, 0..1
float karst(float x,float seed,float w){float h=0;[loop]for(int i=-2;i<=2;++i){float c=floor(x/w)+i;float2 r=h22(float2(c,seed));float d=abs(x-(c+.5+(r.x-.5)*.7)*w)/(w*(.42+.5*r.y));h=max(h,(.35+.65*h11(c*3.1+seed))*pow(sat(1-pow(d,2.6)),.55));}
    return h+(fbm(float2(x/w*5,seed),4)-.5)*.16+(fbm(float2(x/w*19,seed+4),3)-.5)*.05;}
// A tiered pagoda: x coverage, y window glow, z tier shade. o: the foot's centre, s: half width of the lowest body, n tiers
float3 pagoda(float2 p,float2 o,float s,int n){float2 q=(p-o)*float2(1,-AS);q.x=abs(q.x);float cov=0,win=0,sh=0,y=0,k=s;
    [loop]for(int i=0;i<n;++i){float h=k*1.05;float body=box(q-float2(0,y+h*.5),float2(k*.72,h*.5));float wx=abs(frac(q.x/(k*.36)+.5)-.5)*k*.36;float w=max(wx-k*.085,abs(q.y-y-h*.42)-h*.23);if(q.x<k*.6)win=max(win,aa(w));
        float ry=q.y-y-h;float rw=k*1.36;float curve=pow(sat(q.x/rw),3.4)*k*.34;float t=sat(ry/(k*.62));float top=lerp(rw,k*.62,pow(t,.55));float roof=max(max(q.x-top,-(ry-curve*(1-t))),ry-k*.62);
        float c=aa(min(body,roof));cov=max(cov,c);sh=lerp(sh,roof<body?1.:.45,c);y+=h+k*.55;k*=.82;}
    float sp=max(q.x-k*.10*sat(1-(q.y-y)/(k*2.2)),max(y-q.y,q.y-y-k*2.2));cov=max(cov,aa(sp));return float3(cov,win*(1-aa(-9)),sh);}
// A silk lantern, premultiplied emission: c centre, r half width
float4 lantern(float2 p,float2 c,float r,float3 hot,float3 silk){float2 d=(p-c)*float2(1,AS)/float2(r,r*.86);float e=length(d);float4 o=0;if(abs(d.x)>1.4||d.y<-1.9||d.y>3.2)return o;
    float b=aa((e-1)*r*.86);float th=asin(clamp(d.x/sqrt(max(1-d.y*d.y,.02)),-1,1));float rib=.72+.28*sm(.0,.16,abs(frac(th/PI*7+.5)-.5));float3 col=silk*(.30+.35*(1-e))*rib+hot*exp(-dot(d-float2(0,.12),d-float2(0,.12))*2.6)*rib;
    o=float4(col*b,b);float cap=min(box((d-float2(0,-.94))*r,float2(.42,.10)*r),box((d-float2(0,.94))*r,float2(.42,.10)*r));float ca=aa(cap);o=lerp(o,float4(rgb(150,98,30)*.55,1),ca);
    float ts=max(abs(d.x)-.13-.05*(d.y-1),abs(d.y-1.75)-.75)*r;float tl=aa(ts)*(.6+.4*sm(.2,.5,abs(frac(d.x*14)-.5)));o=lerp(o,float4(silk*.5,1),tl);float ln=aa(max(abs(d.x)*r-.22,abs(d.y+1.4)*r-.5*r));return lerp(o,float4(rgb(24,16,14),1),ln);}
// , the squared spiral of temple friezes: 1 where the relief is raised. p in units of one motif
float fret(float2 p){float2 i=floor(p),f=frac(p);if(fmod(abs(i.x),2)>.5)f.x=1-f.x;f*=9;int2 c=int2(f);static const uint R[9]={0x1FF,0x101,0x17D,0x145,0x155,0x15D,0x141,0x17F,0x000};return (R[c.y]>>(8-c.x))&1;}
float yin(float2 p){float r=length(p);float a=p.x>0?1.:0.;float2 q=p;if(length(q-float2(0,-.5))<.5)a=1;if(length(q-float2(0,.5))<.5)a=0;if(length(q-float2(0,-.5))<.15)a=0;if(length(q-float2(0,.5))<.15)a=1;return r<1?a:0;}
// Lit clouds: density by domain-warped noise, light marched towards the source. xyz colour weight(lit), y density
float cden(float2 q,float cover){float2 w=float2(fbm(q*.7+3.1,3),fbm(q*.7+8.7,3));return sat((fbm(q+w*1.5,5)-cover)*3.2);}
float2 clouds(float2 q,float2 dir,float cover){float d=cden(q,cover);[branch]if(d<=0)return float2(0,1);float s=0;[loop]for(int i=1;i<=5;++i)s+=cden(q+dir*i*.11,cover);return float2(d,exp(-s*.62));}
// A smaller picture (uLess) draws a drop wider and fainter, or its line breaks up
float rainf(float2 p,float cell,float len,float slope,float seed){float2 q=float2(p.x-p.y*slope,p.y);float c=floor(q.x/cell);float r=h11(c+seed);float y=q.y/len+r*37-tim*(12+r*5);float k=floor(y);float r2=h21(float2(c,k+seed));float x=(frac(q.x/cell)-.5)*cell;float thin=exp2(uLess);return thin*sm(.17/thin,.0,abs(x))*sm(0,.25,frac(y))*sm(1,.75,frac(y))*step(.62,r2)*r2;}
// A band of mist, gone past 3.2 of its widths; a range is its ragged edge between these rows, all or nothing beyond them
bool band_(float y,float at,float w){return abs(y-at)<3.2*w;}
float ridgeline(float2 p,float base,float hh,float x,float seed,float w){if(p.y<base-1.12*hh-1)return 0;if(p.y>base+.12*hh+1)return 1;return aa(base-karst(x,seed,w)*hh-p.y);}
)HLSL";
inline constexpr char kGround[] = R"HLSL(// A floor seen from the fighters' camera: world units under pixel p, and slabs of cut stone on it
struct G{float2 w;float z;float3 n;float tone;float joint;float wet;float2 id;};
float2 persp(float2 p,float yh,float k){float z=k/max(p.y-yh,2);return float2((p.x-267+uFloor.x+uFloor.y*p.y)*z+uHome,z*200);}      // k = the distance (rows) where a unit is a pixel
G slabs(float2 p,float yh,float k,float2 size,float bev,float puddle,float seed){G g;g.w=persp(p,yh,k);g.z=k/max(p.y-yh,2);float2 q=g.w/size;float row=floor(q.y);q.x+=frac(row*.5)*1.+h11(row+seed)*.18;float2 id=floor(q),f=q-id;g.id=id;
    float2 e=min(f,1-f)*size;float wob=(vn(g.w*.5)-.5)*.9;float jd=min(e.x,e.y)+wob*.6;float foot=g.z*px()*1.4;g.joint=1-sm(.25,.95+foot,jd);
    float2 dir=e.x<e.y?float2(f.x<.5?1:-1,0):float2(0,f.y<.5?1:-1);float b=sm(2.6,.4,jd);float2 t=(h22(id+seed)-.5);float2 mq=g.w*.55;float lodf=sat(1.6-g.z*.35);float n0=fbm(mq,4);float2 gr=float2(fbm(mq+float2(.12,0),4)-n0,fbm(mq+float2(0,.12),4)-n0)*2.6*lodf;
    float2 v=voro(g.w/size.x*1.7+id*3.1);float cr=(h21(id+seed*1.7)>.62)?sm(.035+foot*.02,.0,v.y):0;g.joint=max(g.joint,cr*.8);
    g.n=normalize(float3(-dir.x*b*bev-gr.x+t.x*.10,-1.6,-dir.y*b*bev*.8-gr.y+t.y*.10));g.tone=(.72+.5*h21(id+seed*9))*(.72+.56*n0)*(1-.35*sm(.52,.7,fbm(g.w*.045+seed,4)));
    float pd=fbm(g.w*float2(.016,.022)+seed*3.3,4);g.wet=sat(sm(.62-puddle*.4,.70-puddle*.4,pd+g.joint*.05-.04*(h21(id)-.5)));return g;}
// What the wet floor shows of the finished scenery above it, and of the fighters standing on it
float3 reflect2(float2 p,float y0,float sq,float3 n,float rough,float str){float2 q=float2(p.x+n.x*26*str,y0-(p.y-y0)*sq+n.z*30*str);q.y=clamp(abs(q.y),1,y0-.5);float3 c=0;[unroll]for(int i=-2;i<=2;++i)c+=SMP(tA,UV(q+float2(0,i*rough*3.2)),rough*4.2).rgb*(i?(abs(i)>1?.12:.22):.32);return c;}
float4 feet(float2 p,float3 n,float rough,float str,float yf){float2 q=float2(p.x+n.x*14*str,2*yf-p.y+n.z*10*str);float4 f=tFig.SampleLevel(S,UV(q),1+rough*3);f.rgb=lin(f.rgb);f.a*=step(yf-1,p.y)*sm(0,1.5,p.y-yf);return f;}
)HLSL";
inline constexpr char kPasses[] = R"HLSL(// The floor's blood (mk5_gore.hpp): its depth, 1 a splash's, smooth between the arcade's pixels (a cubic B-spline in four taps)
float pool(float2 p){float2 q=UV(p)*SZ-.5,i=floor(q),f=q-i,f2=f*f,f3=f2*f,a=(1-f)*(1-f)*(1-f)/6,b=(4-6*f2+3*f3)/6,d=f3/6,g=a+b,h=1-g,s=(i-.5+b/g)/SZ,t=(i+1.5+d/h)/SZ;
    return 2.55*(g.y*(g.x*tFront.SampleLevel(S,s,0).a+h.x*tFront.SampleLevel(S,float2(t.x,s.y),0).a)+h.y*(g.x*tFront.SampleLevel(S,float2(s.x,t.y),0).a+h.x*tFront.SampleLevel(S,t,0).a));}
// Its film at p: the pools with an edge of their own, and the drops strewn around them. w: the floor's grain, which goes with it
float film(float2 p,float2 w,float2 o){float h=pool(p+o);float body=sm(.36,1.15,h);float d=0;
    [branch]if(h<.62&&h>.012)[loop]for(int k=0;k<2;++k){float2 q=(w+float2(o.x,o.y*3)*.5+k*41.7)/(k?float2(2.1,2.5):float2(4.6,5.4)),i=floor(q),f=q-i;[loop]for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){float2 g=float2(x,y),r=h22(i+g+31+k*9);float z=h21(i+g+77);
        float s=(.09+.36*r.y*r.y)*sm(z*.42,z*.42+.14,h);d=max(d,sat(1-length((g+.25+.5*r-f)*float2(1,1+.4*r.x))/max(s,1e-3))*step(.03,s)*(k?.6:1));}}
    return max(body,sqrt(d)*.42);}
#ifndef WET
#define WET 1   // a painted stage's own: how much of the floor's light the blood takes
#endif
float3 gore(float2 p,M m,float3 c){[branch]if(uGore<.5||p.y<uGround-3)return c;[branch]if(pool(p)<=.004)return c;
    float2 w=float2(p.x+cam,p.y*3);float a=fbm(w*.085,3)-.5,b=fbm(w*.33+7,3)-.5,s=fbm(w*1.1+3,2)-.5;float2 o=float2(a*9+b*5+s*1.6,b*2.2+a*2+s*.7);float e=.3;
    float t=film(p,w,o);[branch]if(t<=.002)return c;float2 g=float2(film(p+float2(e,0),w+float2(e,0),o)-t,film(p+float2(0,e),w+float2(0,e*3),o)-t)/e;
    float cover=sm(.0,.10,t)*(1-m.flags),deep=t*(1.25+.9*a+.6*sat(pool(p+o)-1));   // a prop stands before it
    float3 E=SMP(tA,UV(p),3.5).rgb/(alb(p,3.5)+.02);E=min(lerp(E,lum(E),.5),2.6)*WET;                         // the light on the floor here
    float3 n=normalize(float3(-g.x*.62+b*.10,1.5,-g.y*.42+a*.08));
    float3 under=c*exp(-deep*float3(1.5,8.5,9.5)*1.6),body=max(E,.34*uLight)*(rgb(112,2,4)*exp(-deep*1.25)+rgb(46,1,3))*(1-exp(-deep*3.2));   // the floor through it; its own red, darker as it is deeper, never lost in a shadow
    float3 r=reflect2(p,uGround,1.5,float3(n.x,n.y,-n.z*.4),.55,.8);r*=min(1,.17/max(lum(r),1e-3));r=lerp(r,lum(r)*float3(2.2,.42,.38),.85);float fr=.05+.34*pow(1-sat(n.y*.80),2.);
    float3 shine=(r*fr*2.+E*(pow(sat(dot(n,normalize(float3(-.30,.92,-.55)))),70)*.80+pow(sat(dot(n,normalize(float3(.42,.86,-.50)))),90)*.46))*sm(.03,.30,t);
    return lerp(c,under+body+shine,cover);}
#ifndef SHADE
#define SHADE .86
#endif
float4 Scene(float4 sp:SV_Position):SV_Target{float2 p=sp.xy/res*SZ-float2(-uOff,uMore.w);M m=masks(p,0);return float4(max(scene(p,m),0),1);}
float4 Floor(float4 sp:SV_Position):SV_Target{float2 u=sp.xy/res,p=u*SZ-float2(-uOff,uMore.w);M m=masks(p,0);float3 c=tA.SampleLevel(S,u,0).rgb;c=gore(p,m,floorp(p,m,c));c*=1-SHADE*m.shadow;return float4(max(c,0),1);}
// The scene, painted at the masks' own 4x, to the screen's size: Catmull-Rom in five taps
float3 dim(float2 u){float3 c=tB.SampleLevel(S,u,0).rgb;return c/(1+lum(c));}       // a flame weighs no more than its neighbours
float3 sharp(float2 u,float2 rb){float2 q=u*rb,c=floor(q-.5)+.5,f=q-c;float2 w0=f*(-.5+f*(1-.5*f)),w1=1+f*f*(-2.5+1.5*f),w2=f*(.5+f*(2-1.5*f)),w3=f*f*(-.5+.5*f),w=w1+w2;float2 a=(c-1)/rb,b=(c+w2/w)/rb,d=(c+2)/rb;
    float4 o=float4(dim(float2(b.x,a.y)),1)*w.x*w0.y+float4(dim(float2(a.x,b.y)),1)*w0.x*w.y+float4(dim(b),1)*w.x*w.y+float4(dim(float2(d.x,b.y)),1)*w3.x*w.y+float4(dim(float2(b.x,d.y)),1)*w.x*w3.y;float3 r=max(o.rgb/o.a,0);return r/max(1-lum(r),.02);}
#ifndef GRAIN
#define GRAIN 0
#endif
#ifndef GLOW
#define GLOW(x) sm(1.5,5.,x)   // past what the curve shows as white
#endif
#ifndef TONE
#define TONE(c) aces((c)*EXPO)
#define VIG .55
#endif
float4 Post(float4 sp:SV_Position):SV_Target{float2 u=sp.xy/res,p=u*SZ-float2(-uOff,uMore.w);float2 rb;tB.GetDimensions(rb.x,rb.y);float less=log2(res.y/rb.y);float3 c=less>.01?sharp(u,rb):tB.SampleLevel(S,u,0).rgb;float3 b=0;float w=0;
    [loop]for(int i=2;i<8;++i){float k=pow(.72,i-2);float2 o=exp2(i+uLess)/res*.5;float l=i-less+uLess;b+=k*.25*(tB.SampleLevel(S,u+o,l).rgb+tB.SampleLevel(S,u-o,l).rgb+tB.SampleLevel(S,u+float2(o.x,-o.y),l).rgb+tB.SampleLevel(S,u+float2(-o.x,o.y),l).rgb);w+=k;}
    c=lerp(c,b/w,BLOOM);c=air(p,c);float2 v=u-.5;c*=1-dot(v,v)*VIG;float hot=max(c.r,max(c.g,c.b))*EXPO;c=enc(TONE(c));c=lerp(dot(c,float3(.3,.59,.11)).xxx,c,SATU);
    c+=GRAIN;float n=(h21(sp.xy)-.5)/255;return float4(sat(c*uLight+n),1-GLOW(hot)+n);}   // alpha: 1 less how much of it is light (mk5_hdr.hpp)
)HLSL";
inline constexpr char kCourtyard[] = R"HLSL(// THE COURTYARD in code: a low sun on the yard; the figures are the game's own, read from the player's ROM (tArt, 4x), the rest is drawn
#define BLOOM .06
#define EXPO 1.12
#define SATU 1.04
#define SHADE .72
#define WET 1.6
#define GLOW(x) (sm(.72,1.,aces(x))*.35)   // of the finished brightness: flames, the sun, the moon
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)-1)*.012
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
Texture2D tArt:register(t10);
static const float2 MONK[9]={{4,1324},{392,1324},{780,1324},{1168,1324},{4,1512},{392,1512},{780,1512},{1168,1512},{4,1700}};
static const float2 MAN[4]={{4,4},{316,4},{628,4},{940,4}};
static const float4 GUARD=float4(1252,4,328,368);
static const float4 BANNER=float4(4,480,112,332);
static const float4 FRIEZE=float4(124,480,1056,288);
static const float4 ROOF=float4(4,820,1536,248);
static const float4 LIONS=float4(4,1076,416,240);
static const float4 PED=float4(428,1076,352,220);
static const float4 SEAT=float4(788,1076,192,220);
static const float4 DRAGON=float4(988,1076,308,188);
static const float4 POST=float4(392,1700,48,172);
static const float4 PARA=float4(448,1700,192,104);
static const float4 RAIL=float4(648,1700,224,68);
static const float2 AT=float2(1600,1888);
static const float2 MANZ=float2(304,468),MONKZ=float2(380,180);
#define WP (uSize.x<450?1.09:1.28)   // the wall's pace to the chair's (uMore.y), measured on the arcade, 4:3 and wide
#define LP (uSize.x<450?.91:.73)   // the lattice's
static const float2 SUN=float2(452,97);static const float3 KEY=float3(1.55,.86,.40),AMB=float3(.40,.37,.46);   // the light, from the right; what the sky gives
static const float3 SL=float3(.70,-.40,.59);
float LOD(float z){return max(0,log2(4*px()*z));}      // z: how much a picture is reduced
float4 pic(float2 q,float4 r,float z){[branch]if(any(q<-.5)||any(q*4>r.zw+2))return 0;float2 t=clamp(q*4,.5,r.zw-.5);return SMP(tArt,(r.xy+t)/AT,LOD(z));}
// A figure in this light: its own shading as slopes, the sun on the side turned to it. fl: -1 drawn mirrored
float4 fig(float2 q,float4 r,float z,float fl,float k){if(fl<0)q.x=r.z/4-q.x;float4 c=pic(q,r,z);[branch]if(c.a<.004)return 0;float e=.55;static const float3 L=float3(.3,.59,.11);
    float4 a=pic(q+float2(e,0),r,z*2),b=pic(q-float2(e,0),r,z*2),d=pic(q+float2(0,e),r,z*2),u=pic(q-float2(0,e),r,z*2);float2 g=float2(dot(a.rgb,L)-dot(b.rgb,L),dot(d.rgb,L)-dot(u.rgb,L)),o=float2(a.a-b.a,d.a-u.a);g.x*=fl;o.x*=fl;
    float3 n=normalize(float3(-(g*1.6+o*1.1)*k,.8));float key=pow(sat(dot(n,SL)),1.2),rim=sat(-(o.x)*1.6)*sat(1-c.a*.0);float3 soft_=SMP(tArt,(r.xy+clamp(q*4,4,r.zw-4))/AT,LOD(z)+2.2).rgb;float3 t=c.rgb;t=max(t.g*.001,soft_*(dot(t,L)+.02)/(dot(soft_,L)+.02));t=lerp(t,c.rgb,.14);t=lin(min(t,1));t=lerp(lum(t),t,.86);t=t/(1+.45*lum(t));t.gb+=.012*t.r;
    return float4(t*(AMB*(.75+.25*-n.y+.25)+KEY*key*1.05)+KEY*rim*.16*(.3+t),c.a);}
float3 lay(float3 c,float4 f){return lerp(c,f.rgb,f.a);}
float A(float d){return sat(.5-d/(px()*AS));}
float rb(float2 q,float2 c,float2 h,float k){return length(max(abs((q-c)*float2(1,AS))-h*float2(1,AS)+k,0))+min(max(abs(q.x-c.x)-h.x+k,(abs(q.y-c.y)-h.y)*AS+k),0)-k;}
// ---- the sky: torn cloud, its undersides on fire
float bank(float2 q,int o){float2 w=float2(fbm(q*.6+3.1,3),fbm(q*.6+8.7,3))-.5;return sat((fbm(q+w*1.7,o)*.72+ridge(q*1.9+w,3)*.28-.42)*3.2);}
float3 heaven(float2 s){float2 d=(s-SUN)*float2(1,AS);float r=length(d*float2(.8,1.5)),h=sat(s.y/112);
    float3 c=lerp(I3(104,84,118,.72),I3(255,150,66,1.12),pow(h,1.15));c=lerp(c,I3(255,186,88,1.6),exp(-r/90));c+=I3(255,226,168,2.2)*exp(-r*r/300);
    float2 q=float2(s.x/120+tim*.005+4.3,s.y/19+1.2);float k=bank(q,6),t=0;[branch]if(k>.003){float2 dir=normalize(float2(-d.x/70,.8));[loop]for(int i=1;i<=4;++i)t+=bank(q+dir*i*.08,4);}
    float li=exp(-t*.60);float3 cl=lerp(I3(98,62,76,.60),I3(255,126,62,1.35),li*(.35+.65*exp(-r/190)));cl+=I3(255,214,150,1.1)*pow(sat(1-abs(k-.30)*2.6),3)*li*exp(-r/120);
    return lerp(c,cl,k*.88);}
float3 hills(float2 s,float3 c){[unroll]for(int i=0;i<3;++i){float x=s.x+(cam-366)*(.02+.02*i)+i*331;float y=(i==0?99:i==1?93:88)-(i==0?15:i==1?30:44)*(.18+.82*sm(.25,.75,fbm(float2(x/(i==0?74:96),i*7+1.3),6)))-2.2*(fbm(float2(x/5.5,i*5+2.),4)-.5)*(i==2?lerp(.30,1,sm(330,40,s.x)):i==1?1-.6*sm(180,420,s.x):1);float a=A((y-s.y)*AS);
        [branch]if(a>.002){float2 w=float2(x,s.y*AS);float sc=i==2?1:.6;float n=fbm(w/3.2/sc+i*9,5),b=fbm(w/float2(17,12)+i*3,4),t=vn(w/1.5+3)*.6+vn(w/.8)*.4;float lit=sat(.5+2.6*(b-fbm((w+float2(2.6,-1.6))/float2(17,12)+i*3,4)));float hz=sm(62,112,s.y);float3 k=i==0?I3(206,134,108,.9):i==1?I3(128,92,82,.7):lerp(I3(62,60,44,.42),I3(84,66,50,.55),sm(.4,.6,b));k*=(.45+.65*n)*(.62+.55*t)*(.55+.95*lit);k+=I3(255,170,96,.16)*sm(1.3,.1,s.y-y)*(i+1)*.5*sm(.35,.7,vn(float2(x/9,i*3)));k=lerp(k,I3(240,138,72,.85),hz*(.40-.09*i)+.20*exp(-abs(s.x-SUN.x)/110));c=lerp(c,k,a);}}
    return c;}
// ---- stone: cut blocks, worn and stained. e: slopes; v: how light
float2 fray(float2 w,int o,float e){float n=fbm(w,o);return float2(fbm(w+float2(e,0),o)-n,fbm(w+float2(0,e),o)-n)/e;}
static const float2x2 TW=float2x2(.46,.888,-.888,.46);
float3 rock(float2 w,float2 e,float v,float3 tint){float2 u=float2(w.x,w.y*AS),t=mul(TW,u);t+=(float2(vn(t*.8+9),vn(t*.8+31))-.5)*1.1;float n=fbm(t*1.3,5),big=fbm(u/float2(23,31)+3,4);float2 g=mul(fray(t*1.3,4,.25),TW);float3 N=normalize(float3(clamp(e,-1.6,1.6)-g*.11,.72));
    float2 cq=u/float2(17,21)+(float2(vn(u/6),vn(u/6+7))-.5)*.55;float cr=sm(.040,.008,voro(cq).y)*sm(.62,.76,vn(u/15+61));float run=sm(.50,.78,fbm(float2(u.x/3.2,u.y/46),4));
    float a=v*(.60+.78*n)*(1-.5*cr)*(1-.34*run)*(.68+.62*big);tint=lerp(tint,I3(116,112,82,1),sm(.52,.72,fbm(u/float2(15,11)+9,4))*.40);
    return a*tint*(AMB*(.72-.5*N.y)+KEY*pow(sat(dot(N,SL)),1.3)*.95);}
// a ledge between two rows: x slope, y light, by where it stands in its own height
float2 roll(float y,float a,float b){float t=(y-a)/(b-a);return t<0||t>1?0:float2((t*2-1)*1.0,1);}
float blocks(float2 q,float w,float h,float o){float r=floor(q.y/h);float x=q.x+frac(r*.5)*w+o;float2 f=float2(abs(frac(x/w)-.5)*w,abs(frac(q.y/h)-.5)*h);return 1-.55*max(sat(.5+(f.x-w*.5+.35)/(px()+.3)),sat(.5+(f.y-h*.5+.35)/(px()+.3)));}
float3 STONE(){return I3(172,164,150,.66);}
// The wall under the dragons, its carving the game's own; the host's block; the steps between them
float3 yard(float2 p,float3 c){float x=p.x+WP*uMore.y,y=p.y;[branch]if(y<99)return c;float3 s=STONE();
    // the low part in the middle, in the others' shade
    {float a=A((114-y)*AS)*A(max(170-x,x-368));[branch]if(a>.002){float2 l=roll(y,114,118),k=roll(y,127,132);float v=.24;v*=1-.45*sm(6,0,y-118)*step(118,y)-.45*sm(6,0,y-132)*step(132,y);v=lerp(v,.38,max(l.y,k.y));v*=y>132?blocks(float2(x,y-132),30,15,4):1;
        c=lerp(c,rock(float2(x+91,y),float2(0,l.x+k.x),v,s),a);c*=1;}}
    // the two walls
    float side=x<269?-1:1,ex=side<0?198.5-x:x-339.5;{float a=A(max(-ex,(100.8-y)*AS));[branch]if(a>.002){float2 e=0;float v=.34;
        float2 cap=roll(y,101,106.5),lip=roll(y,107.5,110);e.y+=cap.x*.9+lip.x*.7;v=lerp(v,.44,cap.y);v*=1-.42*sm(110,107,y)*sm(106,107,y)*(1-lip.y)-.38*sm(4,0,y-110)*step(110,y);
        float u=ex-19.5;float lm=min(104-abs(frac(u/208)*208-104),101.5);[branch]if(u>1&&y>109){float2 q=float2(lm,y-101);float k=sm(1,6,u)*sm(108.5,112,y);static const float3 L=float3(.3,.59,.11);float f=dot(pic(q,LIONS,1).rgb,L),b=dot(SMP(tArt,(LIONS.xy+clamp(q*4,2,LIONS.zw-2))/AT,5.2+LOD(1)).rgb,L);float E=1.0;
            float2 g=float2(dot(pic(q+float2(E,0),LIONS,2).rgb-pic(q-float2(E,0),LIONS,2).rgb,L),dot(pic(q+float2(0,E),LIONS,2).rgb-pic(q-float2(0,E),LIONS,2).rgb,L));if((frac(u/208)>.5)==(side>0))g.x=-g.x;else g.x=g.x;e-=g*2.2*sm(.01,.04,length(g))*k*sm(101.5,99,lm);v*=lerp(1,clamp(pow(f/max(b,.05),2.6),.22,2.1),k);}
        float b1=blocks(float2(ex,y-110),39,17,0);v*=y>110?lerp(b1,1,.72):1;e.x-=side*.8*sm(2.2,0,ex);c=lerp(c,rock(float2(x,y),e,v,s),a);}
        else c*=1-.40*exp(ex/7)*step(ex,0)*A((114-y)*AS);}
    // his block, square to us, and its disc
    {float2 q=float2(x-268,y);float d=rb(q,float2(0,140),float2(44,35),1.2)+(fbm(float2(x,y)*.5,3)-.5)*.5;float a=A(d);[branch]if(a>.002){float2 e=0;float v=.46*blocks(float2(x-224+7,y-105),29.4,18.3,0);float2 cap=roll(y,105,108.5);e.y+=cap.x*.7;e.x+=.8*sm(-2,0,d)*sign(q.x)*step(108,y);v*=1+.10*cap.y-.25*sm(3,0,y-108.5)*step(108.5,y);
        float2 k=(q-float2(0,133.5))*float2(1,AS)/15.8;float r=length(k);[branch]if(r<1.12){float yy=yin(float2(k.x,-k.y)),w=px()*AS/15.8;float2 o=k/max(r,.01);float in_=sat(.5-(r-.955)/w);v*=lerp(1,lerp(.50,1.10,yy),in_);float h=.10;
            float gx=yin(float2(k.x+h*.4,-k.y))-yin(float2(k.x-h*.4,-k.y)),gy=yin(float2(k.x,-k.y-h*.4))-yin(float2(k.x,-k.y+h*.4));e-=float2(gx,gy)*.55*in_;float g=sm(.07,.02,abs(r-1.0));e+=o*(r>1?-1:1)*.9*g;v*=1-.35*sm(.045,.01,abs(r-.985));}
        c=lerp(c,rock(float2(x+400,y),e,v,I3(192,180,156,.78)),a);}}
    return c*(1-.30*sm(150,176,y));}
// Red lacquer, round: x from its axis, -1..1
float3 lacquer(float x,float v){float3 n=float3(x,0,sqrt(sat(1-x*x)));return I3(122,20,17,1)*v*(AMB*(.6+.4*n.z)+KEY*pow(sat(dot(n,SL)),1.2))+KEY*.07*pow(sat(dot(n,normalize(SL+float3(0,0,1)))),30);}
float3 columns(float2 p,float3 c){[unroll]for(int i=0;i<4;++i){float b=i<2?LP:1.;float q=p.x+b*uMore.y-(i==0?143:i==1?391:i==2?125:411),w=i<2?6.6:5.4;[branch]if(abs(q)<w+1&&p.y>38&&p.y<104){float v=(i<2?.62:.95)*(.80+.35*fbm(float2(q*1.2+i*9,p.y/14),4))*(1-.55*sm(60,46,p.y));c=lerp(c,lacquer(clamp(q/w,-1,1),v),A(abs(q)-w));}}return c;}
// The chair, and the host on it; he claps with the monks (the pose past 6 of uMore.x)
float3 host(float2 p,float3 c){float2 q=float2(p.x+uMore.y-268,p.y);[branch]if(abs(q.x)>30||q.y<44||q.y>108)return c;float g=fbm(q*float2(2.4,.6)+7,3);float3 gold=I3(214,160,82,1);
    float d=rb(q,float2(0,76),float2(14.5,15.5),1.5);{float w=.75+.35*g;c=lerp(c,I3(150,22,24,1)*w*(AMB+KEY*.35)*(1-.45*exp(-pow(q.x/9,2))),A(d));float t=rb(q,float2(0,61.6),float2(14.5,1.6),.8);c=lerp(c,gold*(AMB+KEY*(.55-.3*(q.y-61.6)/1.6))*.8,A(t));}
    [unroll]for(int i=-1;i<=1;i+=2){float x=q.x-i*15.2;float a=A(rb(float2(x,q.y),float2(0,78),float2(2.1,20.5),1));c=lerp(c,lacquer(clamp(x/2.1,-1,1),1.1*(.8+.4*g)),a);a=A(rb(float2(x,q.y),float2(0,57.6),float2(2.5,1.3),.9));c=lerp(c,gold*(AMB+KEY*sat(.5+x/4))*1.1,a);}
    int m=uMore.x<5.99?0:uMore.x<6.5?3:uMore.x<7.5?1:2;float4 r=float4(MAN[m],MANZ);float4 f=fig(float2(q.x/.55+37.5,(q.y-51.4)/.55),r,1.82,1,1.1);f.a*=A((q.y-105.6)*AS);f.rgb*=.98*(1-.45*sm(92,106,q.y));c=lay(c,f);
    [unroll]for(int j=-1;j<=1;j+=2){float x=q.x-j*18.2;float dd=rb(float2(x,q.y),float2(0,94.2),float2(5.4,11.6),1.2);float a=A(dd);float3 k=lacquer(clamp(x/5.8,-1,1),1.05*(.75+.5*g));float fr=fret(float2(x/4.4+8.5,q.y/4.4));k*=1-.35*(1-fr)*sm(-.8,-1.8,dd);k=lerp(k,gold*(AMB+KEY*sat(.55+x/9)),.85*A(abs(q.y-84.4)*AS-.9)+.85*A(abs(q.y-104.3)*AS-.9));c=lerp(c*(1-.35*exp(-max(dd,0)/1.5)),k,a);}
    return c;}
float4 crowd(float2 q,int k,float s){float i=floor(q.x/87);float4 c=fig(float2(q.x-i*87+4,q.y+2),float4(MONK[k],MONKZ),1,1,1.0);float j=vn(float2(q.x/19,s*7+3));c.rgb*=.80+.34*j;return c;}
float3 monks(float2 p,float3 c){[branch]if(p.y<132||p.y>181)return c;float x=p.x+.92*uWall;float v=uMore.x;int k,n;float f;if(v>=5.99){k=n=clamp(int(v+.5),6,8);f=0;}else{k=int(floor(v))%6;n=(k+1)%6;f=sm(.35,.65,frac(v));}
    [unroll]for(int i=0;i<2;++i){float2 q=float2(x+(i?24:68),p.y-(i?149:136));float4 a=crowd(q,k,i);[branch]if(f>.01)a=lerp(a,crowd(q,n,i),f);a.rgb*=i?.80:.52;a.rgb*=1-.45*sm(168,181,p.y);c*=1-.30*a.a*(1-a.a);c=lay(c,a);}return c;}
float3 parapet(float2 p,float3 c){float y=p.y,x=p.x+uWall;float a=A((178.8-y)*AS);[branch]if(a<=0)return c;float2 t=roll(y,179,185.5),b=roll(y,199.5,205.5);float2 e=float2(0,t.x*.9+b.x*.8);float v=.36;v=lerp(v,.55,max(t.y,b.y*.4));v*=1-.50*sm(5,0,y-185.5)*step(185.5,y);v*=(y>185.5&&y<199.5)?blocks(float2(x,y-185.5),44,14,9):1-.4*sat(.5-(abs(frac((x+20)/88)-.5)*88-.3)/(px()+.3));
    return lerp(c,rock(float2(x+130,y),e,v,STONE()),a);}
float3 guards(float2 p,float3 c){float x=p.x+uWall;[unroll]for(int i=0;i<4;++i){static const float4 G[4]={float4(-91,-1,0,0),float4(95,-1,0,0),float4(340,1,0,0),float4(530,1,0,0)};float2 q=float2(x-G[i].x,p.y-114);[branch]if(q.x>-1&&q.x<83&&q.y>-1){float fx=G[i].y>0?q.x-55:27-q.x;c*=1-.45*exp(-(fx*fx/500+pow((p.y-206)/4,2)));float4 f=fig(q,GUARD,1,G[i].y,1.0);f.rgb*=float3(.80,.70,.60);c=lay(c,f);}}return c;}
// ---- the paving, worn flags in the low sun, and the long shadows of the posts to the right
float gap(float e,float w,float h){h=.6*h+.16;return sat((min(e+h,w)-max(e-h,-w))/(2*h));}   // how much of a pixel h wide the joint covers
float3 paving(float2 p){float y=p.y,gx=p.x+uFloor.x+uFloor.y*y;float z=70/(y-163);float2 w=float2((gx-267)*z,46*z);float n=fbm(float2(gx,y*3)*1.1,5),big=fbm(float2(gx/31,y/9)+4,4);
    float2 q=w/float2(25,5.6)+(float2(vn(w*.2),vn(w*.2+5))-.5)*float2(.16,.16);float row=floor(q.y);q.x+=frac(row*.5)+h11(row)*.35;float2 id=floor(q),f=q-id,s=float2(25,5.6);float2 e=min(f,1-f)*s;float jy=70*46*px()/((y-163)*(y-163)),jx=px()*(z+abs(gx-267)*70/((y-163)*(y-163)));
    float j=(1-gap(e.x,.34,jx))*(1-gap(e.y,.30,jy));float2 v=voro(w/7+id*3.1);float cr=h21(id+1.7)>.5?sm(.035,.0,v.y):0;float2 dir=e.x<e.y*1.2?float2(f.x<.5?-1:1,0):float2(0,f.y<.5?-1:1);float bv=sm(1.5,.3,min(e.x,e.y))/(1+2.5*(e.x<e.y*1.2?jx:jy));
    float2 g=fray(float2(gx,y*3)*1.1,4,.3),t=h22(id+3)-.5;float3 N=normalize(float3(-g.x*.30+dir.x*bv*.55+t.x*.22,1,-g.y*.16+dir.y*bv*.3+t.y*.2));
    float sh=0;[unroll]for(int i=0;i<5;++i){static const float P[5]={-60,118,330,470,690};float c=gx+(y-206)*2.35-P[i]-40;sh=max(sh,sm(3.4+(y-206)*.10,1.2,abs(c)-(i&1?2.6:6.5)));}
    sh=max(sh,sm(10,1,y-206));float a=.40*(.80+.30*h21(id+11))*(.50+1.0*n)*(.60+.80*big)*(.28+.72*j)*(1-.5*cr);
    float l=sat(dot(N,normalize(float3(.72,.62,-.30))));float3 lit=AMB*1.05+KEY*pow(l,1.4)*1.75*(1-.82*sh)*(.62+.38*exp(-abs(p.x-400)/230));
    float3 c=a*lerp(I3(178,134,108,.92),I3(166,140,122,.92),h21(id+5))*lit;c+=KEY*.05*pow(sat(n*.6+.5*big),5)*(1-sh)*j;return c*(1-.35*sm(4,0,y-206));}
// The carved stone at each end of the yard
float carve(float2 q){float2 u=q/float2(5.2,5.6)+(float2(vn(q/5),vn(q/5+9))-.5)*1.5;return sin(6.2832*length(frac(u)-.5)*1.6+3*vn(u))*.5+.5;}
float3 ends(float2 p,float3 c){float x=p.x+cam-366;[branch]if(p.y<158||p.y>216||(x>-180&&x<680))return c;float s=x<240?1:-1,u=s>0?x+201:702-x;   // u: from the near stone's axis, inwards
    [unroll]for(int i=0;i<2;++i){float2 q=float2(u+(i?0:25.5),p.y-(i?0:1.5));float top=162+(i?0:7)+pow(abs(q.x)/12,4)*3;float d=max(abs(q.x)-12+(fbm(p*.6+i*5,3)-.5)*.8,max((top-q.y)*AS,(q.y-207)*AS));c*=1-.42*exp(-max(d,0)/3)*step(0,q.y-172);float a=A(d);[branch]if(a>.002){
        float2 w=float2(q.x+i*31,(q.y-162)*AS);float h=carve(w),e=.5;float2 g=float2(carve(w+float2(e,0))-h,carve(w+float2(0,e))-h);float in_=sm(-1.5,-3.2,d);float2 n=-g*2.1*in_;n.x+=clamp(q.x/12,-1,1)*.75;n.y-=.8*sm(4,0,q.y-top);n.x*=s;
        c=lerp(c,rock(float2(x,p.y),n,(i?.40:.26)*lerp(1,.55+.65*h,in_)*(1-.4*sm(198,208,q.y)),I3(170,156,146,.72)),a);}}
    return c;}
float3 scene(float2 p,M m){float3 c;[branch]if(p.y>205.5){c=paving(p);return ends(p,guards(p,c));}
    c=heaven(p);c=hills(p,c);float S0=uMore.y;
    {float x=p.x+S0;[unroll]for(int i=0;i<2;++i){float2 q=float2(x-(i?462:43),p.y-21);float w=sin(q.y*.09+tim*1.1+i*2)*.5*sat(q.y/40);q.x+=w;[branch]if(q.x>-1&&q.x<29&&q.y>-1&&q.y<84){float4 f=fig(q,BANNER,1,i?-1:1,.5);float fold=.80+.34*vn(float2(q.x/6+w,q.y/60+i*5+tim*.10));f.rgb*=fold*(.40+.24*fbm(float2(q.x,q.y*1.3)*1.7,3));c=lay(c,f);}}}
    {float x=p.x+WP*S0;float u=x<269?60.5-x:x-472.5;[branch]if(u>0&&p.y>83&&p.y<102){float4 r=fig(float2(u-56*floor(u/56),p.y-84),RAIL,1,1,.6);r.rgb*=1.1;c=lay(c,r);}}
    {float4 f=fig(float2(p.x+LP*S0-137,p.y-38),FRIEZE,1,1,.7);c=lay(c,f);}c=columns(p,c);
    c=yard(p,c);{float2 q=float2(p.x+WP*S0,p.y-57);[unroll]for(int i=0;i<2;++i){float2 d=float2(q.x-(i?348:109),q.y);[branch]if(d.x>-1&&d.x<78&&d.y<48){float4 f=fig(d,DRAGON,1,i?1:-1,1.2);f.rgb*=float3(1.02,.84,.64);f.a*=A((p.y-101.6)*AS);c*=1-.30*exp(-pow((q.y-46)/2.5,2));c=lay(c,f);}}}
    c=host(p,c);
    {float x=p.x+S0;float2 q=float2(x-76,p.y);[branch]if(q.y<47&&q.x>-1&&q.x<385){float4 f=fig(float2(q.x,max(q.y+16,.1)),ROOF,1,1,1.3);float3 o=pic(float2(q.x,max(q.y+16,.1)),ROOF,4).rgb;float gr=sm(.02,.12,o.g-o.r);[branch]if(gr>.01){float sl=clamp((q.x-192)/150,-1,1);float u=(q.x-1.5-sl*max(abs(q.x-192)-96,0)*0)/12,ry=(q.y+1.2*cos(u*6.2832))/5.2;float bx=frac(u)*2-1;float br=.42+.75*sqrt(sat(1-bx*bx*1.1))+.30*sat(bx)*sat(1-abs(bx));float st=frac(ry);br*=(.62+.55*st)*(1-.55*sm(.10,.0,st));br*=.75+.5*fbm(float2(q.x,q.y)*.9,4);f.rgb=lerp(f.rgb,lerp(f.rgb,I3(46,104,62,1)*(AMB*1.1+KEY*.42*(1+.6*bx))*br,.80),gr);}f.rgb*=lerp(float3(.66,.62,.62),1,gr)*(1-.25*sm(20,46,q.y));c=lay(c,f);}}
    c=monks(p,c);c=parapet(p,c);c=guards(p,c);c=ends(p,c);
    float2 d=(p-SUN)*float2(1,AS);return c+I3(255,166,86,.06)*exp(-length(d)/85);}
float3 floorp(float2 p,M m,float3 c){return c;}
float3 air(float2 p,float3 c){return c;}
)HLSL";
inline constexpr char kThrone[] = R"HLSL(// THRONE ROOM in code: night at the windows, torches on the piers, fire bowls; the figures are the game's own, read from the player's ROM (tArt, 4x), the rest is drawn
#define BLOOM .10
#define EXPO 1.15
#define SATU 1.0
#define SHADE .72
#define WET 7
#define GLOW(x) (sm(.72,1.,aces(x))*.5)
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)-1)*.012
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
Texture2D tArt:register(t10);
static const float4 MAN[10]={{944,4,304,468},{1256,4,304,468},{4,836,304,468},{316,836,304,468},{628,836,304,468},{940,836,304,468},{1252,836,304,468},{4,1312,304,468},{316,1312,304,468},{628,1312,304,468}};
static const float4 COL=float4(4,4,192,824);
static const float4 SEAT=float4(204,4,212,656);
static const float4 WIN=float4(424,4,512,632);
static const float4 PICB=float4(940,1312,176,416);
static const float4 PICA=float4(1124,1312,208,396);
static const float4 DISC=float4(4,1788,392,376);
static const float4 DRAG=float4(404,1788,592,368);
static const float2 AT=float2(1600,2172);
static const float3 LU=float3(.3,.59,.11);
static const float3 AMB=float3(.068,.058,.050),MOONC=float3(.085,.105,.13),FIRE=float3(2.5,.94,.27),ML=float3(-.30,-.55,.78);   // the room's own dusk, what the windows give, the fires
static const float TOR[3]={84,251,343},TCH[2]={84,343},BWL[2]={251,485},LPS[4]={84,343,251,485};   // no fire behind the dragons, 53 to 200 of their plane (clear4.py)
// The arcade's planes. w: the wall's, from its middle; s: the throne's and the dragons'
float WX(float x){return x-263+uWall;}
float SX(float x){return x-262.5+uMore.y;}
float A(float d){return sat(.5-d/(px()*AS));}
float LOD(float z){return max(0,log2(4*px()*z));}
float4 pic(float2 q,float4 r,float z){[branch]if(any(q<-.5)||any(q*4>r.zw+2))return 0;float2 t=clamp(q*4,.5,r.zw-.5);return SMP(tArt,(r.xy+t)/AT,LOD(z));}
float4 surf(float2 q,float4 r,float z,float fl,float k,out float3 n){n=float3(0,0,1);if(fl<0)q.x=r.z/4-q.x;float4 c=pic(q,r,z);[branch]if(c.a<.004)return 0;float2 e=float2(.55,0);
    float4 a=pic(q+e.xy,r,z*2),b=pic(q-e.xy,r,z*2),d=pic(q+e.yx,r,z*2),u=pic(q-e.yx,r,z*2);float2 g=float2(dot(a.rgb-b.rgb,LU),dot(d.rgb-u.rgb,LU)),o=float2(a.a-b.a,d.a-u.a);g.x*=fl;o.x*=fl;n=normalize(float3(-(g*1.6+o*1.1)*k,.8));return c;}
float2 fray(float2 w,int o,float e){float n=fbm(w,o);return float2(fbm(w+float2(e,0),o)-n,fbm(w+float2(0,e),o)-n)/e;}
float2 grain(float2 u,out float v){float2 t=mul(float2x2(.46,.888,-.888,.46),u);float n=fbm(t*1.5,5),big=fbm(u/float2(23,31)+3,4);v=(.62+.74*n)*(.70+.58*big);return mul(fray(t*1.5,4,.25),float2x2(.46,.888,-.888,.46));}
float cracks(float2 u){float2 q=u/float2(17,21)+(float2(vn(u/6),vn(u/6+7))-.5)*.55;return sm(.036,.006,voro(q).y)*sm(.72,.84,vn(u/15+61));}
float3 lay(float3 c,float4 f){return lerp(c,f.rgb,f.a);}
float rb(float2 q,float2 c,float2 h,float k){return length(max(abs((q-c)*float2(1,AS))-h*float2(1,AS)+k,0))+min(max(abs(q.x-c.x)-h.x+k,(abs(q.y-c.y)-h.y)*AS+k),0)-k;}
float2 roll(float y,float a,float b){float t=(y-a)/(b-a);return t<0||t>1?0:float2(t*2-1,1);}
float seg(float2 p,float2 a,float2 b){p.y*=AS;a.y*=AS;b.y*=AS;float2 d=b-a;return length(p-a-d*sat(dot(p-a,d)/dot(d,d)));}
float cloud_(float2 q){float s=0;[unroll]for(int i=0;i<5;++i){float o=i-2,k=abs(o)==1?1:abs(o)==2?.62:.86;float2 d=(q-float2(o*7.3,abs(o)==1?-.5:abs(o)==2?2.0:1.0))/k;float r=length(d);float sp=abs(frac(r*.40-atan2(d.y,d.x*(o>=0?1:-1))/6.2832+.35)-.5)*2;s=max(s,sm(.30,.62,sp)*sm(4.4,3.7,r));}
    s=max(s,sm(.75,.35,abs(q.y-3.4+.9*sin(q.x*.55))-.25)*sm(18.5,17,abs(q.x)));return s;}
float flick(float i){return .84+.32*vn(float2(tim*3.1+i*17.3,i*5.7));}
static float3 gD;static float gK;
void lamp(float2 w,float2 at,float z,float R,float k){float3 v=float3(at.x-w.x,(at.y-w.y)*AS,z);float d=dot(v,v),a=k*R*R/(R*R+d);a*=sat(1.25-sqrt(d)/(R*7));gD+=v/sqrt(d)*a;gK+=a;}
void fires(float2 p){gD=0;gK=0;float x=WX(p.x);[loop]for(int i=0;i<8;++i){int j=i%4;float s=i<4?1:-1;bool t=j<2;float X=s*LPS[j];[branch]if(abs(x-X)<175)lamp(float2(x,p.y),float2(X,t?55:140),t?11:15,t?19:24,(t?.62:.95)*flick(i));}}
float3 lit(float3 t,float3 n,float ao){return t*(AMB*(.8-.3*n.y)+MOONC*pow(sat(dot(n,ML)),1.35)+FIRE*(gK*.30+max(dot(n,gD),0)))*ao;}
float3 rock(float2 w,float2 e,float v,float3 tint,float ao){float2 u=float2(w.x,w.y*AS);float a;float2 g=grain(u,a);a*=1-.5*cracks(u);return lit(a*v*tint,normalize(float3(clamp(e,-1.6,1.6)-g*.10,.72)),ao);}
static const float3 STONE=float3(.215,.190,.160),GOLD=float3(.62,.36,.10);
float4 tongue(float2 d,float h,float w,float s){float y=d.y/h;[branch]if(y<-.14||y>1.3||abs(d.x)>w*2.6)return 0;float t=tim*1.35+s*7.3;float x=d.x/w+(vn(float2(y*1.7-t*1.5,s*3.1))-.5)*1.9*sat(y)+(vn(float2(y*4.1-t*2.5,s*5+3))-.5)*.9*sat(y);
    float pr=sqrt(sat(y+.12)*2.2)*pow(sat(1.10-y),1.15)*1.15;float n=fbm(float2(d.x/w*1.3+s*9,y*2.3-t*1.9),4);float k=(pr-abs(x))/max(pr,.15)+(n-.55)*2.2*(.15+y);return float4(sm(.0,.28,k),sat(k*.95-.55*y+.05),0,0);}
float4 ember(float2 a){float3 c=lerp(float3(1.05,.13,.012),float3(1.55,.47,.05),sm(.02,.40,a.y));c=lerp(c,float3(1.9,1.18,.42),sm(.42,.95,a.y));return float4(c*a.x,a.x*sat(.45+a.y*1.4));}
float4 fire(float2 d,float h,float w,float s){return ember(tongue(d,h,w,s).xy);}
float3 iron(float2 u,float e){float n=fbm(u*1.6,3);return lit(I3(92,66,48,.34)*(.5+n),normalize(float3(e,-.2,.7)),1);}
float3 halo_(float2 d,float r){float l=length(d)/r;return FIRE*(.085*exp(-l*1.2)+.022*exp(-l/2.2))*sm(4,2,l);}
// Gold leaf: its own colour in the light, and what shines back
float3 gilt(float3 n,float v){float3 h=normalize(float3(gD.xy*1.0,length(gD)+.35)+float3(0,-.12,.8)*.25);return lit(GOLD*v,n,1.15)+FIRE*GOLD*gK*pow(sat(dot(n,h)),14)*.9*v+GOLD*AMB*2.2*pow(sat(dot(n,normalize(float3(-.35,-.6,.7)))),6);}
// A figure in gold leaf: l its shade in the ROM, 0..1
float3 leaf(float l,float3 n,float2 u,float3 tint){float v=.80+.40*fbm(u*2.3,3);float t=sat(l*1.08-.06);float3 k=lerp(I3(26,15,7,1),I3(128,84,34,1),sm(.05,.52,t));k=lerp(k,I3(232,190,112,1),sm(.45,.98,t));k*=tint*v;k=lerp(k,l*l*float3(.95,.66,.36)*tint,.25);float3 h=normalize(float3(gD.xy,length(gD)+.4)+float3(-.12,-.25,.6)*.4);float3 L=lit(1,n,1.1);L=lerp(lum(L),L,.55);L+=float3(.13,.105,.075)*pow(sat(dot(n,normalize(float3(-.45,-.5,.75)))),1.2)*2;return k*1.6*L+k*(FIRE*gK*.55+AMB*1.6)*pow(sat(dot(n,h)),12)*t;}
// The ROM's shade there, its fine lines drawn out; and an outline without its steps (z: rows of blur)
float crisp(float2 q,float4 r,float k){float a=dot(pic(q,r,1).rgb,LU),b=dot(pic(q,r,9).rgb,LU);return sat(a+(a-b)*k);}
float trim(float2 q,float4 r,float z){return sm(.40,.60,SMP(tArt,(r.xy+clamp(q*4,.5,r.zw-.5))/AT,max(LOD(1),z)).a);}
// ---- the night in the windows
float bank(float2 q,int o){float2 w=float2(fbm(q*.6+3.1,3),fbm(q*.6+8.7,3))-.5;return sat((fbm(q+w*1.7,o)*.72+ridge(q*1.9+w,3)*.28-.36)*2.3);}
float3 outside(float2 p){float2 s=float2(p.x+.10*cam,p.y);float2 q=float2(s.x/70+tim*.006,s.y/30);float k=bank(q,5),k2=bank(q+float2(.10,-.13),4);float3 c=lerp(I3(16,26,40,.9),I3(66,86,106,.9),sat(p.y/115));c=lerp(c,lerp(I3(36,49,64,.9),I3(140,154,166,.95),sat(.35+(k-k2)*1.6+.25*k)),k*.92);
    [loop]for(int i=0;i<2;++i){float x=p.x+cam*(.12+.06*i)+i*331;float y=(i?137:122)-(i?16:26)*sm(.25,.75,fbm(float2(x/(i?46:70),i*7+4.3),5))-1.8*(fbm(float2(x/4.,i*5+2.),4)-.5);float a=A((y-p.y)*AS);float n=fbm(float2(x/5,p.y/4)+i*9,4);c=lerp(c,(i?I3(18,26,31,.6):I3(38,52,64,.75))*(.6+.8*n)+I3(120,140,156,.12)*sm(16,0,p.y-y),a);}
    return c;}
// ---- the window. q: from its top left corner, 128 wide; the right one is the left one's mirror. The rings, the lobes and the mouldings are drawn; the dragon and the tracery are the ROM's
float ccut(float2 q){float2 o=q-float2(64,67.5);float2 a=abs(o);float d=length(o)-38.5;d=min(d,length(float2(a.x-37.5,o.y))-21.6);d=min(d,length(float2(o.x,a.y-33.8))-21.6);return min(d,max(a.x-10.6,20-a.y));}   // the cross of stone
float2 holes(float2 q){float2 o=q-float2(64,67.5);float2 a=abs(o);float R=length(o);float ring=R-32.4;float lobe=min(length(float2(a.x-37.5,o.y)),length(float2(o.x,a.y-33.8)))-14.6;return float2(ring,max(lobe,39.4-R));}
float cloth(float2 q){q.y=abs(q.y-1)+1;float2 t=clamp(q*4,2,WIN.zw-2);return SMP(tArt,(WIN.xy+t)/AT,max(LOD(1),2.75)).a;}   // the ROM's shapes, their steps smoothed away
// x: stone's cover, y: its height, z: the red border's cover
float3 winh(float2 q){float d=ccut(q),w=px();float pan=max(max(5-q.x,q.x-123),q.y-152.5);pan=max(pan,7.2-d);float2 h=holes(q);float in_=max(pan+4.6,q.y-146);   // in_<0: a corner's opening
    float body=min(d,pan);float open=min(min(h.x,h.y),in_);float shape=max(body,-open);float cov=sat(.5-shape/w);float hi=sat(-shape/1.7);hi=1-(1-hi)*(1-hi);
    float2 o=q-float2(64,67.5);float R=length(o);hi-=.55*sm(1.3,.1,abs(R-35.6))*step(h.x,8)*step(d,0);
    [branch]if(open<1.8){float al=cloth(q),t=sm(.42,.58,al);float inside=sat(.5-open/w);float bar=h.x<1.8?t:h.y<1.8?0:t;cov=max(cov,bar*inside);hi=max(hi,sm(.40,.86,al)*(h.y<1.8&&h.x>1.8?0:1));}
    float red=sat(.5-max(-body,0)/w)*0+sat(.5+body/w);return float3(cov,hi,red);}
float3 window(float2 p,float2 q,float s,float3 c){float3 f=winh(q);float e=.65;c=outside(p);[branch]if(f.x<.99){float up=winh(q+float2(0,-2.4)).x;c*=1-.6*up*(1-f.z);}
    float2 g=float2(winh(q+float2(e,0)).y-f.y,winh(q+float2(0,e)).y-f.y)/e;g.x*=s;float2 w=float2(p.x+uWall+400,p.y);float l=dot(pic(float2(q.x,abs(q.y-1)+1),WIN,2).rgb,LU);
    [branch]if(f.x>.004){float3 k=rock(w,-g*1.5,(.62+.75*l)*(.55+.50*f.y),STONE*float3(1.02,1.04,1.06),1);k+=I3(150,172,196,.30)*pow(sat(dot(normalize(float3(-g*1.5,.6)),ML)),3)*sat(length(g)*1.4)*sm(.12,.5,f.y);c=lerp(c,k,f.x*f.x*(3-2*f.x));}
    [branch]if(f.z>.004&&f.x<.99){float d=ccut(q),pn=max(max(5-q.x,q.x-123),q.y-152.5);float ed=min(d,abs(max(pn,7.2-d)));float outer=min(q.x,min(128-q.x,157.5-q.y));float v=(.50+.5*sm(0,2.0,ed))*(.75+.4*fbm(w*float2(1.2,1.2),4));float bead=sm(.9,.2,abs(outer-1.4))+sm(.7,.15,abs(ed-2.9));float3 k=lit(I3(120,26,20,1)*v*(1+.5*bead),float3(0,0,1),1);c=lerp(c,k,f.z*(1-f.x));}
    return c;}
// ---- the wall
float ogee(float2 q){q=float2(q.x/22,q.y/30);float r=floor(q.y);q.x+=.5*fmod(abs(r),2);float2 f=frac(q)-.5;float2 a=float2(abs(f.x)*22,f.y*30*AS);float th=atan2(a.y,a.x),d=length(a*float2(1,.78));float pet=5.2+2.3*cos(th*4)+.9*cos(th*8);float m=sm(1.0,.1,abs(d-pet)-.35)+sm(.9,0,d-2.0)+.8*sm(.9,.1,abs(d-pet*1.42)-.2)*step(d,10);float lat=abs(frac(q.x+(frac(q.y)-.5)*0)-.5);float o=abs(abs(f.x)-.5*abs(cos(f.y*PI)))*22;return sat(m+.8*sm(.9,.1,o-.15));}
float3 damask(float2 w,float v){float o=ogee(w),wv=.90+.10*sin(w.x*5.2)*sin(w.y*5.2);float n=fbm(w*.11,4),f=fbm(w*float2(1.7,.9),3);return I3(118,27,22,1)*v*wv*(.60+.55*n+.15*f)*(1+.42*o);}
// A moulding: d from its middle line, h half its width. Two beads and a hollow
float2 mould(float d,float h){float t=d/h;return float2(-sin(t*PI*1.5)*.9*sat(1.15-abs(t)),step(abs(t),1));}
float3 bar(float2 w,float d,float h,bool up,float3 c){float a=A(abs(d)-h);[branch]if(a>.002){float2 m=mould(d,h);float3 n=normalize(float3(up?0:-m.x,up?-m.x:0,.8));float v=.62+.55*fbm(w*float2(1.1,1.1),3);c=lerp(c,gilt(n,v*(.55+.45*sm(1,.55,abs(d)/h))),a);}return c;}
float3 frame(float2 w,float2 q,float2 o,float2 hs,float h,float3 c){float2 d=(abs(q-o)-hs)*float2(1,AS);float dd=max(d.x,d.y);[branch]if(abs(dd)<h+4){c*=1-.42*sm(4,0,dd-h)*step(0,dd);bool up=d.y>d.x;float2 m=mould(dd*(1),h);float2 sg=sign(q-o);float a=A(abs(dd)-h);float3 n=normalize(float3(up?0:-m.x*sg.x,up?-m.x*sg.y:0,.8));float v=.62+.55*fbm(w*1.1,3);c=lerp(c,gilt(n,v*(.5+.5*sm(1,.5,abs(dd)/h))),a);}return c;}
float3 pier(float2 w,float2 q,float3 c){float x=abs(q.x);float ca=sm(12.6,9.5,q.y),ba=sm(143.5,146.5,q.y);float hw=11.6+2.6*step(q.y,11)*(1-.45*step(6,q.y))+2.4*step(146,q.y);float d=x-hw;c*=1-.45*sm(5,0,d)*step(0,d);float a=A(d);[branch]if(a>.002){
        float row=floor((q.y+8)/19),f=frac((q.y+8)/19)*19;float split=fmod(abs(row),2)>.5?(h11(row+w.x*.01)>.0?3.5:-3.5):-4;float jy=min(f,19-f)*AS,jx=abs(q.x-split);bool sh=q.y>11&&q.y<146;float j=sh?(1-sm(.7,.15,jy))*(1-sm(.6,.1,jx)):1;float2 e=0;e.x+=.75*sm(-2.2,0,d)*sign(q.x);if(sh){e.y+=(f<2?-1:f>17?1:0)*.55;e.x+=sm(1.8,.3,jx)*sign(q.x-split)*-.4;}
        float2 r1=roll(q.y,6,8.2),r2=roll(q.y,9.6,11.4),r3=roll(q.y,146,148.4),r4=roll(q.y,151.5,153.5);e.y+=(r1.x+r2.x+r3.x+r4.x)*.8;float v=(.72+.5*h21(float2(row,floor(w.x/40)+(q.x>split?3:0))))*(.35+.65*j);if(!sh)v=.95;c=lerp(c,rock(w,e,v,STONE,1),a);}return c;}
float3 torch(float2 p,float2 q,float3 c,float s){[branch]if(abs(q.x)>40||q.y<-44||q.y>40)return c;float f=flick(s);
    c*=1-.45*exp(-pow((q.x-1.2)/1.8,2))*sm(25,18,q.y)*step(0,q.y);c=lerp(c,iron(p,q.x*.9),A(max(abs(q.x)-.8,max(1-q.y,(q.y-19)*AS))));c=lerp(c,iron(p,q.x*.4)*1.3,A(rb(q,float2(0,14),float2(2.6,5),1)));c=lerp(c,iron(p,q.x)*1.4,A(length((q-float2(0,21))*float2(1,AS))-1.7));
    float w=lerp(4.4,1.5,sat((q.y+1)/8));float a=A(max(abs(q.x)-w,max(-1.5-q.y,q.y-7.5)*AS));[branch]if(a>.002){float b=q.x/w;float3 k=iron(p,b*1.2);float br=sm(.34,.22,abs(frac(b*2)-.5))*step(.4,q.y)*step(q.y,4.6);k=lerp(k,float3(1.15,.42,.07)*f*(.4+.7*vn(q*1.3-float2(0,tim*2))),br);k*=1+.9*sm(.6,.2,abs(q.y+.7));c=lerp(c,k,a);}
    c+=halo_(q*float2(1,AS)+float2(0,7),8)*f*(.25+c);return over(c,fire(float2(q.x,(-.6-q.y)*AS),17,3.6,s));}
float3 bowl(float2 p,float2 q,float3 c,float s){[branch]if(abs(q.x)>62||q.y<-52||q.y>42)return c;float f=flick(s);{float r=length((q-float2(0,30.5))*float2(1,AS*2.4)/13);c*=1-.55*sm(1.2,.3,r);}
    [loop]for(int i=-1;i<=1;++i){float a=A(seg(q,float2(i*6,8),float2(i*8.2,30-abs(i)*0+(i==0?1.6:0)))-1.15);c=lerp(c,iron(p,i*.5)*.9,a);}
    float d=max(length(q*float2(1,AS)*float2(1,1.15))-11.4,-q.y*AS);float a=A(d);[branch]if(a>.002){float b=q.x/11.4;float3 k=iron(p,b*1.2);k*=1+.6*sm(.8,.3,abs(q.y-4.2))*sm(.25,.5,abs(frac(q.x/2.6)-.5)*2);k+=FIRE*.07*f*sm(9,0,q.y)*(.4+.6*fbm(p*.9,3));c=lerp(c,k,a);}
    a=A(rb(q,float2(0,-.2),float2(13,1.2),1));c=lerp(c,iron(p,q.x/16)*1.5+FIRE*.09*f,a);c+=halo_((q+float2(0,8))*float2(1,AS),14)*f*(.2+c);
    float2 u=float2(q.x,(-1-q.y)*AS),t=tongue(u,21,4.8,s).xy;[loop]for(int j=0;j<4;++j){float o=j<2?j*2-1:(j*2-5)*2.;t=max(t,tongue(u-float2(o*3.5,0),j<2?15.5:9,j<2?3.6:2.5,s+j*3+1.7).xy);}{float b=sm(1.05,.55,length((u-float2(0,1.6))/float2(10,4.4)))*step(-.4,u.y);t=max(t,float2(b,b*(.10+.75*fbm(float2(u.x*.55,u.y*.7-tim*1.6),4))));}return over(c,ember(t));}
// The great disc behind the throne, orange lacquer with its studs, a carved red rim and the ROM's crest over it
float3 disc(float2 p,float2 q,float3 c){float2 u=(q-float2(0,50.5))*float2(1,AS)/float2(40,42*AS);float r=length(u),d=(r-1)*41;c*=1-.5*sm(9,2,d-1)*step(0,d);float2 dir=u/max(r,.01);
    float a=A(d-4.6);[branch]if(a>.002){float th=atan2(u.y,u.x);float2 m=mould(d-2.3,2.5);float sc=sin(th*46)*sm(2.2,.6,abs(d-2.3));float3 n=normalize(float3(-dir*m.x+float2(-dir.y,dir.x)*cos(th*46)*.5*sm(2,.6,abs(d-2.3)),.8));c=lerp(c,lit(I3(150,30,22,1)*(.6+.35*sc+.4*fbm(q*.9,3)),n,1),a);}
    a=A(d);[branch]if(a>.002){float2 g=q*float2(1,AS)/3.6;g.x+=.5*fmod(abs(floor(g.y)),2);float2 f=frac(g)-.5;float st=sm(.27,.14,length(f));float3 n=normalize(float3(-f*st*2.2+u*.10,.8));float v=(.55+.5*fbm(q*.22,4))*(.92+.25*fbm(q*1.4,3))*sm(0,-7,d)*lerp(1,.62,sat(u.y*.5+.5));c=lerp(c,lit(I3(232,146,50,1)*1.45*v*(1+.45*st),n,1.1)+GOLD*gK*.10*st*v,a);}
    [branch]if(q.y<22&&abs(q.x)<48){float2 t=float2(q.x+49,abs(q.y)+1);float4 r4=DISC;float3 k=SMP(tArt,(r4.xy+clamp(t*4,.5,r4.zw-.5))/AT,LOD(1)).rgb;float cr=sm(.05,.13,k.g-.15*k.r)*sm(-1,1,d-0)*sm(31,28,abs(q.x));float3 n;surf(t,r4,1,1,1.4,n);c=lerp(c,lit(I3(176,44,32,1)*(.22+3.0*dot(k,LU)),n,1.1),cr);}
    return c;}
float3 wall(float2 p){float x=WX(p.x),y=p.y,X=abs(x),s=x<0?1:-1;float2 w=float2(x+700,y);
    [branch]if(abs(X-172)<64||abs(X-485)<64){float o=X<300?172:485;float2 q=float2((X-o)*-1+64,y+1);   // the dragon looks to the throne
        float3 c=window(p,float2(q.x,q.y),x<0?1:-1,0);return c;}
    float3 c;{float dado=136;c=lit(damask(w,1),float3(0,0,1),1);
        [branch]if(y>dado){float t=(y-dado)/(157-dado);float2 q=float2(frac(x/44+.5)*44-22,(y-147.6)*AS);float fr=max(abs(q.x)-19.5,abs(q.y)-6.6);float h=cloud_(q*float2(1,1)),E=.4;float2 e=float2(cloud_(q+float2(E,0))-cloud_(q-float2(E,0)),cloud_(q+float2(0,E))-cloud_(q-float2(0,E)))*step(fr,-.6);float3 n=normalize(float3(-e*.9+float2(0,0),.8));float ed=sm(.9,.2,abs(fr));c=lit(I3(122,32,24,1)*(.85+.5*h*step(fr,-.6))*(.7+.5*fbm(w*float2(.5,1.8),3))*(1-.5*ed),n,1);c+=GOLD*gK*.10*ed*step(fr,0);}
        c=bar(w,(y-dado)*AS,2.0,true,c);
        [branch]if(y<9){float2 u=float2(x/6.2,(y+.6)/6.4);float h=fret(u);c=lit(I3(70,22,16,1)*(.6+.5*fbm(w*float2(.4,2),3)),float3(0,0,1),1);c=lerp(c,gilt(float3(0,-.2,.98),.75),h*step(-.4,u.y)*step(u.y,1)*.8);}
        c=bar(w,(y-8.6)*AS,1.7,true,c);c=bar(w,(y+1.6)*AS,1.3,true,c);c*=1-.45*sm(8,0,y-10)*step(10,y);}
    [branch]if(X<72){c=frame(w,float2(x,y),float2(0,73),float2(64,57),1.5,c);c=disc(p,float2(x+1,y),c);}
    [branch]if(abs(X-294)<44){float2 q=float2(x-(x<0?-294:294)+26,y-18);[branch]if(abs(q.x-26)<27&&abs(q.y-49.5)<51){float3 k=lin(pic(clamp(q,.8,float2(51.2,98.2)),PICA,1).rgb);c=lit(k*float3(.60,.52,.40)*(.85+.3*fbm(w*.3,3)),float3(0,0,1),1);}c=frame(w,q,float2(26,49.5),float2(27.6,51),1.9,c);}
    [branch]if(abs(X-389)<40){float2 q=float2(x-(x<0?-389:389)+22,y-17);[branch]if(abs(q.x-22)<23&&abs(q.y-52)<53){float3 k=lin(pic(clamp(q,.8,float2(43.2,103.2)),PICB,1).rgb);c=lit(k*float3(.72,.62,.46)*(.85+.3*fbm(w*.3,3)),float3(0,0,1),1);}c=frame(w,q,float2(22,52),float2(23.4,53.4),1.9,c);}
    [loop]for(int i=0;i<3;++i)[branch]if(X>TOR[i]-22&&X<TOR[i]+22)c=pier(w,float2(X-TOR[i],y),c);
    return c;}
// the stone skirting under all of it
float3 skirt(float2 p){float x=WX(p.x);float2 a=roll(p.y,157,160),b=roll(p.y,164.6,167.5);float2 e=float2(0,a.x*.8+b.x*.7);float jx=abs(frac(x/54+.3)-.5)*54;float v=.95*(1-.45*sm(1.6,0,p.y-160)*step(160,p.y))*(1-.6*sm(.6,.1,27-jx));return rock(float2(x+500,p.y+30),e,v,STONE,1);}
// ---- the floor and its carpet
float gap(float e,float w,float h){h=.6*h+.16;return sat((min(e+h,w)-max(e-h,-w))/(2*h));}
float3 slab(float2 p){float z=191/(p.y-48);float2 g=float2((p.x-267+uFloor.x+uFloor.y*p.y)*z+uHome,z*200);float2 sz=float2(46,34);float r=floor(g.y/sz.y);float2 q=float2(g.x/sz.x+.5*fmod(abs(r),2)+h11(r)*.2,g.y/sz.y);float2 id=floor(q),f=q-id;
    float ex=min(f.x,1-f.x)*sz.x/z,dy=z/(p.y-48)*200/sz.y,ey=min(f.y,1-f.y)/dy;float j=(1-gap(ex,.30,px()))*(1-gap(ey,.24,px()));float2 u=g*float2(1,1)*.55;float n=fbm(u,5),big=fbm(g*.035+4,4);float2 k=fray(u,4,.25),t=h22(id+3)-.5;float vein=sm(.05,.0,abs(fbm(g*.05+id*3.1,5)-.5))*.35;
    float3 N=normalize(float3(-k.x*.22+t.x*.12,-1,.55-k.y*.12+t.y*.1));float a=(.45+.9*n)*(.6+.75*big)*(.78+.4*h21(id+11))*(.22+.78*j)*(1-vein);float3 c=lit(float3(.42,.375,.325)*a,N,1);float sp=pow(sat(.35+.9*n*big+.2*t.x),3);c+=FIRE*gK*.040*sp*j;return c;}
float3 floor_(float2 p){float3 c=slab(p);c*=1-.55*sm(7,0,p.y-167);
    [branch]if(p.y>206&&p.y<247.5){float y=p.y,x=p.x+cam;c*=1-.4*sm(248,245.2,y);float a=A(max(207.6-y,y-245.2)*AS);float e=min(y-207.6,245.2-y);float wv=.86+.14*sin(x*4.7)*sin(y*6.1),n=fbm(float2(x*.09,y*.25),4),f=fbm(float2(x*1.6,y*3.1),3);
        float2 q=float2(x/17,(y-226.4)/9.6);q.x+=.5*fmod(abs(floor(q.y+.5)),2);float2 g=float2(frac(q.x)-.5,q.y+.5-floor(q.y+.5)-.5);float r=length(g*float2(17,20))/5.5,th=atan2(g.y*20,g.x*17);float m=sm(.10,.0,abs(r-.62-.20*cos(th*4)))+sm(.22,.1,r);
        float3 k=I3(176,62,55,1)*(.86+.5*n+.22*f)*wv*(1+.35*m*step(6,e));float gb=sm(.35,.75,e)*sm(5.2,4.8,e);float2 b=float2(frac(x/5.2)-.5,(e-2.7)/3.4);float pat=max(sm(.17,.05,abs(abs(b.x)*1.3+abs(b.y)-.42))*step(abs(e-2.7),1.5),sm(.62,.34,abs(e-.95))+sm(.42,.2,abs(e-4.5)));k=lerp(k,I3(236,172,70,1)*(.85+.5*f)*wv,gb*sat(pat)*.92);
        k*=1-.3*sm(1.2,.2,abs(e-5.4));float3 L=AMB*1.25+MOONC*.5+FIRE*(gK*.30+.55*max(-gD.y,0));c=lerp(c,k*L*1.25,a);}
    return c;}
// ---- the throne on its step, and its host, who claps with the crowd (uMore.x: 6 to 12 his head's turns, 13 to 15 his claps)
float3 throne(float2 p,float3 c){float2 q=float2(SX(p.x),p.y);[branch]if(abs(q.x)>120)return c;float X=abs(q.x);
    [branch]if(q.y>140&&X<70){c*=1-.5*sm(6,0,(q.y-184)*AS)*step(184,q.y)*sm(58,50,X);float hw=lerp(40,53.5,sat((q.y-151)/14)),top=A(max(X-hw,max(151-q.y,q.y-165.6)*AS)),fr=A(max(X-53.5,max(165-q.y,q.y-184)*AS));float2 w=float2(q.x+1330,q.y+400);
        [branch]if(top>.002){float3 k=rock(float2(q.x*53/hw+1330,q.y*3),float2(0,-1.1),2.1,STONE*1.05,1);k*=1-.6*exp(-pow((X-28)/8,2)-pow((q.y-163)/4,2))-.45*sm(34,20,X)*sm(154,164,q.y);c=lerp(c,k,top);}
        [branch]if(fr>.002){float2 a=roll(q.y,165,167.6),b=roll(q.y,180.5,184);float2 e=float2(.7*sm(-1.8,0,X-53.5)*sign(q.x),a.x*.8+b.x*.7);float v=2.2*(1-.4*sm(2.4,0,q.y-167.6)*step(167.6,q.y));float2 u=float2(frac(q.x/27+.5)*27-13.5,(q.y-174)*AS);float fd=max(abs(u.x)-11.5,abs(u.y)-5);v*=1-.35*sm(.8,.2,abs(fd));[branch]if(fd<0){float h=fret(float2((u.x+11)/5.5,(q.y-170.4)/7.2))*step(abs(u.x),11)+step(11,abs(u.x));v*=.62+.5*h;}c=lerp(c,rock(w,e,v,STONE,1),fr);}}
    [branch]if(X<54&&q.y>28&&q.y<166){{float a=A(max(X-24,max(100-q.y,q.y-160)*AS));c=lerp(c,float3(.006,.005,.005),a);}
        float2 t=float2(51.2-max(X-.8,0),q.y+1);float fl=q.x<0?1:-1;float3 n;float4 f=surf(t,SEAT,1,1,.55,n);n.x*=fl*sm(.5,3,X);[branch]if(f.a>.004){float3 k=f.rgb;float3 k2=pic(t,SEAT,4.5).rgb;float teal=sm(.0,.10,k2.b-k2.r);f.a*=trim(t,SEAT,1.8)*(1-step(t.x,31)*step(94,t.y))*step(t.y,122);float l=dot(k,LU);float3 tl=lit(lerp(l,k,.7)*lerp(l,k,.7)*float3(.55,.80,.74)*.85,n,1);tl+=FIRE*gK*.05*pow(sat(n.z),10)*l;float3 gd=leaf(l*1.05,n,t,1);c=lay(c,float4(lerp(gd,tl,teal)*(1-.35*sm(120,160,q.y)),f.a));}
        {float ax=X-31.2,v=.80+.35*fbm(q*float2(1.2,.7),3);[branch]if(abs(ax)<13&&q.y>92){float tp=102.6-(ax-7.7)*.62;   // the arms: enamel, gold rings, a cap cut on the slant
            c*=1-.4*sm(3,0,abs(ax)-8)*step(8,abs(ax))*step(104,q.y);float a=A(max(abs(ax)-7.7,max(tp-q.y,q.y-160)*AS));float b=ax/7.8;float3 R=float3(b*(q.x<0?-1:1),0,sqrt(sat(1-b*b)));
            [branch]if(a>.002){float2 g=float2(asin(clamp(b,-1,1))*2.1,q.y/5.6);g.x+=.5*fmod(abs(floor(g.y)),2);float r=length(frac(g)-.5);float o=sm(.10,.03,abs(r-.30))+sm(.14,.07,r);float3 k=lit(I3(20,84,78,1)*v,R,1)+FIRE*gK*.10*pow(R.z,16)*.4+I3(120,170,170,.10)*pow(sat(dot(R,normalize(float3(-.45,-.1,.8)))),18);k=lerp(k,leaf(.62,R,q,1),sat(o)*.8);c=lerp(c,k*(1-.5*sm(5,0,q.y-tp-2))*(1-.3*sm(120,160,q.y)),a);}
            [loop]for(int i=0;i<4;++i){static const float2 Y[4]={{124.6,1.7},{139.8,1.7},{154.4,1.9},{160.4,3.0}};float d=rb(float2(ax,q.y),float2(0,Y[i].x),float2(i==3?10.2:9.4,Y[i].y),1.2);float a2=A(d);[branch]if(a2>.002){float3 N=normalize(float3(R.x*.8,(q.y-Y[i].x)/Y[i].y*.8,.7));c=lerp(c,leaf(.72-.22*abs(ax)/10,N,q,1)*(i==3?.9:1),a2);}}
            float cp=max(abs(ax)-9.8,max(tp-3.6-q.y-.05*ax*ax*step(0,ax),q.y-tp-1.2)*.86);a=A(cp);c=lerp(c,leaf(.78-.25*sm(-2.4,1.2,q.y-tp),normalize(float3(R.x*.5,-.5+.35*(q.y-tp+2),.7)),q,1),a);}}
        [branch]if(X<40&&q.y>45){int m=int(max(uMore.x-5.5,0));float2 u=float2(p.x-224+uMore.y,q.y-47);c*=1-.55*pic(u+float2(-1.5,-2),MAN[m],8).a*step(q.y,150);float3 n2;float4 h=surf(u,MAN[m],1,1,1.0,n2);h.a*=trim(u,MAN[m],1.9);[branch]if(h.a>.004){float3 k=h.rgb*h.rgb;float l=lum(k);k=lerp(l,k,.88);float2 g=grain(u*1.6,l);k*=.72+.4*l;float3 L=AMB*1.6+FIRE*(gK*.34+max(dot(n2,normalize(gD+float3(0,-.05,.25))),0)*gK*.55);c=lay(c,float4(k*L*1.8+k*.07,h.a));}}}
    return c;}
// The golden dragons at its sides
float3 beasts(float2 p,float3 c){float x=SX(p.x);float2 q=float2(abs(x)-52.5,p.y-99);[branch]if(q.x<-2||q.x>150||q.y<-2||q.y>95)return c;float s=x<0?-1:1;
    {float2 u=(q-float2(76,84))/float2(66,5);c*=1-.55*sm(1.15,.3,length(u));}
    float3 n;[branch]if(q.y<30&&q.x<80){float2 a=(q-float2(14.6,11.9))*float2(1,AS),b=float2(0,0);float d=abs(length(a)-8.9)-.62;float2 u=float2(q.x-48,q.y-(21.6+1.3*sin((q.x-48)*.13)-.05*(q.x-48)));float d2=max(abs(u.y)*AS-max(.95*sat(1-u.x/27),.5*px()),max(-u.x,u.x-25));u.y=q.y-(24.0-.9*sin((q.x-48)*.2)+.10*(q.x-48));d2=min(d2,max(abs(u.y)*AS-max(.8*sat(1-u.x/17),.5*px()),max(-u.x,u.x-16)));
        float r=length(a)/max(d+.62,.01);float3 nr=float3(normalize(a)*clamp((length(a)-8.9)/.62,-1,1)*float2(s,1),.6);c=lay(c,float4(leaf(.72,normalize(nr),q,1),A(d)));c=lay(c,float4(leaf(.68,normalize(float3(0,-.5,.8)),q,1),A(d2)));}
    float4 f=surf(q,DRAG,1,1,.75,n);n.x*=s;f.a*=sm(.52,.74,SMP(tArt,(DRAG.xy+clamp(q*4,.5,DRAG.zw-.5))/AT,max(LOD(1),1.7)).a);[branch]if(f.a>.004){float l=crisp(q,DRAG,.8);
        {float2 a=(q-float2(68,68))*float2(1,AS);float r=length(a),k=sm(17,20,r)*sm(43,39,r)*sm(70,64,q.y)*sm(34,40,q.x)*sm(101,96,q.x);[branch]if(k>.01){float2 g=float2(atan2(a.y,a.x)*30/3.6,(r-18)/3.2);g.x+=.5*fmod(abs(floor(g.y)),2);float2 v=frac(g)-float2(.5,.05);float d=length(v*float2(1,.9));l*=1+k*(.42*sm(.62,.30,d)-.50*sm(.12,.02,abs(d-.60))-.05);n.xy+=float2(v.x*s,-v.y*.6)*.55*k;n=normalize(n);}}c=lay(c,float4(leaf(l*1.05,n,q,float3(1,.94,.88)),f.a));}
    return c;}
// The red columns, a golden dragon winding up each; their plane is half way between the ground's and the wall's, in the wide picture and in the 4:3 one
float3 columns(float2 p,float3 c){[loop]for(int i=0;i<4;++i){static const float L[4]={-171,36,463,674};float2 q=float2(p.x-L[i]+(cam-507+uWall-1)*.5,p.y+1);float x=(q.x-23)/21.5;[branch]if(q.x>-14&&q.x<62&&p.y<214){
        {float2 u=(q-float2(24,204))/float2(33,7);c*=1-.6*sm(1.1,.3,length(u))*step(196,q.y);}
        float ba=step(179,q.y);float3 n;float cy=q.y<1?q.y+71:q.y;float4 f=surf(float2(q.x,cy),COL,1,1,.55,n);   // above the picture (an uppercut): its own pattern again
            f.a=A(abs(q.x-23)-20.9)*step(q.y,190);ba=0;[branch]if(f.a>.004){float b=clamp(ba>0?(q.x-24)/24.5:x,-.97,.97);float3 R=float3(b,0,sqrt(1-b*b));n=normalize(float3(n.xy*1.0,n.z)+R*float3(1.2,0,.6));float3 k=f.rgb;float red=sm(.16,.34,k.r-k.g);float l=crisp(float2(clamp(q.x,3.5,43),cy),COL,ba>0?0:.2);
            float3 LD=normalize(float3(-.55,-.25,.80));float key=pow(sat(dot(n,LD)),1.2);float3 L=AMB*1.1+float3(.30,.17,.075)*key+FIRE*gK*.12+FIRE*max(dot(n,float3(gD.xy,0)),0)*.45*pow(1-R.z,1.5);float gr=.75+.4*fbm(q*float2(1.3,.6),4);
            float3 rd=I3(140,26,22,1)*(.40+1.3*l)*gr*L*1.6*(.35+.65*R.z)+float3(1,.6,.35)*.05*pow(sat(dot(R,normalize(LD+float3(0,0,1)))),40);float t=sat(l*1.15-.16);float3 gd=lerp(I3(66,40,15,1),I3(150,104,42,1),sm(.05,.55,t));gd=lerp(gd,I3(232,186,100,1),sm(.45,1,t));L=lerp(lum(L),L,.62);gd=gd*L*1.55*gr*(.45+.55*R.z)+gd*.30*pow(sat(dot(n,normalize(LD+float3(0,0,1)))),16);
            float3 o=lerp(gd,rd,red);if(ba>0)o=lerp(o,o*float3(.80,.72,.66),1);o*=1-.35*sm(170,180,q.y)*(1-ba);c=lay(c,float4(o,f.a));}
        {float u=(q.x-24)/24.4,h=sqrt(sat(1-u*u)),y0=180.5+3.4*h,y1=198.5+6.2*h;float a=A(max(abs(q.x-24)-24.4,max(y0-q.y,q.y-y1)*AS));[branch]if(a>.002){float v=(q.y-y0)/(y1-y0),f_=fret(float2(asin(clamp(u,-1,1))*3.2+20.5,(v-.24)/.56))*step(.24,v)*step(v,.80);float rim=sm(.20,.12,v)+sm(.84,.90,v);float3 N=normalize(float3(u*1.1,(v<.12||v>.93)?(v<.5?-.6:.5):-.05,h+.15));   // the bronze foot
            float g=.75+.4*fbm(q*float2(1.3,.9)+i*7,4);float3 k=lerp(I3(40,25,15,1),I3(150,102,52,1),sat(f_*.85+rim))*g;float3 L=AMB*1.1+float3(.30,.19,.10)*pow(sat(dot(N,normalize(float3(-.55,-.25,.80)))),1.2)+FIRE*gK*.12;c=lerp(c,k*L*1.9*(.4+.6*h)+k*.25*rim*pow(sat(dot(N,normalize(float3(-.4,-.4,.8)))),12),a);}}
        }}return c;}
float3 scene(float2 p,M m){fires(p);float3 c;if(p.y<157)c=wall(p);else if(p.y<167.5)c=skirt(p);else c=floor_(p);
    float x=WX(p.x),X=abs(x),s=x<0?-1:1;[loop]for(int i=0;i<2;++i)c=torch(p,float2(x-s*TCH[i],p.y-61),c,i*2+(s>0?31:32));
    [loop]for(int j=0;j<2;++j)c=bowl(p,float2(x-s*BWL[j],p.y-146),c,j*2+(s>0?3:4));
    c=throne(p,c);c=beasts(p,c);return columns(p,c);}
float3 floorp(float2 p,M m,float3 c){return c;}
float3 air(float2 p,float3 c){return c;}
// The carpet drinks the blood: what it mirrors is faint and without edges (the common gore() calls reflect2)
float3 damp(float2 p,float y0,float sq,float3 n,float rough,float str){return reflect2(p,y0,sq,n,rough*5,str)*.22;}
#define reflect2 damp
)HLSL";
inline constexpr char kPalace[] = R"HLSL(// PALACE GATES in code: a cold night, the lions' fires; the figures are the game's own, read from the player's ROM (tArt, 4x), the rest is drawn
#define BLOOM .10
#define EXPO 1.15
#define SATU 1.0
#define SHADE .72
#define WET 1.9
#define GLOW(x) (sm(.72,1.,aces(x))*.5)
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)-1)*.012
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
Texture2D tArt:register(t10);
static const float4 GATE=float4(4,4,760,1016);
static const float4 RIGHT=float4(772,4,416,856);
static const float4 SAGEB=float4(1196,4,272,660);
static const float4 POST=float4(4,1028,184,476);
static const float4 GUARD=float4(196,1028,328,416);
static const float4 SAGE=float4(532,1028,144,408);
static const float4 BANNER=float4(684,1028,112,332);
static const float4 BASE=float4(804,1028,256,164);
static const float4 TRA=float4(1068,1028,256,164);
static const float4 TRB=float4(4,1512,336,136);
static const float4 TRC=float4(348,1512,176,104);
static const float2 AT=float2(1600,1656);
static const float3 LU=float3(.3,.59,.11);
static const float3 AMB=float3(.088,.112,.138),MOONC=float3(.30,.39,.49),FIRE=float3(2.9,.86,.17),ML=float3(-.42,-.62,.66);   // what the sky gives, the moon, the fires; the moon's side
static const float MR=10.2;float2 MOON(){return float2(234-.2*cam,44.5);}
static const float LION5[5]={149.5,428.5,567.5,845.5,984.5},BRZ[5]={355,652,756,913,1053};
#define ZG 1.0   // the guards' size to the ROM's
static const float2 WARD[4]={{302,1},{584,1},{746,-1},{1031,-1}};
// ---- fires: their light on what stands at p, worked out once a pixel
static float3 gD;static float gK;
float flick(float i){return .80+.40*vn(float2(tim*3.1+i*17.3,i*5.7));}
void lamp(float2 w,float2 at,float z,float R,float k){float3 v=float3(at.x-w.x,(at.y-w.y)*AS,z);float d=dot(v,v),a=k*R*R/(R*R+d);a*=sat(1.25-sqrt(d)/(R*7));gD+=v/sqrt(d)*a;gK+=a;}
void fires(float2 p){gD=0;gK=0;float2 w=float2(p.x+cam,p.y);[branch]if(p.y<50&&w.x>420&&w.x<1000)return;
    [unroll]for(int i=0;i<5;++i){[branch]if(abs(w.x-BRZ[i])<170)lamp(w,float2(BRZ[i],168),13,21,1.05*flick(i));
        [branch]if(abs(w.x-LION5[i])<130){lamp(w,float2(LION5[i]-17.3,147),6,11,1.35*flick(i+7));lamp(w,float2(LION5[i]+17.3,147),6,11,1.35*flick(i+13));}}
    lamp(w,float2(287.5,46),9,15,.9*flick(21));lamp(w,float2(1121.5,46),9,15,.9*flick(22));lamp(w,float2(1154,74),8,17,.55*flick(23));lamp(w,float2(1214,20),12,20,.42*flick(24));}
float3 lit(float3 t,float3 n,float ao){return t*(AMB*(.75-.35*n.y)+MOONC*pow(sat(dot(n,ML)),1.35)+FIRE*(gK*.30+max(dot(n,gD),0)))*ao;}
// ---- the ROM's figures
float LOD(float z){return max(0,log2(4*px()*z));}
float4 pic(float2 q,float4 r,float z){[branch]if(any(q<-.5)||any(q*4>r.zw+2))return 0;float2 t=clamp(q*4,.5,r.zw-.5);return SMP(tArt,(r.xy+t)/AT,LOD(z));}
float A(float d){return sat(.5-d/(px()*AS));}
float4 surf(float2 q,float4 r,float z,float fl,float k,out float3 n){n=float3(0,0,1);if(fl<0)q.x=r.z/4-q.x;float4 c=pic(q,r,z);[branch]if(c.a<.004)return 0;float2 e=float2(.55,0);
    float4 a=pic(q+e.xy,r,z*2),b=pic(q-e.xy,r,z*2),d=pic(q+e.yx,r,z*2),u=pic(q-e.yx,r,z*2);float2 g=float2(dot(a.rgb-b.rgb,LU),dot(d.rgb-u.rgb,LU)),o=float2(a.a-b.a,d.a-u.a);g.x*=fl;o.x*=fl;n=normalize(float3(-(g*1.6+o*1.1)*k,.8));return c;}
float2 fray(float2 w,int o,float e){float n=fbm(w,o);return float2(fbm(w+float2(e,0),o)-n,fbm(w+float2(0,e),o)-n)/e;}
float2 grain(float2 u,out float v){float2 t=mul(float2x2(.46,.888,-.888,.46),u);float n=fbm(t*1.5,5),big=fbm(u/float2(23,31)+3,4);v=(.62+.74*n)*(.70+.58*big);return mul(fray(t*1.5,4,.25),float2x2(.46,.888,-.888,.46));}
float cracks(float2 u){float2 q=u/float2(17,21)+(float2(vn(u/6),vn(u/6+7))-.5)*.55;return sm(.036,.006,voro(q).y)*sm(.72,.84,vn(u/15+61));}
// A block of worn stone under this light. e: its slopes, v: how light
float3 rock(float2 w,float2 e,float v,float3 tint,float ao){float2 u=float2(w.x,w.y*AS);float a;float2 g=grain(u,a);a*=1-.5*cracks(u);a*=1-.30*sm(.50,.78,fbm(float2(u.x/3.2,u.y/46),4));return lit(a*v*tint,normalize(float3(clamp(e,-1.6,1.6)-g*.10,.72)),ao);}
static const float3 STONE=float3(.225,.220,.180);
// The ROM's masonry: its own colours and slopes, with the stone's grain finer than its pixels
float4 mason(float2 q,float4 r,float2 w,float k,float v,float a_){[branch]if(a_<.004)return 0;float2 e=float2(.55,0),t=clamp(q*4,3,r.zw-3);
#define MP(o) SMP(tArt,(r.xy+clamp(q*4+(o)*4,3,r.zw-3))/AT,LOD(2)).rgb
    float3 c=SMP(tArt,(r.xy+t)/AT,LOD(1)).rgb;float2 g=float2(dot(MP(e.xy)-MP(-e.xy),LU),dot(MP(e.yx)-MP(-e.yx),LU));float a;float2 h=grain(float2(w.x,w.y*AS),a);float3 n=normalize(float3(-g*1.6*k-h*.10,.8));c=lin(c);c=lerp(lum(c),c,.30);c*=c/(lum(c)+.12)*1.15;return float4(lit(c*v*a*(1-.5*cracks(w*float2(1,AS)+77)),n,1),a_);}
// A statue: one stone, its shape from the ROM's shading
float4 statue(float2 q,float4 r,float2 w,float z,float fl,float k,float3 tint){float3 n;float4 c=surf(q,r,z,fl,k,n);[branch]if(c.a<.004)return 0;float2 qm=fl<0?float2(r.z/4-q.x,q.y):q;c.a=sm(.36,.64,SMP(tArt,(r.xy+clamp(qm*4,.5,r.zw-.5))/AT,LOD(z)+2.3).a);float l=dot(c.rgb,LU),a;float2 g=grain(float2(w.x,w.y*AS)*1.4,a);n=normalize(n-float3(g*.07,0));float st=sm(.45,.75,fbm(float2(w.x/2.6,w.y/19)+5,4));
    return float4(lit(tint*(.10+1.25*l*l)*lerp(1,a,.6)*(1-.25*st),n,1),c.a);}
float3 lay(float3 c,float4 f){return lerp(c,f.rgb,f.a);}
float rb(float2 q,float2 c,float2 h,float k){return length(max(abs((q-c)*float2(1,AS))-h*float2(1,AS)+k,0))+min(max(abs(q.x-c.x)-h.x+k,(abs(q.y-c.y)-h.y)*AS+k),0)-k;}
float2 roll(float y,float a,float b){float t=(y-a)/(b-a);return t<0||t>1?0:float2(t*2-1,1);}
float seg(float2 p,float2 a,float2 b){p.y*=AS;a.y*=AS;b.y*=AS;float2 d=b-a;return length(p-a-d*sat(dot(p-a,d)/dot(d,d)));}
// ---- the night
float bank(float2 q,int o){float2 w=float2(fbm(q*.6+3.1,3),fbm(q*.6+8.7,3))-.5;return sat((fbm(q+w*1.7,o)*.72+ridge(q*1.9+w,3)*.28-.36)*2.3);}
float3 night(float2 s){float2 mo=MOON(),d=(s-mo)*float2(1,AS);float r=length(d),h=sat(s.y/150);
    float3 c=lerp(I3(10,20,34,1),I3(40,66,92,.85),h*h)+I3(140,170,200,.34)*exp(-max(r-MR,0)/9)+I3(84,118,150,.30)*exp(-r/70);
    [branch]if(r<MR+1){float2 m=d/MR;float z=sat(1-dot(m,m));float2 u=m*(1+.18*(1-sqrt(z)));float t=.98+.4*(fbm(u*3+4,5)-.5)-.40*sm(.44,.62,fbm(u*1.3+2.3,4));c=lerp(c,I3(214,224,232,1.35)*t*(.70+.30*sqrt(z)),aa(r-MR));}
    float2 cell=float2(74,25),q=float2((s.x+.2*cam)/cell.x+tim*.005+1.7,s.y/cell.y+3.2),dir=normalize((mo-s)/cell+.001);float k=bank(q,6),t=0;[branch]if(k>.003){[loop]for(int i=1;i<=5;++i)t+=bank(q+dir*i*.07,4);}
    float li=exp(-t*.62),near_=exp(-max(r-MR,0)/62);float3 cl=lerp(I3(17,28,43,1),I3(158,182,204,.92),li*(.10+.90*near_));cl+=I3(60,92,122,.45)*li*(.3+.7*h);cl+=I3(190,212,230,.5)*pow(sat(1-abs(k-.35)*2.4),3)*near_*li;
    return lerp(c,cl,k*lerp(.90,.10,sm(MR+7,MR-2,r)));}
float3 hills(float2 s,float3 c){[unroll]for(int i=0;i<2;++i){float x=s.x+cam*(.06+.05*i)+i*331;float y=(i?128:112)-(i?20:26)*sm(.25,.75,fbm(float2(x/(i?70:92),i*7+4.3),6))-1.6*(fbm(float2(x/4.5,i*5+2.),4)-.5);float a=A((y-s.y)*AS);
    [branch]if(a>.002){float n=fbm(float2(x/6,s.y/4)+i*9,5);float3 k=(i?I3(24,36,46,.62):I3(40,60,78,.62))*(.55+.9*n);k=lerp(k,I3(58,84,106,.55),sm(y,150,s.y)*.55);c=lerp(c,k,a);}}return c;}
// The far palace: two roofs of green tile, their eaves turned up, on dark timber
float3 palace(float2 p,float3 c){float2 q=float2(p.x+.156*cam-335.6,p.y-52);float x=abs(q.x);[branch]if(x>92||q.y<-6||q.y>107)return c;float nz=fbm(q*.8,4);float3 haze=I3(54,80,104,.42);
    {float hw=q.y<50?lerp(53,49,(q.y-25)/24):q.y<83?lerp(70,63,(q.y-62)/21):62.5;float a=A(max(x-hw,max(23.5-q.y,min(q.y-50,60.5-q.y))*AS));[branch]if(a>.002){float top=q.y<50?25:62;float d=q.y-top;float2 e=float2(q.x/5.2,d/4.4);float bx=abs(frac(e.x+.5*fmod(abs(floor(e.y)),2))-.5),by=frac(e.y);float br=sm(.38,.28,bx+by*.24)*sm(1,.82,by)*step(d,8.8);
        float col=sm(1.5,1.1,abs(frac(q.x/14.2+.5)-.5)*14.2)*step(8.8,d),win=step(8.8,d)*(1-col)*sm(.30,.18,min(abs(frac(q.x/2.4)-.5),abs(frac(d/2.6)-.5)));float3 k=I3(24,38,66,.40)*(.55+.9*br)*(.6+.8*nz);k=lerp(k,I3(74,34,38,.36)*(.6+.8*nz),col);k*=1-.45*win;k*=.45+.7*sm(0,5,d);k=q.y>83?I3(66,34,40,.26)*(.6+.8*nz):k;c=lerp(c,lerp(k,haze,.10+.22*sm(60,105,q.y)),a);}}
    [unroll]for(int j=1;j>=0;--j){float y0=j?48:3.5,y1=j?61.5:25,w0=j?53:31,w1=j?79:61;float cv=y1-4.6*pow(sat(x/w1),5),t=sat((q.y-y0)/(cv-y0));float hw=lerp(w0,w1,.30*t+.70*pow(t,2.4));float d=max(max(x-hw,(y0-q.y)*AS),(q.y-cv)*AS);
        {float2 u=float2(x-w1+2,q.y-(y1-5.0));float w=2.2*sat(1-u.x/8);float dd=max(abs(u.y+.25*u.x+.030*u.x*u.x)*AS-w*.6,max(-u.x,u.x-8));c=lerp(c,I3(34,58,54,.28),A(dd));}
        float a=A(d);[branch]if(a>.002){float rx=q.x*lerp(w1/w0*.80,1,pow(t,.8))/2.9,b=frac(rx)*2-1,rib=sqrt(sat(1-b*b)),row=frac((q.y+.5*rib)/1.7);float3 k=lit(I3(46,80,74,.50)*(.30+.80*rib)*(1-.55*sm(.22,.0,row))*(.55+.9*nz),normalize(float3(b*.9,-.55,.6)),1.1);
            float ed=sm(2.0,1.4,cv-q.y);k=lerp(k,I3(56,84,80,.08)*(.4+1.2*sm(.42,.2,abs(frac(rx)-.5))),ed);k=lerp(k,I3(40,70,64,.16),sm(1.6,1.0,hw-x)*step(t,.98));c=lerp(c,lerp(k,haze,.12),a);}
        float rd=max(x-w0-.8,abs(q.y-y0)*AS-1.35);{float2 u=float2(x-w0,q.y-y0);rd=min(rd,length(float2(u.x+.4,(u.y+2.6)*AS)*float2(1,.62))-1.5);rd=min(rd,length(float2(u.x-1.2,(u.y+4.6)*AS))-.8);}float ra=A(rd);c=lerp(c,lit(I3(54,86,80,.40)*(.6+.8*nz),normalize(float3(0,(q.y-y0)*.8,.8)),1.2),ra);}
    return c;}
// ---- trees in flower: the ROM's crowns, leaved again
float2 leaves(float2 q){float b=0,a=.5,e=0;[loop]for(int i=0;i<4;++i){float2 v=voro(q);b+=a*(1-sat(v.x*1.25));e+=a*sat(v.y*2.2);q=mul(RO,q)*2.05+5.3;a*=.5;}return float2(b,e);}
void crown(float2 q,float4 r,float fl,inout float2 cov){[branch]if(q.x<-3||q.x*4>r.z+12||q.y<-3||q.y*4>r.w+12)return;if(fl<0)q.x=r.z/4-q.x;float4 c=SMP(tArt,(r.xy+clamp(q*4,.5,r.zw-.5))/AT,max(LOD(1),2.6));float2 o=max(max(-q,q-r.zw/4),0);c.a*=sat(1-max(o.x,o.y)/3);if(c.a>cov.x)cov=float2(c.a,dot(c.rgb,LU));}
float3 grove(float2 q,float2 cov,float3 c,float far_){[branch]if(cov.x<.02)return c;float2 w=float2(q.x,q.y*AS);w+=(float2(vn(w/7),vn(w/7+9))-.5)*2;float2 u=w/3.0,l=leaves(u),l2=leaves(u+normalize(float2(-.5,-.8))*.32);float a=sm(.36,.60,cov.x+(l.x-.42)*1.25);
    float clump=fbm(w/8+3,3),li=sat((l.x-l2.x)*2.8+.40)*sm(.22,.68,clump);float3 k=I3(40,38,42,.45)+I3(200,184,176,.98)*li*(.35+1.5*cov.y)*(.35+.9*l.y);float3 o=k*(AMB*1.15+MOONC*.55*(.35+.9*li))*(1.05-.25*far_)+k*FIRE*gK*.26*(1-far_);o=lerp(o,I3(46,66,86,.40),far_*.30);return lerp(c,o,a);}
float3 trees(float2 p,float3 c){[branch]if(p.y<44||p.y>160)return c;float2 cov=0;float x=p.x+.42*cam;static const float2 T[2]={{112,48},{594,50}};[unroll]for(int i=0;i<2;++i){float2 q=float2(x-T[i].x,p.y-T[i].y);[branch]if(q.x>-4&&q.x<100){crown(q-float2(27,0),TRA,-1,cov);crown(q-float2(0,41),TRB,1,cov);crown(q-float2(4,75),TRC,1,cov);crown(q-float2(38,70),TRA,1,cov);}}
    static const float2 B[9]={{20,112},{72,120},{182,116},{232,122},{292,114},{470,120},{520,113},{560,121},{668,116}};[unroll]for(int j=0;j<9;++j)crown(float2(x-B[j].x,p.y-B[j].y),TRA,j&1?1:-1,cov);c=grove(float2(x,p.y),cov,c,1);
    cov=0;x=p.x+cam;static const float3 N[15]={{118,113,1},{1106,112,1},{1142,119,-1},{176,118,1},{222,121,-1},{318,116,1},{362,122,-1},{462,117,1},{505,121,-1},{600,122,1},{786,120,-1},{878,116,1},{922,122,-1},{1016,117,1},{1062,121,-1}};[unroll]for(int m=0;m<15;++m){float2 q=float2(x-N[m].x,p.y-N[m].y);[branch]if(q.x>-4&&q.x<68)crown(q,TRA,N[m].z,cov);}return grove(float2(x+700,p.y),cov,c,.25);}
// ---- the wall: a cap, a fretted band, carved panels
float cloud_(float2 q){float s=0;[unroll]for(int i=0;i<5;++i){float o=i-2,k=abs(o)==1?1:abs(o)==2?.62:.86;float2 d=(q-float2(o*7.3,abs(o)==1?-.5:abs(o)==2?2.0:1.0))/k;float r=length(d);float sp=abs(frac(r*.40-atan2(d.y,d.x*(o>=0?1:-1))/6.2832+.35)-.5)*2;s=max(s,sm(.30,.62,sp)*sm(4.4,3.7,r));}
    s=max(s,sm(.75,.35,abs(q.y-3.4+.9*sin(q.x*.55))-.25)*sm(18.5,17,abs(q.x)));return s;}
float3 face(float x,float y,float2 w,float jp){float2 e=0;float v=1;float2 cap=roll(y,157.6,161),lip=roll(y,168,170.2),pl=roll(y,182.5,188);e.y+=cap.x*.8+lip.x*.8+pl.x*.35;
    v*=1-.50*sm(2.5,0,y-161)*step(161,y)*step(y,168)-.45*sm(4,0,y-170.2)*step(170.2,y)*step(y,182.5);
    [branch]if(y>161&&y<168){float2 u=float2(x/6.4,(y-161.2)/6.6);float h=fret(u),q=px()*.6+.35;float gx=fret(u+float2(q/6.4,0))-fret(u-float2(q/6.4,0)),gy=fret(u+float2(0,q/6.6))-fret(u-float2(0,q/6.6));e-=float2(gx,gy)*.55;v*=.50+.5*h;}
    [branch]if(y>170.2&&y<182.5){float u=frac(x/46)*46-23;float2 q=float2(u,(y-176.4)*AS);float fr=max(abs(u)-20.5,abs(q.y)-5.8);bool sd=abs(u)-20.5>abs(q.y)-5.8;float ed=sm(.9,.2,abs(fr));e+=float2(sd?sign(u):0,sd?0:sign(q.y))*ed*.8;v*=1-.3*ed;[branch]if(fr<-.5){float h=cloud_(q),E=.4;e-=float2(cloud_(q+float2(E,0))-cloud_(q-float2(E,0)),cloud_(q+float2(0,E))-cloud_(q-float2(0,E)))*.8;v*=.52+.60*h;}}
    float jx=y<161?abs(frac(x/38+.2)-.5)*38:9;v*=1-.5*sat(.5+(jx-19+.3)/(px()+.3));return rock(w,e,v,STONE,1);}
float3 wall(float2 p,float3 c){float a=A((157.6-p.y)*AS);[branch]if(a<=0||p.y>188)return c;float x=p.x+cam;return lerp(c,face(x,p.y,float2(x,p.y),1),a);}
// Iron and fire. d: from the flame's foot, up
float4 tongue(float2 d,float h,float w,float s){float y=d.y/h;[branch]if(y<-.14||y>1.3||abs(d.x)>w*2.6)return 0;float t=tim*1.35+s*7.3;float x=d.x/w+(vn(float2(y*1.7-t*1.5,s*3.1))-.5)*1.9*sat(y)+(vn(float2(y*4.1-t*2.5,s*5+3))-.5)*.9*sat(y);
    float pr=sqrt(sat(y+.12)*2.2)*pow(sat(1.10-y),1.15)*1.15;float n=fbm(float2(d.x/w*1.3+s*9,y*2.3-t*1.9),4);float k=(pr-abs(x))/max(pr,.15)+(n-.55)*2.2*(.15+y);return float4(sm(.0,.28,k),sat(k*.95-.55*y+.05),0,0);}
float4 ember(float2 a){float3 c=lerp(float3(1.05,.13,.012),float3(1.55,.47,.05),sm(.02,.40,a.y));c=lerp(c,float3(1.9,1.18,.42),sm(.42,.95,a.y));return float4(c*a.x,a.x*sat(.45+a.y*1.4));}
float4 fire(float2 d,float h,float w,float s){return ember(tongue(d,h,w,s).xy);}
float3 iron(float2 u,float e){float n=fbm(u*1.6,3);return lit(I3(92,66,48,.34)*(.5+n),normalize(float3(e,-.2,.7)),1);}
float3 halo_(float2 d,float r){float l=length(d)/r;return FIRE*(.085*exp(-l*1.2)+.022*exp(-l/2.2))*sm(4,2,l);}
float3 brazier(float2 p,float3 c,float X,float s){float2 q=float2(p.x+cam-X,p.y);[branch]if(abs(q.x)>60||q.y<120||q.y>205)return c;float f=flick(s);
    float r=length((q-float2(0,192))*float2(1,AS*2.4)/12);c*=1-.5*sm(1.2,.3,r);
    float bowl=max(length(q*float2(1,AS)-float2(0,173*AS))-9.8,(173.3-q.y)*AS);[unroll]for(int i=-1;i<=1;++i){float a=A(seg(q,float2(i*5.5,180),float2(i*7.6,192.3-abs(i)*0+(i==0?1.2:0)))-1.1);c=lerp(c,iron(p,i*.5)*.8,a);}
    {float a=A(bowl);[branch]if(a>.002){float b=q.x/10;float3 k=iron(float2(p.x+cam,p.y),b*1.2);float bd=sm(.8,.3,abs(q.y-177.4));k*=1+.6*bd*sm(.25,.5,abs(frac(q.x/2.6)-.5)*2);k+=FIRE*.10*f*sm(182,173,q.y)*(.4+.6*fbm(p*.9,3));c=lerp(c,k,a);}}
    {float a=A(rb(q,float2(0,173),float2(11.4,1.15),1));c=lerp(c,iron(p,q.x/16)*1.5+FIRE*.12*f,a);}
    c+=halo_((q-float2(0,165))*float2(1,AS),13)*f*(.2+c);float2 u=float2(q.x,(172.4-q.y)*AS),a=tongue(u,19,4.2,s).xy;[loop]for(int j=0;j<4;++j){float o=j<2?j*2-1:(j*2-5)*2.;a=max(a,tongue(u-float2(o*3.1,0),j<2?14.5:8.5,j<2?3.3:2.3,s+j*3+1.7).xy);}{float b=sm(1.05,.55,length((u-float2(0,1.6))/float2(8.6,4.2)))*step(-.4,u.y);a=max(a,float2(b,b*(.10+.75*fbm(float2(u.x*.55,u.y*.7-tim*1.6),4))));}return over(c,ember(a));}
float3 torch(float2 p,float3 c,float X,float Y,float z,float s){float2 q=float2(p.x+cam-X,p.y-Y)/z;[branch]if(abs(q.x)>46||q.y<-46||q.y>42)return c;float f=flick(s);float2 g=float2(p.x+cam,p.y);
    [branch]if(z<1.2){c*=1-.35*exp(-pow((q.x-1.4)/1.6,2))*sm(17,12,q.y)*step(0,q.y);c=lerp(c,iron(g,q.x*.9),A((max(abs(q.x)-.62,max(-q.y,q.y-15)))*z));}
    float w=1.3+1.7*sat(1-q.y/5);w=lerp(w,2.9,sm(1,-1,q.y));float d=max(abs(q.x)-w,max(-2.6-q.y,q.y-5.2)*AS);float a=A(d*z);[branch]if(a>.002){float b=q.x/w;float3 k=iron(g,b);float bar=sm(.36,.24,abs(frac(b*2)-.5))*step(q.y,2.6)*step(-1.6,q.y)*sm(.45,.7,abs(q.y-.6));k=lerp(k,float3(1.15,.42,.07)*f*(.5+.8*vn(g*1.3-float2(0,tim*2))),bar);k*=1+.7*sm(.5,.2,abs(q.y+2.1));c=lerp(c,k,a);}
    c+=halo_(q*float2(1,AS)+float2(0,5),7)*f*(.25+c);return over(c,fire(float2(q.x,(-1.0-q.y)*AS),11.5,2.7,s));}
// ---- the guardian lion, modelled. Units: a column; y up from its paws, z to us
float eli(float3 p,float3 c,float3 r){p-=c;float k=length(p/r);return k*(k-1)/length(p/(r*r));}
float sph(float3 p,float3 c,float r){return length(p-c)-r;}
float cap3(float3 p,float3 a,float3 b,float r,float s){float3 d=b-a;float h=sat(dot(p-a,d)/dot(d,d));return length(p-a-d*h)-lerp(r,s,h);}
float smin_(float a,float b,float k){float h=max(k-abs(a-b),0)/k;return min(a,b)-h*h*k*.25;}
float beast(float3 p){float3 q=float3(abs(p.x),p.y,p.z);
    float d=eli(p,float3(0,17,-1.2),float3(6.9,12.0,6.0));d=smin_(d,eli(q,float3(6.2,6.8,-2.5),float3(4.6,7.2,6)),1.5);d=smin_(d,eli(q,float3(3.0,19.0,3.6),float3(4.2,4.8,3.6)),1.4);
    d=smin_(d,cap3(q,float3(6,18,3.4),float3(6.1,3,5.8),3.1,2.35),1.2);d=smin_(d,eli(q,float3(6.1,1.7,7.6),float3(3.1,1.9,3.6)),.7);[loop]for(int i=0;i<4;++i)d=smin_(d,sph(q,float3(3.9+i*1.45,1.35,10.4-abs(i-1.5)*.55),.95),.35);
    d=smin_(d,max(abs(length((p-float3(0,23.6,2.6)).xz*float2(1,1.05))-7.0)-.6,abs(p.y-23.2+.30*p.z)-.75),.3);d=min(d,sph(p,float3(0,19.6,8.6),1.35));
    // the head
    float h=eli(p,float3(0,35,2.6),float3(7.3,8.2,7.4));h=smin_(h,eli(p,float3(0,31.2,8.2),float3(4.7,3.0,3.8)),1.2);h=smin_(h,eli(p,float3(0,27.4,7.4),float3(3.9,1.7,3.6)),.6);h=smin_(h,eli(q,float3(4.6,31.4,7.0),float3(2.2,2.6,2.6)),1);
    h=smin_(h,eli(float3(q.x,p.y-.42*q.x,p.z),float3(3.2,36.2,9.2),float3(3.0,1.0,1.7)),.5);h=smin_(h,eli(p,float3(0,33.7,11.4),float3(2.3,1.35,1.5)),.6);h=smin_(h,cap3(p,float3(0,38,8.8),float3(0,34.5,10.6),1.0,1.1),.8);
    h=max(h,-eli(q,float3(3.1,34.9,9.9),float3(1.9,1.05,1.3)));h=min(h,sph(q,float3(3.0,34.75,8.9),1.12));h=max(h,-eli(float3(p.x,p.y-.035*p.x*p.x,p.z),float3(0,28.9,11),float3(4.5,.85,4)));h=min(h,sph(q,float3(2.6,29.0,9.8),.62));
    float m=1e3;[loop]for(int j=0;j<7;++j){float t=-.95+j*.42;float2 k=float2(cos(t),sin(t));float3 c=float3(k.x*7.5,34.0+k.y*8.4,3.2-.25*abs(j-3)*0);float3 u=q-c;float r=length(u);m=min(m,r-2.15+.24*sin(r*5.2+atan2(u.y,u.x)));c=float3(k.x*6.4,34.6+k.y*8.2,-1.6);m=min(m,sph(q,c+k.xyy*float3(1.8,1.8,0),2.3));}
    [loop]for(int l=0;l<4;++l){float t=.35+l*.42;float3 c=float3(cos(t)*4.9,35.4+sin(t)*7.0,6.4-1.2*l*.2);m=min(m,sph(q,c,1.5));}
    h=smin_(h,m,.5);h=min(h,eli(q,float3(6.6,40.2,3.4),float3(1.5,2.2,1.1)));return min(smin_(d,h,.8),1e3);}
// its cushion, the cloth hung over it, and the step below
float seat_(float3 p){float2 a=float2(abs(p.x),p.y+7.6);float s=9.0+1.0*pow(abs(a.y)/6.6,3)-.9*sm(4.5,6.6,abs(a.y))*0;float d=max(max(a.x-s,abs(p.z)-s),abs(a.y)-7.0)-.4;float t=max((a.x*.9+(-p.y-12.2)*.75)/1.17,-p.y-13);d=smin_(d,max(max(t,abs(p.z)-s-.8),-p.y-13),.35);
    d=min(d,max(max(a.x,abs(p.z))-9.8,abs(p.y+15.4)-1.0)-.3);d=min(d,max(max(a.x,abs(p.z))-10.4,abs(p.y+18.2)-1.4)-.3);return min(d,max(max(a.x,abs(p.z))-11.1,abs(p.y+22.6)-2.8)-.2);}
// ---- the Buddha. Units: a column; y up from the wall's cap
float curls(float3 p){float2 u=float2(atan2(p.x,p.z+1),asin(clamp((p.y-108)/length(p-float3(0,108,-1)),-1,1)));float r=floor(u.y*7.6);u.x*=max(cos((r+.5)/7.6),.2)*7.2;u.x+=.5*fmod(abs(r),2);float2 k=float2(frac(u.x)-.5,frac(u.y*7.6)-.5);return sm(.52,.05,length(k));}
float bust(float3 p){float3 q=float3(abs(p.x),p.y,p.z);float d=eli(p,float3(0,99,1),float3(12.0,15.5,12.4));d=smin_(d,eli(p,float3(0,89.5,3.4),float3(8.8,6.8,8.8)),4);d=smin_(d,eli(q,float3(6.4,94,6.6),float3(4.8,5.6,5.4)),2.5);
    d=smin_(d,cap3(p,float3(0,104.5,12.7),float3(0,97.2,15.0),.9,1.7),1.6);d=smin_(d,eli(q,float3(1.6,96.2,13.8),float3(1.5,1.1,1.5)),.7);float bx=q.x-5.4;d=smin_(d,cap3(float3(q.x,p.y+.055*bx*bx,p.z),float3(1.9,105.4,12.8),float3(10,105.4,8.6),.55,.40),1.0);
    d=smin_(d,eli(q,float3(5.3,100.9,10.4),float3(3.7,2.0,2.5)),.8);float ex=q.x-5.3;d=max(d,-(length(float2(p.y-99.8-.07*ex*ex,max(abs(ex)-3.3,0)))-.30+max(9-p.z,0)));
    d=smin_(d,eli(float3(q.x,p.y+.03*q.x*q.x,p.z),float3(0,91.6,12.0),float3(4.1,1.0,1.9)),.35);d=smin_(d,eli(p,float3(0,89.6,11.7),float3(3.1,1.1,1.9)),.35);d=smin_(d,eli(p,float3(0,85.6,10.4),float3(3.4,2.4,2.4)),1.4);
    d=smin_(d,eli(q,float3(12.7,97.6,-1.2),float3(1.7,8.6,3.0)),.7);d=smin_(d,eli(q,float3(12.9,88.6,-.6),float3(1.5,3.4,1.9)),.8);
    [branch]if(p.y>98){float hl=106.8+.030*p.x*p.x*0-.022*(q.x-6)*(q.x-6)*step(6,q.x);float h=smin_(eli(p,float3(0,108.5,-1),float3(14.2,13.2,14.2)),eli(p,float3(0,119.4,-1.5),float3(7.4,6.0,7.4)),2.6);h=max(h-.95*curls(p)*step(h,4),(hl+1.6-p.y)*.8-max(4-p.z,0)*1.2);d=smin_(d,h,.35);}
    return min(d,eli(p,float3(0,107.3,13.0),float3(.95,.95,.8)));}
float trunk(float3 p){float3 q=float3(abs(p.x),p.y,p.z);float side=p.x<0?-1:1;
    float t=smin_(eli(p,float3(0,48,-3),float3(23,34,14)),cap3(q,float3(8,73,-3),float3(19.5,67,-3),7,7.6),6);float bare=smin_(smin_(t,eli(q,float3(7.6,62,7),float3(8.6,7.5,5.4)),3),eli(p,float3(0,39,5),float3(16,12,10)),4);bare=smin_(bare,cap3(p,float3(0,90,0),float3(0,74,-1),7.6,8.6),3);
    bare=max(bare,-sph(p,float3(0,37.5,16.3),1.3));   // the open robe: thicker than he is, folded along its edge
    float op=lerp(11.5,4.6,sat((p.y-46)/32));op=lerp(op,11.5,sat((46-p.y)/12)*.2);float ed=q.x-op;float robe=max(bare-1.5-.40*sin(ed*1.25+.6)*sm(1,3,ed)*sm(26,10,ed)-.6*sm(2.4,0,abs(ed-1.6)),-ed);robe=smin_(robe*.8,bare,.5);
    float arm=smin_(cap3(q,float3(21.5,64,-2),float3(27,31,3),7.8,8.6),p.x<0?cap3(p,float3(-27,31,3),float3(-13,37,18),8.4,4.6):cap3(p,float3(27,31,3),float3(11,23.5,18),8.4,4.8),4);arm-=.36*sin(p.y*.75+q.x*.42+2*sin(p.y*.16))*sm(74,62,p.y);
    return smin_(robe,arm,2.4);}
float lapse(float3 p){float3 q=float3(abs(p.x),p.y,p.z);float d=smin_(cap3(q,float3(8,13,3),float3(35,11.5,5),12.5,11.6),cap3(p,float3(-34,8,10),float3(12,7.5,18),8.4,6.2),3);d=smin_(d,cap3(p,float3(33,8,10),float3(-8,11,15),8.2,5.6),2.4);
    float r=length(float2(p.x*.62,p.y-44));d-=(.44+.20*sin(p.x*.17+r*.21))*sin(r*.92+1.9*sin(p.x*.075+.6))*sm(4,16,p.z+6);
    // the hand held up, the other under the bowl
    [unroll]for(int i=0;i<4;++i){float3 a=float3(-11.6+i*1.1,39.5-i*2.1,20.6),b=a+float3(6.6+i*.5,7.4-i*1.7,1.2);d=min(d,cap3(p,a,b,1.5,1.0));}d=smin_(d,eli(p,float3(-12.6,36.6,19),float3(4.2,4.8,3.0)),1.6);d=min(d,cap3(p,float3(-12,40.5,20),float3(-9.2,46,21.4),1.35,1.0));
    d=min(d,smin_(eli(p,float3(4.5,20.6,21),float3(8.6,2.4,4.6)),cap3(p,float3(-3,20.4,23),float3(-7.6,21.2,22.4),1.5,1.1),1.2));
    float b=max(eli(p,float3(3.6,30.2,20.5),float3(7.6,8.0,7.6)),p.y-32.6);b=max(b,-sph(p,float3(3.6,36.2,20.5),6.2));b=min(b,length(float2(length(p.xz-float2(3.6,20.5))-7.3,p.y-32.8))-.75);return max(min(d,b),-p.y);}
float sage_(float3 p){float d=1e3;[branch]if(p.y>70)d=bust(p);[branch]if(p.y<96)d=smin_(d,trunk(p),1.2);[branch]if(p.y<56)d=smin_(d,lapse(p),.8);return d;}
float whole(float3 p,float2 t,int kind){float d;[branch]if(kind){d=sage_(p);}else{float3 q=p;q.xz=float2(p.x*t.x-p.z*t.y,p.x*t.y+p.z*t.x);d=min(q.y>-2.5?beast(q):1e3,p.y<2.5?seat_(p):1e3);}return d;}
float3 carved(float2 q,float2 w,float sd,int kind,float3 c){float3 o=float3(q.x,-q.y,kind?32:24);[branch]if(kind?abs(q.x)>49||o.y>128||o.y<0:abs(q.x)>13.5||o.y>46.5||o.y<-26)return c;float2 t=float2(cos(.24),sin(.24)*sd);float z=0,d=0,mn=9;[loop]for(int i=0;i<44;++i){d=whole(o-float3(0,0,z),t,kind);mn=min(mn,d);if(d<.02||z>50)break;z+=d*(kind?.80:.86);}
    float a=d<.05||z<=50&&d<1.5?1:sat(.5-mn/px());[branch]if(a<.01)return c;if(z>50)z=kind?30:22;float3 h=o-float3(0,0,z);float2 e=float2(.11,-.11);float3 n=0;[loop]for(int j=0;j<4;++j){float3 v=j==0?e.xyy:j==1?e.yyx:j==2?e.yxy:e.xxx;n+=v*whole(h+v,t,kind);}n=normalize(n);
    float ao=1;[loop]for(int u=0;u<2;++u){float r=(u?3.2:1.1)*(kind?1.6:1);ao*=sat((u?.35:.25)+(u?.65:.75)*whole(h+n*r,t,kind)/r);}n.y=-n.y;float g;float2 k=grain(float2(w.x,w.y*AS)*1.5,g);n=normalize(n-float3(k*.07,0));float st=sm(.45,.78,fbm(float2(w.x/2.4,w.y/17)+5,4));return lerp(c,lit((kind?float3(.29,.295,.255):float3(.27,.27,.235))*lerp(1,g,.6)*(1-.35*st)*(.72+.35*sat(-n.y)),n,ao*1.15),a);}
// The lions on their stones
float3 lions(float2 p,float3 c){float x=p.x+cam;int i=0;[unroll]for(int m=1;m<5;++m)if(abs(x-LION5[m])<abs(x-LION5[i]))i=m;{bool bd=abs(x-705)<50;float2 q=float2(x-LION5[i],p.y);[branch]if(bd?p.y<158:abs(q.x)<14)c=carved(float2(bd?x-705:q.x,(p.y-(bd?158:125.4))*AS),float2(x,p.y),i==1||i==2?-1:1,bd,c);[branch]if(abs(q.x)<40&&q.y>140){float fl=(i==0||i==3||i==4)?-1:1;
        {float y=q.y-146,h=20.3+y*.272;float a=A(max(max(abs(q.x)-h-(fbm(float2(x,p.y)*.7,3)-.5)*.5,-y*AS),(y-41)*AS));c*=1-.35*sm(4,0,abs(q.x)-h)*step(0,abs(q.x)-h)*step(146,q.y)*step(q.y,187);
         [branch]if(a>.002){float2 u=q-float2(-31.5,146);float E=.8;float2 g=float2(dot(pic(u+float2(E,0),BASE,2).rgb-pic(u-float2(E,0),BASE,2).rgb,LU),dot(pic(u+float2(0,E),BASE,2).rgb-pic(u-float2(0,E),BASE,2).rgb,LU));float l=dot(pic(u,BASE,1).rgb,LU),m=dot(pic(u,BASE,20).rgb,LU);float in_=sm(27,24,abs(q.x))*sm(3,6,y)*sm(41,38,y);float2 e=-g*4.5*in_;float2 cap=roll(y,0,3);e.y+=cap.x*.7*cap.y;e.x+=.75*sm(-2.2,0,abs(q.x)-h)*sign(q.x);float v=.95*lerp(1,clamp(pow(l/max(m,.05),2.4),.3,1.9),in_);v*=1-.25*sm(2.5,0,y-3)*step(3,y);c=lerp(c,rock(float2(x,p.y),e,v,STONE,1),a);}}
        }
        [loop]for(int k=0;k<2;++k)c=torch(p,c,LION5[i]+(k*2-1)*17.3,151.5,1,i*2+31+k);}return c;}
float3 flags(float2 p,float3 c){float x=p.x+cam;[unroll]for(int i=0;i<2;++i){float2 q=float2(x-(i?763:621),p.y-75);float w=sin(q.y*.09+tim*1.1+i*2)*.5*sat(q.y/40);q.x+=w;[branch]if(q.x>-1&&q.x<29&&q.y>-1&&q.y<84){float3 n;float4 f=surf(q,BANNER,1,i?1:-1,.4,n);[branch]if(f.a>.004){float3 t=lin(f.rgb);float fold=vn(float2(q.x/5+w,q.y/60+i*5+tim*.10));n=normalize(float3(cos(q.x*.9+w*2)*.25+(fold-.5)*.8,0,.8));t*=(.75+.35*fbm(float2(q.x*2.2,q.y*3.1),3))*(.75+.4*fold);c=lay(c,float4(lit(t*1.15*float3(1,.70,.50),n,1)+t*.02,f.a));}}}return c;}
float3 guards(float2 p,float3 c){float x=p.x+cam;int i=0;[unroll]for(int m=1;m<4;++m)if(abs(x-WARD[m].x-41)<abs(x-WARD[i].x-41))i=m;{float2 q=float2(x-WARD[i].x,p.y-98)/ZG;[branch]if(q.x>-2&&q.x<84&&q.y>-1&&q.y<106){float fl=-WARD[i].y;float fx=fl>0?q.x-55:27-q.x;c*=1-.72*exp(-(fx*fx/360+pow((p.y-201)/2.6,2)));float2 b=float2((fl<0?82-q.x:q.x)-5.6+.045*(q.y-50),q.y);[branch]if(abs(b.x)<4){float w_=lerp(.95,.62,sat(q.y/100));float d=max(abs(b.x)-w_,max(10-b.y,b.y-101.5)*AS);float bd=step(b.y,17)*step(.25,frac((b.y-9.4)/2.4));float3 k=lit(lerp(I3(122,84,58,.75),I3(150,34,24,.8),bd)*(.7+.5*vn(float2(b.x*3,b.y*.5))),normalize(float3(b.x/w_*fl*1.2,0,.7)),1.1);c=lerp(c,k,A(d));
            float v=sat(b.y/10),bw=2.0*(v<.62?pow(v/.62,.8):lerp(1,.42,(v-.62)/.38));k=lit(I3(214,212,206,.85)*(b.x<0?1.05:.6),normalize(float3((b.x<0?-.6:.6)*fl,-.2,.8)),1.3);c=lerp(c,k,A(max(abs(b.x)-bw,max(-b.y,b.y-10.2))));}
        float3 n;float4 f=surf(q,GUARD,ZG,fl,1.0,n);[branch]if(f.a>.004){float2 k=fl<0?float2(82-q.x,q.y):q;float3 s=SMP(tArt,(GUARD.xy+clamp(k*4,4,GUARD.zw-4))/AT,LOD(ZG)+2.4).rgb;f.a=lerp(f.a,sm(.36,.64,SMP(tArt,(GUARD.xy+clamp(k*4,.5,GUARD.zw-.5))/AT,LOD(ZG)+2.0).a),.75*sm(30,33,k.y));float3 t=f.rgb;float L=dot(t,LU);L=sat(L+(L-dot(s,LU))*.9);float sk=sm(58,63,k.y),se=(k.y-58)/40,sash=sm(.35,-.35,max(abs(k.x-43.2-.6*se)-4.0-.9*se,57.6-k.y+.30*(k.x-43)))*sm(102.6,101.6,k.y),robe=sm(31,34,k.y)*lerp(sm(.74,.56,L),1,sk)*(1-sash),dk_=lerp(.30,1,sm(.05,.22,dot(s,LU)));L=lerp(L,lerp(.46,.60,dot(s,LU))*lerp(dk_,1,sash),sk);t=lerp(t,float3(.90,.86,.80)*(.62+.3*sat(.5+.5*sin(k.x*1.9+.8*sin(k.y*.12)))),sash);
            float2 u=float2(k.x+1.6*fbm(k/5,3),k.y);float fo=ridge(float2(u.x*.28+u.y*.10,u.y*.13-u.x*.05)+3,3),E=.35,fx_=ridge(float2((u.x+E)*.28+u.y*.10,u.y*.13-(u.x+E)*.05)+3,3)-fo,fy_=ridge(float2(u.x*.28+(u.y+E)*.10,(u.y+E)*.13-u.x*.05)+3,3)-fo;float pl=(k.x-55)*(1-.0045*(k.y-60))/3.7+.55*vn(float2(k.x*.21,2.7))+.12*vn(float2(k.x*.6,k.y*.07));float pd=cos(pl*6.2832+1.2*sin(pl*1.7));
            n=normalize(n*float3(1,1,.9)+float3(lerp(-fx_*3.2,pd*.42,sk)*fl,lerp(-fy_*3.2,0,sk),0)*lerp(.45,1,robe));float we=.80+.40*fbm(k*float2(3.1,lerp(3.1,1.0,sk)),3);float br=sm(.52,.60,fbm(k*float2(.9,.9)+11,3))*(1-sk);
            float3 cl=I3(142,120,92,.84)*(.22+1.25*L)*lerp(1,.70,br)*lerp(1,.80+.32*sin(pl*6.2832+1.2*sin(pl*1.7)-.9),sk);t=lin(t);t=lerp(t/(1+.6*lum(t))*float3(1,.90,.78),cl*L*1.35,robe)*lerp(1,we,sm(31,34,k.y))*(1-.62*sm(2.6,1.6,abs(k.y-60.6))*sm(16,14,abs(k.x-54)));c=lay(c,float4(lit(t*1.0,n,1),f.a));}}}return c;}
// ---- the obelisks, the wall that comes to us and the gate, at both ends of the yard
float3 ends(float2 p,float3 c){float x=p.x+cam;[branch]if(x>345&&x<1064)return c;float s=x<700?1:-1;float X=s>0?x:1409-x;float2 w=float2(x,p.y);
    [branch]if(p.y<208&&X>212&&X<295){float u=X-232,t=2.2-.036*u,b=45-.335*u;float y=p.y-161;c*=1-.4*sm(3,0,(y-b)*AS)*step(b,y)*step(X,276);c=lerp(c,face(u*.62+4,lerp(157.6,188,(y-t)/(b-t)),w,.6),A(max((t-y)*AS,(y-b)*AS)*.95)*step(X,292));}
    {float2 q=float2(X-269,p.y-67);float l=lerp(7.4,-.4,(q.y-4)/114),r=lerp(30,43.6,(q.y-4)/114),ar=lerp(24.6,36.5,(q.y-4)/114);if(q.y<4.5){l=12.6;r=27.2;}float bot=117.2-.42*max(q.x-ar,0);float d=max(max(l-q.x,q.x-r),max(-q.y,q.y-bot)*AS);
     [branch]if(p.y>180&&p.y<194)c*=1-.45*sm(4,0,(q.y-117)*AS)*step(117,q.y)*sm(24,20,abs(q.x-22));float a=A(d);[branch]if(a>.002)c=lay(c,mason(q,POST,w,1.0,.95*(1+.25*sm(1.1,.2,abs(q.x-ar)))*(q.x>ar?.75:1),a));}
    c=torch(p,c,s>0?287.5:1121.5,57.4,1.9,s>0?61:62);
    [branch]if(s>0){float2 q=float2(x-64,p.y);float post=q.x-69.2,beam=max(52.0-0+(q.x-72)*.4196-q.y,0);float up=(q.x-124.5)*.832-q.y;   // >0: over the upper beam
        float b1=max(max(q.y-(52+(q.x-72)*.4196),up)*.92,q.x-165);float pil=max(max(143.4-q.x,q.x-182.6),max(max(23.6-q.y,(q.x-171.5)*1.0+23.6-q.y),q.y-(211-.36*max(q.x-171,0)))*AS);float kn=min(max(max(181-q.x,q.x-189),max(45.5-q.y+.35*(q.x-182),q.y-71)*AS),max(max(181-q.x,q.x-186),max(76.5-q.y,q.y-93)*AS));
        float d=min(min(post,b1),min(pil,kn));[branch]if(p.y>205)c*=1-.45*sm(4,0,(q.y-211)*AS)*step(211,q.y)*sm(24,20,abs(q.x-164));float a=A(d);[branch]if(a>.002){float2 t=q;if(t.y<.8){t.x-=(t.y-.8)*step(72,q.x)*1.6;t.y=.8;}if(q.x<69.6)t.x=min(t.x,67.6);else if(q.y>84&&q.x>143)t.x=clamp(t.x,145,q.x>182?188:180.5);c=lay(c,mason(t,GATE,w,1.1,.88,a));}}
    else{float2 q=float2(x-1165,p.y);float d=max(lerp(6.3,4.7,sm(70,92,q.y))-q.x,(q.y-213)*AS);c=lay(c,mason(float2(q.x,max(q.y,.8)),RIGHT,w,1,1.3,A(d)));
        {float t=70.8-.515*(q.x-53.4);float e=max(53.4-q.x,max(t-q.y,q.y-212.6)*.9);[branch]if(q.x>52&&e<1){float u=(q.x-53.4)/4.9,g,k=abs(frac(u)-.5),b=abs(q.x-78);float2 h=grain(w*float2(1.6,AS*.35),g);bool gold=b<4.2;float3 n=normalize(float3(gold?-sm(1.2,0,abs(b-3.1))*sign(q.x-78)*.8*sign(b-3.1):(frac(u)-.5)*-.5,0,.8)-float3(h*.05,0));   // the red doors, plank by plank, and the pale battens where they meet
            float3 tn=gold?I3(196,160,96,.62):I3(168,22,18,.80);float sh=(gold?lerp(.35,1,sm(.12,.5,b))*lerp(.55,1,sm(.0,.5,abs(b-2.2))):lerp(.35,1,sm(.5,.42,k)))*lerp(.30,1,sm(0,13,q.y-t))*lerp(.45,1,sm(0,7,q.x-53.4))*(b>4.2?lerp(.5,1,sm(4.2,6,b)):1)*(1-.5*sm(196,212,q.y));c=lerp(c,lit(tn*(.38+.55*g)*sh,n,1),A(e));}}float d2=seg(p+float2(cam,0),float2(1148.5,88.5),float2(1187,107))-1.15;c=lerp(c,iron(w,-.2)*1.3,A(d2));c=torch(p,c,1150,85.5,2.0,63);
        q=float2(x-1156,p.y-114);c*=1-.4*exp(-pow((p.y-215)/3,2))*sm(-4,3,q.x);c=lay(c,statue(q,SAGE,w,1,1,1.5,float3(.42,.42,.37)));
        q=float2(x-1234,p.y-89);c*=1-.4*exp(-pow((p.y-252)/4,2))*sm(-6,5,q.x);c=lay(c,statue(q,SAGEB,w,1,1,1.5,float3(.46,.46,.40)));
        d2=seg(p+float2(cam,0),float2(1215,41),float2(1275,64))-1.7;c=lerp(c,iron(w,-.2)*1.3,A(d2));c=torch(p,c,1213.5,34.5,2.3,64);}
    return c;}
// ---- the ground: flags at the wall's foot, a kerb, cobbles, a kerb
float3 cell(float2 p){float2 i=floor(p),f=p-i;float a=9,b=9,id=0;[loop]for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){float2 g=float2(x,y),h=h22(i+g),r=g+h*.86+.07-f;float k=dot(r,r)*(.80+.45*h.y);if(k<a){b=a;a=k;id=h21(i+g+3.3);}else if(k<b)b=k;}return float3(sqrt(a),sqrt(b)-sqrt(a),id);}
float gap(float e,float w,float h){h=.6*h+.16;return sat((min(e+h,w)-max(e-h,-w))/(2*h));}
float3 pave(float2 p){float x=p.x+cam,y=p.y;float3 pool=0;[branch]if(y<208.5){float v=pow(sat((y-184)/26),1.35)*4.4;float r=floor(v),f=v-r;float dv=4.4*1.35/26*pow(sat((y-184)/26),.35);float2 id=float2(floor(x/21+h11(r)*3+(vn(float2(x/9,r*3))-.5)*.2),r);float u=x/21+h11(r)*3+(vn(float2(x/9,r*3))-.5)*.2-id.x;u+=(f-.5)*.10*(h21(id)-.5);
        float ex=min(u,1-u)*21,ey=min(f,1-f)/dv;float j=(1-gap(ex,.32,px()))*(1-gap(ey,.28,px()));float n=fbm(float2(x,y*3)*1.0,5),big=fbm(float2(x/31,y/9)+4,4);float2 g=fray(float2(x,y*3)*1.0,4,.3),t=h22(id+3)-.5;
        float3 N=normalize(float3(-g.x*.25+t.x*.25,-1,.42-g.y*.12+t.y*.2));float a=(.42+.95*n)*(.6+.8*big)*(.72+.45*h21(id+11))*(.25+.75*j);float3 c=lit(I3(142,140,120,.42)*a,N,1);c+=FIRE*gK*I3(150,130,100,.13)*a;c+=I3(110,136,160,.05)*pow(sat(n*.7+.4*big),4)*j;return c*(1-.45*sm(4,0,y-187));}
    [branch]if(y<211.5||y>247.2){float lo=y>230?1:0;float t=lo>0?(y-247.2)/6:(y-208.5)/3;float jx=abs(frac(x/49)-.5)*49;float notch=lo>0?step(jx,2.6)*step(abs(t-.38),.16):0;float2 e=float2(0,lo>0?.1:(t*2-1)*.8);float v=(lo>0?.62:.85)*(1-.75*notch)*(1-.55*gap(24.5-jx,.35,px()))*(1-.6*sm(.8,.0,abs(y-(lo>0?247.2:211.5))));return rock(float2(x,y+90),e+float2(0,-.6),v,STONE*float3(.82,.94,1.05),1)*(lo>0?1-.5*sm(249,254,y):1);}
    // cobbles, each a worn head, broken edges, damp between
    float sc=(y-206)/33;float z=log(max(sc,.05))*7.6;float2 q0=float2(x/11.0+vn(float2(x/23,z*.5))*.5,z),q=q0+(float2(fbm(float2(x/2.6,y/1.5),3),fbm(float2(x/2.6,y/1.5)+31,3))-.5)*float2(.11,.18);float dz=7.6/(y-206);float3 v0=cell(q);float E=.5*px()/11+.05;float2 nx=float2(cell(q+float2(E,0)).y-cell(q-float2(E,0)).y,cell(q+float2(0,E)).y-cell(q-float2(0,E)).y)/(2*E);
    float n=fbm(float2(x,y*2.2)*1.1,5),big=fbm(float2(x/37,y/11)+9,4);float2 g=fray(float2(x,y*2.2)*1.1,4,.3);float w_=.02+.09*vn(q0*2.3);float j=sm(w_*.4,w_+.10+dz*px()*.8,v0.y),slope=sm(.42,.10,v0.y);
    float3 N=normalize(float3(-nx.x*.70*slope-g.x*.22,-1,.42-g.y*.12-nx.y*.95*slope));float id=v0.z;float a=(.38+.9*n)*(.60+.76*big)*(.50+.95*id)*(.07+.93*j)*(1.12-.42*sat(v0.x*1.3));
    float3 c=lit(I3(112,130,132,.50)*a,N,1);float sp=pow(sat(dot(N,normalize(float3(-.30,-.62,.72)))),7);c+=MOONC*.10*sp*j*(.2+1.2*n);c+=FIRE*gK*.022*a*(1+2*sp);return c*(1-.40*sm(5,0,y-211.5));}
float3 mist(float2 p,float3 c){float b=(p.y-188)/13;[branch]if(abs(b)<2.4){float x=p.x+cam;float n=fbm(float2(x/82-tim*.035,p.y/24+tim*.012),4)*.65+fbm(float2(x/35-tim*.075,p.y/12),3)*.35;float k=sat(.42+3.3*(n-.5))*exp(-b*b)*.40;c=c*(1-.4*k)+(I3(96,116,134,.42)+FIRE*gK*.10)*k;}return c;}
float3 scene(float2 p,M m){fires(p);float3 c=0;[branch]if(p.y>187)c=pave(p);else{[branch]if(p.y<158.6){c=night(p);c=hills(p,c);c=palace(p,c);c=trees(p,c);}c=flags(p,c);c=wall(p,c);}
    c=lions(p,c);{int i=0;[unroll]for(int k=1;k<5;++k)if(abs(p.x+cam-BRZ[k])<abs(p.x+cam-BRZ[i]))i=k;c=brazier(p,c,BRZ[i],i);}c=mist(p,c);c=guards(p,ends(p,c));return c;}
float3 floorp(float2 p,M m,float3 c){return c;}
float3 air(float2 p,float3 c){return c;}
)HLSL";
inline constexpr char kShrine[] = R"HLSL(// WARRIOR SHRINE in code alone: the arcade's own pixels, drawn anew along their lines and lit by the moon behind them
#define BLOOM .05
#define EXPO 1.25
#define SATU 1.
#define SHADE .8
#define WET 1.9
#define GLOW(x) (sm(.78,1.,aces(x))*.35)
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)-1)*.012
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
static const float2 MOON=float2(196.5,56.5);static const float MR=37.5;
float solidity(float2 p,float l){float4 a=SMP(tM0,UV(p),l);return 1-a.x-a.y-a.z-SMP(tM1,UV(p),l).w;}   // what stands before the sky, the hills and the trees
float line_(float2 p){return al(p,1)+.8*solidity(p,1);}
// The way the drawing runs at p: the tangent, and how sure it is
float3 tangent(float2 p){float3 j=0;[unroll]for(int i=0;i<4;++i){float2 q=p+float2(i&1?.9:-.9,i&2?.9:-.9);float2 g=float2(line_(q+float2(.7,0))-line_(q-float2(.7,0)),line_(q+float2(0,.7))-line_(q-float2(0,.7)));j+=float3(g.x*g.x,g.y*g.y,g.x*g.y);}
    float d=j.x-j.y,r=sqrt(d*d+4*j.z*j.z);float a=.5*atan2(2*j.z,d+1e-6)+PI*.5;return float3(cos(a),sin(a),r/(j.x+j.y+.004)*sm(.006,.05,j.x+j.y));}
// ---- the sky
float bank(float2 q,int o){float2 w=float2(fbm(q*.6+3.1,3),fbm(q*.6+8.7,3))-.5;return sat((fbm(q+w*1.7,o)*.72+ridge(q*1.9+w,3)*.28-.46)*3.4);}
float crater(float2 q){float s=0,a=1;[loop]for(int i=0;i<3;++i){float2 c=floor(q),f=q-c;float2 r=h22(c+i*7);float d=length(f-.3-.4*r)/(.10+.20*r.x);s+=a*(sm(1.35,1.02,d)*sm(.70,1.02,d)*.8-sm(1.,.5,d)*.55)*step(.35,h21(c+i*3));q=mul(RO,q)*1.9+3.7;a*=.72;}return s;}
float3 night(float2 s){float2 d=(s-MOON)*float2(1,AS);float r=length(d),h=sat(s.y/190);
    float3 c=lerp(I3(7,10,14,1),I3(34,46,56,.9),h*h)+I3(128,148,166,.30)*exp(-max(r-MR,0)/15)+I3(78,98,116,.20)*exp(-r/110);
    [branch]if(r<MR+2){float2 m=d/MR;float z=sat(1-dot(m,m));float2 u=m*(1+.18*(1-sqrt(z)));float mar=sm(.44,.62,fbm(u*1.5+2.3,5)),t=.90+.42*(fbm(u*4+4,6)-.5)-.46*mar*(.7+.6*fbm(u*7+1,4))+.09*crater(u*2.3+1.7)+.06*crater(u*5.3+5);
        c=lerp(c,I3(196,206,214,1.12)*max(t,.16)*(.62+.38*sqrt(z)),aa(r-MR));}
    float2 q=float2(s.x/88+tim*.006+2.3,s.y/30+1.2),dir=normalize((MOON-s)/float2(88,34)+.001);float k=bank(q,6),t=0;[branch]if(k>.003){[loop]for(int i=1;i<=5;++i)t+=bank(q+dir*i*.07,4);}
    float li=exp(-t*.62),near_=exp(-max(r-MR*.5,0)/62);float3 cl=lerp(I3(11,15,20,1),I3(156,168,178,.95),li*(.14+.86*near_));cl+=I3(190,206,220,.5)*pow(sat(1-abs(k-.35)*2.4),3)*near_*li;
    return lerp(c,cl,k*lerp(.92,.20+.75*sm(-.25,.95,d.y/MR),sm(MR+16,MR-6,r)));}
float3 hills(float2 s,float3 c){[unroll]for(int i=0;i<3;++i){float x=s.x+(cam-444)*(.10+.07*i)+i*331;float r=ridgeline(s,150+i*11,58-i*12,x,3.3+i*5,96-i*22);[branch]if(r>.002){float n=fbm(float2(x/9,s.y/7)+i*9,4);float3 k=lerp(I3(36,46,54,.9),I3(14,19,24,1),i*.5)*(.55+.9*n);k=lerp(k,I3(58,72,82,.85),sat((s.y-(128+i*11))/46)*.75);c=lerp(c,k,r);}}return c;}
// Leaves in clumps: x how much light a clump takes, y its edge
float2 leaves(float2 q){float b=0,a=.5,e=0;[loop]for(int i=0;i<4;++i){float2 v=voro(q);b+=a*(1-sat(v.x*1.25));e+=a*sat(v.y*2.2);q=mul(RO,q)*2.05+5.3;a*=.5;}return float2(b,e);}
float3 wood(float2 p,float3 c){float cov=SMP(tM0,UV(p),2.4).z;[branch]if(cov<.015)return c;float2 q=float2(p.x+(cam-444)*.38,p.y*AS),to=normalize((MOON-p)*float2(1,AS));
    float clump=fbm(q/8.5+3,4),face=sat(.45+(cov-SMP(tM0,UV(p+to*float2(3.4,3)),2.6).z)*1.7),hi=SMP(tAlb,UV(p),2.6).b;float lit=sm(.30,.72,clump)*(.30+.9*face)*(.55+.9*hi);
    c=lerp(c,I3(8,12,15,1)+I3(40,52,54,.55)*lit*fbm(q/1.6,3),sm(.40,.62,cov+(fbm(q/2.1,3)-.5)*.55));
    float2 u=q/2.5;float aa_=px()*AS/2.5;[loop]for(int k=0;k<3;++k){float2 i=floor(u),near_=0;[loop]for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){float2 g=i+float2(x,y),r=h22(g+k*31.7),e=u-g-.15-.7*r;float an=6.2832*h21(g+k*13.1+5),s_,c_;sincos(an,s_,c_);e=float2(c_*e.x+s_*e.y,c_*e.y-s_*e.x);
            float len=.50+.26*r.x,t=e.x/len;float d=abs(e.y)-.27*len*(1-t*t)*(1.15-.4*t);[branch]if(abs(t)<1&&d<aa_){float al_=sat(.5-d/aa_)*sm(.40,.52,cov+(r.y-.5)*.62);
                float sh=(.30+.95*r.x*r.x)*(e.y*s_>0?1.18:.72)*(.75+.25*sm(.0,.05,abs(e.y)));float3 l=I3(12,17,19,1)+I3(92,112,108,.62)*lit*sh*(.55+.25*k);c=lerp(c,l,al_);}}
        u=mul(RO,u)+float2(7.3,3.1);}
    return c;}
// The red railing behind the plinths: its beams where the arcade's stand (offsets from a panel's own middle), lit from above
float beam(float2 q,float4 b,float s){float2 d=abs(q-b.xy)-b.zw;return sat(.5-max(d.x,d.y*AS)/s);}
float3 rails(float2 p,float3 c){[branch]if(p.y<141||p.y>160||abs(p.x+cam-709.5)<54)return c;float has=SMP(tM1,UV(p),3.2).y;[branch]if(has<.02)return c;
    static const float X[6]={352,458,572,840,951,1060};float s=px(),x=p.x+cam;[loop]for(int i=0;i<6;++i){float u=abs(x-X[i]);[branch]if(u<29){float v=abs(u-9*round(u/9));
        float2 q=float2(u,p.y);float a=0,h=0;
        float y=p.y;float up=v<9?sat(.5-(v-.85)/s)*step(u,20)*sat(.5-max(max(143-y,y-147.5)*1,0)/s):0,lo=sat(.5-(v-.85)/s)*step(u,20)*step(154.5,y);
        a=max(up,lo);h=.50+.35*sat(.85-v);float b=beam(q,float4(0,147.5,23,.52),s);h=lerp(h,1.0-.5*sat(y-147.2),b);a=max(a,b);b=beam(q,float4(0,154.5,23,.52),s);h=lerp(h,1.0-.5*sat(y-154.2),b);a=max(a,b);
        b=beam(q,float4(22.5,151,.52,4),s);h=lerp(h,.62,b);a=max(a,b);b=beam(q,float4(24.8,151,2.6,.9),s);h=lerp(h,1.0-.45*sat(y-150.6),b);a=max(a,b);
        b=beam(q,float4(27,152,1,9),s);h=lerp(h,.70+.35*sat(1-abs(u-27.)*1.4),b);a=max(a,b);b=beam(q,float4(0,143,28.3,1.),s);h=lerp(h,1.65-1.05*sat(y-142.2),b);a=max(a,b);
        float n=.72+.5*fbm(float2(x/2.3,y*1.7),4);c=lerp(c,I3(118,30,24,.52)*h*n*(.75+.25*sm(160,150,y)),a*sm(.02,.07,has));}}
    return c;}
// ---- the stone
float2 rise(float2 p,float l,float e){return float2(SMP(tM2,UV(p+float2(e,0)),l).z-SMP(tM2,UV(p-float2(e,0)),l).z,SMP(tM2,UV(p+float2(0,e)),l).z-SMP(tM2,UV(p-float2(0,e)),l).z)/(2*e);}
float2 fray(float2 w,int o,float e){float n=fbm(w,o);return float2(fbm(w+float2(e,0),o)-n,fbm(w+float2(0,e),o)-n)/e;}
struct D{float3 c;float near_,sp1,temple,flr,flags,solid;};
D drawn(float2 p,float3 t){D d;float3 c=0;float w=0;float4 a=0,b=0;float2 cs=0;float k=lerp(.18,.62,sm(.25,.75,t.z))*lerp(1,.62,SMP(tM2,UV(p),1).x);
    [unroll]for(int i=-4;i<=4;++i){float g=exp(-i*i/9.);float2 u=UV(p+t.xy*i*k);c+=g*SMP(tAlb,u,0).rgb;a+=g*SMP(tM0,u,0);b+=g*SMP(tM1,u,0);cs+=g*float2(SMP(tM2,u,0).x,0);w+=g;}
    c/=w;a/=w;b/=w;cs/=w;float2 n=float2(-t.y,t.x);float3 o=(SMP(tAlb,UV(p+n*1.1),1).rgb+SMP(tAlb,UV(p-n*1.1),1).rgb)*.5;c=max(c+(c-o)*.75*t.z,0);
    [branch]if(p.y>138&&abs(p.x+cam-709.5)>52){a.x+=b.y;b.y=0;}float nr=1-a.x-a.y-a.z-b.w;d.near_=sm(.30,.70,nr);d.sp1=cs.x;d.temple=a.w;d.flr=b.x;d.flags=b.y;float3 soft=SMP(tAlb,UV(p),2.4).rgb;d.c=lerp(soft,c,sat(t.z*1.6+.15+.35*d.sp1));d.solid=sat(nr-cs.x-a.w-b.x-b.y);return d;}
float3 stone(float2 p,D d,float3 t){float2 w=float2(p.x+cam,p.y*AS);float st=sat(d.sp1/max(d.near_,.2));float l=dot(d.c,float3(.3,.59,.11)),mean=al(p,5);
    float v=lerp(l*pow(clamp(.46/max(mean,.05),.6,1.7),.55),l*pow(clamp(.42/max(mean,.05),.55,2.2),.45),st);{float f=al(p,.6)-al(p,2.6),h=al(p,1.6)-al(p,3.6);v=lerp(v*v*1.18*(1+clamp(f*3.2+h*2.2,-.62,.7)),pow(max(l*pow(clamp(.42/max(mean,.05),.7,1.7),.35)+f*.75+h*.22,0),1.45)*1.02+.022,st);}   // the drawing's own light, its dark figures raised a little
    float n=fbm(w*1.3,5),big=fbm(w/float2(23,31)+3,4);float2 g=fray(w*1.3,4,.25);float2 r=-(lerp(.35,1.3,st)*rise(p,lerp(2.2,1.2,st),.45)+lerp(1.5,.9,st)*rise(p,2.8,1.1)+1.0*rise(p,4,2.4));
    float3 N=normalize(float3(clamp(r,-1.,1.)*lerp(1.0,.85,st)-g*.10,.80));
    float2 to=(MOON-p)*float2(1,AS);float dist=length(to);to/=max(dist,1);
    // cracks and pits, sparse, and the damp that ran down
    float2 cq=w/float2(17,21)+(float2(vn(w/6),vn(w/6+7))-.5)*.55;float2 vo=voro(cq);float cr=sm(.045,.008,vo.y)*step(.70,h21(floor(cq*.5)+3))*(1-.6*st);float pit=sm(.74,.84,vn(w*.9+4))*.28;
    float run=sm(.50,.78,fbm(float2(w.x/3.2,w.y/46),4))*(1-.5*st);float a=v*(.62+.76*n)*(1-.55*cr)*(1-pit)*(1-.38*run)*(.72+.56*big);
    float3 tint=lerp(I3(182,180,170,1.),I3(170,176,176,1),st);tint=lerp(tint,I3(122,140,112,1),sm(.52,.72,fbm(w/float2(15,11)+9,4))*sm(120,190,p.y)*.55*(1-st));      // moss, low down
    float sky=.5-.5*N.y,key=pow(sat(dot(N,normalize(float3(-.62,-.62,.48)))),1.3);
    float edge=1-sat((solidity(p+to*2.2,1.5)));float rim=edge*sat(dot(N.xy,to)+.55);                                                      // the moon behind: a cold line round what it passes
    float3 e=I3(112,124,134,.72)*(.45+.55*sky)+I3(204,208,204,1.35)*key+I3(180,198,212,1.9)*rim*exp(-dist/150);
    float foot=sm(196,168,p.y);e*=lerp(.50,1,foot*.7+.3)*(.80+.20*sm(0,60,p.y));
    return a*tint*e;}
// ---- the statues' heads: the fighters' own faces (the select screen's portraits, read from the player's game) cut in the stone
Texture2D tFace:register(t10);   // seven cells of 64x80: colour, and the head's own outline in alpha
// A relief lit as the statues are. v: the drawing's light; r: its slope; edge: 1 at the outline
float3 carved(float2 p,float v,float2 r,float edge,float2 out_){float2 w=float2(p.x+cam,p.y*AS);float n=fbm(w*1.3,5),big=fbm(w/float2(23,31)+3,4);float2 g=fray(w*1.3,4,.25);float3 N=normalize(float3(clamp(r,-1.4,1.4)-g*.07,.80));
    float2 to=(MOON-p)*float2(1,AS);float dist=length(to);to/=max(dist,1);float pit=sm(.76,.86,vn(w*.9+4))*.18;float a=v*(.76+.48*n)*(1-pit)*(.80+.40*big);
    float sky=.5-.5*N.y,key=pow(sat(dot(N,normalize(float3(-.62,-.62,.48)))),1.3),rim=edge*sat(dot(out_,to)+.45);
    return a*I3(170,176,176,1)*(I3(112,124,134,.72)*(.45+.55*sky)+I3(204,208,204,1.35)*key+I3(180,198,212,1.6)*rim*exp(-dist/150))*(.80+.20*sm(0,60,p.y));}
float4 cub(float2 q,float l){float2 z=float2(448,80)/exp2(l);q=q*z/float2(448,80)-.5;float2 i=floor(q),f=q-i,f2=f*f,f3=f2*f,a=(1-f)*(1-f)*(1-f)/6,b=(4-6*f2+3*f3)/6,d=f3/6,g=a+b,h=1-g,s=(i-.5+b/g)/z,t=(i+1.5+d/h)/z;
    return g.y*(g.x*tFace.SampleLevel(S,s,l)+h.x*tFace.SampleLevel(S,float2(t.x,s.y),l))+h.y*(g.x*tFace.SampleLevel(S,float2(s.x,t.y),l)+h.x*tFace.SampleLevel(S,t,l));}
float flum(float2 q){float3 c=cub(q,0).rgb;c+=(c-cub(q,1).rgb)*.55;c=max(c,0);float l=dot(c,float3(.34,.52,.14));
    [branch]if(q.x>256&&q.x<320){float2 a=q-float2(258,2);float m=sm(1.06,.96,length((a-float2(30.8,38.))/float2(10.6,14.4)))*sm(27.2,28.6,a.y+.16*abs(a.x-30));float x=a.x-29.6-.05*(a.y-28);   // the ninja's mask, plain cloth over nose and chin: the photo's shine splits it
        float k=.58-.0036*x*x-.020*max(a.y-42,0)+.20*exp(-x*x/3.5)*sm(41,33,a.y)*sm(27,31,a.y)-.10*exp(-pow((a.y-44.5+.55*x)/1.1,2))*sm(-7,-3,x)*sm(8,2,x)-.15*exp(-pow((abs(x)-3.4-.25*(a.y-34))/1.,2))*sm(29,32,a.y)*sm(40,36,a.y);l=lerp(l,k,m*.88);l*=1-.45*exp(-pow((a.y+.16*abs(a.x-30)-28.)/.9,2))*sm(11.5,9.5,abs(a.x-31));}
    if(q.x<64)l=max(l,.50*sm(50.5,53,q.y-2));return l;}
// Where each stands: the world's column and row of its portrait's corner, native pixels a portrait's pixel, the row its old head ends at
static const float4 HEAD[7]={float4(448.6,34.2,.380,53),float4(558.2,35.3,.355,54),float4(941.2,35.2,.415,49.5),float4(830.3,32.9,.385,55),float4(337.9,30.5,.415,51),0..xxxx,float4(1055.,33.9,.390,54)};
static const float4 ZONE[7]={float4(451,470,33,54.5),float4(558,577,34,54),float4(941.5,966.5,34,47),float4(830,850,32,54),float4(341,357.6,29,47),0..xxxx,float4(1056.5,1074.5,32,55.6)};   // left, right, top, bottom of what the old head leaves
float4 face(float2 p,int i){float4 h=HEAD[i];float2 a=(float2(p.x+cam,p.y)-h.xy)/h.z;[branch]if(any(a<-1.9)||a.x>61.9||a.y>77)return 0;float2 q=a+2+float2(i*64,0);
    float e=.8;float A=cub(q,0).a,al_=sm(.5-.22,.5+.22,A);[branch]if(al_<.004)return 0;float2 o=-float2(cub(q+float2(e,0),1).a-cub(q-float2(e,0),1).a,cub(q+float2(0,e),1).a-cub(q-float2(0,e),1).a);
    float l=flum(q);float2 r=-float2(flum(q+float2(e,0))-flum(q-float2(e,0)),flum(q+float2(0,e))-flum(q-float2(0,e)))/(2*e);
    float v=.075+.62*pow(l,.95);r=r*1.15+o*1.5;float edge=sm(.99,.60,cub(q,1).a);
    al_*=1-sm(-6,0,a.y-(i==4?63:56));return float4(carved(p,v,r,edge,normalize(o+1e-4)),1)*al_;}
// ---- the four-armed one: no portrait of him in the game's files; cut by hand after his face
static const float2 GO=float2(704.6,18.6);
float gs(float x,float w){x/=w;return exp(-x*x);}
float seg(float2 p,float2 a,float2 b){float2 d=b-a;return length(p-a-d*sat(dot(p-a,d)/dot(d,d)));}
float gshape(float2 q){float x=abs(q.x);float top=length(float2(x,q.y+3.2)*float2(1,.98))-7.4,w=q.y<5?lerp(7.25,6.9,sat((q.y+3)/8)):6.9-3.7*pow(sat((q.y-5)/6.4),1.9);return min(top,max((x-w)*.9,max(q.y-11.2,-q.y-3.2)));}   // the head's outline, a signed distance
float ears(float2 q){q.x=abs(q.x);float t=sat((2.-q.y)/5.4);return max(abs(q.x-lerp(7.0,8.7,t))-lerp(1.1,.12,t*t),max(-q.y-3.6,q.y-4.));}
float tail_(float2 q){float t=sat((-9.8-q.y)/11);float w=lerp(2.3,5.6,sqrt(t));return max(abs(q.x)-w,q.y+9.4);}
float goroH(float2 q){float x=abs(q.x),d=gshape(q),h=5.4*sqrt(sat(-d/6.4));                                    // the mass of the head
    h+=1.7*exp(-pow(seg(float2(x,q.y),float2(1.2,-.5),float2(5.6,-2.7))/1.35,2))+.5*gs(x-3.2,1.6)*gs(q.y+4.6,1.3);  // the heavy brow, a V, and the bumps over it
    h-=1.9*gs(x-3.2,1.9)*gs(q.y-.95+.30*(x-3.2),.95);h+=.85*gs(x-3.2,1.15)*gs(q.y-1.15+.22*(x-3.2),.50);            // the slanted eyes, deep under it
    h+=1.5*gs(x,lerp(.8,1.5,sat(q.y/3.4)))*sm(-1.4,.4,q.y)*sm(4.7,3.6,q.y);h+=.85*gs(x-1.55,.7)*gs(q.y-3.3,.75);    // the short flat nose
    h+=1.2*gs(x-5.0,1.4)*gs(q.y-3.2,1.5)+1.0*gs(x-1.5,1.6)*gs(q.y-5.6,1.0);h-=.75*exp(-pow(seg(float2(x,q.y),float2(2.3,3.6),float2(4.4,7.4))/.60,2));   // cheekbones, the thick lip's mass, the folds beside it
    float my=q.y-7.1-.012*x*x;h+=.30*gs(x,2.8)*(gs(my+.8,.6)+1.5*gs(my-1.0,.75));h-=.75*gs(my,.38)*sm(4.0,3.2,x);h-=.30*gs(x,2.0)*gs(q.y-9.1,.5);h+=.7*gs(x,2.6)*gs(q.y-10.4,1.2);
    h-=.5*gs(q.x,.45)*gs(q.y+2.6,1.7);h-=.28*gs(q.y+4.6-.07*x*x,.32)*sm(5.0,3.0,x);h-=.5*gs(x-1.0,.32)*gs(q.y+1.5,.9);return h;}
float4 brute(float2 p){float2 q=(float2(p.x+cam,p.y)-GO)*float2(1,AS);[branch]if(abs(q.x)>12||q.y>14)return 0;float s=.30;
    float d=gshape(q),de=ears(q),dt=tail_(q);float4 o=0;float e=.22;
    float3 lit;float wv=.13*sin(q.y*1.9);
    [branch]if(dt<s){float ph=q.x/lerp(2.3,5.6,sqrt(sat((-9.8-q.y)/11)))*16.+wv*5,st=.5+.5*cos(ph);float bz=.5+.5*sin(q.y*2.3);float a=sm(s,-s,dt);o=float4(carved(p,.13+.17*st*lerp(.7,1,bz),float2(.55*sin(ph)+q.x*.12,-.25*cos(q.y*2.3)),sm(-1.2,0,dt),float2(sign(q.x),0)),1)*a;
        float ring=sm(1.05,.75,abs(q.y+10.3));o=lerp(o,float4(carved(p,.42,float2(q.x*.35,(q.y+10.3)*.7),0,0),1)*a,ring);}
    [branch]if(de<s){float in_=sm(-.25,-.85,de);float a=sm(s,-s,de);float4 k=float4(carved(p,lerp(.40,.13,in_),float2(sign(q.x)*.5,-.2),sm(-.7,0,de),float2(sign(q.x),0)),1)*a;o=o*(1-k.a)+k;}
    [branch]if(d<s){float h=goroH(q);float2 r=-float2(goroH(q+float2(e,0))-goroH(q-float2(e,0)),goroH(q+float2(0,e))-goroH(q-float2(0,e)))/(2*e);float x=abs(q.x);
        float ao=1-.84*gs(x-3.2,2.2)*gs(q.y-.75+.30*(x-3.2),.85);ao*=1-.80*gs(q.y-7.1-.012*x*x,.36)*sm(4.1,3.3,x);ao*=1-.70*gs(x-.85,.45)*gs(q.y-4.2,.38);ao*=1-.28*gs(q.y-8.9,.6)*gs(x,1.9);ao*=1-.30*gs(q.x,.5)*gs(q.y+1.8,1.6);ao*=lerp(1,.60,sm(-1.8,0,d)*sm(-4,3,q.y));
        float lid=gs(x-3.2,1.0)*gs(q.y-1.2+.22*(x-3.2),.34);float v=.44*ao+.30*lid*(1-.75*gs(x-2.9,.42));v*=1-.45*sm(8.5,11.5,q.y);float a=sm(s,-s,d)*(1-sm(10.3,11.6,q.y));float4 k=float4(carved(p,v,r*.62,sm(-1.1,0,d)*sm(5,0,q.y),normalize(q+float2(0,3)+1e-3)),1)*a;o=o*(1-k.a)+k;}
    return o;}
// What the old heads leave to the sky, and the new ones over it
float bald(float2 p){float x=p.x+cam,k=0;[loop]for(int i=0;i<7;++i){float4 z=ZONE[i];k=max(k,step(1,z.y)*sm(-.6,.6,x-z.x)*sm(-.6,.6,z.y-x)*sm(1.2,-1.2,p.y-z.w)*step(z.z-20,p.y));}
    k=max(k,sm(12.4,11.6,abs(x-GO.x))*sm(24.5,22.5,p.y));return k;}
float4 crowns(float2 p){float x=p.x+cam;[branch]if(p.y>62)return 0;[loop]for(int i=0;i<7;++i)[branch]if(ZONE[i].y>0&&x>ZONE[i].x-6&&x<ZONE[i].y+6)return face(p,i);return brute(p);}
float3 cloth(float2 p,D d,float3 t){float2 w=float2(p.x+cam,p.y*AS);float3 c=lin(d.c);float gold=sat(c.g*2.2/max(c.r,.02));float th=.94+.06*sin(w.x*7.3)*sin(w.y*6.1);
    float rail=step(52,abs(w.x-709.5));float red=max(sat((c.r-c.g*3)*2),rail);float fold=.62+.55*sm(.25,.8,vn(float2(w.x/5.5+vn(w/19)*2,w.y/70)));
    float3 k=lerp(I3(146,122,80,.56),lerp(I3(118,20,16,.75),I3(104,24,20,.60),rail),red)*lerp(.45+.9*dot(d.c,float3(.3,.59,.11)),1,red*.6)*fold*th*(.70+.6*fbm(w/2.1,4));k*=1-.55*sm(.55,.75,fbm(w/float2(13,24)+5,4));return k*I3(210,216,216,1.);}
// What stands at the back, in the world's columns, for the shadows it throws: the pixels themselves are hidden where the fighters are
float pole(float x,float c,float w,float s){return sm(w+s,w-s,abs(x-c));}
float stands(float x,float r,float s){x=abs(x-709.5);float o=max(pole(x,197.5,13.5,s),pole(x,307.5,13.5,s));o=max(o,max(pole(x,75,lerp(11,17,sat((r-93)/60)),s)*sm(93-s,93+s,r),pole(x,419,lerp(12,18,sat((r-75)/80)),s)));o=max(o,pole(x,483,20,s));
    float k=x<60?0:x<190?133:x<300?245:357,big=k==0?1.35:1;float u=abs(x-k),t=sat((r-112)/46);o=max(o,pole(u,(5+17*t)*big,(9-3*t)*big,s));o=max(o,pole(u,0,20*big,s)*sm(112+s,112-s,r));o=max(o,max(pole(u,0,33,s),pole(x,75,29,s))*sm(158-s,158+s,r));return max(o,sm(168-s,168+s,r));}
// ---- the ground: rows keep the arcade's bands; what lies in them is laid anew
static const float BACK=193;
float2 lay(float2 p){return float2(p.x+uFloor.x+uFloor.y*p.y+444*0,p.y);}
float3 ground_(float2 p,D d,float3 t){float gx=p.x+uFloor.x+uFloor.y*p.y;float y=p.y;float3 art=d.c;float l=dot(art,float3(.3,.59,.11));
    float z=60/(y-150);float2 w=float2((gx-267)*z,60*z);                    // a plane seen from the fighters' camera
    float n=fbm(float2(gx,y*3)*1.1,5),big=fbm(float2(gx/31,y/9)+4,4);float h=.5,j=0,tone=1;float3 col=1;
    // the paving behind: worn flags
    float pv=sm(217.5,216.5,y);float2 q=w/float2(9.5,3.3)+(float2(vn(w*1.4),vn(w*1.4+5))-.5)*.16;float row=floor(q.y);q.x+=frac(row*.5)+h11(row)*.3;float2 id=floor(q),f=q-id;float2 ed=min(f,1-f)*float2(9.5,3.3);float jd=min(ed.x,ed.y*1.6);
    float je=3600*px()/((y-150)*(y-150));float flag=sm(.05,.55+je*1.3,jd+je*.35),ft=.55+.75*h21(id+11);
    // cobbles: the row at the front, the finer one behind the path
    float cob=max(sm(218.5,219.5,y)*sm(227,226,y),sm(242,243,y)*sm(252,251,y))*sm(.50,.60,al(p,2.6));float big_=step(235,y);float2 cq=float2(gx/lerp(5.2,8.6,big_),(y-(big_?243:219.6))/lerp(3.4,4.4,big_));cq.x+=(vn(cq*1.3)-.5)*.3;float2 vo=voro(cq);float peb=sm(.03,.13,vo.y)*(.62+.55*sat(1-vo.x*1.3)),pt=.55+.7*h21(floor(cq)+2);
    // the medallions, one each 486 columns
    float mx=gx-267.5;mx-=508*round(mx/508);float2 mq=float2(mx/68,(y-234.6)/17.5);float mr=length(mq),ang=atan2(mq.y,mq.x);float e=fwidth(mr)+.004;
    float in_=sm(.90+e,.90-e,mr);float carve=0;carve=max(carve,sm(.020+e,.0,abs(mr-.86)));carve=max(carve,sm(.016+e,.0,abs(mr-.60)));carve=max(carve,sm(.012+e,.0,abs(mr-.24)));
    float sp=abs(frac(ang/PI*8+.5)-.5)/8*PI*mr;carve=max(carve,sm(.010+e*.6,.0,sp)*step(.24,mr)*step(mr,.60)*.8);
    [branch]if(mr>.60&&mr<.86){float k=fret(float2(ang/(2*PI)*28+28,(mr-.62)/.22*.999));carve=max(carve,(1-k)*.55*sm(.62,.63,mr)*sm(.85,.84,mr));}
    float slab=max(sm(.47,.40,al(p,1.6)),in_)*(1-pv);
    float a=l*l*1.15;
    a=lerp(a,.23*ft*(.25+.75*flag),pv*.90);a=lerp(a,.33*pt*(.10+.90*peb),cob);a=lerp(a,.150+.05*n,slab*.85);a*=1+in_*.25;a*=1-.72*carve*in_;
    a*=(.55+.9*n)*(.70+.60*big);
    float2 g=fray(float2(gx,y*3)*1.1,4,.3);float3 N=normalize(float3(-g.x*.16,1,-g.y*.10+.05));
    // the moon behind throws what stands there over the paving, towards the eye
    float s=y-BACK;float sh=s>0?stands(p.x+(MOON.x-p.x)*s*.012+cam,BACK-3-s*3.1,.9+s*.16):1;sh=lerp(sh,.40,sm(22,46,s));
    float3 lit=I3(88,102,116,.50)+I3(190,204,212,1.55)*(1-.86*sh)*(.75+.25*N.x)*(.55+.45*exp(-abs(p.x-MOON.x-60)/260));
    float ao=1-.70*sm(6,0,s);
    float3 tint=lerp(I3(180,176,164,1),I3(166,168,170,1),slab);tint=lerp(tint,I3(108,130,96,1),(1-flag)*pv*.5+.3*sm(.55,.7,fbm(float2(gx/12,y/4),4)));
    float spec=pow(sat(n*.55+.55*sm(.4,.75,big)),5)*(1-sh)*.5;return a*tint*lit*ao+I3(150,176,200,.10)*spec*(peb*cob+flag*pv+slab);}
float3 fog(float2 p,float3 c){float b=(p.y-187)/15;[branch]if(abs(b)<2.4){float x=p.x+cam;float n=fbm(float2(x/82-tim*.035,p.y/24+tim*.012),4)*.65+fbm(float2(x/35-tim*.075,p.y/12),3)*.35;float k=sat(.40+3.3*(n-.5))*exp(-b*b)*.42;c=c*(1-.4*k)+I3(96,112,124,.55)*k;}return c;}
float3 scene(float2 p,M m){float3 t=tangent(p);D d=drawn(p,t);float3 c=0;[branch]if(p.y<62)d.near_*=1-bald(p);
    [branch]if(d.near_<.998){c=hills(p,night(p));c=wood(p,c);c=rails(p,c);}
    [branch]if(d.near_>.002){float s=max(d.sp1+d.temple+d.flr+d.flags+d.solid,.05);float3 k=0;float fl=d.flr/s,cl=d.flags/s;
        [branch]if(fl>.003)k+=ground_(p,d,t)*fl;[branch]if(cl>.003)k+=cloth(p,d,t)*cl;[branch]if(fl+cl<.997)k+=stone(p,d,t)*(1-fl-cl);c=lerp(c,k,d.near_);}
    [branch]if(p.y<62){float4 h=crowns(p);c=c*(1-h.a)+h.rgb;}return fog(p,c);}
float3 floorp(float2 p,M m,float3 c){return c;}
float3 air(float2 p,float3 c){return c;}
)HLSL";
inline constexpr char kMight[] = R"HLSL(// TEST YOUR MIGHT in code alone: the Shrine's yard by the same moon
#define BLOOM .05
#define EXPO 1.25
#define SATU 1.
#define SHADE .8
#define WET 1.9
#define GLOW(x) (sm(.78,1.,aces(x))*.35)
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)-1)*.012
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
static const float2 MOON=float2(196.5,56.5);static const float MR=37.5;
// ---- the sky
float bank(float2 q,int o){float2 w=float2(fbm(q*.6+3.1,3),fbm(q*.6+8.7,3))-.5;return sat((fbm(q+w*1.7,o)*.72+ridge(q*1.9+w,3)*.28-.46)*3.4);}
float crater(float2 q){float s=0,a=1;[loop]for(int i=0;i<3;++i){float2 c=floor(q),f=q-c;float2 r=h22(c+i*7);float d=length(f-.3-.4*r)/(.10+.20*r.x);s+=a*(sm(1.35,1.02,d)*sm(.70,1.02,d)*.8-sm(1.,.5,d)*.55)*step(.35,h21(c+i*3));q=mul(RO,q)*1.9+3.7;a*=.72;}return s;}
float3 night(float2 s){float2 d=(s-MOON)*float2(1,AS);float r=length(d),h=sat(s.y/190);
    float3 c=lerp(I3(7,10,14,1),I3(34,46,56,.9),h*h)+I3(128,148,166,.30)*exp(-max(r-MR,0)/15)+I3(78,98,116,.20)*exp(-r/110);
    [branch]if(r<MR+2){float2 m=d/MR;float z=sat(1-dot(m,m));float2 u=m*(1+.18*(1-sqrt(z)));float mar=sm(.44,.62,fbm(u*1.5+2.3,5)),t=.90+.42*(fbm(u*4+4,6)-.5)-.46*mar*(.7+.6*fbm(u*7+1,4))+.09*crater(u*2.3+1.7)+.06*crater(u*5.3+5);
        c=lerp(c,I3(196,206,214,1.12)*max(t,.16)*(.62+.38*sqrt(z)),aa(r-MR));}
    float2 q=float2(s.x/88+tim*.006+2.3,s.y/30+1.2),dir=normalize((MOON-s)/float2(88,34)+.001);float k=bank(q,6),t=0;[branch]if(k>.003){[loop]for(int i=1;i<=5;++i)t+=bank(q+dir*i*.07,4);}
    float li=exp(-t*.62),near_=exp(-max(r-MR*.5,0)/62);float3 cl=lerp(I3(11,15,20,1),I3(156,168,178,.95),li*(.14+.86*near_));cl+=I3(190,206,220,.5)*pow(sat(1-abs(k-.35)*2.4),3)*near_*li;
    return lerp(c,cl,k*lerp(.92,.20+.75*sm(-.25,.95,d.y/MR),sm(MR+16,MR-6,r)));}
float3 hills(float2 s,float3 c){[unroll]for(int i=0;i<3;++i){float x=s.x+(cam-444)*(.10+.07*i)+i*331;float r=ridgeline(s,150+i*11,58-i*12,x,3.3+i*5,96-i*22);[branch]if(r>.002){float n=fbm(float2(x/9,s.y/7)+i*9,4);float3 k=lerp(I3(36,46,54,.9),I3(14,19,24,1),i*.5)*(.55+.9*n);k=lerp(k,I3(58,72,82,.85),sat((s.y-(128+i*11))/46)*.75);c=lerp(c,k,r);}}return c;}
float2 fray(float2 w,int o,float e){float n=fbm(w,o);return float2(fbm(w+float2(e,0),o)-n,fbm(w+float2(0,e),o)-n)/e;}
float3 fog(float2 p,float3 c){float b=(p.y-187)/15;[branch]if(abs(b)<2.4){float x=p.x+cam;float n=fbm(float2(x/82-tim*.035,p.y/24+tim*.012),4)*.65+fbm(float2(x/35-tim*.075,p.y/12),3)*.35;float k=sat(.40+3.3*(n-.5))*exp(-b*b)*.42;c=c*(1-.4*k)+I3(96,112,124,.55)*k;}return c;}
// ---- the place: every edge is drawn (the game has pixels only where nothing stands before them); columns and rows are the arcade's
// q: the frame at rest. The arcade throws all but the moon 8 rows up when the blows land; read from the floor's first row
float jolt(){float n=0;[unroll]for(int i=0;i<4;++i)n+=SMP(tM1,UV(float2(69+7*i,211.5)),0).x+SMP(tM1,UV(float2(443+7*i,211.5)),0).x;return n>3.5?-8:0;}
static const float2x2 TW=float2x2(.46,.888,-.888,.46);     // the grain runs off the rows and columns, or it shows as dashes
float A(float d){return sat(.5-d/(px()*AS));}
struct E{float a,v,ed,st;float2 r,o;};      // coverage, the drawing's light, how near the outline, plain grey stone; slope; the way out
float wear(float2 q){return (fbm(mul(TW,float2(q.x,q.y*AS))*.55+40,4)-.5)*1.1;}
// A block between two rows, its half widths at each, corners rounded by k: distance and the way out
float3 blk(float2 q,float c,float y0,float w0,float y1,float w1,float k){float t=sat((q.y-y0)/(y1-y0)),x=q.x-c;float2 h=float2(abs(x)-lerp(w0,w1,t),max(y0-q.y,q.y-y1)*AS)+k,m=max(h,0);float l=length(m);
    float2 g=l>1e-3?m/l:(h.x>h.y?float2(1,0):float2(0,1));return float3(l+min(max(h.x,h.y),0)-k,g.x*(x<0?-1:1),g.y*(q.y-y0<y1-q.y?-1:1));}
void put(inout E e,float3 b,float bev,float k,float v,float out_){float a=A(b.x);[branch]if(a<=0)return;float s=sm(-bev,0,b.x);e.a=max(e.a,a);e.v=lerp(e.v,v,a);e.r=lerp(e.r,b.yz*k*s,a);e.ed=lerp(e.ed,out_*sm(-2.4,-.2,b.x),a);e.o=lerp(e.o,b.yz,a);}
void sunk(inout E e,float3 b,float w,float k){float a=A(b.x)*A(-b.x-w);e.r-=b.yz*k*a;e.v*=1+a*(.55*sign(k)*dot(b.yz,float2(.707,.707))-.12);e.v*=1-.10*A(b.x);}                 // a panel let into the face: its four slopes
void cut_(inout E e,float d,float w,float k){e.v*=1-k*sat(.5-(abs(d)-w)/(px()*AS+.25));}                                             // a joint
// What is carved there, from the arcade's own pixels: its lights and its darks, and their slopes
void relief(inout E e,float2 p,float m,float k,float s,float grain){[branch]if(m<=0)return;float f=0,w=0;float2 r=0;[unroll]for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){float g=exp(-(x*x+y*y)*.9);float2 o=float2(x,y)*.36;f+=g*al(p+o,.3);w+=g;}f/=w;
    float d=f-al(p,3.4);d=sign(d)*max(abs(d)-grain,0);r=float2(al(p+float2(.7,0),1.3)-al(p-float2(.7,0),1.3),al(p+float2(0,.7),1.3)-al(p-float2(0,.7),1.3))/1.4;e.v*=lerp(1,clamp(1+d*k,.16,2.1),m);e.r-=r*s*m*sm(grain*.7,grain*2.8,length(r));}
float3 rock(float2 q,E e){float2 w=float2(q.x+cam,q.y*AS),tw=mul(TW,w);tw+=(float2(vn(tw*.8+9),vn(tw*.8+31))-.5)*1.1;float n=fbm(tw*1.3,5),big=fbm(w/float2(23,31)+3,4);float2 g=mul(fray(tw*1.3,4,.25),TW);float3 N=normalize(float3(clamp(e.r,-1.3,1.3)-g*.10,.80));
    float2 to=(MOON-q)*float2(1,AS);float dist=length(to);to/=max(dist,1);
    float2 cq=w/float2(17,21)+(float2(vn(w/6),vn(w/6+7))-.5)*.55;float2 vo=voro(cq);float cr=sm(.045,.008,vo.y)*sm(.62,.76,vn(w/15+61))*(1-.45*e.st);float pit=sm(.26,.08,voro(w*.34+3).x)*sm(.50,.72,vn(tw*.16+5))*.30;
    float run=sm(.50,.78,fbm(float2(w.x/3.2,w.y/46),4))*(1-.5*e.st);float a=e.v*(.62+.76*n)*(1-.55*cr)*(1-pit)*(1-.38*run)*(.72+.56*big);
    float3 tint=lerp(I3(182,180,170,1.),I3(166,173,176,1),e.st);tint=lerp(tint,I3(122,140,112,1),sm(.52,.72,fbm(w/float2(15,11)+9,4))*sm(146,216,q.y)*.55*(1-.7*e.st));
    float sky=.5-.5*N.y,key=pow(sat(dot(N,normalize(float3(-.62,-.62,.48)))),1.3),rim=e.ed*sat(dot(e.o,to)+.35);
    float3 l=I3(112,124,134,.72)*(.45+.55*sky)+I3(204,208,204,1.35)*key+I3(180,198,212,1.9)*rim*exp(-dist/150);
    float foot=lerp(sm(222,194,q.y),1,e.st);l*=lerp(.50,1,foot*.7+.3)*(.80+.20*sm(0,60,q.y));return a*tint*l;}
// A column: round, with the arcade's pale fillet and its dark flute
void column(inout E e,float2 q,float c,float y1){float x=(q.x-c)/14.,d=(abs(x)-1)*14+wear(q)*.35;[branch]if(q.y>y1||d>1)return;float a=A(d);float z=sqrt(sat(1-x*x));e.a=max(e.a,a);
    float v=.31+.17*exp(-pow((x+.40)/.075,2))-.05*exp(-pow((x+.27)/.05,2))-.13*exp(-pow((x-.55)/.17,2))+.05*exp(-pow((x-.86)/.07,2));v*=1-.35*sm(y1-7,y1,q.y);
    e.v=lerp(e.v,v,a);e.r=lerp(e.r,float2(x/max(z,.42)*.62,0),a);e.ed=lerp(e.ed,sm(-3.4,-.2,d),a);e.o=lerp(e.o,float2(x<0?-1:1,0),a);}
void obelisk(inout E e,float2 q,float c,float s){float2 z=float2((q.x-c)*s,q.y);[branch]if(abs(z.x)>32||z.y<88)return;E k=(E)0;float w=wear(q);
    float3 b=blk(z,.2,181,22.5,220,29,2.2);b.x+=w*.6;put(k,b,3,.9,.34,0);
    float t=sat((z.y-96)/85);b=blk(z,lerp(-.2,2.2,t),94,11.6,183,16.4,3.);b.x+=w*.45;put(k,b,1.6,.8,.35,1);
    float arris=7.+1.6*t,sd=sm(-.5,.5,z.x-arris)*A(b.x);k.r+=float2(.42,0)*sd;k.v*=1-.30*sd;k.v+=.16*exp(-pow((z.x-arris+.7)/.6,2))*A(b.x+1)*sm(95,98,z.y);           // the narrow side, and the edge between
    b=blk(z,-.2,91,7.4,95,7.9,1.4);b.x+=w*.3;put(k,b,1.5,.9,.38,1);
    k.r.x*=s;k.o.x*=s;float gc=c-2.2*s;float2 g=(q-float2(gc,117.2))*float2(1,AS);float3 f=blk(q,gc,110.4,6.6,124,6.8,.4);sunk(k,f,1.0,1.1);f=blk(q,gc,113.4,4.1,121,4.2,.3);sunk(k,f,.9,-1.1);cut_(k,box(g,float2(1.7,2.)),.45,.55);
    e.v=lerp(e.v,k.v,k.a);e.r=lerp(e.r,k.r,k.a);e.ed=lerp(e.ed,k.ed,k.a);e.o=lerp(e.o,k.o,k.a);e.a=max(e.a,k.a);}
void wall_(inout E e,float2 q){[branch]if(q.y<184)return;float w=wear(q);
    float3 b=blk(q,267,197.4,400,217,400,.1);put(e,b,2.4,.9,.33,0);
    float row=step(207.5,q.y),j=(q.x-102+row*23)/46.;float jd=abs(j-round(j))*46;cut_(e,jd+w*.25,.18,.62*step(199,q.y));cut_(e,(q.y-207.5)*AS+w*.3,.16,.5);
    b=blk(q,267,189.6,400,197.2,400,.6);put(e,b,1.6,.9,.15,1);e.v*=lerp(1,.62+.5*sm(.12,.2,abs(frac(q.x/3.4)-.5)),A(blk(q,267,192.2,400,195.4,400,.1).x));
    b=blk(q,267,196.7,400,199.2,400,.9);b.x+=w*.35;put(e,b,1.3,1.1,.40,0);
    [unroll]for(int i=0;i<2;++i){float c=i?424:102.2;b=blk(q,c,199,19.5,217,20.5,.8);b.x+=w*.4;put(e,b,1.8,1.,.36,0);sunk(e,blk(q,c,202.5,14.5,213,15.,.4),.9,.9);
        b=blk(q,c,186.6,17.6,189.9,19.2,1.3);b.x+=w*.25;put(e,b,1.7,1.1,.36,1);b=blk(q,c,184.6,15.4,187,15.9,1.);put(e,b,1.2,1.,.38,1);}}
void middle(inout E e,float2 q,float2 p){float c=264.8,w=wear(q);[branch]if(abs(q.x-c)>40)return;column(e,q,263.6,141);
    float3 b=blk(q,263.6,138.6,15.2,141.4,16.2,1.1);put(e,b,1.4,1.,.38,1);b=blk(q,263.8,141,18.4,145,22.6,1.4);b.x+=w*.25;put(e,b,1.8,1.,.36,1);
    b=blk(q,c,186,33.4,220,34.6,1.2);b.x+=w*.45;put(e,b,2.2,1.,.34,0);sunk(e,blk(q,c,190.4,28.4,210,28.9,.4),1.1,1.1);sunk(e,blk(q,c,194.6,22.2,206.2,22.6,.3),1.,-1.0);
    b=blk(q,c,211.2,35.2,220,36.,.8);b.x+=w*.4;put(e,b,1.7,1.,.33,0);
    b=blk(q,c-.4,144.4,24.2,186,30.4,2.4);b.x+=w*.5;put(e,b,2.8,1.,.36,1);e.v*=1-.4*sm(182.5,186,q.y)*A(b.x)*step(q.y,186);
    float2 g=(q-float2(263.4,166.3))/float2(27,12.5);relief(e,p,sm(1.,.72,length(g)),9.,5.5,.005);}
void front(inout E e,float2 q,float2 p){float c=q.x<264.5?178:351,w=wear(q);float2 z=float2(q.x-c,q.y);[branch]if(q.y<203||abs(z.x)>84)return;e.st=1;
    float3 b=blk(z,0,245.5,80,290,80,1.);b.x+=w*.35;put(e,b,1.8,1.,.27,0);b=blk(z,0,231.2,64,237,77,.6);b.x=max(b.x*.8,-9);float3 b2=blk(z,0,236.6,77,290,77,.6);b2.x+=w*.3;put(e,b2,1.8,1.,.27,0);b.yz=float2(z.x<0?-.3:.3,-.95);put(e,b,9.,.8,.30,0);
    e.v*=1-.45*sm(75,65,abs(z.x));
    b=blk(z,0,206.8,65,290,65,.8);float ch=((abs(z.x)-65)+(207-z.y)*AS+3.6)*.707;[flatten]if(ch>b.x)b=float3(ch,.707*(z.x<0?-1:1),-.707);b.x+=w*.3;put(e,b,2.0,1.,.30,0);float in_=A(b.x);
    float x=abs(z.x);sunk(e,blk(float2(x,z.y),49.2,213,10.4,243.4,10.4,.4),1.6,1.35*1);
    float slab=A(blk(z,0,210.4,32.4,290,32.4,.6).x);{float3 f=blk(z,0,210.4,32.4,290,32.4,.6);e.r+=f.yz*sm(-1.7,0,f.x)*slab;}
    float jl=max(sat(.5-(abs(x-33.6)-.62)/(px()*AS+.2))*step(209.6,z.y),sat(.5-(abs(z.y-250.9)*AS-.55)/(px()*AS+.2))*step(33.6,x));jl=max(jl,sat(.5-(abs(z.y-209.9)*AS-.42)/(px()*AS+.2))*step(x,33.6));e.v*=1-.86*jl*in_;
    float2 m=(z-float2(-.5,239.5))*float2(1,1.10);float r=length(m);float2 o=m/max(r,.01);
    float ring=sm(1.5,0,abs(r-24.2));e.r+=o*(r>24.2?1:-1)*.95*ring*sm(.1,.7,abs(r-24.2));e.v*=1+.25*sm(.8,.1,abs(r-24.2));cut_(e,r-25.7,.40,.72);cut_(e,r-22.6,.45,.66);
    float disc=sm(22.4,21.4,r);e.v*=1-.12*disc;relief(e,p,disc,9.5,5.6,.022);}
// The banners: gold and red from the arcade's drawing, its steps smoothed away
float3 banner(float2 q,float2 p,float3 c){float s=q.x<264?-1:1;float x=q.x-(s<0?236.2:291.3);[branch]if(abs(x)>14||q.y<118||q.y>220)return c;float sway=.35*sin(q.y*.16+s)+.25*sin(q.y*.37);
    float d=max(abs(x+sway*.3)-12.6-.25*wear(q),(120.6-1.4*sm(9.4,10.4,abs(x))-q.y)*AS);float n=frac((q.y-122.9)/9.05)*9.05;float tab=max(abs(abs(x)-11.3)-.75,abs(n-4.7)*AS-1.6);
    float a=A(d);[branch]if(a<=0)return c;float f=0,w=0;[unroll]for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){float g=exp(-(i*i+j*j)*.30);float2 o=p+float2(i,j)*.39;float3 k=lin(SMP(tAlb,UV(o),0).rgb);f+=g*sat((k.r-k.g*3)*6)*SMP(tM1,UV(o),0).y;w+=g;}
    f/=w;float2 v=float2(q.x+cam,q.y*AS);float red=sm(.40,.60,f+(fbm(v*1.4,3)-.5)*.22);float th=.94+.06*sin(v.x*7.3)*sin(v.y*6.1),fold=.62+.55*sm(.25,.8,vn(float2(v.x/5.5+vn(v/19)*2,v.y/70)));
    float3 k=lerp(I3(146,122,80,.80),I3(118,20,16,.88),red)*fold*th*(.70+.6*fbm(v/2.1,4));k*=1-.55*sm(.55,.75,fbm(v/float2(13,24)+5,4));k*=1-.35*sm(-1.4,-.2,d);k*=1-.88*A(tab);k*=1-.6*exp(-max(abs(q.x-263.8)-lerp(14,24,sm(139,146,q.y)),0)/2.6);
    return lerp(c,k*I3(210,216,216,1),a);}
// The trees: low behind the wall, tall past the columns, where the wide picture goes on
float grove(float2 q){float x=q.x-267,o=0;static const float4 T[6]={float4(-247,139,33,27),float4(-214,166,26,20),float4(-268,170,30,26),float4(243,133,31,30),float4(209,164,24,19),float4(262,168,30,25)};
    [unroll]for(int i=0;i<6;++i){float2 d=(float2(x,q.y)-T[i].xy)/T[i].zw;o=max(o,1.25-length(d)*.85);}
    o=max(o,(q.y-(181-13*vn(float2(q.x/19+4,2))-6*vn(float2(q.x/7,9))))/16+.35);return sat(o+(fbm(float2(q.x,q.y*AS)/7.5+11,4)-.5)*.95)*sm(.0,.22,o);}
float3 wood(float2 p,float3 c){float cov=grove(p);[branch]if(cov<.03)return c;float2 q=float2(p.x,p.y*AS),to=normalize((MOON-p)*float2(1,AS));
    float clump=fbm(q/8.5+3,4),face=sat(.45+(cov-grove(p+to*float2(3.4,3)))*1.7);float lit=sm(.30,.72,clump)*(.30+.9*face)*(.55+.9*.34);
    c=lerp(c,I3(8,12,15,1)+I3(40,52,54,.55)*lit*fbm(q/1.6,3),sm(.40,.62,cov+(fbm(q/2.1,3)-.5)*.55));
    float2 u=q/2.5;float aa_=px()*AS/2.5;
    [loop]for(int k=0;k<3;++k){float2 i=floor(u),near_=0;[loop]for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){float2 g=i+float2(x,y),r=h22(g+k*31.7),e=u-g-.15-.7*r;float an=6.2832*h21(g+k*13.1+5),s_,c_;sincos(an,s_,c_);e=float2(c_*e.x+s_*e.y,c_*e.y-s_*e.x);
            float len=.50+.26*r.x,t=e.x/len;float d=abs(e.y)-.27*len*(1-t*t)*(1.15-.4*t);[branch]if(abs(t)<1&&d<aa_){float al_=sat(.5-d/aa_)*sm(.40,.52,cov+(r.y-.5)*.62);
                float sh=(.30+.95*r.x*r.x)*(e.y*s_>0?1.18:.72)*(.75+.25*sm(.0,.05,abs(e.y)));float3 l=I3(12,17,19,1)+I3(92,112,108,.62)*lit*sh*(.55+.25*k);c=lerp(c,l,al_);}}
        u=mul(RO,u)+float2(7.3,3.1);}
    return c;}
// ---- the ground: the Shrine's, 26 rows lower
float pole(float x,float c,float w,float s){return sm(w+s,w-s,abs(x-c));}
float stands(float x,float r,float s){float o=max(max(pole(x,102.2,13.5,s),pole(x,424,13.5,s)),pole(x,263.6,14,s));o=max(o,pole(x,264.4,lerp(24,31,sat((r-144)/42)),s)*sm(144-s,144+s,r));o=max(o,max(pole(x,207.5,lerp(11,16,sat((r-94)/85)),s),pole(x,322.5,lerp(11,16,sat((r-94)/85)),s))*sm(92-s,92+s,r));
    o=max(o,max(pole(x,207.5,28,s),pole(x,322.5,28,s))*sm(181-s,181+s,r));o=max(o,pole(x,263.8,40,s)*sm(120-s,120+s,r)*.9);return max(o,sm(190-s,190+s,r));}
static const float BACK=190;
float3 ground_(float2 q_){float2 p=q_-float2(0,26);float gx=p.x+uFloor.x+uFloor.y*p.y;float y=p.y;float l=.44;
    float z=60/(y-150);float2 w=float2((gx-267)*z,60*z);                    // a plane seen from the fighters' camera
    float n=fbm(float2(gx,y*3)*1.1,5),big=fbm(float2(gx/31,y/9)+4,4);float h=.5,j=0,tone=1;float3 col=1;
    // the paving behind: worn flags
    float pv=sm(217.5,216.5,y);float2 q=w/float2(9.5,3.3)+(float2(vn(w*.42),vn(w*.42+5))-.5)*.20;float row=floor(q.y);q.x+=frac(row*.5)+h11(row)*.3;float2 id=floor(q),f=q-id;float2 ed=min(f,1-f)*float2(9.5,3.3);float jd=min(ed.x,ed.y*1.6);
    float je=3600*px()/((y-150)*(y-150));float jx=px()*abs(gx-267)*60/((y-150)*(y-150)),flag=sm(.05,.55+je*1.3,ed.y*1.6+je*.35)*lerp(sm(.05,.55+jx*1.3,ed.x+jx*.35),.8,sat(jx*.8-.5)),ft=.55+.75*h21(id+11);
    // cobbles: the row at the front, the finer one behind the path
    float cob=max(sm(218.5,219.5,y)*sm(227,226,y),sm(242,243,y)*sm(252,251,y));float big_=step(235,y);float2 cq=float2(gx/lerp(5.2,8.6,big_),(y-(big_?243:219.6))/lerp(3.4,4.4,big_));cq.x+=(vn(cq*1.3)-.5)*.3;float2 vo=voro(cq);float peb=sm(.03,.13,vo.y)*(.62+.55*sat(1-vo.x*1.3)),pt=.55+.7*h21(floor(cq)+2);
    // the medallions, one each 486 columns
    float mx=gx-267.5;mx-=508*round(mx/508);float2 mq=float2(mx/68,(y-234.6)/17.5);float mr=length(mq),ang=atan2(mq.y,mq.x);float e=fwidth(mr)+.004;
    float in_=sm(.90+e,.90-e,mr);float carve=0;carve=max(carve,sm(.020+e,.0,abs(mr-.86)));carve=max(carve,sm(.016+e,.0,abs(mr-.60)));carve=max(carve,sm(.012+e,.0,abs(mr-.24)));
    float sp=abs(frac(ang/PI*8+.5)-.5)/8*PI*mr;carve=max(carve,sm(.010+e*.6,.0,sp)*step(.24,mr)*step(mr,.60)*.8);
    [branch]if(mr>.60&&mr<.86){float k=fret(float2(ang/(2*PI)*28+28,(mr-.62)/.22*.999));carve=max(carve,(1-k)*.55*sm(.62,.63,mr)*sm(.85,.84,mr));}
    float slab=max(1-cob,in_)*(1-pv);
    float a=l*l*1.15;
    a=lerp(a,.23*ft*(.25+.75*flag),pv*.90);a=lerp(a,.33*pt*(.10+.90*peb),cob);a=lerp(a,.150+.05*n,slab*.85);a*=1+in_*.25;a*=1-.72*carve*in_;
    a*=(.55+.9*n)*(.70+.60*big);
    float2 g=fray(float2(gx,y*3)*1.1,4,.3);float3 N=normalize(float3(-g.x*.16,1,-g.y*.10+.05));
    // the moon behind throws what stands there over the paving, towards the eye
    float s=y-BACK;float sh=s>0?stands(p.x+(MOON.x-p.x)*s*.012,BACK+23-s*3.1,.9+s*.16):1;sh=lerp(sh,.40,sm(22,46,s));
    float3 lit=I3(88,102,116,.50)+I3(190,204,212,1.55)*(1-.86*sh)*(.75+.25*N.x)*(.55+.45*exp(-abs(p.x-MOON.x-60)/260));
    float ao=1-.70*sm(6,0,s);
    float3 tint=lerp(I3(180,176,164,1),I3(166,168,170,1),slab);tint=lerp(tint,I3(108,130,96,1),(1-flag)*pv*.5+.3*sm(.55,.7,fbm(float2(gx/12,y/4),4)));
    float spec=pow(sat(n*.55+.55*sm(.4,.75,big)),5)*(1-sh)*.5;return a*tint*lit*ao+I3(150,176,200,.10)*spec*(peb*cob+flag*pv+slab);}
float3 scene(float2 p,M m){float j=jolt();float2 q=float2(p.x,p.y-j);float3 c=0;E f=(E)0,e=(E)0;front(f,q,p);
    [branch]if(f.a<.998){middle(e,q,p);[branch]if(e.a<.998){E b=(E)0;wall_(b,q);column(b,q,102.2,185);column(b,q,424,185);obelisk(b,q,207.3,1);obelisk(b,q,322.7,-1);
            [branch]if(q.y>216){c=ground_(q);}else [branch]if(b.a<.998){c=hills(q-float2(0,16),night(p));c=wood(q,c);}
            [branch]if(b.a>.002)c=lerp(c,rock(q,b),b.a);c=banner(q,p,c);}
        [branch]if(e.a>.002)c=lerp(c,rock(q,e),e.a);
        c=fog(q-float2(0,27),c);float2 z=float2(abs(q.x-(q.x<264.5?178:351)),q.y);float d=max(z.x-78,(212-z.y)*AS);c*=1-.42*exp(-max(d,0)/5)*sm(206,224,q.y);}
    [branch]if(f.a>.002)c=lerp(c,rock(q,f),f.a);return c;}
float3 floorp(float2 p,M m,float3 c){return c;}
float3 air(float2 p,float3 c){return c;}
)HLSL";
inline constexpr char kPit[] = R"HLSL(// THE PIT: today's storm stays (its moon, clouds, lightning); the bridge is rebuilt. 0 carved bridge, 1 + guardian lanterns, 2 + the living abyss
#define BLOOM .12
#define EXPO 1.2
#define SATU 1.0
static const float2 SUN=float2(195,57);static const float BX=uMore.y;        // the strike now: uMore = how strong, its column, its shape; the clouds glow from inside at 438 all the time
float bolt(float2 p,float x0,float y0,float y1,float seed,float slant){float t=sat((p.y-y0)/(y1-y0));float x=x0+slant*t+(fbm(float2(p.y/17,seed),4)-.5)*44*sm(0,.12,t)+(fbm(float2(p.y/4.2,seed+5),2)-.5)*7;return abs(p.x-x)+max(0,y0-p.y)*2+max(0,p.y-y1)*2;}
float3 flash(float2 p,out float core){float d=bolt(p,BX,-30,300,31.7+uMore.z,14);float b1=bolt(p,BX+6,72,150,12.3+uMore.z,54)*1.5,b2=bolt(p,BX+2,58,134,47.9+uMore.z,-52)*1.6;core=sm(1.0,.15,d)+.7*sm(.8,.1,b1)+.6*sm(.8,.1,b2);return rgb(150,140,255)*(.75*exp(-d/7)+.3*exp(-min(b1,b2)/6)+.22*exp(-d/40));}
float3 skyc(float2 o,M m){float2 p=o+float2(0,uMore.w);float v=al(o,0);float2 q=float2(p.x/92+tim*.012,p.y/34);float in_=.95*halo(p,float2(438,70),92)+.6*halo(p,float2(96,122),70)+.35*halo(p,SUN,80);float2 k=clouds(q*float2(1,1.5)+12,float2(.5,-.6),.40);
    float3 c=lerp(rgb(7,9,24),lerp(rgb(9,11,28),rgb(58,62,114),k.y),k.x)*lerp(.6,.85,sat(p.y/160));c+=rgb(150,140,255)*in_*pow(sat(k.x),1.6)*.42;
    float d=length((p-SUN)*float2(1,AS));float3 mo=0;[branch]if(d-42<px()){float2 mq=(p-SUN)*float2(1,AS)/42;mo=rgb(222,226,246)*(.55+.6*fbm(mq*3.2+3,5)-.42*sm(.47,.62,fbm(mq*1.5+7,4)))*1.1;}c+=rgb(170,180,240)*.16*exp(-max(d-42,0)/26);c=lerp(c,mo,aa(d-42)*(1-k.x*.45));
    [branch]if(m.cloud>0){float3 cl=lerp(rgb(9,10,24),rgb(196,198,246),pow(sat(v*1.35),1.5))*(.30+1.25*sat(in_));float3 N=bump(o,3,.2,p);cl*=.75+.6*sat(dot(N,normalize(float3(BX-p.x,60-p.y,60))));c=lerp(c,cl,m.cloud);}
    if(uMore.x>.004){float co;float3 f=flash(p,co)*uMore.x;c+=f*(1-m.cloud*.55);c+=rgb(240,238,255)*5*co*uMore.x*(1-m.cloud*.8);}
    // the ranges past the abyss
    int n=0==2?4:2;[loop]for(int i=0;i<n;++i){float ii=0==2?i:i+2;float hh=0==2?(74-ii*15):(46-ii*8),base=226;float x=p.x+cam*.04*(ii+1)+ii*91+30;float a=ridgeline(p,base,hh,x,31.+ii*7,74-ii*9);float f2=.2+.22*ii;float3 mt=lerp(rgb(40,43,80),rgb(6,8,20),f2)+rgb(150,140,255)*.35*uMore.x*exp(-abs(p.x-BX-10)/70)*sat((fbm(float2(x/6,p.y/8),4)-.4)*3);
        if(0==2&&(i==1||i==2)){float ox=i==1?118:338;float ow=ox+cam*.04*(ii+1)+ii*91+30;float oy=base-karst(ow,31.+ii*7,74-ii*9)*hh+4;float3 g=pagoda(p,float2(ox,oy),i==1?9:12,i==1?7:5);c=lerp(c,mt*.55,g.x);c+=rgb(255,160,70)*2.6*g.y*g.x;}
        c=lerp(c,mt,a*(.25+.75*sm(base-4,base-62+ii*8,p.y)));[branch]if(band_(p.y,base-30+ii*7,17)){float fg=sat(fbm(float2(x/58+tim*.03,p.y/10+i*5),5)*2.2-.72)*exp(-pow((p.y-base+30-ii*7)/17,2));c=lerp(c,rgb(108,114,168)*.62,fg*.62);}}
    return c;}
static const float LS=0>0?133.:9999.;
float2 lampAt(int i){return float2(i*LS-fmod(cam,LS)+20-LS,178);}
float3 lampL(float2 p,float3 N,float z){float3 L=0;
    return L;}
float3 stone(float2 p,float3 a,float3 N){float lt=1+0*p.x;float3 L=rgb(66,76,128)*.75*(1+.5*sat(-N.y));L+=rgb(186,182,255)*sat(dot(N,normalize(float3(BX-p.x,-120,70))))*(.45+2.1*(.4+.6*uMore.x)*exp(-pow((p.x-BX)/130,2)));L+=rgb(190,204,246)*.55*sat(dot(N,normalize(float3(SUN.x-p.x,-150,90))));return a*(L+lampL(p,N,16));}
float3 scene(float2 p,M m){float open=sat(m.sky+m.cloud+m.moon+m.far);float3 c=0;[branch]if(open<1){float3 a=alb(p,0);M n1=masks(p,1.6);float ed=sm(.03,.30,sat(n1.sky+n1.cloud+n1.moon+n1.far));float3 N=normalize(lerp(bump(p,3.4,.35,p+float2(cam,0)),float3(0,-.1,1),ed));a=min(a,lerp(9,alb(p+float2(p.x<267?-1.5:1.5,1),1.5)*1.15+.02,ed));c=stone(p,lerp(a,lum(a),.35),N);float gold=sat((a.r-a.b*1.7)*9)*m.solid*step(p.y,190);c=lerp(c,c*float3(1.35,1.05,.6),gold*.6);
    }[branch]if(open>0)c=lerp(c,skyc(p,m),open);
    return c;}
float deck(float2 p){float u=min(p.x+cam-14,1262-p.x-cam);return u<12?999:u<102?max(222.2-.411*(u-12),187):203.6;}      // where the walk begins: at the ends, along the foot of the leaning stones
float3 floorp(float2 p,M m,float3 c){float dk=deck(p),u=min(p.x+cam-14,1262-p.x-cam);float en=step(12,u)*aa(12-u)*m.solid;
    float wx=p.x+cam;float yt=204,yf=221.5,yb=236.5;float3 k;[branch]if(m.flr<=0&&!(m.solid>0&&u>=12&&p.y>=dk-.5))return c;
    if(p.y<yf){G g=slabs(p,120,100,float2(58,22),1.0,.72,12);float3 V=0;float3 al0=rgb(92,94,106);float3 a=al0*g.tone*(1-.75*g.joint);float mo=sat(g.joint*.9+sm(.56,.72,fbm(g.w*.05+4,5)))*sm(.35,.6,fbm(g.w*.09+9,3));a=lerp(a,rgb(46,70,48)*(.6+.6*fbm(g.w*1.2,3)),mo*.7);
        float3 n=normalize(float3(g.n.x,g.n.z*.8-.55,1));k=stone(p,a,n)+a*rgb(150,150,235)*.5;float w=g.wet;float3 rn=lerp(g.n,float3(0,-1,0),.85*w);
        float2 rq=g.w/float2(9,9);float2 ri=floor(rq);float2 rr=h22(ri+floor(tim*2+h21(ri)));float rd=length((frac(rq)-.3-.4*rr));float rg=sm(.05,0,abs(rd-.18-.1*rr.x))*step(rr.x,.45);rn.x+=rg*.12*w;
        float3 rf=reflect2(p,yt,4.2,rn,lerp(.55,.10,w),1);k=k*(1-.5*w)+rf*lerp(.22,.75,w)+rgb(190,196,255)*rg*.10*w;float4 ft=feet(p,rn,lerp(.7,.25,w),1,218);k=lerp(k,ft.rgb*.35+k*.3,ft.a*.5);k*=1-.62*en*exp(-max(p.y-dk,0)/2.6);float lip=sm(yf-1.6,yf-.2,p.y);k=lerp(k,k*1.35+rgb(170,176,240)*.12,lip);}
    else if(p.y<yb){ // the face: cut blocks with a band of squared spirals between two mouldings, a boss at every pier
        float h=(p.y-yf)/(yb-yf);float bay=170;float bx=fmod(wx+40+bay*4,bay)-bay*.5;float2 fu=float2(wx/9.4,(h-.22)/.56);float2 e=float2(.05,0);float inb=step(.22,h)*step(h,.78);float f0=fret(fu),fx=fret(fu+e.xy),fy=fret(fu+float2(0,.06));float3 n=float3(0,-.05,1);float rel=1;
        if(inb>0){n=float3((f0-fx)*1.1,(f0-fy)*1.1-.05,1);rel=.38+.72*f0;}else{float mh=h<.22?h/.22:(h-.78)/.22;n=float3(0,lerp(-1.1,1.1,mh),1);}
        float br=length(float2(bx,(p.y-(yf+yb)*.5)*AS));float bs=aa(br-8.6);if(bs>0){float rr=br/8.6;n=normalize(float3(bx/8.6*rr*1.2,(p.y-(yf+yb)*.5)/7.3*rr*1.2,1));float yy=yin(float2(bx,(p.y-(yf+yb)*.5)*AS)/6.4);rel=rr<.76?lerp(.35,1.05,sat(yy)):.95;}
        float jx=abs(frac(wx/42.5+.5)-.5)*42.5;float jt=sm(.7,.2,jx)*(1-bs);float n0=fbm(float2(wx,p.y)*.55,5);n.xy+=(float2(fbm(float2(wx+.4,p.y)*.55,4),fbm(float2(wx,p.y+.4)*.55,4))-fbm(float2(wx,p.y)*.55,4))*2.2;float3 a=rgb(92,92,102)*rel*(.55+.85*n0)*(1-.7*jt);
        float drip=sm(.52,.75,fbm(float2(wx/5,p.y/38),4));a*=1-.45*drip;a=lerp(a,rgb(42,66,44)*(.5+n0),sat(sm(.5,.72,fbm(float2(wx/22,p.y/9),4))*.75));k=stone(p,a,normalize(n))*1.7+a*rgb(110,120,190)*.35;k*=lerp(1.,.8,h);k+=rgb(170,180,240)*.10*sm(.12,0,h);k+=rgb(150,160,230)*.16*drip*sat(n0*2-1);}
    else{ // the vaults below, sinking into the dark
        float3 a=alb(p,0);float3 N=bump(p,3.4,.5,p+float2(cam,0));k=stone(p,lerp(a,lum(a),.4)*.8,N)*lerp(.75,.25,sat((p.y-yb)/18));k*=sm(yb-1,yb+4,p.y)*.8+.2;}
    float sel=max(m.flr,m.solid*step(12,u)*aa((dk-p.y)));if(p.y>=yf-1&&p.y<yb&&u>=12)sel=1;return lerp(c,k,sel);}
float3 air(float2 p,float3 c){float r=rainf(p,2.6,30,.17,3)*.5+rainf(p*1.7,2.9,34,.15,9)*.32+rainf(p*.62,3.2,34,.19,5)*.5;c+=rgb(170,180,240)*r*.42;float f=sat(fbm(float2(p.x/70+cam/70+tim*.05,p.y/14),5)*2-.8);c=lerp(c,rgb(84,92,150)*.5,f*(exp(-pow((p.y-200)/12,2))*.35+sm(234,254,p.y)*.7));
    return c;}
)HLSL";
inline constexpr char kLair[] = R"HLSL(// MK2's LAIR, the dungeon: one cold lamp high on the left rakes the near pier, the chains' and the bones' long shadows on it, the tunnels black with a breath of mist, wet slabs. Layers: tunnels (sky), the wall behind (trees), the near piers (wall), floor, bones, chains and plinths (flags)
#define BLOOM .055
#define EXPO 1.3
#define SATU .92
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)+h21(floor(sp.xy*1440/res.y/1.4)+91.3)-1.5)*.026*(.35+.65*sat(1-hot))
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
#define DN (FRONT-269.8)      // from the sheet's camera, 372: the piers and what hangs on them; the wall behind; a row of the floor
#define DB (uWall+85)
float row(float y){return (cam-372)*(.311+(y-157)*.0084);}
#define Y0 180.
float open1(float2 p,float l){float2 u=UV(p);return SMP(tM0,u,l).x;}
float prop(float2 p,float l){return SMP(tM1,UV(p),l).y;}
#define FRONT (cam*(.70+.0000675*cam))
#define NM 4
static const float ML[NM]={-259.,0.,254.,513.};static const float MW=187;        // the mouths' left sides on the wall, their width
int mouth(float x){float w=x+uWall;return w<-36?0:w<220?1:w<477?2:3;}
float2 mhole(int i){return float2(ML[i]-uWall,ML[i]+MW-uWall);}
#define NE 8
static const float3 EY[NE]={float3(62,117,.58),float3(118,133,.58),float3(24,134,.58),float3(90,140,.58),float3(150,115,.58),float3(40,104,.58),float3(163,138,.58),float3(134,101,.58)};
float4 eye(int m,int i){float3 e=EY[i];float s=m*8+i;return float4(mhole(m).x+(m&1?e.x:MW-e.x)+(h11(s+3)-.5)*12,e.y+(h11(s+5)-.5)*6,e.z,s);}
float lid(float s){float T=3.2+4.5*h11(s*1.3);float t=frac(tim/T+h11(s*2.9))*T;float shut=sm(.16,.05,abs(t-.16));float away=sm(.62,.70,vn(float2(tim*.11+s*7.3,s)))*step(1.,fmod(s,8));return max((1-shut)*(1-away),.0);}      // they blink; the small ones go and come back
float3 eyesd(float2 p){float3 c=0;int mo=mouth(p.x);[loop]for(int i=0;i<NE;++i){float4 e=eye(mo,i);float2 q=(p-e.xy)*float2(1,AS)/e.z;if(abs(q.x)>26||abs(q.y)>20)continue;float op=lid(e.w);op*=step(.9,min(masks(e.xy-float2(9*e.z,0),0).sky,masks(e.xy+float2(9*e.z,0),0).sky));if(op<=0)continue;q.y/=max(op,.08);float o=h11(e.w*3.7);
    float2 d=float2(abs(q.x)-4.6,q.y);d=float2(d.x*.93+d.y*-.37,d.y*.93+d.x*.37);d=float2(d.x,-d.y);float u=d.x/3.3;float arch=sat(1-u*u);float sh=max(d.y-1.05*arch*(.75+.35*u),-d.y-1.55*arch);float k=aa(sh*e.z*.8)*step(abs(u),1);
    float r=length(d*float2(1,.8));float slit=aa((.42*sat(1-pow(abs(d.y)/1.7,2))-abs(d.x+.1))*-e.z);float3 ir=lerp(rgb(255,34,16)*3.6,rgb(206,4,2)*2.6,sm(.2,2.3,r))*(1-.94*slit)*(.8+.4*sm(.2,.6,vn(float2(atan2(d.y,d.x)*7,e.w))));
    float f=1/(1+dot(q*float2(.62,1),q*float2(.62,1))*.045);float skin=fbm(q*float2(.55,.8)+e.w*9,4);                       // a red breath of light on a brow and a muzzle, no more
    c+=op*rgb(255,16,6)*(.030*f*f*f*e.z+.10*pow(sat(skin*1.7-.55),2)*pow(f,5)*e.z)*(1+o*.4);c+=op*rgb(255,10,4)*.26*exp(-dot(d,d)/7);c=lerp(c,ir,k);}
    return c;}
// The art's own relief, from the logarithm of its light (Masks): what stands out at three sizes, the slow shading left out
float2 rise(float2 p,float l,float e){return float2(SMP(tM2,UV(p+float2(e,0)),l).z-SMP(tM2,UV(p-float2(e,0)),l).z,SMP(tM2,UV(p+float2(0,e)),l).z-SMP(tM2,UV(p-float2(0,e)),l).z)/(2*e);}
float2 relief(float2 p){return clamp(-.812*(1.1*rise(p,.7,.3)+.4*rise(p,2.6,.8)+.7*rise(p,4.2,2.4)-2.2*rise(p,5,8)),-.34,.34);}
// The light painted into the art, taken out in part: the piers' (Masks keeps their share), the wall's behind them (the rest of the light up there), the slabs'
float plain(float2 p,bool fl,float mid){float2 v=0;[unroll]for(int i=0;i<5;++i){float2 q=p+(i==1?float2(14,0):i==2?float2(-14,0):i==3?float2(0,14):i==4?float2(0,-14):0);float2 u=UV(q);float4 a=SMP(tM0,u,5);float w=SMP(tM2,u,5).w;v+=fl?float2(al(float2(q.x,clamp(q.y,Y0+9,248)),5),1):mid>.5?float2(max(al(q,5)-w,0),a.z):float2(w,a.w);}
    return pow(clamp((fl?.205:mid>.5?.197:.272)/(v.x/max(v.y,.02)+.03),.5,2.4),1.1);}
struct Q{float3 P,N;float gl;float3 d,s;};
void pl(inout Q q,float3 at,float3 c,float r,float wrap){at.y*=AS;float3 D=at-q.P;float l=length(D);D/=l;float n=sat((dot(q.N,D)+wrap)/(1+wrap));float3 e=c/(1+l*l/(r*r));
    q.d+=e*n;float3 H=normalize(D+normalize(float3(0,-.12,1)));q.s+=e*pow(sat(dot(q.N,H)),lerp(5,160,q.gl*q.gl))*lerp(.6,7,q.gl)*sat(n*4);}
// The lamp goes with the near pier; what hangs 22 off the stone stops it. Past the picture's edge nothing is known: no shadow from there
#define LX 126.
#define LAMP float3(LX-DN,-110,150)
float cast(float3 P){float t=(22-P.z)/(150-P.z);[branch]if(P.z>20)return 1;float2 q=lerp(float2(P.x,P.y/AS),LAMP.xy,t);return 1-.93*prop(q,.3+t*1.5)*sm(0,.04,t)*sm(uOff,uOff+12,q.x);}
float3 skyc(float2 p){return I3(3,4,5,.3)+I3(70,90,90,.10)*sm(100,190,p.y)*fbm(float2(p.x+DB,p.y)/float2(40,18)+tim*.03,5);}
float3 scene(float2 p,M m){float open=m.sky;open=sat(lerp(open,open/max(1-m.solid,.05),sm(.55,.25,m.solid)));float3 c=0;
    [branch]if(open<.997){float f=m.flr,bk=m.trees,ps=m.flags;bool fl=f>.5;float3 lo=alb(p,2.4),hue=fl?alb(p,3.4):lerp(lo,alb(p,1),ps);float l0=lum(alb(p,fl?.4:.3*bk)),l1=l0+(l0-lum(lo))*(fl?.9:.5)*(1-.4*bk);float3 a0=max(l1,l0*.3)*hue/max(lum(hue),.0005);a0*=lerp(1,plain(p,fl,bk),sat(m.temple+bk+f));
        float3 a=lerp(lum(a0).xxx,a0,fl?lerp(1.1,.5,sm(168,200,p.y)):lerp(.7,.4,bk))*lerp(lerp(float3(1,.99,.95),float3(.8,.84,.82),bk),float3(1,1.04,.95),f);
        float z=100/max(p.y-112,2),k=1.1*(fl?sat(1.5-z*.5):lerp(1,.5,bk));float2 w=fl?float2((p.x-267+row(p.y))*z+411.3,z*200):p+float2(ps>.5?457+(p.y<197?DN:row(p.y)):274.2+(bk>.5?DB:DN),0),g=(w+0)*1.4;
        float n0=fbm(g,5);float2 gr=float2(fbm(g+float2(.22,0),5)-n0,fbm(g+float2(0,.22),5)-n0)*k;a*=1+(n0-.5)*1.1*k;a*=1-.45*sm(.42,.68,fbm(w/float2(46,38)+7,5));
        [branch]if(p.y<Y0&&!fl)a*=1-.616*sm(.17,.40,fbm(float2(w.x/2.6,w.y/70)+3,4)*fbm(w/float2(30,60)+5,3))*sm(Y0,Y0-24,p.y);
        float2 rl=relief(p)*(fl?2:1);Q q;q.gl=.35;q.d=0;q.s=0;q.P=fl?float3(p.x,(Y0+30)*AS,max(.01,90*sat((p.y-Y0)/(254-Y0)))):float3(p.x,p.y*AS,22*ps-110*bk);q.N=normalize(fl?float3(rl.x*.55-gr.x*.7,-1,.22+rl.y*.5-gr.y):float3(rl-gr*.7,.62));
        float ao=1-.75*sat((prop(p,4.6)*.5+prop(p,5)*.7)*1.1)*(1-ps)*(1-.5*f)-.35*bk*(1-sat(SMP(tM0,UV(p),5).z+open1(p,5)));ao=max(ao*(1-.5*exp(-abs(p.y-Y0)/7)*(1-.5*ps)),.12);
        q.d=lerp(I3(44,54,44,.3),I3(116,126,134,1.3),.5-.5*q.N.y)*(fl?.9:1)*ao;pl(q,LAMP,I3(205,214,216,5.5)*cast(q.P),230,.06);pl(q,float3(735-DN,-110,150),I3(205,214,216,3.6),230,.06);
        c=a*q.d*(.35+.65*ao)+q.s*.22*lerp(1,.6,bk)*(.4+1.2*n0)*(.35+1.95*lum(a0));}
    [branch]if(open>.003)c=lerp(c,skyc(p)+eyesd(p)*1.15,open);
    return c;}
float3 calm(float3 c){c.r=min(c.r,max(c.g,c.b)*1.1);return c;}      // the eyes stay in the dark: the wet floor does not carry their red
float3 floorp(float2 p,M m,float3 c){float dark=1-.85*m.shadow*m.flr;[branch]if(m.flr<.004)return c*dark;float2 w=float2((p.x-267+row(p.y))*100/max(p.y-112,2)+411.3,20000/max(p.y-112,2));
    float v=al(p,0),n0=fbm(w*float2(.02,.034)+3.7,6),wet=sm(.50,.58,n0-(v-.3)*.25);float2 rl=relief(p)*2.6*lerp(1,.133,wet);
    float3 rn=float3(rl.x,-1,rl.y);float r=lerp(.16*(.5+v),.55,wet)*lerp(1,.45,sat((p.y-Y0)/54));
    float3 k=c*(1-.55*wet)+calm(reflect2(p,Y0,1.75,rn,lerp(1.05,.10,wet),1))*r;float4 ft=feet(p,rn,lerp(1.1,.15,wet),1,234);k=lerp(k,ft.rgb*.3+k*.2,ft.a*lerp(.16,.5,wet));return lerp(c,k,m.flr)*dark;}
float3 air(float2 p,float3 c){float2 v=(p+float2(-uOff,uMore.w))/SZ-.5;float d=dot(v,v);c*=(1-.85*d)/(1-.55*d);return lerp(c*float3(.97,1,1.05),c,sat(lum(c)*(1-.55*d)*EXPO*6));}
)HLSL";
inline constexpr char kTomb[] = R"HLSL(// MK2's TOMB, the last sun: a low fire behind the arches, the stone cold and against the light. Layers: arches and balustrade (wall), railing and columns (trees), floor, the painted sunset (cloud), the dragons in flight (far)
#define BLOOM .055
#define EXPO 1.25
#define SATU .92
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)+h21(floor(sp.xy*1440/res.y/1.4)+91.3)-1.5)*.026*(.35+.65*sat(1-hot))
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
static const float2 SUN=float2(210,150);
float opn(float2 p,float l){float4 b=SMP(tM1,UV(p),l);return SMP(tM0,UV(p),l).x+b.z;}
float thru(float2 p,float l){float4 a=SMP(tM0,UV(p),l);return sat(a.x+a.y+a.z+SMP(tM1,UV(p),l).z);}   // what is no stone
// The open sky as a lamp: it lights what is beside it, from its side. The masks' ladder ends at 8 pixels: what is farther comes in rings
float spillo(float2 p,float3 N){static const float3 R[4]={float3(12,6,.092),float3(27,8,.041),float3(48,8,.031),float3(78,8,.022)};float s=.272*opn(p,5);[unroll]for(int i=0;i<4;++i)[unroll]for(int k=0;k<int(R[i].y);++k){float a=(k+.5*i)*2*PI/R[i].y;s+=R[i].z*opn(p+R[i].x*float2(cos(a),sin(a)),5);}
    float2 g=float2(opn(p+float2(9,0),5)-opn(p-float2(9,0),5),opn(p+float2(0,9),5)-opn(p-float2(0,9),5));return s*(.35+1.4*sat(dot(N,normalize(float3(g*3,.35)))));}
// The art's own relief, from the logarithm of its light (Masks): what stands out at three sizes, the slow shading left out
float2 rise(float2 p,float l,float e){return float2(SMP(tM2,UV(p+float2(e,0)),l).z-SMP(tM2,UV(p-float2(e,0)),l).z,SMP(tM2,UV(p+float2(0,e)),l).z-SMP(tM2,UV(p-float2(0,e)),l).z)/(2*e);}
float2 relief(float2 p){return clamp(-.812*(1.1*rise(p,.7,.3)+.4*rise(p,2.6,.8)+.7*rise(p,4.2,2.4)-2.2*rise(p,5,8)),-.34,.34);}
// A deck of cloud seen from the ground: it runs away to the horizon
float cd7(float2 q,int w,int o){return sat((fbm(q+float2(fbm(q*.6+3.1,w),fbm(q*.6+8.7,w))*1.7,o)-.40)*2.6);}
float glo(float2 p,float r){return exp(-length((p-SUN)*float2(1,AS))/r);}
float3 skyc(float2 p){float h=sat(p.y/158),v=max(158-p.y,0)*.45+58;float2 q=float2((p.x-267)/v*1.15,330/v)*1.56+float2(tim*.01,0),dir=normalize(float2(-.45,1));
    float d=cd7(q,3,7),s=0;[branch]if(d>.003)[loop]for(int i=1;i<=6;++i)s+=cd7(q+dir*i*.07,3,4);float ky=exp(-s*.55);
    float3 hor=I3(196,84,50,.8),gl=I3(255,150,70,1.1)*glo(p,60),c=lerp(I3(34,30,46,.7),hor,pow(h,2.4))+gl;
    float3 cl=lerp(I3(32,28,40,.7),I3(214,92,56,1),ky*(.25+.75*glo(p,132)))+gl*.35*ky;return lerp(c,lerp(cl,hor,.55*h*h*h),d*.94);}
struct Q{float3 P,N;float gl;float3 d,s;};
void pl(inout Q q,float3 at,float3 c,float r,float wrap){at.y*=AS;float3 D=at-q.P;float l=length(D);D/=l;float n=sat((dot(q.N,D)+wrap)/(1+wrap));float3 e=c/(1+l*l/(r*r));
    [branch]if(at.z<0&&q.P.z>0){float t=-q.P.z/(at.z-q.P.z);float2 k=lerp(q.P.xy,at.xy,t);k.y/=AS;e*=thru(k,3+t*1.2)*step(1,k.y)*sm(2,9,q.P.z);}   // on the floor: through the openings only
    q.d+=e*n;float3 H=normalize(D+normalize(float3(0,-.12,1)));q.s+=e*pow(sat(dot(q.N,H)),lerp(5,160,q.gl*q.gl))*lerp(.6,7,q.gl)*sat(n*4);}
float3 scene(float2 p,M m){M o=masks(p,1.5);if(o.temple+o.flr+o.far+o.solid<.01)m=o;   // the railing and the columns against the sky are out of focus
    float open=sat(m.sky+m.cloud);open=sat(lerp(open,open/max(1-m.solid,.05),sm(.55,.25,m.solid)));float3 c=0;
    [branch]if(open<.997){float f=m.flr,far=m.trees,wl=sat(1-f-far-m.sky-m.cloud-m.far);bool fl=f>.5;float3 a0=alb(p,1.6*far),a=a0;
        a=(lerp(lum(a).xxx,a,.25)*float3(1,1.02,1.05)*(wl*lerp(1.14,.86,sm(60,160,p.y))+f*.9)+lerp(lum(a).xxx,a,.3)*float3(.35,.34,.36)*.86*far);
        float4 mt=float4(.16,.3,1.1,1.5)*(wl+f+float4(.6,1,.5,1)*far);float z=100/max(p.y-112,2),k=mt.z*(fl?sat(1.5-z*.5):1-.4*far);
        float2 w=fl?float2((p.x-267+(cam-855)*(.005835*p.y-.434))*z+uHome-85.5,z*200):p+float2((cam-855)*.7+513,0),g=w*mt.w;
        float n0=fbm(g,5);float2 gr=float2(fbm(g+float2(.22,0),5)-n0,fbm(g+float2(0,.22),5)-n0)*k;a*=1+(n0-.5)*1.1*k;a*=1-.45*sm(.42,.68,fbm(w/float2(46,38)+7,5));
        [branch]if(p.y<203&&!fl)a*=1-.55*sm(.17,.40,fbm(float2(w.x/2.6,w.y/70)+3,4)*fbm(w/float2(30,60)+5,3))*sm(203,179,p.y);
        float2 rl=relief(p)*(fl?1.4:1);Q q;q.gl=.3;q.d=0;q.s=0;q.P=fl?float3(p.x,233*AS,max(.01,90*sat((p.y-203)/51))):float3(p.x,p.y*AS,-110*far);q.N=normalize(fl?float3(rl.x*.55-gr.x*.7,-1,.22+rl.y*.5-gr.y):float3(rl-gr*.7,.62));
        float ao=1;[branch]if(far>.01)ao-=.35*far*(1-thru(p,5.2));ao=max(ao*(1-.5*exp(-abs(p.y-203)/7)),.12);
        q.d=(lerp(I3(70,48,44,.35),I3(98,116,152,.62),.5-.5*q.N.y)*(fl?.9:1)+I3(235,110,64,.8)*spillo(p,fl?float3(0,-.6,.8):q.N))*ao;
        pl(q,float3(SUN,-70),I3(255,120,60,9),260,.06);pl(q,float3(420,-60,190),I3(150,150,190,.55),260,.12);
        c=a*q.d*(.35+.65*ao)+q.s*mt.x*(.4+1.2*n0)*(.35+1.95*lum(a0))+a0*.12*m.far;}
    [branch]if(open>.003)c=lerp(c,skyc(p),open);
    return c;}
float3 floorp(float2 p,M m,float3 c){float dark=1-.85*m.shadow;[branch]if(m.flr<.004)return c*dark;float2 rl=relief(p)*1.2;   // against the light a shadow is black
    float3 rn=float3(rl.x,-1,rl.y);
    float3 k=c+reflect2(p,203,1.75,rn,1.05,1)*.10*(.5+al(p,0))*lerp(1,.45,sat((p.y-203)/54));float4 ft=feet(p,rn,1.1,1,234);k=lerp(k,ft.rgb*.3+k*.2,ft.a*.10);return lerp(c,k,m.flr)*dark;}
float3 air(float2 p,float3 c){float2 v=(p+float2(-uOff,uMore.w))/SZ-.5;float d=dot(v,v);c*=(1-.85*d)/(1-.55*d);return lerp(c*float3(.97,1,1.05),c,sat(lum(c)*(1-.55*d)*EXPO*6));}
)HLSL";
inline constexpr char kTower[] = R"HLSL(// MK2's TOWER, the night watch (the user's picture of 23/12/2026; no moon and no braziers since 24/12): a storm rolling past the great round window, torches on the marble, the carpet deep red. Layers: panelled wall, floor and carpet, the sky (and cloud: the painted one), the gilt panels (sp1), the columns (flags)
#define BLOOM .085
#define EXPO 1.3
#define SATU 1.
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)-1)*.018*(.35+.65*sat(1-hot))
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
static const float C0=361;     // the camera of the sheet
#define WX (267-(cam-C0)*.5333)   // the window's middle: the wall's pace
static const float4 kTorch=float4(-274,-117,119,274);   // from the window's middle
static const float TY=85.;   // a torch's rim
// The art's own relief, from the logarithm of its light (Masks): what stands out at three sizes, the slow shading left out
float2 rise(float2 p,float l,float e){return float2(SMP(tM2,UV(p+float2(e,0)),l).z-SMP(tM2,UV(p-float2(e,0)),l).z,SMP(tM2,UV(p+float2(0,e)),l).z-SMP(tM2,UV(p-float2(0,e)),l).z)/(2*e);}
float2 relief(float2 p){return clamp(-.812*(1.1*rise(p,.7,.3)+.4*rise(p,2.6,.8)+.7*rise(p,4.2,2.4)-2.2*rise(p,5,8)),-.34,.34);}
// The storm. One in two or three spells of 5.2 s has its stroke: the channel fires two to four times within half a second, the cloud's glow dying slower.
// x: the light now, y: the channel's own, z: where on the sky, w: the stroke's seed
float4 stroke(){float T=5.2,k=floor(tim/T),r=h11(k*1.7+3.1);if(r>.58)return 0;float t=(tim/T-k)*T-.4-2.6*h11(k*2.3+1),e=0,b=0;if(t<0)return 0;
    [unroll]for(int i=0;i<4;++i){float s=i*(.075+.06*h11(k+i*5.1)),a=i==0?.55:i==1?1:h11(k*3.7+i)*.8-.1;if(t>s&&a>0){e+=a*exp(-(t-s)/.075);b+=a*exp(-(t-s)/.034);}}
    return float4(e+.22*exp(-t/.42),b*step(h11(k*4.9+2),.55),(h11(k*6.1)-.5)*150,k);}
// Banks of cloud: billows on billows, slowly boiling
float bank(float2 q,int o){float n=fbm(q*.55+3.7,3),b=0,a=.5;float2 u=q*1.15+(float2(fbm(q*.8+float2(3.1,tim*.03),2),fbm(q*.8+float2(8.7-tim*.024,2),2))-.5)*.9;[loop]for(int i=0;i<o;++i){b+=a*(1-pow(sat(voro(u).x*1.15),2));u=mul(RO,u)*2.1+7.7;a*=.5;}return sat((n*1.15+b*.62-.76)*2.7);}
float channel(float2 p,float x,float seed,float y0,float y1,float lean){float t=sat((p.y-y0)/(y1-y0)),c=x+lean*t+(fbm(float2(p.y/26,seed),3)-.5)*46*sm(0,.15,t)+(fbm(float2(p.y/6.5,seed+7),3)-.5)*11+(vn(float2(p.y/1.7,seed+3))-.5)*1.6;return abs(p.x-c)+3*(max(0,y0-p.y)+max(0,p.y-y1));}
float3 skyc(float2 p){float2 s=float2(p.x-(267-(cam-C0)*.44),p.y);float h=sat(s.y/165);float4 f=stroke();
    float2 q=float2(s.x/44+tim*.17,s.y/27+1.6),dir=normalize(float2(-.35,-.94));float d0=bank(q,5),t=0;[loop]for(int i=1;i<=4;++i)t+=bank(q+dir*i*.13,3);
    float n0=d0,li=pow(exp(-t*.95),1.15);   // the heaps, their crowns in the last light, their bellies dark
    float3 c=lerp(I3(40,52,66,.80),I3(108,124,142,.70),sm(.25,.70,fbm(q*float2(.35,.8)+float2(tim*.05,9),4)));c=lerp(c,lerp(I3(17,23,33,1),I3(172,190,210,1.10),li),d0*.97)*lerp(.72,1.10,h);
    float d1=fbm(float2(s.x/62+tim*.27,s.y/20)+7.1+(vn(q*.9)-.5)*.8,5),k1=sm(.48,.68,d1),l1=.25+.5*li;   // ragged scud under them, faster
    float3 g=0;[branch]if(f.x>.002){float2 L=float2(f.z,46+30*h11(f.w*8.3)),D=(s-L)*float2(1,AS);float r=length(D),thin=1-.86*pow(n0,.7)*(1-.55*li);
        g=I3(168,188,255,1)*f.x*(thin*(1.5*exp(-r*r/2600)+.26*exp(-r/80))+.5*exp(-r*r/700)*(.3+.7*li));   // from inside the deck: its thin places burn, its thick ones stay dark
        [branch]if(f.y>.004){float y1=130+60*h11(f.w*9.1),ln=(h11(f.w*5.3)-.5)*70,m=channel(s,f.z,f.w*1.31,34,y1+40,ln);float m2=channel(s,f.z+ln*.25,f.w*2.17+40,64,64+44,34+26*h11(f.w)),m3=channel(s,f.z+ln*.5,f.w*3.03+80,92,92+38,-30-30*h11(f.w+4));
            g+=f.y*(I3(226,232,255,7)*sm(.85,.1,m)+I3(150,170,255,1.)*exp(-m/3.2)+I3(120,140,240,.26)*exp(-m/17)+I3(200,212,255,2.2)*(sm(.55,.05,m2)+.8*sm(.5,.05,m3))+I3(130,150,250,.35)*(exp(-m2/2.4)+exp(-m3/2.4)))*(1-.55*n0);}}
    c+=g;float3 low=lerp(I3(9,13,20,1),I3(66,80,97,.62),l1*l1)*lerp(.8,1.15,h);low+=g*(.16+.5*sm(.72,.50,d1));return lerp(c,low,k1*.62);}
// A flame over (0,0), y up, s its height: a body that leans and tears, licks that leave it. 0..1 and more in its heart
float blaze(float2 q,float s,float w,float seed){q/=s;if(q.y<-.08||q.y>1.25||abs(q.x)>w*1.7)return 0;float t=tim*1.15+seed*7.3;q.x+=((vn(float2(q.y*2.1-t*1.7,seed))-.5)*.34+(vn(float2(q.y*5.3-t*3.1,seed+9))-.5)*.16)*sat(q.y*1.6);
    float y=sat(q.y),e=1-abs(q.x)/(w*(.62+.55*sat(q.y*6))*pow(1-y*.93,.8)+.001),tg=0;[unroll]for(int i=0;i<3;++i){float c=(i-1)*w*.62+(h11(seed+i)-.5)*.1,hh=(i==1?1.:.52+.2*h11(seed*3+i))*(.8+.35*vn(float2(t*1.9,i*7+seed)));tg=max(tg,1-abs(q.x-c*(1-y*.5))/(w*.46*pow(sat(1-y/hh),.7)+.001));}
    float n=fbm(float2(q.x*7+seed,q.y*3.2-t*2.1),4);return sat(max(min(e*2.2,tg*1.15),e*1.5-5*sat(y-.08))+(n-.55)*(1.3+1.5*y)-.06*y)*sm(-.08,.03,q.y);}
float3 heat(float v){return v<=0?0:lerp(I3(236,70,10,.8),lerp(I3(255,122,28,2.),I3(255,204,112,5.2),sm(.55,1,v)),sm(.15,.65,v))*sm(0,.25,v);}
float flick(float i){return .86+.28*vn(float2(tim*3.1,i*13.7))*(.6+.8*vn(float2(tim*7.7,i*5.1+3)));}
// A torch in its iron basket. q: columns, y up in the same unit
void iron(inout float3 c,float d,float3 lit){c=lerp(c,lit,aa(d));}
float3 torch(float2 p,float3 c,float x,float i){float2 q=float2(p.x-x,(TY-p.y)*AS);[branch]if(abs(q.x)>12||q.y<-34||q.y>24)return c;float ax=abs(q.x);
    c*=1-.45*sm(5,0,abs(q.x-1.5))*sm(-31,-22,q.y)*sm(3,-4,q.y);
    float d=max(ax-1.15-.5*sm(-14,-6,q.y),max(q.y+6,-26-q.y));d=min(d,max(ax-lerp(1.4,3.2,sat((q.y+8)/3.)),max(q.y+4.6,-8-q.y)));d=min(d,box(q-float2(0,-25),float2(.8,2.4)));
    float3 m=lerp(I3(20,16,16,1),I3(120,74,40,.55),sat(.35+q.x*.16)*sm(-26,0,q.y));iron(c,d,m);
    float v=blaze(q+float2(0,3.6),20,.27,i);c=lerp(c,0,sat(v*1.2)*.8)+heat(v);
    float b=min(abs(q.y+.2)-.5,abs(q.y+4.4)-.45);b=max(b,ax-4.3);float s=max(min(min(abs(ax-3.9),abs(ax-1.35)),9)-.36,max(q.y-1.6,-5-q.y));iron(c,min(b,s),I3(56,30,16,.8));return c;}
struct Q{float3 P,N;float gl;float3 d,s;};
void pl(inout Q q,float3 at,float3 c,float r,float wrap){at.y*=AS;float3 D=at-q.P;float l=length(D);D/=l;float n=sat((dot(q.N,D)+wrap)/(1+wrap));float3 e=c/(1+l*l/(r*r)*(1+l/(r*2.2)));
    q.d+=e*n;float3 H=normalize(D+normalize(float3(0,-.12,1)));q.s+=e*pow(sat(dot(q.N,H)),lerp(5,160,q.gl*q.gl))*lerp(.6,7,q.gl)*sat(n*4);}
float3 scene(float2 p,M m){float open=sat(m.sky+m.cloud);open=sat(lerp(open,open/max(1-m.solid,.05),sm(.55,.25,m.solid)));float3 c=0;
    [branch]if(open<.997){float f=m.flr;bool fl=f>.5;float col=m.flags;float3 a0=alb(p,0);float l0=lum(a0);a0*=pow(clamp(l0/max(lum(alb(p,4)),.004),.25,3),lerp(.55,.8,f));float red=fl?sm(1.9,3.2,a0.r/max(a0.g,.004)):0,gold=sat(m.sp1+col*sm(1.5,2.6,a0.r/max(a0.b,.004)))*(1-f);
        float3 a=lerp(l0.xxx,a0,.85)*(fl?float3(1.06,.94,.74)*1.55:float3(.98,.80,.73)*1.12);a=lerp(a,lerp(l0.xxx,a0,.9)*float3(1.05,.88,1.18)*1.7,col*(1-gold));a=lerp(a,l0*float3(1.20,.90,.58)*lerp(3.4,6.5,col),gold);a=lerp(a,I3(150,10,30,1)*(.30+17*l0),red);
        float z=100/max(p.y-112,2),k=fl?sat(1.5-z*.5)*(1-.6*red):1;float2 w=fl?float2((p.x-267+(cam-C0)*(.00487*p.y-.256))*z+C0*.9,z*200):p+float2(C0*.6+(cam-C0)*lerp(.5333,.615,col),0),g=w*1.5;
        float n0=fbm(g,5);float2 gr=float2(fbm(g+float2(.22,0),5)-n0,fbm(g+float2(0,.22),5)-n0)*k;a*=1+(n0-.5)*1.15*k;
        float vein=sm(.10,.0,abs(fbm(w/float2(21,17)+float2(fbm(w/9,3),fbm(w/9+7,3))*1.6,5)-.5));a*=fl?1-.35*sm(.42,.68,fbm(w/float2(46,38)+7,5)):(1-.30*sm(.40,.68,fbm(w/float2(30,26)+7,5)))*(1+.55*vein*(1-gold)*(1-.6*col));
        float2 rl=relief(p)*(fl?2:1.25);Q q;q.gl=lerp(fl?.42*(1-red):.32,.5,gold);q.d=0;q.s=0;q.P=fl?float3(p.x,213*AS,max(.01,90*sat((p.y-183)/71))):float3(p.x,p.y*AS,12*col);
        float3 N=fl?float3(rl.x*.55-gr.x*.7,-1,.22+rl.y*.5-gr.y):float3(rl-gr*.7,.62);
        [branch]if(col>.01){float cx=p.x-(267-(cam-C0)*.615);cx-=cx<0?-173:174;N.x+=clamp(cx/17.5,-1,1)*.85*col;N.z*=1-.5*col*sat(abs(cx)/19);}
        q.N=normalize(N);float ao=1-.5*exp(-abs(p.y-181)/6);
        float4 st=stroke();float wd=length((p-float2(WX,96))*float2(1,AS));q.d=(lerp(I3(94,82,78,.60),I3(146,140,148,.92),.5-.5*q.N.y)*(fl?1.2:1)+(I3(120,150,190,.42)*sm(130,40,wd)+I3(168,190,255,1.35)*st.x*(exp(-wd/(fl?95:62))+.05))*(fl?1.25:.25+.75*sat(dot(q.N.xy,normalize(float2(WX,96)-p))+.3)))*ao;   // the window's own light, and its storm's
        [loop]for(int i=0;i<4;++i){float tx=WX+kTorch[i];
            [branch]if(abs(p.x-tx)<170)pl(q,float3(tx,TY-7,fl?26:15),I3(255,160,104,fl?2.6:3.3)*flick(i),fl?46:29,.12);}
        q.s*=fl?.22:1;
        c=a*q.d*(.35+.65*ao)+q.s*lerp(fl?.34*(1-.9*red):.13,.5,gold)*(.4+1.2*n0)*(.35+1.95*l0)*lerp(1,float3(1,.72,.4),gold);
        [branch]if(!fl){[unroll]for(int j=0;j<4;++j)c=torch(p,c,WX+kTorch[j],j);}}
    [branch]if(open>.003)c=lerp(c,skyc(p),open);
    [unroll]for(int j=0;j<4;++j){float a=length((p-float2(WX+kTorch[j],TY-6))*float2(1,AS));c+=I3(255,128,48,.095)*exp(-a/14)*flick(j)*(1-.5*open);}
    return c;}
float3 floorp(float2 p,M m,float3 c){float dark=1-.80*m.shadow;[branch]if(m.flr<.004)return c*dark;float3 a0=alb(p,0);float red=sm(1.9,3.2,a0.r/max(a0.g,.004));float2 rl=relief(p)*2.6;
    float z=100/max(p.y-112,2);float2 w=float2((p.x-267+(cam-C0)*(.00487*p.y-.256))*z,z*200);float wet=sm(.40,.60,fbm(w*float2(.03,.05)+2,4));
    float3 rn=float3(rl.x+.10*(vn(float2(w.x*.35,p.y*1.9))-.5),-1,rl.y+.25*(vn(float2(w.x*.2+4,p.y*2.3))-.5));
    float3 rf=reflect2(p,184,1.75,rn,lerp(.9,.45,wet),1);rf*=min(1,.16/max(lum(rf),.001));   // the wall and the sky, no flame of its own
    float3 k=c+rf*(.5+al(p,0))*lerp(lerp(.55,1.0,wet),.05,red)*lerp(1,.6,sat((p.y-184)/50));float4 ft=feet(p,rn,1.1,1,234);k=lerp(k,ft.rgb*.3+k*.2,ft.a*.18*(1-.7*red));return lerp(c,k,m.flr)*dark;}
float3 air(float2 p,float3 c){float2 v=(p+float2(-uOff,uMore.w))/SZ-.5;float d=dot(v,v);return c*(1-.35*d);}
)HLSL";
inline constexpr char kForest[] = R"HLSL(// MK2's LIVING FOREST, the last light: a low sun in the haze between the trunks, their long shadows on the path, the canopy in the dark. Layers: the haze (sky), far trunks (far), brush (trees), the path (floor), the near trunks: the first ones (temple), those behind (flags)
#define BLOOM .055
#define EXPO 1.25
#define SATU .92
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)+h21(floor(sp.xy*1440/res.y/1.4)+91.3)-1.5)*.026*(.35+.65*sat(1-hot))
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
static const float C0=452;     // the camera of the sheet
#define GONE (cam-C0)
#define PACE (SZ.x<500?float4(.3125,.5,.625,.75):float4(.1855,.407,.555,.703))   // of the planes behind the first one, far to near: the arcade's, and the wide picture's
#define SUN float2(300,150)    // the haze stands still on the screen as the arcade's farthest trunks do, the sun in it
#define Y0 220.
#define YB 207.                // the ground goes on under the brush up to here
// The path's edge: tufts rooted on it and over it, no straight cut. x: with the scenery. rgb: their light, a: their cover; dim: what they keep off the ground
float4 tufts(float2 q,float e,out float dim){float4 o=0;dim=0;[loop]for(int i=0;i<3;++i){float cw=2.1+.5*i;[loop]for(int j=-3;j<=3;++j){float id=floor(q.x/cw)+j,a=h11(id*1.37+i*31.7),cl=sat(vn(float2(id*cw/19+i*5.3,i*3.1))*2.1-.6);
        if(h11(id*2.11+i*17.3)<cl*1.15){float hi=(4.5+10*h11(id*3.7+i))*(.45+.75*cl),rx=(id+a)*cw,ry=Y0-2+i*2.4+(h11(id*5.3+i*7)-.35)*5*cl,t=(ry-q.y)/hi,dx=q.x-rx-(h11(id*7.9+i*3)-.5)*9*t*t-.35*sin(tim*1.3+rx*.11)*t*t;
            dim=max(dim,.75*cl*exp(-abs(q.y-ry-1)/2.6-abs(q.x-rx)/3.2));[branch]if(t>0&&t<1){float k=sat((.62*(1-t*t)+.12-abs(dx))*1.7+.5);float3 g=lerp(I3(34,34,14,.35),lerp(I3(150,150,44,.95),I3(196,140,50,.9),h11(id*9.1)),t*t)*(.2+e*(.3+.85*t));o=lerp(o,float4(g,1),k);}}}}return o;}
float glo(float2 p,float2 c,float r){return exp(-length((p-c)*float2(1,AS))/r);}
float gap(float2 p,float l){return SMP(tM0,UV(p),l).x;}
float thru(float2 p,float l){return dot(SMP(tM0,UV(p),l).xyz,1);}   // where no near trunk stands: what the sun reaches the path by
// The haze as a lamp: it lights what is beside it, from its side. The masks' ladder ends at 8 pixels: what is farther comes in rings
float spillo(float2 p,float3 N){static const float3 R[4]={float3(12,6,.092),float3(27,8,.041),float3(48,8,.031),float3(78,8,.022)};float s=.272*gap(p,5);[unroll]for(int i=0;i<4;++i)[unroll]for(int k=0;k<int(R[i].y);++k){float a=(k+.5*i)*2*PI/R[i].y;s+=R[i].z*gap(p+R[i].x*float2(cos(a),sin(a)),5);}
    float2 g=float2(gap(p+float2(9,0),5)-gap(p-float2(9,0),5),gap(p+float2(0,9),5)-gap(p-float2(0,9),5));return s*(.35+1.4*sat(dot(N,normalize(float3(g*3,.35)))));}
// The art's own relief, from the logarithm of its light (Masks): what stands out at three sizes, the slow shading left out
float2 rise(float2 p,float l,float e){return float2(SMP(tM2,UV(p+float2(e,0)),l).z-SMP(tM2,UV(p-float2(e,0)),l).z,SMP(tM2,UV(p+float2(0,e)),l).z-SMP(tM2,UV(p-float2(0,e)),l).z)/(2*e);}
float2 relief(float2 p){return clamp(-.812*(1.1*rise(p,.7,.3)+.4*rise(p,2.6,.8)+.7*rise(p,4.2,2.4)-2.2*rise(p,5,8)),-.34,.34);}
float3 skyc(float2 p){return lerp(I3(16,12,14,.6),I3(150,94,62,.7),pow(sat((p.y-10)/150),2))*(.5+.8*fbm(p/float2(50,24)+3,5))+I3(255,170,86,3.2)*glo(p,SUN,24)+I3(255,150,84,.7)*glo(p,SUN,80);}
// The sun's light in the haze between the trunks: shafts() of the haze and the far trunks alone
float rays(float2 p){float2 d=(SUN-p)*.9/28;float j=h21(p*res.y/SZ.y),a=0,w=1,t=0;[loop]for(int i=0;i<28;++i){a+=dot(SMP(tM0,UV(p+d*(i+j)),2).xy,float2(1,.35))*w;t+=w;w*=.965;}return a/t;}
struct Q{float3 P,N;float gl;float3 d,s;};
void pl(inout Q q,float3 at,float3 c,float r,float wrap){at.y*=AS;float3 D=at-q.P;float l=length(D);D/=l;float n=sat((dot(q.N,D)+wrap)/(1+wrap));float3 e=c/(1+l*l/(r*r));
    [branch]if(at.z<0&&q.P.z>0){float t=-q.P.z/(at.z-q.P.z);float2 k=lerp(q.P.xy,at.xy,t);k.y=min(k.y/AS,YB-2);e*=thru(k,1.5+t*1.2)*step(1,k.y);}   // on the path: between the trunks only
    q.d+=e*n;float3 H=normalize(D+normalize(float3(0,-.12,1)));q.s+=e*pow(sat(dot(q.N,H)),lerp(5,160,q.gl*q.gl))*lerp(.6,7,q.gl)*sat(n*4);}
float3 scene(float2 p,M m){float back=m.sky+m.far;[branch]if(back>.003){float2 b=SMP(tM0,UV(p),1.7).xy+1e-4;m.far=back*b.y/(b.x+b.y);m.sky=back-m.far;}   // out of the lens's focus
    float open=m.sky;open=sat(lerp(open,open/max(1-m.solid,.05),sm(.55,.25,m.solid)));float f=m.flr;float wx=p.x+GONE;
    [branch]if(p.y>YB-6&&p.y<Y0&&f<.5){float e=sm(YB+4,Y0-1,p.y+11*(fbm(float2(wx/13,p.y/9),4)-.5)+5*(vn(float2(wx/3.1,p.y/2.2))-.5));if(e>.5){m.trees=m.flags=m.temple=m.far=m.sky=0;open=back=0;f=1;}}   // earth between the bushes
    bool fl=f>.5;float wl=sat(1-back-m.trees-f);float3 c=0;
    [branch]if(open<.997){float2 pa=fl&&p.y<Y0?float2(p.x,2*Y0+1-p.y):p;float3 a0=alb(pa,1.7*m.far+.7*m.trees);a0=max(a0+(a0-alb(pa,2.4))*.55*wl,a0*.3);float3 a=lerp(lum(a0).xxx,a0,.7)*float3(1,.97,.93)*(wl+f)+lerp(lum(a0).xxx,a0,.4)*float3(.4,.34,.32)*m.far+lerp(lum(a0).xxx,a0,.8)*float3(.85,.95,.8)*m.trees+a0*m.sky;
        float near=1-m.far;float z=100/max(p.y-112,2);float4 pc=PACE;float way=GONE*(m.flags>.5?pc.w:m.trees<.5?1:p.y<173?pc.x:p.y<182?pc.y:p.y<192?pc.z:1);
        float2 w=fl?float2((p.x-267+GONE*(.00389*p.y+.1495))*z+471,z*200):p+float2(way+(m.flags>.5?275:172),0),g=w*1.3*(fl?float2(1,1):float2(1.7,.38));
        float4 mt=float4(.10,.2,1.5,0)*(wl+f)+float4(.06,.2,.75,0)*(m.far*.3+m.trees);float k=mt.z*(fl?sat(1.5-z*.5):1)*near;
        float n0=.5;float2 gr=0;[branch]if(near>.01){n0=fbm(g,5);gr=float2(fbm(g+float2(.22,0),5)-n0,fbm(g+float2(0,.22),5)-n0)*k;a*=1+(n0-.5)*1.1*k;a*=1-.45*sm(.42,.68,fbm(w/float2(46,38)+7,5))*near;
            [branch]if(p.y<Y0&&!fl)a*=1-.55*sm(.17,.40,fbm(float2(w.x/2.6,w.y/70)+3,4)*fbm(w/float2(30,60)+5,3))*near*sm(Y0,Y0-24,p.y);}
        float2 rl=relief(p)*(fl?2:1)-.6*rise(p,.3,.3)*wl;Q q;q.gl=mt.y;q.d=0;q.s=0;
        q.P=fl?float3(p.x,(Y0+30)*AS,max(.01,90*sat((p.y-YB)/(254-YB)))):float3(p.x,p.y*AS,-260*m.far-110*m.trees);q.N=normalize(fl?float3(rl.x*.55-gr.x*.7,-1,.22+rl.y*.5-gr.y):float3(rl*(1-m.far*.5)-gr*.7,.62));
        float ao=max((1-.35*(1-thru(p,5))*sat(m.far+m.trees))*(1-(fl?.55*exp(-max(p.y-YB,0)/6):.3*exp(-abs(p.y-Y0)/5))),.12);
        q.d=(lerp(I3(34,32,30,.25),I3(74,96,142,.72),.5-.5*q.N.y)*(fl?.9:1)+I3(255,160,90,.8)*spillo(p,fl?float3(0,-.6,.8):q.N))*ao;
        pl(q,float3(SUN.x,140,-60),I3(255,158,78,14),210,.06);pl(q,float3(240,40,110),I3(150,165,205,1.05),120,.12);pl(q,float3(SUN.x,120,34),I3(255,150,74,1.2),90,.12);
        c=a*q.d*(.35+.65*ao)+q.s*mt.x*near*(.4+1.2*n0)*(.35+1.95*lum(a0));
        c=lerp(c,I3(120,82,66,.5)*(.75+.5*fbm(p/float2(60,22)+tim*.02,4)),sat((m.far+m.trees*.15+wl*.06)*.42*(.55+.45*sat((p.y-20)/120))));}
    [branch]if(open>.003){float3 k=skyc(p);[branch]if(p.y>160){float2 u=float2(p.x+GONE*PACE.z,p.y);float n=fbm(u/float2(9,5),4),l=fbm(u/float2(1.5,3.4)+n*3,4),e=exp(-abs(p.x-SUN.x)/110);k=lerp(k,lerp(lerp(I3(36,29,13,.5),I3(122,92,40,.66),e),lerp(I3(104,88,34,.6),I3(196,152,60,.75),e),sm(.34,.72,l*.7+n*.35))*(.6+.6*e),sm(169,174,p.y+10*(n-.5)+4*(l-.5)));}c=lerp(c,k,open);}   // under the bushes' tops the ground goes on in the haze: no sky
    [branch]if(p.y>YB-9&&p.y<Y0+12){float dim,e=.12+1.1*thru(float2(p.x,YB-8),3.5)*(.35+.65*exp(-abs(p.x-SUN.x)/150));float4 g=tufts(float2(wx,p.y),e,dim);c=lerp(c*(1-dim*(fl?1:.4)),g.rgb,g.a);}
    c+=I3(255,160,84,.75)*pow(rays(p),1.4)*exp(-length((p-SUN)*float2(1,AS))/150)*(1-.85*open)*(.7+.6*fbm(p/float2(34,20)+tim*.03,4));
    float2 up=float2(p.x+GONE*.4,p.x+GONE*(m.flags>.5?PACE.w:1));   // the canopy
    [branch]if(back>.003&&p.y<130)c*=lerp(1,sm(34,122,p.y+16*fbm(float2(up.x/22,2),4)-8),sat(back));[branch]if(p.y<73)c*=lerp(1,sm(16,66,p.y+14*fbm(float2(up.y/14,3),4)-7),sat(wl+m.trees));return c;}
float3 floorp(float2 p,M m,float3 c){float dark=1-.85*m.shadow;[branch]if(m.flr<.004)return c*dark;float2 rl=relief(p)*2.6;
    float3 rn=float3(rl.x,-1,rl.y);float r=.10*(.5+al(p,0))*lerp(1,.45,sat((p.y-Y0)/(254-Y0)));
    float3 k=c+reflect2(p,Y0,1.75,rn,1.05,1)*r;float4 ft=feet(p,rn,1.1,1,234);k=lerp(k,ft.rgb*.3+k*.2,ft.a*.10);return lerp(c,k,m.flr)*dark;}
float3 air(float2 p,float3 c){float2 v=(p+float2(-uOff,uMore.w))/SZ-.5;float d=dot(v,v);c*=(1-.85*d)/(1-.55*d);return lerp(c*float3(.97,1,1.05),c,sat(lum(c)*(1-.55*d)*EXPO*6));}
)HLSL";
inline constexpr char kArmory[] = R"HLSL(// MK2's ARMORY, the foundry: the channel of lava lights the stone and the slabs from below, a cold breath of light from above, the blades dark against it. Layers: wall, its seal (sp2), pillars (trees), floor, the near weapons (flags), the far ones (far), lava (sp1)
#define BLOOM .055
#define EXPO 1.3
#define SATU .92
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)+h21(floor(sp.xy*1440/res.y/1.4)+91.3)-1.5)*.026*(.35+.65*sat(1-hot))
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
#define GONE (cam-512)   // since the camera of the fight's start, where the wide picture's planes and the 4:3 one's agree
#define PACE (SZ.x<500?float3(.375,.65625,.875):float3(.2531,.5892,.8506))   // of the wall, of the lava and of the pillars
#define Y0 198.
float rack(float2 p,float l){return SMP(tM1,UV(p),l).y+SMP(tM0,UV(p),l).y;}
float lava(float2 p){return SMP(tM2,UV(p),5).x;}
// The lava as a lamp: it lights what is beside it, from its side. The masks' ladder ends at 8 pixels: what is farther comes in rings
float spill(float2 p,float3 N){static const float3 R[4]={float3(12,6,.109),float3(27,8,.033),float3(48,8,.043),float3(78,8,.027)};float s=.310*lava(p);[unroll]for(int i=0;i<4;++i)[unroll]for(int k=0;k<int(R[i].y);++k){float a=(k+.5*i)*2*PI/R[i].y;s+=R[i].z*lava(p+R[i].x*float2(cos(a),sin(a)));}
    float2 g=float2(lava(p+float2(9,0))-lava(p-float2(9,0)),lava(p+float2(0,9))-lava(p-float2(0,9)));return s*(.35+1.4*sat(dot(N,normalize(float3(g*3,.35)))));}
// The art's own relief, from the logarithm of its light (Masks): what stands out at three sizes, the slow shading left out
float2 rise(float2 p,float l,float e){return float2(SMP(tM2,UV(p+float2(e,0)),l).z-SMP(tM2,UV(p-float2(e,0)),l).z,SMP(tM2,UV(p+float2(0,e)),l).z-SMP(tM2,UV(p-float2(0,e)),l).z)/(2*e);}
float2 relief(float2 p){return clamp(-.812*(1.1*rise(p,.7,.3)+.4*rise(p,2.6,.8)+.7*rise(p,4.2,2.4)-2.2*rise(p,5,8)),-.34,.34);}
// The light painted into the art, taken out in part: the stone's (Masks keeps its share), the pillars' and the slabs' (read off the lava)
float plain(float2 p,bool fl,bool wall){float2 v=0;[unroll]for(int i=0;i<5;++i){float2 q=p+(i==1?float2(14,0):i==2?float2(-14,0):i==3?float2(0,14):i==4?float2(0,-14):0);v+=!wall?float2(al(fl?float2(q.x,clamp(q.y,Y0+9,248)):q,5),1):float2(SMP(tM2,UV(q),5).w,SMP(tM0,UV(q),5).w);}return pow(clamp((fl?.216:.238)/(v.x/max(v.y,.02)+.03),.5,2.4),1.1);}
struct Q{float3 P,N;float gl;float3 d,s;};
void pl(inout Q q,float3 at,float3 c,float r,float wrap){at.y*=AS;float3 D=at-q.P;float l=length(D);D/=l;float n=sat((dot(q.N,D)+wrap)/(1+wrap));float3 e=c/(1+l*l/(r*r));
    q.d+=e*n;float3 H=normalize(D+normalize(float3(0,-.12,1)));q.s+=e*pow(sat(dot(q.N,H)),lerp(5,160,q.gl*q.gl))*lerp(.6,7,q.gl)*sat(n*4);}
float3 scene(float2 p,M m){float f=m.flr,arm=m.flags+m.far;bool fl=f>.5;float3 a0=alb(p,0)*lerp(1,plain(p,fl,m.temple>m.trees),sat(m.temple+m.trees+f)),l0=lum(a0).xxx;
    float3 a=lerp(l0,a0,.45)*float3(.95,.92,.92)*sat(1-f-arm)+lerp(l0,a0,.5)*float3(.82,.82,.86)*f+lerp(l0,a0,.3)*float3(.8,.86,.95)*arm;
    float4 mt=lerp(float4(.16,.3,1.1,1.4),float4(1.6,.75,.3,2),arm);float z=100/max(p.y-112,2),k=mt.z*(fl?sat(1.5-z*.5):1);
    float hx=abs(p.x+GONE*PACE.y-317)-385.5;bool low=p.y>155||(abs(hx)<65&&p.y>55);   // the channel, and the two houses it runs into
    float2 w=fl?float2((p.x-267+GONE*(.00534*p.y-.337))*z+471.6,z*200):p+(m.flags>.5?float2(519+GONE*PACE.z,0):arm>.5?float2(520.5+GONE*PACE.y,0):m.trees>.5?float2(309.3+GONE*PACE.z,0):m.sp1>.5&&low?float2(311+GONE*PACE.y,0):float2(313+GONE*PACE.x,0)),g=w*(arm>.5?2:1.4);
    float n0=fbm(g,5);float2 gr=float2(fbm(g+float2(.22,0),5)-n0,fbm(g+float2(0,.22),5)-n0)*k;a*=1+(n0-.5)*1.1*k;a*=1-.45*sm(.42,.68,fbm(w/float2(46,38)+7,5));
    [branch]if(p.y<Y0&&!fl)a*=1-.55*sm(.17,.40,fbm(float2(w.x/2.6,w.y/70)+3,4)*fbm(w/float2(30,60)+5,3))*sm(Y0,Y0-24,p.y);
    float2 rl=relief(p)*(fl?2:1);Q q;q.gl=mt.y;q.d=0;q.s=0;q.P=fl?float3(p.x,(Y0+30)*AS,max(.01,90*sat((p.y-Y0)/(254-Y0)))):float3(p.x,p.y*AS,34*arm);q.N=normalize(fl?float3(rl.x*.55-gr.x*.7,-1,.22+rl.y*.5-gr.y):float3(rl-gr*.7,.62));
    float ao=1-.75*sat((rack(p,4.6)*.5+rack(p,5)*.7)*1.1)*(1-arm)*(1-.5*f);ao=max(ao*(1-.5*exp(-abs(p.y-Y0)/7)*(1-.5*arm)),.12);
    q.d=(lerp(I3(50,46,42,.2),I3(96,108,140,.55),.5-.5*q.N.y)*(fl?.9:1)+I3(255,120,44,1.5)*spill(p,fl?float3(0,-.6,.8):q.N))*ao;
    bool post=m.trees>.5;float st=post?139:106.03,u=(p.x+GONE*(post?PACE.z:PACE.y)-(post?65:88.4))/st;   // where the channel pours; a pillar has its own warm places, that stay on it
    [loop]for(int i=-2;i<=2;++i){float n=round(u)+i;pl(q,float3(p.x+(n-u)*st,172,14),I3(255,130,50,post?6:4.65)*sm(2.5,1.7,abs(u-n)),34,.06);}
    pl(q,float3(250,-40,170),I3(160,176,210,.8),150,.12);
    float3 c=a*q.d*(.35+.65*ao)+q.s*mt.x*(.4+1.2*n0)*(.35+1.95*l0)+a0*I3(255,190,120,2.4)*m.sp1;
    float y=(p.y-164)/20;[branch]if(abs(y)<3)c+=I3(255,120,44,.10)*exp(-y*y)*(.4+fbm(p/float2(26,10)+float2(GONE*PACE.y/26,tim*.4),5));   // hot air over it
    return c;}
float3 floorp(float2 p,M m,float3 c){float dark=1-.85*m.shadow;[branch]if(m.flr<.004)return c*dark;float2 rl=relief(p)*2.6;
    float3 rn=float3(rl.x,-1,rl.y);float r=.16*(.2+2.5*al(p,0))*lerp(1,.45,sat((p.y-Y0)/54));
    float3 k=c+reflect2(p,Y0,1.75,rn,1.05,1)*r;float4 ft=feet(p,rn,1.1,1,234);k=lerp(k,ft.rgb*.3+k*.2,ft.a*.22);return lerp(c,k,m.flr)*dark;}
float3 air(float2 p,float3 c){float2 v=(p+float2(-uOff,uMore.w))/SZ-.5;float d=dot(v,v);c*=(1-.85*d)/(1-.55*d);return lerp(c*float3(.97,1,1.05),c,sat(lum(c)*(1-.55*d)*EXPO*6));}
)HLSL";
inline constexpr char kKahn[] = R"HLSL(// MK2's KAHN'S ARENA, late afternoon in Outworld: a low sun behind torn clouds, its light raking the stone from the right, the throne's and the posts' shadows on the wall. Layers: sky and its clouds (one new sky), the arena (wall), the crowd (trees), the throne and the posts (flags), floor
#define BLOOM .055
#define EXPO 1.2
#define SATU .92
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)+h21(floor(sp.xy*1440/res.y/1.4)+91.3)-1.5)*.026*(.35+.65*sat(1-hot))
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
#define GONE (cam-364)      // from the sheet's camera
// The arcade's planes and the wide picture's: the stands and the crowd, the ledges under them down to the ground (rows 168, 176 and 187), the throne and the posts with the last
float pace(float y,bool near_){float4 k=SZ.x<500?float4(.25,.5012,.6259,.811):float4(.052,.3812,.5342,.7666);return near_||y>187?k.w:y<168?k.x:y<176?k.y:k.z;}
#define Y0 212.
#define SUN float2(420,86)   // stands still on the screen, as the sky does
float open1(float2 p,float l){float2 u=UV(p);float4 b=SMP(tM1,u,l);return SMP(tM0,u,l).x+b.z+b.w;}
float prop(float2 p,float l){return SMP(tM1,UV(p),l).y;}
// The open sky as a lamp: it lights what is beside it, from its side. The masks' ladder ends at 8 pixels: what is farther comes in rings
float spillo(float2 p,float3 N){static const float3 R[4]={float3(12,6,.092),float3(27,8,.041),float3(48,8,.031),float3(78,8,.022)};float s=.272*open1(p,5);[unroll]for(int i=0;i<4;++i)[unroll]for(int k=0;k<int(R[i].y);++k){float a=(k+.5*i)*2*PI/R[i].y;s+=R[i].z*open1(p+R[i].x*float2(cos(a),sin(a)),5);}
    float2 g=float2(open1(p+float2(9,0),5)-open1(p-float2(9,0),5),open1(p+float2(0,9),5)-open1(p-float2(0,9),5));return s*(.35+1.4*sat(dot(N,normalize(float3(g*3,.35)))));}
// The art's own relief, from the logarithm of its light (Masks): what stands out at three sizes, the slow shading left out
float2 rise(float2 p,float l,float e){return float2(SMP(tM2,UV(p+float2(e,0)),l).z-SMP(tM2,UV(p-float2(e,0)),l).z,SMP(tM2,UV(p+float2(0,e)),l).z-SMP(tM2,UV(p-float2(0,e)),l).z)/(2*e);}
float2 relief(float2 p){return clamp(-.812*(1.1*rise(p,.7,.3)+.4*rise(p,2.6,.8)+.7*rise(p,4.2,2.4)-2.2*rise(p,5,8)),-.34,.34);}
// The light painted into the art, taken out in part: the stone's (Masks keeps its share), the slabs'
float plain(float2 p,bool fl){float2 v=0;[unroll]for(int i=0;i<5;++i){float2 q=p+(i==1?float2(14,0):i==2?float2(-14,0):i==3?float2(0,14):i==4?float2(0,-14):0);v+=fl?float2(al(float2(q.x,clamp(q.y,Y0+9,248)),5),1):float2(SMP(tM2,UV(q),5).w,SMP(tM0,UV(q),5).w);}return pow(clamp((fl?.40:.255)/(v.x/max(v.y,.02)+.03),.5,2.4),.5);}
// A deck of cloud seen from the ground: it runs away to the horizon. s: the screen's own place
float cd7(float2 q,int o){return sat((fbm(q+float2(fbm(q*.6+3.1,3),fbm(q*.6+8.7,3))*1.7,o)-.40)*2.6);}
float3 skyc(float2 p){float2 s=p+float2(0,uMore.w);float h=sat(s.y/100),v=max(100-s.y,0)*.45+58,l=length((s-SUN)*float2(1,AS)),g=exp(-l/70);float3 hor=I3(206,120,84,.85),gl=I3(255,176,110,.8)*g;
    float2 q=float2((s.x-267)/v*1.15,330/v)*1.8+float2(tim*.01+2,2),dir=normalize(float2(.45,1));float d=cd7(q,7),k=0;[branch]if(d>.003)[loop]for(int i=1;i<=6;++i)k+=cd7(q+dir*i*.07,5);k=exp(-k*.55);
    float3 c=lerp(I3(52,40,66,.8),hor,pow(h,2.4))+gl,cl=lerp(I3(46,34,50,.9),I3(236,130,84,1),k*(.25+.75*exp(-l/154)))+gl*.35*k;return lerp(c,lerp(cl,hor,.55*h*h*h),d*.94);}
struct Q{float3 P,N;float gl;float3 d,s;};
void pl(inout Q q,float3 at,float3 c,float r,float wrap){at.y*=AS;float3 D=at-q.P;float l=length(D);D/=l;float n=sat((dot(q.N,D)+wrap)/(1+wrap));float3 e=c/(1+l*l/(r*r));
    q.d+=e*n;float3 H=normalize(D+normalize(float3(0,-.12,1)));q.s+=e*pow(sat(dot(q.N,H)),lerp(5,160,q.gl*q.gl))*lerp(.6,7,q.gl)*sat(n*4);}
// The throne and the posts stop the sun before the wall and the first slabs: their shadows lie OFF columns to the left and go with them
#define OFF 80.
float cast(float2 p,float z){float t=(26-z)/(130-z);[branch]if(z>24)return 1;float2 q=float2(p.x+OFF*t*5,lerp(p.y,-30,t));return 1-.93*prop(q,1.5+t*1.5)*sm(0,.04,t)*sm(uOff+SZ.x,uOff+SZ.x-12,q.x);}
float3 scene(float2 p,M m){float open=sat(m.sky+m.cloud+m.moon);open=sat(lerp(open,open/max(1-m.solid,.05),sm(.55,.25,m.solid)));float3 c=0;
    [branch]if(open<.997){float f=m.flr,cr=m.trees,ps=m.flags;bool fl=f>.5;float3 a0=alb(p,.3*cr);a0=max(a0+(a0-alb(p,2.4))*(fl?.9:.5)*(1-.4*cr),a0*.3);a0*=lerp(1,plain(p,fl),sat(m.temple+f));float3 a=lerp(lerp(lum(a0).xxx,a0,.2)*float3(1,.99,.98),lerp(lum(a0).xxx,a0,.7)*float3(.92,.93,1.06),cr);
        float z=100/max(p.y-112,2),k=1.1*(fl?sat(1.5-z*.5):lerp(1,.5,cr));float2 w=fl?float2((p.x-267+GONE*(.006375*p.y-.5373))*z+324.9,z*200):p+float2((ps>.5?361:216.6)+GONE*pace(p.y,ps>.5),0),g=w*1.5;
        float n0=fbm(g,5);float2 gr=float2(fbm(g+float2(.22,0),5)-n0,fbm(g+float2(0,.22),5)-n0)*k;a*=1+(n0-.5)*1.1*k;a*=1-.45*sm(.42,.68,fbm(w/float2(46,38)+7,5));
        [branch]if(p.y<Y0&&!fl)a*=1-.55*sm(.17,.40,fbm(float2(w.x/2.6,w.y/70)+3,4)*fbm(w/float2(30,60)+5,3))*sm(Y0,Y0-24,p.y);
        float2 rl=relief(p)*(fl?2:1);Q q;q.gl=.25;q.d=0;q.s=0;q.P=fl?float3(p.x,(Y0+30)*AS,max(.01,90*sat((p.y-Y0)/(254-Y0)))):float3(p.x,p.y*AS,26*ps-110*cr);q.N=normalize(fl?float3(rl.x*.55-gr.x*.7,-1,.22+rl.y*.5-gr.y):float3(rl-gr*.7,.62));
        float ao=1-.75*sat((prop(p,4.6)*.5+prop(p,5)*.7)*1.1)*(1-ps)*(1-.5*f)-.35*cr*(1-sat(SMP(tM0,UV(p),5).z+open1(p,5)));ao=max(ao*(1-.5*exp(-abs(p.y-Y0)/7)*(1-.5*ps)),.12);
        q.d=(lerp(I3(50,46,42,.2),I3(108,118,166,.66),.5-.5*q.N.y)*(fl?.9:1)+I3(230,140,100,.5)*spillo(p,fl?float3(0,-.6,.8):q.N))*ao;
        pl(q,float3(640,-30,130),I3(255,182,126,1.9)*(cr<.5&&ps<.5?cast(fl?float2(p.x,Y0+30):p,q.P.z):1),420,.06);
        c=a*q.d*(.35+.65*ao)+q.s*.12*lerp(1,.6,cr)*(.4+1.2*n0)*(.35+1.95*lum(a0));}
    [branch]if(open>.003)c=lerp(c,skyc(p),open);
    return c;}
float3 floorp(float2 p,M m,float3 c){float dark=1-.85*m.shadow*m.flr;[branch]if(m.flr<.004)return c*dark;float2 rl=relief(p)*2.6;
    float3 rn=float3(rl.x,-1,rl.y);float r=.10*(.5+al(p,0))*lerp(1,.45,sat((p.y-Y0)/54));
    float3 k=c+reflect2(p,Y0,1.75,rn,1.05,1)*r;float4 ft=feet(p,rn,1.1,1,234);k=lerp(k,ft.rgb*.3+k*.2,ft.a*.10);return lerp(c,k,m.flr)*dark;}
float3 air(float2 p,float3 c){float2 v=(p+float2(-uOff,uMore.w))/SZ-.5;float d=dot(v,v);c*=(1-.85*d)/(1-.55*d);return lerp(c*float3(.97,1,1.05),c,sat(lum(c)*(1-.55*d)*EXPO*6));}
)HLSL";
inline constexpr char kPit2[] = R"HLSL(// MK2's THE PIT II, moonlight and one lantern (the user's picture of 23/12/2026): a full moon over torn clouds, blue peaks with thin falls, the far bridge's small fires, mist in the abyss; the lantern warms the cracked stone, the bones before it stay cold. What is far stands still on the screen and is painted whole here; layers used: the near bridge (wall, floor) and its bones (flags)
#define BLOOM .09
#define EXPO 1.3
#define SATU 1.
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)-1)*.018*(.35+.65*sat(1-hot))
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
static const float2 MOON=float2(331,54);
#define DECK (210.+uWall)   // the near bridge's back edge
static const float DY=130;     // the far bridge's top
float lampx(float x){return (frac((x+cam-818)/374+.5)-.5)*374;}   // columns from the nearest lantern: one each 374 of the bridge
float2 rise(float2 p,float l,float e){return float2(SMP(tM2,UV(p+float2(e,0)),l).z-SMP(tM2,UV(p-float2(e,0)),l).z,SMP(tM2,UV(p+float2(0,e)),l).z-SMP(tM2,UV(p-float2(0,e)),l).z)/(2*e);}
float2 relief(float2 p){return clamp(-.812*(1.1*rise(p,.7,.3)+.4*rise(p,2.6,.8)+.7*rise(p,4.2,2.4)-2.2*rise(p,5,8)),-.34,.34);}
float blaze(float2 q,float s,float w,float seed){q/=s;if(q.y<-.08||q.y>1.25||abs(q.x)>w*1.7)return 0;float t=tim*1.15+seed*7.3;q.x+=((vn(float2(q.y*2.1-t*1.7,seed))-.5)*.34+(vn(float2(q.y*5.3-t*3.1,seed+9))-.5)*.16)*sat(q.y*1.6);
    float y=sat(q.y),e=1-abs(q.x)/(w*(.62+.55*sat(q.y*6))*pow(1-y*.93,.8)+.001),tg=0;[unroll]for(int i=0;i<3;++i){float c=(i-1)*w*.62+(h11(seed+i)-.5)*.1,hh=(i==1?1.:.52+.2*h11(seed*3+i))*(.8+.35*vn(float2(t*1.9,i*7+seed)));tg=max(tg,1-abs(q.x-c*(1-y*.5))/(w*.46*pow(sat(1-y/hh),.7)+.001));}
    float n=fbm(float2(q.x*7+seed,q.y*3.2-t*2.1),4);return sat(max(min(e*2.2,tg*1.15),e*1.5-5*sat(y-.08))+(n-.55)*(1.3+1.5*y)-.06*y)*sm(-.08,.03,q.y);}
float3 heat(float v){return v<=0?0:lerp(I3(236,70,10,.8),lerp(I3(255,122,28,2.),I3(255,204,112,5.2),sm(.55,1,v)),sm(.15,.65,v))*sm(0,.25,v);}
float flick(float i){return .86+.28*vn(float2(tim*3.1,i*13.7))*(.6+.8*vn(float2(tim*7.7,i*5.1+3)));}
float bank(float2 q,int o){float2 w=float2(fbm(q*.6+3.1,3),fbm(q*.6+8.7,3))-.5;return sat((fbm(q+w*1.5,o)*.75+ridge(q*1.9+w,3)*.25-.47+.03*sin(q.y*1.7))*3.6);}
float heap(float2 q,int o){float n=fbm(q*.55+3.7,3),b=0,a=.5;float2 u=q*1.15+(float2(fbm(q*.8+3.1,2),fbm(q*.8+8.7,2))-.5)*.9;[loop]for(int i=0;i<o;++i){b+=a*(1-pow(sat(voro(u).x*1.15),2));u=mul(RO,u)*2.1+7.7;a*=.5;}return sat((n*1.15+b*.55-.96)*4.);}
float3 night(float2 s){float2 d=(s-MOON)*float2(1,AS);float r=length(d),h=sat(s.y/210);float3 c=lerp(I3(4,7,13,1),I3(17,29,42,.9),h)+I3(110,155,195,.50)*exp(-(r-23)/13)*sm(20,24,r)+I3(70,104,136,.17)*exp(-r/80);
    [branch]if(r<25){float2 m=d/23.5;float z=sat(1-dot(m,m));float t=.78+.55*(fbm(m*2.7+4,6)-.5)-.52*sm(.42,.58,fbm(m*1.7+2.3,4))+.25*sm(.62,.75,fbm(m*5+3,4));c=lerp(c,I3(196,222,244,1.5)*max(t,.2)*(.74+.26*sqrt(z)),aa(r-23.5));}
    float2 q=float2(s.x/66+tim*.008+1.3,s.y/23+2.2),dir=normalize((MOON-s)/float2(62,25)+.001);float k=bank(q,6),t=0;[branch]if(k>.003){[loop]for(int i=1;i<=5;++i)t+=bank(q+dir*i*.07,4);}
    float li=exp(-t*.55);float3 cl=lerp(I3(7,11,18,1),I3(120,146,170,.72),li*(.10+.95*exp(-r/80)));c=lerp(c,cl,k*.95*sm(24,46,r));
    // the low bank: heaped, its crests to the moon
    float b=sm(70,84,s.y)*sm(156,122,s.y);[branch]if(b>.003){float2 u=float2(s.x/30+tim*.012+4,s.y/13.+1);float o=heap(u,4)*b,z=0;[branch]if(o>.003){[loop]for(int i=1;i<=4;++i)z+=heap(u+float2(.03,-.13)*i,3);}float e=exp(-z*.85);c=lerp(c,lerp(I3(9,14,22,1),I3(150,176,200,.80),e*(.20+.80*exp(-r/120))),o*.95);}return c;}
float crag(float2 q,float s){float2 w=float2(fbm(q/17+s,3),fbm(q/17+s+9,3))-.5;float2 u=float2(q.x/10.5+q.y/60,q.y/27)+w*1.5+s*3;float2 v=voro(u),t=voro(u*2.3+4);return sat(.50*(1-v.x)+.26*(1-t.x)+.30*ridge(float2(q.x/6.,q.y/17)+w*1.7+s,4)-.05*sm(.07,.0,v.y));}
// A peak: cx its middle, top its row, w its half width at the abyss, far 0..1 (lost in the haze)
void peak(inout float3 c,float2 s,float cx,float top,float w,float seed,float far){float h=s.y-top;[branch]if(h<-3||abs(s.x-cx)>w*1.5+8)return;
    float u=sat(h/(225-top)),x=s.x-cx+(fbm(float2(s.y/26,seed),3)-.5)*14*sm(0,40,h),jag=(ridge(float2(s.y/9+seed,s.x/40),4)-.5)*5.5,hw=w*(.13*sm(0,9,h)+.87*pow(u,1.25)*(.8+.4*vn(float2(s.y/21,seed+3))))+jag*sm(0,24,h);float d=abs(x)-hw;[branch]if(d>1)return;
    float2 g=float2(s.x+x*.35,s.y);float a=crag(g,seed),ax=crag(g+float2(.55,0),seed),ay=crag(g+float2(0,.55),seed);
    float3 N=normalize(float3((a-ax)*5.2+.7*x/max(hw,1),(a-ay)*5.2-.2,.55)),L=normalize(float3((MOON-s)*float2(1,AS),38));float n=sat(dot(N,L)),gr=fbm(s/2.1+seed,3);
    float3 k=I3(80,90,104,1)*(.45+.8*gr)*(.06+1.05*a*a)*(I3(56,74,104,.34)*(.6-.4*N.y)+I3(158,188,222,2.5)*n*n*(1-.35*u));k+=I3(126,160,200,.40)*pow(sat(1+d/2.2),2)*sat(dot(N.xy,L.xy)+.35);   // its edge to the moon
    // a thin fall down a cleft
    float fx=x-(h11(seed+2)-.5)*w*.55-(fbm(float2(s.y/40,seed+7),2)-.5)*3,fw=.8+3.4*u,fa=sm(fw,fw*.1,abs(fx))*sm(.30,.50,u)*step(.35,h11(seed+5));[branch]if(fa>.003){float fl=fbm(float2(fx*1.7+seed,s.y/13-tim*1.9),4);k=lerp(k,I3(120,160,198,.62)*(.35+1.3*fl),fa*.6);}
    float hz=sat(far+.72*pow(u,1.6));c=lerp(c,lerp(k,I3(20,32,45,.85),hz),aa(d));}
static const float4 kPeak[11]={float4(212,118,58,3.1),float4(316,112,66,8.7),float4(262,150,46,5.3),float4(-14,30,64,1.7),float4(548,34,66,2.3),float4(66,17,74,4.4),float4(468,17,76,6.1),float4(30,74,40,9.2),float4(506,78,42,7.4),float4(117,91,40,11.3),float4(416,91,40,12.9)};   // middle, top row, half width, seed: the far ones first
float3 distance_(float2 s){float3 c=night(s);
    [loop]for(int i=s.y>86?0:3;i<11;++i)peak(c,s,kPeak[i].x,kPeak[i].y,kPeak[i].z,kPeak[i].w,i<2?.74:i<3?.62:i<5?.12:i<7?.05:0);
    // the far bridge: a beam on slim piers, stone brackets, broken teeth, a fire over each pier
    [branch]if(s.y>DY-26&&s.x>104&&s.x<430){float2 q=float2(s.x,(s.y-DY)*AS);float on=sm(118,121,s.x)*sm(415,412,s.x);float gx=(s.x-267)-64.5*clamp(round((s.x-267)/64.5),-1,1),n=fbm(s/1.7,4);float d=max(-q.y,q.y-5.4-.8*n);d=min(d,max(abs(gx)-lerp(8,2.,sat((q.y-5)/7.)),max(4-q.y,q.y-12)));
        float tk=frac(s.x/4.3)-.5,th=h11(floor(s.x/4.3))*step(.62,h11(floor(s.x/4.3)+9));d=min(d,max(abs(tk*4.3+q.y*.18)-.9-.3*q.y*.4,max(-q.y-3.6*th,q.y)));d=min(d,max(4-q.y,q.y-5.5-3.4*sat(vn(float2(s.x/3.1,3))*1.6-.55)));
        float pr=max(abs(gx)-1.9-.25*n,10-q.y);float3 st=I3(112,114,118,1)*(.4+1.*n)*(I3(70,92,126,.55)+I3(170,205,245,.65)*sm(2.2,0,q.y));float warm=0;{int j=s.x<171?0:s.x<267?1:s.x<363?2:3;float fx=j==0?139:j==1?202.5:j==2?331.5:395;float2 f=(s-float2(fx,DY-3))*float2(1,AS);warm=exp(-dot(f,f)/120)*flick(j);}
        st+=I3(140,108,84,1)*(.35+.9*n)*I3(255,160,100,1.5)*warm;float hz=sat((q.y-6)/88);c=lerp(c,lerp(st*(.75+.5*sm(-1.9,1.9,gx)),I3(20,32,45,.85),.88*hz),aa(pr)*on);c=lerp(c,lerp(st,I3(20,32,45,.85),.08),aa(d)*on);
        {int i=s.x<171?0:s.x<267?1:s.x<363?2:3;float fx=i==0?139:i==1?202.5:i==2?331.5:395;float2 f=float2(s.x-fx,(DY-s.y)*AS);c=lerp(c,I3(34,28,28,1),aa(box(f-float2(0,1.),float2(2.6-f.y*.3,1.2))));float v=blaze(f-float2(0,1.8),9.5,.30,i+31);c=lerp(c,0,sat(v*1.2)*.8)+heat(v)*1.1;c+=I3(255,128,48,.16)*max(exp(-length(f-float2(0,5))/6)-.03,0)*flick(i);}}
    // the abyss's mist, in slow banks
    float mi=sm(140,214,s.y);[branch]if(mi>.003){float n=fbm(float2(s.x/58-tim*.03,s.y/15+3),5),st=fbm(float2(s.x/95+tim*.02,s.y/4.6+9),4);c=lerp(c,I3(48,64,80,.95)*(.35+1.2*n),mi*sat(.15+1.1*(n-.28)+1.0*sat(st-.52)));}
    return c;}
// The lantern: roof, glazed cage, foot; a fire over it. q from its middle, y up, columns
#define LY (209.+uWall)   // uWall: how far the bridge has gone up, as somebody falls
float3 lantern(float2 q,float3 c){float ax=abs(q.x),n=fbm(q*1.4+3,4);float3 L=I3(255,140,64,1),ir=I3(120,74,52,1)*(.4+.9*n);
    float v=blaze(q-float2(0,41.),15,.30,51);c=lerp(c,0,sat(v*1.2)*.8)+heat(v);
    float foot=max(ax-lerp(9.5,3.2,sat((q.y-1)/7.)),max(q.y-9,-q.y-1));foot=min(foot,max(ax-3.-.5*sin(q.y*1.2),max(8-q.y,q.y-15)));foot=min(foot,max(ax-lerp(3.4,6.6,sat((q.y-14.4)/3.)),max(14.4-q.y,q.y-18)));
    c=lerp(c,ir*(L*.9*sat(.45+.06*(12-q.y))+I3(120,150,190,.4)*sat(q.x*.12+.2)),aa(foot));
    float bw=lerp(5.7,7.,sat((q.y-18)/14.)),b=max(ax-bw,max(17.6-q.y,q.y-33));[branch]if(b<1){float t=q.x/bw,u=asin(clamp(t,-.99,.99))/1.5708*2.5,cell=abs(frac(u+.5)-.5);float g=sm(.36,.30,cell)*sm(19.4,20.4,q.y)*sm(31.4,30.2,q.y+cell*cell*14);float f=fbm(float2(q.x*.5,q.y*.33-tim*1.6),3);
        float3 gl=lerp(I3(255,96,22,1.6),I3(255,206,120,5.6),sat(exp(-pow((q.y-23)/6.,2))*(1.1-abs(t))*1.2+f-.45));c=lerp(c,lerp(ir*L*.7*(1-.5*abs(t)),gl*flick(5),g),aa(b));}
    float rf=max(ax-lerp(12.4,3.6,pow(sat((q.y-32.6)/7.),.65)),max(32.4-q.y,q.y-40.6));c=lerp(c,ir*(lerp(L*1.5,I3(150,180,220,.55),sat((q.y-33)/3.))+L*1.1*sm(37,41,q.y)),aa(rf));return c;}
struct Q{float3 P,N;float gl;float3 d,s;};
void pl(inout Q q,float3 at,float3 c,float r,float wrap){at.y*=AS;float3 D=at-q.P;float l=length(D);D/=l;float n=sat((dot(q.N,D)+wrap)/(1+wrap));float3 e=c/(1+l*l/(r*r)*(1+l/(r*2.2)));
    q.d+=e*n;float3 H=normalize(D+normalize(float3(0,-.12,1)));q.s+=e*pow(sat(dot(q.N,H)),lerp(5,160,q.gl*q.gl))*lerp(.6,7,q.gl)*sat(n*4);}
float3 scene(float2 p,M m){float dx=lampx(p.x),old=sm(13,11,abs(dx))*sm(LY-3,LY-5,p.y)*sm(LY-44,LY-42,p.y);float near_=sat(m.temple*(1-old)+m.flr+m.flags+m.solid*0);near_=sat(near_/max(1-m.solid,.05));float3 c=0;
    [branch]if(near_<.997)c=distance_(float2(p.x,p.y));
    [branch]if(m.solid>.003&&p.y<DY+8){float3 a=alb(p,0);float b=sm(1.6,3.,a.r/max(a.b+a.g*.5,.004));c=lerp(c,a*lerp(I3(150,170,205,.75),I3(255,190,130,3.4)*(.7+.6*vn(float2(p.y/3+tim*7,p.x/3))),b),m.solid);}   // the two who fight over there, one of them alight
    [branch]if(p.y>LY-52&&abs(dx)<22){c=lerp(c,lantern(float2(dx,(LY-p.y)*AS),c),1);}
    [branch]if(near_>.003){bool bn=m.flags>.5,fl=!bn&&p.y>DECK;float3 a0=alb(p,0);float l0=lum(a0);a0*=pow(clamp(l0/max(lum(alb(p,4)),.004),.25,3),.4);l0=lum(a0);float2 w=float2(p.x+cam,p.y*AS),g=w*1.5;
        float3 a=lerp(l0.xxx,a0,bn?.25:.12)*(bn?float3(1.,.97,.90)*3.2:fl?float3(1.0,.93,.84)*.85:float3(1.1,.92,.78)*1.3);float n0=fbm(g,5);float2 gr=float2(fbm(g+float2(.22,0),5)-n0,fbm(g+float2(0,.22),5)-n0);a*=1+(n0-.5)*1.1;a*=1-.35*sm(.42,.68,fbm(w/float2(40,16)+7,5));
        float cr=0;[branch]if(fl){float2 v=float2(w.x,(p.y-DECK-2)*4.2);v+=(float2(vn(v/9),vn(v/9+5))-.5)*7;cr=sm(.075,.015,voro(v/float2(27,23)).y);a*=(1-.8*cr)*(.75+.5*h21(floor(v/float2(27,23))));}
        float2 rl=relief(p)*(fl?1.4:1.5);Q q;q.gl=fl?.40:.3;q.d=0;q.s=0;q.P=fl?float3(p.x,(DECK+4)*AS,max(.01,60*sat((p.y-DECK-2)/24))):float3(p.x,p.y*AS,bn?66:-2);q.N=normalize(fl?float3(rl.x*.7-gr.x*.8,-1,.25+rl.y*.6-gr.y):float3(rl-gr*.7,.6));
        q.d=lerp(I3(40,43,48,.45),I3(100,116,138,.80),.5-.5*q.N.y)*(bn?.95:.9);pl(q,float3(MOON.x+60,20,120),I3(160,184,212,1.6),260,.1);
        float lx=p.x-dx;[unroll]for(int j=-1;j<=1;++j)pl(q,float3(lx+j*374,LY-17,fl?22:bn?10:20),I3(255,142,76,bn?1.4:fl?5.2:4.2)*flick(5),bn?44:fl?64:46,bn?.0:.2);
        c=lerp(c,a*q.d+q.s*(fl?.30*(1-cr):.12)*(.4+1.2*n0)*(.35+2*l0),near_);}
    float2 h=float2(dx,(p.y-(LY-22))*AS);c+=I3(255,128,52,.13)*exp(-length(h)/26)*flick(5);
    return c;}
float3 floorp(float2 p,M m,float3 c){float dark=1-.80*m.shadow;[branch]float fd=sat(m.flr+m.temple)*step(DECK,p.y);[branch]if(fd<.004)return c*dark;float2 w=float2(p.x+cam,(p.y-DECK-2)*4.2);float wet=sm(.42,.62,fbm(w*float2(.03,.05)+2,4));float3 rn=float3(.12*(vn(float2(w.x*.35,p.y*1.9))-.5),-1,.25*(vn(float2(w.x*.2+4,p.y*2.3))-.5));
    float3 k=c+reflect2(p,DECK+1,1.75,rn,lerp(.9,.45,wet),1)*(.5+al(p,0))*lerp(.18,.5,wet);float4 ft=feet(p,rn,1.1,1,DECK+24);k=lerp(k,ft.rgb*.3+k*.2,ft.a*.15);return lerp(c,k,fd)*dark;}
float3 air(float2 p,float3 c){float2 v=(p+float2(-uOff,uMore.w))/SZ-.5;float d=dot(v,v);return c*(1-.4*d);}
)HLSL";
inline constexpr char kLair2[] = R"HLSL(// MK2's LAIR, the dungeon: one cold lamp high on the left rakes the near pier, the chains' and the bones' long shadows on it, the tunnels black with a breath of mist, wet slabs. Layers: tunnels (sky), the wall behind (trees), the near piers (wall), floor, bones, chains and plinths (flags)
#define BLOOM .055
#define EXPO 1.3
#define SATU .92
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)+h21(floor(sp.xy*1440/res.y/1.4)+91.3)-1.5)*.026*(.35+.65*sat(1-hot))
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
#define GONE (cam-453)      // from the sheet's camera
// The arcade's planes and the wide picture's: the wall behind, the piers and what hangs on them, the floor in strips (what lies on it goes with its strip); a line through the strips for what is broad, or it would be cut at each
#define LAG(k) (1-(SZ.x<500?1:1.172)*(k))
#define NEAR LAG(.178)
#define BACK LAG(.413)
float strip(float y){return LAG(y<176?.413:y<193?.298:y<205?.178:y<221?.119:y<237?.06:0);}
float broad(float y){return LAG(.413-.0052*(y-166));}
#define Y0 184.
float open1(float2 p,float l){float2 u=UV(p);return SMP(tM0,u,l).x;}
float prop(float2 p,float l){return SMP(tM1,UV(p),l).y;}
// The art's own relief, from the logarithm of its light (Masks): what stands out at three sizes, the slow shading left out
float2 rise(float2 p,float l,float e){return float2(SMP(tM2,UV(p+float2(e,0)),l).z-SMP(tM2,UV(p-float2(e,0)),l).z,SMP(tM2,UV(p+float2(0,e)),l).z-SMP(tM2,UV(p-float2(0,e)),l).z)/(2*e);}
float2 relief(float2 p){return clamp(-.812*(1.1*rise(p,.7,.3)+.4*rise(p,2.6,.8)+.7*rise(p,4.2,2.4)-2.2*rise(p,5,8)),-.34,.34);}
// The light painted into the art, taken out in part: the piers' (Masks keeps their share), the wall's behind them (the rest of the light up there), the slabs'
float plain(float2 p,bool fl,float mid){float2 v=0;[unroll]for(int i=0;i<5;++i){float2 q=p+(i==1?float2(14,0):i==2?float2(-14,0):i==3?float2(0,14):i==4?float2(0,-14):0);float2 u=UV(q);float4 a=SMP(tM0,u,5);float w=SMP(tM2,u,5).w;v+=fl?float2(al(float2(q.x,clamp(q.y,Y0+9,248)),5),1):mid>.5?float2(max(al(q,5)-w,0),a.z):float2(w,a.w);}
    return pow(clamp((fl?.205:mid>.5?.197:.272)/(v.x/max(v.y,.02)+.03),.5,2.4),1.1);}
struct Q{float3 P,N;float gl;float3 d,s;};
void pl(inout Q q,float3 at,float3 c,float r,float wrap){at.y*=AS;float3 D=at-q.P;float l=length(D);D/=l;float n=sat((dot(q.N,D)+wrap)/(1+wrap));float3 e=c/(1+l*l/(r*r));
    q.d+=e*n;float3 H=normalize(D+normalize(float3(0,-.12,1)));q.s+=e*pow(sat(dot(q.N,H)),lerp(5,160,q.gl*q.gl))*lerp(.6,7,q.gl)*sat(n*4);}
// The lamp goes with the near pier; what hangs 22 off the stone stops it. Past the picture's edge nothing is known: no shadow from there
#define LX 165.
#define LAMP float3(LX-GONE*NEAR,-110,150)
float cast(float3 P){float t=(22-P.z)/(150-P.z);[branch]if(P.z>20)return 1;float2 q=lerp(float2(P.x,P.y/AS),LAMP.xy,t);return 1-.93*prop(q,.3+t*1.5)*sm(0,.04,t)*sm(uOff,uOff+12,q.x);}
float3 skyc(float2 p){return I3(3,4,5,.3)+I3(70,90,90,.10)*sm(100,190,p.y)*fbm(float2(p.x+GONE*BACK,p.y)/float2(40,18)+tim*.03,5);}
float3 scene(float2 p,M m){float open=m.sky;open=sat(lerp(open,open/max(1-m.solid,.05),sm(.55,.25,m.solid)));float3 c=0;
    [branch]if(open<.997){float f=m.flr,bk=m.trees,ps=m.flags;bool fl=f>.5;float3 lo=alb(p,2.4),hue=fl?alb(p,3.4):lerp(lo,alb(p,1),ps);float l0=lum(alb(p,fl?.4:.3*bk)),l1=l0+(l0-lum(lo))*(fl?.9:.5)*(1-.4*bk);float3 a0=max(l1,l0*.3)*hue/max(lum(hue),.0005);a0*=lerp(1,plain(p,fl,bk),sat(m.temple+bk+f));
        float3 a=lerp(lum(a0).xxx,a0,fl?lerp(1.1,.5,sm(168,200,p.y)):lerp(.7,.4,bk))*lerp(lerp(float3(1,.99,.95),float3(.8,.84,.82),bk),float3(1,1.04,.95),f);
        float z=100/max(p.y-112,2),k=1.1*(fl?sat(1.5-z*.5):lerp(1,.5,bk));float2 w=fl?float2((p.x-267+GONE*broad(p.y))*z+411.3,z*200):p+float2(ps>.5?457+GONE*max(NEAR,strip(p.y)):274.2+GONE*(bk>.5?BACK:NEAR),0),g=(w+float2(fl?GONE*(strip(p.y)-broad(p.y))*z:0,0))*1.4;
        float n0=fbm(g,5);float2 gr=float2(fbm(g+float2(.22,0),5)-n0,fbm(g+float2(0,.22),5)-n0)*k;a*=1+(n0-.5)*1.1*k;a*=1-.45*sm(.42,.68,fbm(w/float2(46,38)+7,5));
        [branch]if(p.y<Y0&&!fl)a*=1-.616*sm(.17,.40,fbm(float2(w.x/2.6,w.y/70)+3,4)*fbm(w/float2(30,60)+5,3))*sm(Y0,Y0-24,p.y);
        float2 rl=relief(p)*(fl?2:1);Q q;q.gl=.35;q.d=0;q.s=0;q.P=fl?float3(p.x,(Y0+30)*AS,max(.01,90*sat((p.y-Y0)/(254-Y0)))):float3(p.x,p.y*AS,22*ps-110*bk);q.N=normalize(fl?float3(rl.x*.55-gr.x*.7,-1,.22+rl.y*.5-gr.y):float3(rl-gr*.7,.62));
        float ao=1-.75*sat((prop(p,4.6)*.5+prop(p,5)*.7)*1.1)*(1-ps)*(1-.5*f)-.35*bk*(1-sat(SMP(tM0,UV(p),5).z+open1(p,5)));ao=max(ao*(1-.5*exp(-abs(p.y-Y0)/7)*(1-.5*ps)),.12);
        q.d=lerp(I3(44,54,44,.3),I3(116,126,134,1.3),.5-.5*q.N.y)*(fl?.9:1)*ao;pl(q,LAMP,I3(205,214,216,5.5)*cast(q.P),230,.06);
        c=a*q.d*(.35+.65*ao)+q.s*.22*lerp(1,.6,bk)*(.4+1.2*n0)*(.35+1.95*lum(a0));}
    [branch]if(open>.003)c=lerp(c,skyc(p),open);
    return c;}
float3 floorp(float2 p,M m,float3 c){float dark=1-.85*m.shadow*m.flr;[branch]if(m.flr<.004)return c*dark;float2 w=float2((p.x-267+GONE*broad(p.y))*100/max(p.y-112,2)+411.3,20000/max(p.y-112,2));
    float v=al(p,0),n0=fbm(w*float2(.02,.034)+3.7,6),wet=sm(.50,.58,n0-(v-.3)*.25);float2 rl=relief(p)*2.6*lerp(1,.133,wet);
    float3 rn=float3(rl.x,-1,rl.y);float r=lerp(.16*(.5+v),.55,wet)*lerp(1,.45,sat((p.y-Y0)/54));
    float3 k=c*(1-.55*wet)+reflect2(p,Y0,1.75,rn,lerp(1.05,.10,wet),1)*r;float4 ft=feet(p,rn,lerp(1.1,.15,wet),1,234);k=lerp(k,ft.rgb*.3+k*.2,ft.a*lerp(.16,.5,wet));return lerp(c,k,m.flr)*dark;}
float3 air(float2 p,float3 c){float2 v=(p+float2(-uOff,uMore.w))/SZ-.5;float d=dot(v,v);c*=(1-.85*d)/(1-.55*d);return lerp(c*float3(.97,1,1.05),c,sat(lum(c)*(1-.55*d)*EXPO*6));}
)HLSL";
inline constexpr char kPortal[] = R"HLSL(// MK2's PORTAL, the torn sky: a vortex of embers over the void lights the pillars, the rail and the steps, a pale moon in the red haze. Layers: sky, its bands (cloud), the moon, the vortex and its veil (sp1), pillars, rail and steps (wall), floor
#define BLOOM .055
#define EXPO 1.3
#define SATU .92
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)+h21(floor(sp.xy*1440/res.y/1.4)+91.3)-1.5)*.026*(.35+.65*sat(1-hot))
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
#define GONE (cam-419)      // from the sheet's camera
#define NEAR (SZ.x<500?.75:.6966)   // the pillars' and the rail's pace: the arcade's, and the wide picture's; the steps stand still
#define Y0 208.
#define VC float2(270,142-.375*uMore.w)   // the vortex's eye
#define MC float2(129,60-uMore.w)         // the moon stands still on the screen, as the sky does
float open1(float2 p,float l){float2 u=UV(p);float4 b=SMP(tM1,u,l);return SMP(tM0,u,l).x+b.z+b.w;}
float opn(float2 p,float l){float2 u=UV(p);float4 b=SMP(tM1,u,l);return SMP(tM0,u,l).x+b.z+b.w+2.5*SMP(tM2,u,l).x;}   // the vortex gives more than the sky
// The open sky as a lamp: it lights what is beside it, from its side. The masks' ladder ends at 8 pixels: what is farther comes in rings
float spillo(float2 p,float3 N){static const float3 R[4]={float3(12,6,.092),float3(27,8,.041),float3(48,8,.031),float3(78,8,.022)};float s=.272*opn(p,5);[unroll]for(int i=0;i<4;++i)[unroll]for(int k=0;k<int(R[i].y);++k){float a=(k+.5*i)*2*PI/R[i].y;s+=R[i].z*opn(p+R[i].x*float2(cos(a),sin(a)),5);}
    float2 g=float2(opn(p+float2(9,0),5)-opn(p-float2(9,0),5),opn(p+float2(0,9),5)-opn(p-float2(0,9),5));return s*(.35+1.4*sat(dot(N,normalize(float3(g*3,.35)))));}
// The art's own relief, from the logarithm of its light (Masks): what stands out at three sizes, the slow shading left out
float2 rise(float2 p,float l,float e){return float2(SMP(tM2,UV(p+float2(e,0)),l).z-SMP(tM2,UV(p-float2(e,0)),l).z,SMP(tM2,UV(p+float2(0,e)),l).z-SMP(tM2,UV(p-float2(0,e)),l).z)/(2*e);}
float2 relief(float2 p){return clamp(-.812*(1.1*rise(p,.7,.3)+.4*rise(p,2.6,.8)+.7*rise(p,4.2,2.4)-2.2*rise(p,5,8)),-.34,.34);}
// The light painted into the art, taken out in part: the stone's (Masks keeps its share), the slabs'
float plain(float2 p,bool fl){float2 v=0;[unroll]for(int i=0;i<5;++i){float2 q=p+(i==1?float2(14,0):i==2?float2(-14,0):i==3?float2(0,14):i==4?float2(0,-14):0);v+=fl?float2(al(float2(q.x,clamp(q.y,Y0+9,248)),5),1):float2(SMP(tM2,UV(q),5).w,SMP(tM0,UV(q),5).w);}return pow(clamp(.24/(v.x/max(v.y,.02)+.03),.5,2.4),.5);}
float4 moonD(float2 p,float2 c,float r,float3 col,float seed){float2 d=(p-c)*float2(1,AS)/r;float l=length(d);if(l>1.05)return 0;float z=sqrt(sat(1-l*l));float2 q=d/(1+z*.6)*3.1+seed;float t=.60+.5*fbm(q,6)-.22*sm(.46,.62,fbm(q*.45+7,4));float2 v=voro(q*1.6);t*=.86+.2*sm(.0,.35,v.x)+.12*sm(.42,.36,abs(v.x-.12)*4);float k=aa((l-1)*r);return float4(col*t*(.35+.75*z),1)*k;}
// A deck of cloud seen from the ground: it runs away to the horizon. s: the screen's own place
float cd7(float2 q,int w,int o){return sat((fbm(q+float2(fbm(q*.6+3.1,w),fbm(q*.6+8.7,w))*1.7,o)-.36)*2.6);}
float3 deck(float2 p,float2 s){float h=sat(s.y/170),v=max(170-s.y,0)*.45+58,g=length((p-VC)*float2(1,AS));float2 q=float2((s.x-267)/v*1.15,330/v)*1.56+float2(tim*.01+3,3),dir=normalize(float2(.45,1));
    float d=cd7(q,3,7),k=0;[branch]if(d>.003)[loop]for(int i=1;i<=6;++i)k+=cd7(q+dir*i*.07,3,4);float ky=exp(-k*.55);
    float3 hor=I3(96,44,34,.6),gl=I3(255,110,50,.7)*exp(-g/70),c=lerp(I3(16,18,30,.7),hor,pow(h,2.4))+gl;
    float3 cl=lerp(I3(18,17,24,.75),I3(140,68,50,.7),ky*(.25+.75*exp(-g/154)))+gl*.35*ky;return lerp(c,lerp(cl,hor,.55*h*h*h),d*.94);}
float3 whirl(float2 p){float2 d=(p-VC)*float2(1,AS);float r=length(d),an=atan2(d.y,d.x),lr=log(max(r,3)/50),k=an+lr*2.1-tim*.15;float2 q=float2(cos(k),sin(k))*1.15+lr*1.5,e=float2(fbm(q*1.3+3,4),fbm(q*1.3+8,4))-.5;
    float n=fbm(q*1.7+e*1.5,7),n2=fbm(q*1.7+e*1.5+float2(.09,.05),7),li=exp(-max(r-24,0)/52),t=(r-24)/7;float3 ht=I3(255,140,60,1.1),c=lerp(I3(30,12,10,.6),I3(120,44,24,.7),sat(n*1.9-.45));
    c+=ht*(li*li*sat(.5+(n-n2)*5)*sat(n*2.4-.55)*1.6+.8*exp(-t*t)*sat(n*2-.3));return c*sm(8.4,25.2,r);}
float3 skyc(float2 p){float2 s=p+float2(0,uMore.w);float w=sm(120,70,length(p-VC));float3 c=0;[branch]if(w<.997)c=deck(p,s);[branch]if(w>.003)c=lerp(c,whirl(p),w);
    float d=max(length((p-MC)*float2(1,AS))-33,0),t=.8;float3 col=I3(214,178,140,.62);[branch]if(d<80)t=lerp(lerp(.86,1-.7*clouds(float2(s.x/70+2.2,s.y/17),float2(.3,-.8),.46).x,sm(0,14,d)),.8,sm(40,80,d));   // no cloud across its face: it read as a stain
    [branch]if(d<2)c+=moonD(p,MC,33,col,3.7).rgb*t;return c+col*(.10*exp(-d/18.15)+.05*exp(-d/85.8))*(.5+.5*t);}
struct Q{float3 P,N;float gl;float3 d,s;};
void pl(inout Q q,float3 at,float3 c,float r,float wrap){at.y*=AS;float3 D=at-q.P;float l=length(D);D/=l;float n=sat((dot(q.N,D)+wrap)/(1+wrap));float3 e=c/(1+l*l/(r*r));
    [branch]if(at.z<0&&q.P.z>0){float t=-q.P.z/(at.z-q.P.z);float2 k=lerp(q.P.xy,at.xy,t);k.y/=AS;e*=sat(open1(k,2.5+t*1.2))*step(1,k.y)*sm(2,9,q.P.z);}   // on the floor: through the openings only
    q.d+=e*n;float3 H=normalize(D+normalize(float3(0,-.12,1)));q.s+=e*pow(sat(dot(q.N,H)),lerp(5,160,q.gl*q.gl))*lerp(.6,7,q.gl)*sat(n*4);}
float3 scene(float2 p,M m){float open=sat(m.sky+m.cloud+m.moon);open=sat(lerp(open,open/max(1-m.solid,.05),sm(.55,.25,m.solid)));float3 c=0;
    float veil=sat(m.sp1/max(1-open,.02)),lit=veil*(1-.75*sm(.16,.34,al(p,0))*sm(-2,8,p.y-VC.y-12)*sm(52,40,abs(p.x-VC.x)));   // of the vortex's own art only what stands before its foot stays
    [branch]if(max(open,lit)<.997){float f=m.flr;bool fl=f>.5;float st=m.flags;float3 a0=alb(p,0);a0=max(a0+(a0-alb(p,2.4))*(fl?0:lerp(.6,.9,st)),a0*.3);a0*=lerp(plain(p,fl),lerp(1.5,1.05,sm(174,182,p.y)),st);float3 a=lerp(lum(a0).xxx,a0,.3)*lerp(1,float3(1,.88,.8)*lerp(1,.88,f),max(st,max(f,.6)));
        float z=100/max(p.y-112,2),k=fl?sat(1.5-z*.5):1;float2 w=fl?float2((p.x-267+GONE*(.00597*p.y-.5157))*z+377,z*200):p+float2(251+GONE*NEAR*(1-st),0),g=w*1.5;
        float n0=fbm(g,5);float2 gr=float2(fbm(g+float2(.22,0),5)-n0,fbm(g+float2(0,.22),5)-n0)*k;a*=1+(n0-.5)*1.1*k;a*=1-.45*sm(.42,.68,fbm(w/float2(46,38)+7,5));
        [branch]if(p.y<Y0&&!fl)a*=1-.55*sm(.17,.40,fbm(float2(w.x/2.6,w.y/70)+3,4)*fbm(w/float2(30,60)+5,3))*sm(Y0,Y0-24,p.y);
        float2 rl=relief(p)*(fl?2:1)-.6*rise(p,.3,.3)*st;Q q;q.gl=.35;q.d=0;q.s=0;q.P=fl?float3(p.x,(Y0+30)*AS,max(.01,90*sat((p.y-Y0)/(254-Y0)))):float3(p.x,p.y*AS,0);q.N=normalize(fl?float3(rl.x*.55-gr.x*.7,-1,.22+rl.y*.5-gr.y):float3(rl-gr*.7,.62));
        float ao=1-.5*exp(-abs(p.y-Y0)/7);
        q.d=(lerp(I3(50,46,42,.2),I3(104,118,156,.7),.5-.5*q.N.y)*(fl?.9:1)+I3(224,116,74,.3)*spillo(p,fl?float3(0,-.6,.8):q.N))*ao;
        pl(q,float3(VC.x,VC.y-10,-70),I3(255,120,60,7),130,.06);pl(q,float3(MC.x,20,120),I3(190,180,190,.55),170,.12);pl(q,float3(VC,16),I3(255,126,64,1.1),80,.12);
        c=a*q.d*(.35+.65*ao)+q.s*.2*(.4+1.2*n0)*(.35+1.95*lum(a0));}
    [branch]if(max(open,lit)>.003){float3 s=skyc(p);c=lerp(lerp(c,s,open),s,lit);}
    return c;}
float3 floorp(float2 p,M m,float3 c){float dark=1-.85*m.shadow*m.flr;[branch]if(m.flr<.004)return c*dark;float2 rl=relief(p)*2.6;
    float3 rn=float3(rl.x,-1,rl.y);float r=.10*(.5+al(p,0))*lerp(1,.45,sat((p.y-Y0)/54));
    float3 k=c+reflect2(p,Y0,1.75,rn,1.05,1)*r;float4 ft=feet(p,rn,1.1,1,234);k=lerp(k,ft.rgb*.3+k*.2,ft.a*.10);return lerp(c,k,m.flr)*dark;}
float3 air(float2 p,float3 c){float2 v=(p+float2(-uOff,uMore.w))/SZ-.5;float d=dot(v,v);c*=(1-.85*d)/(1-.55*d);return lerp(c*float3(.97,1,1.05),c,sat(lum(c)*(1-.55*d)*EXPO*6));}
)HLSL";
inline constexpr char kDeadPool[] = R"HLSL(// MK2's DEAD POOL, the cellar of the hooks: a brown wet wall, the red fire behind the grates, a cold lamp overhead, acid that holds both. Layers: wall, hooks (flags), acid (sp1), grates (sp2), what is behind them (moon)
#define BLOOM .055
#define EXPO 1.25
#define SATU .92
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)+h21(floor(sp.xy*1440/res.y/1.4)+91.3)-1.5)*.026*(.35+.65*sat(1-hot))
static const float kGrate[]={309,497,784,969};   // the grates, in the arena
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
float ch(int k,float2 p,float l){float2 u=UV(p);if(k<4)return SMP(tM0,u,l)[k];if(k<8)return SMP(tM1,u,l)[k-4];return k==8?SMP(tM2,u,l).x:SMP(tAlb,u,l).a;}
float chs(int k,float2 p,float l){float e=exp2(l)*.0625;return .25*(ch(k,p+float2(e,e),l)+ch(k,p+float2(-e,e),l)+ch(k,p+float2(e,-e),l)+ch(k,p+float2(-e,-e),l));}
// The art's own relief, from the logarithm of its light (Masks): what stands out at three sizes, the slow shading left out
float2 rise(float2 p,float l,float e){return float2(SMP(tM2,UV(p+float2(e,0)),l).z-SMP(tM2,UV(p-float2(e,0)),l).z,SMP(tM2,UV(p+float2(0,e)),l).z-SMP(tM2,UV(p-float2(0,e)),l).z)/(2*e);}
float2 relief(float2 p){return clamp(-.812*(1.1*rise(p,.7,.3)+.4*rise(p,2.6,.8)+.7*rise(p,4.2,2.4)-2.2*rise(p,5,8)),-.34,.34);}
// The light painted into the wall, taken out in part
float plain(float2 p){float2 v=0;[unroll]for(int i=0;i<5;++i){float2 q=p+(i==1?float2(14,0):i==2?float2(-14,0):i==3?float2(0,14):i==4?float2(0,-14):0);v+=float2(SMP(tM2,UV(q),5).w,SMP(tM0,UV(q),5).w);}return pow(clamp(.48/(v.x/max(v.y,.02)+.03),.5,2.4),1.1);}
// A grate's bar read along itself: thin and unbroken
float bar(float2 p){float o=al(p,0),v=o,h=o;[unroll]for(int i=1;i<3;++i){v+=al(p+float2(0,2*i),0)+al(p-float2(0,2*i),0);h+=al(p+float2(2*i,0),0)+al(p-float2(2*i,0),0);}return .13*max(v,h)+.35*o;}
// Where a grate is, by its place in the arena: read from the bars around, the fire went dark between them as the camera walked
float grated(float2 p){float x=p.x+cam,sq=min(abs(x-kGrate[1]),abs(x-kGrate[2])),ro=min(abs(x-kGrate[0]),abs(x-kGrate[3]));return max(sm(36,34,sq),sm(50,48,ro))*sm(124,122,p.y);}
struct Q{float3 P,N;float gl;float3 d,s;};
void pl(inout Q q,float3 at,float3 c,float r,bool stop,float wrap){at.y*=AS;float3 D=at-q.P;float l=length(D);D/=l;float n=sat((dot(q.N,D)+wrap)/(1+wrap));float3 e=c/(1+l*l/(r*r));[branch]if(max(e.r,max(e.g,e.b))<.0006)return;
    [branch]if(stop&&q.P.z<28){float t=(30-q.P.z)/(at.z-q.P.z);float2 k=lerp(q.P.xy,at.xy,t);k.y/=AS;e*=1-.93*chs(5,k,2+t*1.5)*sm(0,.04,t);}   // the hooks stand in its way
    q.d+=e*n;float3 H=normalize(D+normalize(float3(0,-.12,1)));q.s+=e*pow(sat(dot(q.N,H)),lerp(5,160,q.gl*q.gl))*lerp(.6,7,q.gl)*sat(n*4);}
float3 scene(float2 p,M m){float3 a=alb(p,0);float wl=sat(1-m.flags-m.moon),hook=m.flags>.5?1:0;[branch]if(wl>.01)a*=lerp(1,plain(p),m.temple);float3 a0=a;
    a=lerp(lum(a).xxx,a,.75)*float3(1.02,.92,.82)*wl+lerp(lum(a).xxx,a,.3)*float3(.9,.92,.95)*m.flags;float4 mt=float4(.22,.42,1.2,1.3)*wl+float4(.9,.62,.35,2)*m.flags;
    float2 w=p+float2(hook?(cam-387)*1.3+393:cam-151.2,0),g=(hook?float2(al(p,1)*9,p.y):w)*mt.w;   // the hooks hang at four depths: their grain is held by the art itself
    float n0=fbm(g,5);float2 gr=float2(fbm(g+float2(.22,0),5)-n0,fbm(g+float2(0,.22),5)-n0)*mt.z;a*=1+(n0-.5)*1.1*mt.z;
    a*=1-.6*sm(.42,.68,fbm(w/float2(46,38)+7,5));[branch]if(p.y<206)a*=1-.484*sm(.17,.40,fbm(float2(w.x/2.6,w.y/70)+3,4)*fbm(w/float2(30,60)+5,3))*sm(206,182,p.y);
    Q q;q.P=float3(p.x,p.y*AS,30*m.flags);q.N=normalize(float3(relief(p)-gr*.7,.62));q.gl=mt.y;q.d=0;q.s=0;
    float ao=1-.75*sat((chs(5,p,4.6)*.5+chs(5,p,5.8)*.7)*1.1)*(1-m.flags);ao=max(ao*(1-.5*exp(-abs(p.y-206)/7)*(1-.5*m.flags)),.12);
    q.d=lerp(I3(60,70,46,.3),I3(110,112,118,.40),.5-.5*q.N.y)*ao;pl(q,float3(267,-90,150),I3(190,196,205,.9),170,false,.12);
    [loop]for(int i=0;i<4;++i){float x=kGrate[i]-cam,on=sat((x+33)/66)*sat((567-x)/66);[branch]if(on>0)pl(q,float3(x,70,46),I3(255,74,34,5)*on,34,true,.06);}   // as much of its light as of it is on the screen
    float3 c=a*q.d*(.35+.65*ao)+q.s*mt.x*(.4+1.2*n0)*(.35+1.95*lum(a0));
    [branch]if(m.sp2+m.moon>.003&&p.y<160){float rx=min(abs(p.x+cam-kGrate[0]),abs(p.x+cam-kGrate[3])),low=rx<48?max(sm(101,100.2,p.y),sm(18.4,17.6,rx)*sm(108,107.3,p.y)):1;   // a round grate ends in solid iron: no fire past its last row
        float hl=sat(m.moon+m.sp2*sm(.28,.22,bar(p))*low)*(1-m.flags)*grated(p);c=lerp(c*lerp(1,.22,m.sp2),lerp(I3(170,26,10,.9),I3(255,98,36,1.35),pow(sat(p.y/122),1.5))*(.45+1.1*fbm(float2(p.x+cam,p.y)/float2(26,34)+float2(0,tim*.2),5)),hl);}
    return c;}
float3 floorp(float2 p,M m,float3 c){float acid=sat(m.sp1+m.moon)*sm(172,178,p.y);[branch]if(acid<.004)return c;float x=p.x+cam+6;
    float2 r=float2(fbm(float2(x*.10,(p.y-170)*.9-tim*.5),4)-.5,fbm(float2(x*.07+9,(p.y-170)*.8+tim*.4),4)-.5);float3 rf=sm(222,214,p.y)*reflect2(p,177,1.5,float3(r.x*.5,-1,r.y*.7),.35,1);
    return lerp(c,I3(34,58,26,.35)*(.35+1.1*fbm(float2(x*.05,p.y*.3),4))+rf*(.62+1.2*sm(.62,.75,fbm(float2(x*.22,p.y*1.3-tim),4))),acid);}
float3 air(float2 p,float3 c){float2 v=(p+float2(-uOff,uMore.w))/SZ-.5;float d=dot(v,v);c*=(1-.85*d)/(1-.55*d);return lerp(c*float3(.97,1,1.05),c,sat(lum(c)*(1-.55*d)*EXPO*6));}
)HLSL";
inline constexpr char kWasteland[] = R"HLSL(// MK2's WASTELAND, the last ember (the user's words of 23/12/2026: no planet, nothing in the air, darker: the arcade's own picture under a storm): a black sky over a dying red horizon, the ruins against it, the pyres the only warm light. Layers: sky and its painted bands (cloud), the ruins (trees), the pyres and the statues (temple), the rocks (flags), the road (floor)
#define BLOOM .07
#define EXPO 1.3
#define SATU .92
#define GRAIN (h21(floor(sp.xy*1440/res.y/1.4))+h21(floor(sp.xy*1440/res.y/1.4)+37.7)-1)*.018*(.35+.65*sat(1-hot))
#define I3(r,g,b,k) (rgb(r,g,b)*(k))
float opn(float2 p,float l){float4 b=SMP(tM1,UV(p),l);return SMP(tM0,UV(p),l).x+b.z+b.w;}
float2 rise(float2 p,float l,float e){return float2(SMP(tM2,UV(p+float2(e,0)),l).z-SMP(tM2,UV(p-float2(e,0)),l).z,SMP(tM2,UV(p+float2(0,e)),l).z-SMP(tM2,UV(p-float2(0,e)),l).z)/(2*e);}
float2 relief(float2 p){return clamp(-.812*(1.1*rise(p,.7,.3)+.4*rise(p,2.6,.8)+.7*rise(p,4.2,2.4)-2.2*rise(p,5,8)),-.34,.34);}
// The pyres' embers, by the art's own orange; l: how far
float pyre(float2 p,float l){float3 a=SMP(tAlb,UV(p),l).rgb;return sat((a.r-1.35*a.b-.35*a.g)*2.2-.05)*SMP(tM0,UV(p),l).w;}
float cd7(float2 q,int w,int o){return sat((fbm(q+float2(fbm(q*.6+3.1,w),fbm(q*.6+8.7,w))*1.7,o)-.36)*2.6);}
// s: the screen's own place (the sky stays when the view goes up)
float3 sky0(float2 s){float h=sat(s.y/134),v=max(150-s.y,0)*.5+40;float2 q=float2((s.x+cam*.1-300)/v*1.05,300/v)*1.5+float2(tim*.012+7,2),dir=normalize(float2(.1,1));
    float3 c=lerp(I3(9,6,14,1),I3(58,20,46,1),sm(.25,.86,h));c=lerp(c,I3(168,46,62,.95),pow(h,7));
    float d=cd7(q,3,6),k=0;[branch]if(d>.003)[loop]for(int i=1;i<=5;++i)k+=cd7(q+dir*i*.08,3,4);float ky=exp(-k*.6);
    float3 cl=lerp(I3(8,6,12,1),I3(132,42,58,.8),ky*sm(.25,1.05,h));return lerp(c,lerp(cl,c,.6*pow(h,5)),d*.93);}
float3 skyc(float2 p){float2 s=float2(p.x,p.y+uMore.w);float dm=1;[branch]if(p.y>127){s=float2(p.x+(fbm(float2(p.x/9,p.y*.9-tim),3)-.5)*8,127+uMore.w-(p.y-127)*2.);dm=.55*(1+.5*(fbm(float2((p.x+cam*.114)/14,p.y*1.3-tim*.5),3)-.5));}
    float3 c=sky0(s)*dm,a=alb(p,0);float v=al(p,1),x=p.x+(cam-460)*.114,sp=max(sm(1,-1,abs(x-358)-3-max(p.y-80,-9)*.42),sm(1,-1,abs(x-387)-3-max(p.y-92,-9)*.42));float sil=max(sm(101,106,p.y)*sm(.155,.115,v),sp*sm(.135,.10,v));   // the mountains and the pagoda, the arcade's own
    return lerp(c,lum(a)*I3(150,120,170,1.4)+c*.12+a*.5*sm(.02,.08,a.b),sil);}
struct Q{float3 P,N;float3 d,s;};
float3 scene(float2 p,M m){float open=sat(m.sky+m.cloud+m.moon);float3 c=0;
    [branch]if(open<.999){float f=m.flr;bool fl=f>.5;float3 a0=alb(p,0);float l0=lum(a0);a0*=pow(clamp(l0/max(lum(alb(p,4)),.003),.25,3),.35);float go=fl?uFloor.x+uFloor.y*p.y+460:(cam-460)*(m.flags>.5?.78:m.temple>.5?.41:.114)+276;
        float grass=sm(1.15,1.7,a0.g/max(a0.r,.003))*(1-m.trees);float3 a=lerp(lum(a0).xxx,a0,lerp(.42,.55,grass))*lerp(float3(1.,.94,1.02),float3(.8,.9,.7),grass)*lerp(1.9,1.9,m.trees);
        float2 w=p+float2(go,0),g=w*1.5;float n0=fbm(g,5);float2 gr=float2(fbm(g+float2(.22,0),5)-n0,fbm(g+float2(0,.22),5)-n0);a*=1+(n0-.5)*.9;a*=1-.40*sm(.42,.68,fbm(w/float2(46,38)+7,5));
        float2 rl=relief(p)*(fl?1.6:1.2);float3 N=normalize(fl?float3(rl.x*.6-gr.x*.5,-1,.25+rl.y*.6-gr.y*.6):float3(rl-gr*.55,.62));
        float3 L=lerp(I3(52,40,54,.55),I3(114,104,140,1.25),.5-.5*N.y);
        // the horizon behind: a thin red edge on what stands before it
        float2 up=float2(0,-1);float r=sat(.6*opn(p+float2(0,-2.2),1)+.25*(opn(p+float2(2.2,0),1)+opn(p-float2(2.2,0),1))-open)*(1-f);L+=I3(214,72,80,1.5)*r*sm(70,125,p.y);
        L+=I3(190,70,80,.20)*sat(-N.y+.2)*(fl?sm(254,205,p.y)*1.6:1);
        float glow=0;[unroll]for(int i=0;i<5;++i){float a1=i*1.257;glow+=pyre(p+float2(cos(a1),sin(a1))*lerp(9,26,i&1),4.6);}glow=glow*.2+.6*pyre(p,5);float fk=.80+.4*vn(float2(tim*2.6,floor((p.x+go)/300)*7));
        L+=I3(255,122,44,5.5)*glow*fk*(.45+.55*sat(-N.y+.35));
        c=a*L;float e=pyre(p,.3);c+=I3(255,104,26,3.2)*e*e*fk*(.35+1.3*fbm(float2((p.x+go)/3,p.y/4+tim*.9),4));
        c=lerp(c,I3(66,32,56,.6),.42*m.trees*sm(120,176,p.y));}   // the ruins far off, in the dust
    [branch]if(open>.003)c=lerp(c,skyc(p),open);
    return c;}
float3 floorp(float2 p,M m,float3 c){float dark=1-.8*m.shadow;[branch]if(m.flr<.004)return c*dark;float2 w=persp(p,112,100)+float2(-46,0);float n0=fbm(w*float2(.018,.03)+3.7,5);float v=al(p,0),wet=sm(.40,.52,n0+.05-(v-.3)*.3);
    float2 rl=relief(p)*2;float3 rn=lerp(float3(rl.x,-1,rl.y),float3(0,-1,0),.75*wet);
    float3 k=c*(1-.25*wet)+reflect2(p,212,1.75,rn,lerp(1.,.4,wet),1)*lerp(.10,.42,wet)*lerp(1,.6,sat((p.y-212)/50));float4 ft=feet(p,rn,1,1,234);k=lerp(k,ft.rgb*.3+k*.2,ft.a*(.12+.2*wet));return lerp(c,k,m.flr)*dark;}
float3 air(float2 p,float3 c){float2 v=(p+float2(-uOff,uMore.w))/SZ-.5;float d=dot(v,v);return c*(1-.5*d);}
)HLSL";
}  // namespace mk5stagegpu
