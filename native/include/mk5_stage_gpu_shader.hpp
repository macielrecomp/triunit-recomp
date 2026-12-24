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
float seg(float2 p,float2 a,float2 b){float2 q=p-a,v=b-a;return length(q-v*sat(dot(q,v)/dot(v,v)));}
float box(float2 p,float2 b){float2 d=abs(p)-b;return length(max(d,0))+min(max(d.x,d.y),0);}
float sm(float a,float b,float x){return smoothstep(a,b,x);}
float3 mix3(float3 a,float3 b,float3 c,float t){return t<.5?lerp(a,b,t*2):lerp(b,c,t*2-1);}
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
float3 lamp(float2 p,float3 N,float3 at,float3 c,float r,float wrap){float3 L=float3((p-at.xy)*float2(-1,-AS),at.z);float d=length(L);float n=sat((dot(N,L/d)+wrap)/(1+wrap));float f=1/(1+(d*d)/(r*r));return c*n*f*f;}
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
float stars(float2 p){float2 i=floor(p/4.),f=frac(p/4.);float2 r=h22(i);float b=h21(i+7.7);float d=length((f-.2-.6*r)*float2(1,AS))*4;return pow(b,44)*sm(.42,0,d)*1.8;}
float petals(float2 p,float seed,float cell,float size){float2 q=p+float2(tim*-14,tim*-9)*(cell/40);q.x+=sin(q.y*.09+seed)*4;float2 i=floor(q/cell);float2 r=h22(i+seed);if(r.x>.72)return 0;float2 f=(frac(q/cell)-.25-.5*r)*cell;float a=h21(i+seed*3)*6.28;f=float2(f.x*cos(a)-f.y*sin(a),f.x*sin(a)+f.y*cos(a));f/=size*(.6+.6*r.y);f.x/=1.;f.y/=.52;
    float k=length(f)-1+.35*sat(f.x)*(1-abs(f.y));return aa(k*size*.5);}
float motes(float2 p,float seed,float cell,float size){float2 q=p+float2(sin(tim+p.y*.05)*3,tim*6);float2 i=floor(q/cell);float2 r=h22(i+seed);if(r.x>.5)return 0;float2 f=(frac(q/cell)-.2-.6*r.yx)*cell;return exp(-dot(f,f)/(size*size))*r.y;}
// A smaller picture (uLess) draws a drop wider and fainter, or its line breaks up
float rainf(float2 p,float cell,float len,float slope,float seed){float2 q=float2(p.x-p.y*slope,p.y);float c=floor(q.x/cell);float r=h11(c+seed);float y=q.y/len+r*37-tim*(12+r*5);float k=floor(y);float r2=h21(float2(c,k+seed));float x=(frac(q.x/cell)-.5)*cell;float thin=exp2(uLess);return thin*sm(.17/thin,.0,abs(x))*sm(0,.25,frac(y))*sm(1,.75,frac(y))*step(.62,r2)*r2;}
// Light shafts: how much of the way to the source is open sky (screen-space, 28 taps)
// A band of mist, gone past 3.2 of its widths; a range is its ragged edge between these rows, all or nothing beyond them
bool band_(float y,float at,float w){return abs(y-at)<3.2*w;}
float ridgeline(float2 p,float base,float hh,float x,float seed,float w){if(p.y<base-1.12*hh-1)return 0;if(p.y>base+.12*hh+1)return 1;return aa(base-karst(x,seed,w)*hh-p.y);}
float shafts(float2 p,float2 s,float reach){float2 d=(s-p)*reach/28;float j=h21(p*res.y/SZ.y),a=0,w=1,t=0;[loop]for(int i=0;i<28;++i){float2 q=p+d*(i+j);M m=masks(q,2);a+=(m.sky+m.far*.35)*w;t+=w;w*=.965;}return a/t;}
// What rises from a still source o, up to H rows: the whirls it left with ride the air up at v rows a second, thin at first, then folding and thinning out. One wind for all.
float smoke(float2 p,float2 o,float s,float H,float v){float t=o.y-p.y,x=p.x-o.x;if(t<=0||t>=H||abs(x)>10+t*.7)return 0;float q=t-v*tim,g=(vn(float2((tim-t/v)*.35,3.7))-.35)*1.1,a=t*t/(t+36);
    float c1=a*((vn(float2(q/23,s))-.5)*.95+(vn(float2(q/9,s+5))-.5)*.3+g*.4),c2=a*((vn(float2(q/27,s+9))-.5)*1.25+(vn(float2(q/10,s+13))-.5)*.35+g*.4);float w=.75+t*.065;
    float d=exp(-pow((x-c1)/w,2))+.55*exp(-pow((x-c2)/(w*1.7),2))+.35*exp(-pow((x-lerp(c1,c2,.5))/(w*2.6+abs(c1-c2)*.4),2));return d*(.45+1.1*fbm(float2((x-c1)/(w*1.8)+s,q/12),3))*sm(0,3,t)*pow(1-t/H,1.4)/(1+t*.022);}
// A bronze censer standing at o with three sticks of incense; key: the light on it, from dir. The sticks end at o.y-CTOP*s
#define CTOP 16.5
float3 censer(float2 p,float3 c,float2 o,float s,float3 key,float3 dir,float3 amb){float2 q=(p-o)*float2(1,-AS)/s;if(abs(q.x)>10||q.y<-1||q.y>22)return c;float ax=abs(q.x);
    float d=min(max(ax-1.0,abs(q.y-1.8)-2.2),max(abs(ax-4.3+(q.y)*.10)-1.05,abs(q.y-1.9)-2.3));d=min(d,max(length(float2(q.x/6.6,(q.y-7.2)/4.2))*4.2-4.2,q.y-9.2));d=min(d,box(q-float2(0,9.3),float2(7.1,.75)));d=min(d,max(abs(length((float2(ax,q.y)-float2(6.0,11.4))*float2(1,.8))-1.7)-.55,9.6-q.y));
    float3 n=normalize(float3(q.x/6.8,-(q.y-7)*.13-.1,sqrt(sat(1-q.x*q.x/60))+.15));float gr=fbm(q*1.1+3,3);float band=step(5.6,q.y)*step(q.y,8.);float rel=fret(float2(q.x/2.4,(q.y-5.6)/2.4))*band;
    float3 b=lerp(rgb(112,82,46),rgb(58,104,88),sm(.45,.7,gr)*.8)*(.55+.6*rel+.3*gr);float dif=sat(dot(n,normalize(dir))*.8+.2);float3 col=b*(amb+key*dif)+key*pow(dif,14)*.10;
    c=lerp(c,c*.45,sm(1.2,-1.,length(float2(q.x/8.,q.y*1.6))-.6)*(1-aa(d*s)));
    [unroll]for(int i=-1;i<=1;++i){float2 e=float2(i*2.7,i==0?16.5:15.);float k=seg(q,float2(i*1.3,9.),e)-.26;c=lerp(c,rgb(96,40,26)*(amb*1.5+key*.6),aa(k*s));float h=length(q-e);c+=rgb(255,96,24)*(1.1*sm(.6,.2,h)+.05*exp(-h*h/3.))*(.75+.5*vn(float2(tim*1.3+i*7,1)));}
    return lerp(c,col,aa(d*s));}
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
inline constexpr char kCourtyard[] = R"HLSL(// Light only (sky, light, air); the art stays: the full moon and incense
static const float CXP=267-(cam-366)*.1;          // the moon is far behind: it drifts a tenth of the way
#define BLOOM .11
#define EXPO 1.2
#define SATU .95
static const float2 SUN=float2(CXP+66,66);
static const float HZ=113;
float3 skyc(float2 p){float t=sat(p.y/HZ);float d=length((p-SUN)*float2(1,AS));float3 c;float2 q=float2(p.x/95+tim*.01,p.y/34);
    c=lerp(rgb(5,10,26),rgb(36,62,92),sm(0,1,t));c+=rgb(150,190,220)*(.42*exp(-max(d-27,0)/20)+.2*exp(-d/90));float2 k=clouds(q*float2(1,2.2)+9,normalize(SUN-p),.50);c=lerp(c,lerp(rgb(10,18,34),rgb(150,182,206),k.y*exp(-d/110)),k.x*.8);c+=stars(p)*(1-k.x)*(1-t)*sm(30,60,d);
    float2 mq=(p-SUN)*float2(1,AS)/27;float mr=length(mq);[branch]if((mr-1)*27<px()){float cr=.62+.5*fbm(mq*3.2+3,5)-.42*sm(.47,.62,fbm(mq*1.5+7,4));c=lerp(c,rgb(238,240,228)*1.05*cr*(1-.25*mr*mr),aa((mr-1)*27)*(1-k.x*.55));}
    // far karst ranges in the haze, behind the arcade's own mountain
    [loop]for(int i=0;i<3;++i){float base=HZ+2,hh=(46-i*11),x=p.x+i*61+80+(cam-366)*(.12+.03*i);float a=ridgeline(p,base,hh,x,3.+i*5,52-i*9);float f=.24+.25*i;
        float3 m=lerp(rgb(66,98,124),rgb(12,24,42),f+.1)+rgb(120,160,190)*.18*exp(-d/50);
        float mist=sm(base-4,base-32,p.y);c=lerp(c,m,a*(.35+.65*mist));}
    return c;}
float3 light(float2 p,M m,float3 a,float3 N,bool fl){float3 L=0;float d=length((p-SUN)*float2(1,AS));
    float2 dir=normalize(SUN-p);L=rgb(44,66,104)*.75;float o=fl?1:(masks(p+dir*5,3).sky+masks(p+dir*16,4).sky)*.8+.35;L+=rgb(176,206,232)*sat(dot(N,normalize(float3(dir*float2(1,1.1),.5))))*o*1.5*(fl?exp(-pow((p.x-SUN.x+20)/170,2))*1.7+.25:exp(-d/210)*1.5);
    return L;}
static const float GP=uWall;                     // the parapet's own scroll (mk5art::CourtyardParapet)
#define NB 4
static const float BX[NB]={30.,213.,307.,490.};static const float BY=180.6,BS=1.12;      // the censers on its rim, between the guards
float3 scene(float2 p,M m){float bg=m.sky;float3 c=0;[branch]if(bg<1){float3 a=alb(p,0);float2 w=p+float2(cam,0);float3 N=bump(p,3.2,.35,w);float3 L=light(p,m,a,N,false);c=a*L*(.9+.25*fbm(w*1.9,3));
    float3 f;
    f=a*rgb(120,160,190)+rgb(40,66,90)*.4;float2 dir=normalize(SUN-p);c+=rgb(200,224,244)*1.3*sat(masks(p+dir*1.5,1).sky-masks(p,0).sky)*exp(-length(p-SUN)/150)*(1-bg);
    c=lerp(c,f,m.far);}[branch]if(bg>0)c=lerp(c,skyc(p),bg);
    [loop]for(int i=0;i<NB;++i){float2 o=float2(BX[i]-GP,BY);if(abs(p.x-o.x)<14)c=censer(p,c,o,BS,rgb(176,206,232)*1.7,float3(o.x<SUN.x?.7:-.7,-.6,.5),rgb(44,66,104)*.9);}
    c+=rgb(150,186,214)*.30*pow(shafts(p,SUN,.9),1.4)*exp(-length(p-SUN)/170);
    return c;}
float3 floorp(float2 p,M m,float3 c){[branch]if(m.flr<=0)return c;float3 a=alb(p,0);float2 w=p+float2(cam,0);float3 N=bump(p,2.6,.55,w*float2(1,2));float3 k=a*light(p,m,a,N,true)*(.85+.35*fbm(w*float2(1.4,3),4));return lerp(c,k,m.flr);}
float3 air(float2 p,float3 c){
    [branch]if(band_(p.y,186,26)){float f=sat(fbm(float2((p.x+GP)/70+tim*.03,p.y/16),5)*2-.8);c=lerp(c,rgb(120,154,178)*.7,f*exp(-pow((p.y-186)/26,2))*.55);}
    [loop]for(int i=0;i<NB;++i){float2 o=float2(BX[i]-GP,BY-CTOP*BS/AS);c=lerp(c,rgb(178,202,218)*.62,sat(smoke(p,o,i*7+2,112,24)*.62));}
    return c;}
)HLSL";
inline constexpr char kPlate[] = R"HLSL(// A stage painted from its picture (LoadArt): planes, each with its own scroll, and what moves on them. b: the frame at rest, four units an arcade pixel; colours as the picture has them, one plane over another
Texture2D tArt:register(t10);
#define BLOOM .035
#define EXPO 1
#define SATU 1
#define VIG 0
#define TONE(c) sat(c)
#define SHADE .55
float4 art(float2 a,float l){float2 d;tArt.GetDimensions(d.x,d.y);return tArt.SampleLevel(S,a/d,l);}
float LV(){return max(0,log2(1016/res.y));}
float wrap(float x,float w){return x-w*floor(x/w);}
float high(float y){return max(abs(y),.5);}   // above a picture (the view follows an uppercut up): its mirror
float4 piece(float2 q,float4 r,float l){return any(q<0)||any(q>r.zw)?0:art(r.xy+q,l);}
// The floor's picture: its first row is y0 on the screen, yh the horizon, the fighters' feet at 948
float3 ground(float2 b,float4 r,float y0,float yh){float s=(b.y-yh)/(1016-yh);float u=(b.x-1068)/s+cam*4*(1016-yh)/(948-yh);float o=.25/s;float2 y=float2(r.x,r.y+clamp(b.y-y0,.5,r.w-.5));float l=LV();return (art(y+float2(wrap(u-o,r.z),0),l).rgb+art(y+float2(wrap(u+o,r.z),0),l).rgb)*.5;}
float flick(float s){return .74+.52*vn(float2(tim*5.3+s*7.1,s))*(.75+.5*vn(float2(tim*13+s*3.7,s+9)));}
// A flame, premultiplied: its picture (r, from its top left corner at o, k times its size) stands on its wick, its tongues run upwards
float4 flame(float2 b,float2 o,float4 r,float k,float s,bool flip){float2 q=(b-o)/k;if(any(q<0)||any(q>r.zw))return 0;float2 e=min(q,r.zw-q);float edge=sat(e.x/4)*sat(e.y/3);if(flip)q.x=r.z-q.x;
    float h=1-q.y/r.w;float up=q.y+tim*r.w*1.9;q.y=r.w-(r.w-q.y)*(1.02+.30*vn(float2(tim*3.1,s+3)));
    float a=h*h*(3-2*h);q.x+=a*r.z*(.62*(vn(float2(up/r.w*2.3,s))-.5)+.34*(vn(float2(up/r.w*5.5,s+5))-.5));q.y+=a*r.w*.30*(vn(float2(q.x/r.z*3+s,up/r.w*3.2))-.5);
    if(any(q<0)||any(q>r.zw))return 0;return art(r.xy+q,max(0,LV()-log2(k)))*edge*(.86+.28*vn(float2(tim*6.1,s+11)));}
// A sky that drifts where the picture's cover says so (1: still, .5: all of it), in two pictures that take turns
float3 drift(float2 a,float reach,float turn){float l=LV();float4 c=art(a,l);float m=sat((1-c.a)*2);[branch]if(m<=.004)return c.rgb;float2 f=frac(tim/turn+float2(0,.5)),w=1-abs(f*2-1);float2 g=float2(1,.12)*reach;float3 x=art(a-g*(f.x-.5)*m,l).rgb,y=art(a-g*(f.y-.5)*m,l).rgb;return lerp(c.rgb,(x*w.x+y*w.y)/(w.x+w.y),sat(m*2));}
float3 floorp(float2 p,M m,float3 c){return c;}
float3 air(float2 p,float3 c){return c;}
)HLSL";
inline constexpr char kCourtyardPlate[] = R"HLSL(// THE COURTYARD, a low sun on the temple's yard (the user's picture of 24/12/2026): the wall with its sky, the monks, the parapet, the guards, the paving
#define GLOW(x) (sm(.72,1.,x)*.35)
#define WET 1.7
static const float4 WALL=float4(8,8,2408,740),YARD=float4(8,764,2400,194),RAIL=float4(8,974,880,112),CROWD=float4(904,974,348,182),GUARD=float4(1268,974,380,345);
// The monks as the arcade moves them: where each head and body is (4x, in a period of the row), and how far it leans in each of the six pictures
static const float3 MONK[12]={{104,45,0},{219,45,2},{334,45,4},{41,62,1},{158,62,3},{275,62,5},{41,90,0},{158,90,2},{275,90,4},{100,130,1},{215,130,3},{332,130,5}};
static const float2 LEAN[36]={{2.5,-2},{-.5,-.5},{-2,1},{-2,1},{-.5,1},{2.5,-.5},{0,-.5},{0,1},{0,1},{0,1},{0,-.5},{0,-2},{-1.5,1},{-3,1},{-1.5,1},{1.5,-.5},{3,-2},{1.5,-.5},{3,-3},{1.5,-1.5},{-1.5,1.5},{-3,3},{-1.5,1.5},{1.5,-1.5},{-3,1},{-1.5,1},{1.5,-.5},{3,-2},{1.5,-.5},{-1.5,1},{-1,1},{-1,1},{-1,1},{.5,-.5},{2,-2},{.5,-.5}};
float2 lean(float2 q){int k=int(floor(uMore.x))%6,n=(k+1)%6;float f=sm(0,1,frac(uMore.x));float2 d=0;float w=.35;[loop]for(int i=0;i<12;++i){float2 e=q-MONK[i].xy;e.x-=CROWD.z*round(e.x/CROWD.z);float g=exp(-(e.x*e.x/900+e.y*e.y/500));int m=int(MONK[i].z)*6;d+=g*lerp(LEAN[m+k],LEAN[m+n],f);w+=g;}return d/w*1.3;}
float3 scene(float2 p,M m){float2 b=p*4;float w=(cam-138)*4,l=LV();float xa=.14*w;float3 c;
    if(b.y<822){c=drift(WALL.xy+float2(clamp(b.x+xa,.5,WALL.z-.5),min(high(b.y),WALL.w-.5)),26,11);c*=1-.2*sm(530,560,b.y);
        [branch]if(b.y>536&&b.y<722){float2 q=float2(b.x+.31*w,b.y-540);q-=lean(float2(wrap(q.x,CROWD.z),q.y));if(q.y>0&&q.y<CROWD.w)c=over(c,art(CROWD.xy+float2(wrap(q.x,CROWD.z),q.y),l));}
        if(b.y>=712)c=lerp(c,art(RAIL.xy+float2(wrap(b.x+.34*w,RAIL.z),min(b.y-712,RAIL.w-.5)),l).rgb,sat(b.y-712));}
    if(b.y>821){float y=b.y-822;float3 f=ground(b,YARD,822,448);float s=0;static const float POST[5]={300,520,1420,1640,2300};[loop]for(int i=0;i<5;++i){float q=abs(b.x-(POST[i]+260-(cam-366)*2.2)+y*3.1)/(26+y*.12);s+=exp(-q*q*q*q);}
        s=sat(s+sat((60-y)/60)*.35);f*=(1-.42*s)*float3(1.06,.98,.9);c=b.y<822?lerp(c,f,b.y-821):f;}
    c*=1-.28*sm(817,819,b.y)*sm(827,825,b.y);
    [loop]for(int g=0;g<4;++g){static const float2 AT[4]={{-14,0},{170,0},{446,1},{633,1}};float2 q=float2(b.x-(AT[g].x*4-.34*w),b.y-480);[branch]if(all(q>0)&&all(q<GUARD.zw)){if(AT[g].y>0)q.x=GUARD.z-q.x;c=over(c,art(GUARD.xy+q,l));}}
    float2 d=float2((b.x-1860+xa)/620,(b.y-330)/260);c=sat(1-(1-c)*(1-exp(-dot(d,d))*float3(.20,.10,.02)));c=c*(1-.35*(1-c))*1.12;c=max(lerp(dot(c,float3(.3,.59,.11)).xxx,c,1.14),0);
    float2 v=b/float2(2136,1016)-.5;return lin(sat(c*(1-.42*dot(v,v))));}
)HLSL";
inline constexpr char kThronePlate[] = R"HLSL(// THRONE ROOM, stone, red lacquer and gold by torchlight (the user's picture of 24/12/2026). The dragons in the round windows are the game's own, cut in stone from its pixels
#define WET 1.2
#define GLOW(x) (sm(.72,1.,x)*.5)
static const float4 WALL=float4(8,8,3999,746),STONE=float4(8,770,2400,270),TORCH=float4(3320,770,44,68),BOWL=float4(3380,770,88,70),CUT=float4(3484,770,160,128);static const float4 PILLAR[4]={float4(2424,770,208,824),float4(2648,770,208,824),float4(2872,770,208,824),float4(3096,770,208,824)};static const float MID=1999;
static const float3 FIRE[5]={{386,262,.55},{683,566,1},{980,262,.55},{1651,262,.55},{1948,566,1}};
float3 wall(float2 q,float l){float x=abs(q.x);x=x>WALL.z?2*WALL.z-x:x;return art(WALL.xy+float2(clamp(x,.5,WALL.z-.5),min(high(q.y),WALL.w-.5)),l).rgb;}
float fires(float2 b,float tx,bool low){float g=0;[loop]for(int i=0;i<10;++i){float3 f=FIRE[i%5];float2 d=b-float2(tx+(i<5?f.x:-f.x),f.y);[branch]if(abs(d.x)<620){float r=120+.4*clamp(b.y-700,0,400);float a=.50*exp(-(d.x*d.x/22500+d.y*d.y/28900));if(low)a+=.34*exp(-(d.x*d.x/(r*r)+(b.y-770)*(b.y-770)/8100));g+=f.z*a*lerp(1,flick(i),.55);}}return g;}
float3 lit(float3 c,float g){return c*(1+g*float3(1.05,.62,.26)*.9)+g*float3(.055,.026,.007);}
float3 scene(float2 p,M m){float2 b=p*4;float w=(cam-114)*4,l=LV();float ox=MID-1924+.56*w,tx=MID-ox;float3 c;
    if(b.y<747){c=wall(float2(b.x+ox,b.y),l);
        // the dragon: its own shape and shading, stone, an edge of the sky's light on it
        [loop]for(int i=0;i<4;++i){static const float X[4]={-1948,-683,683,1948};float2 e=b-float2(tx+X[i],285);float r=(length(e/float2(130,110))-1)*120;[branch]if(r<.5){
            float k=sm(.12,.88,m.temple);float2 u=UV(p),o=float2(.75,0)/SZ.x,v=float2(0,.75)/SZ.y;float up=sat(m.temple-SMP(tM0,u-v*1.5-o*.4,0).w),dn=sat(m.temple-SMP(tM0,u+v*1.3+o*.4,0).w);
            float3 s=art(CUT.xy+float2(wrap(e.x+400,CUT.z),wrap(e.y+300,CUT.w)),l).rgb*(.62+.55*fbm(e/46+X[i],4));float a=dot(tAlb.SampleLevel(S,u,3).rgb,float3(.3,.59,.11));s*=.55+.62*sat(a*1.2);
            s=lerp(s,float3(.50,.49,.47)*(.75+.5*fbm(e/9,3)),up*.85)*(1-.70*dn);
            c=lerp(c,s,k*sat(.5-r));}}
        [loop]for(int j=0;j<10;++j){float3 f=FIRE[j%5];float s=j<5?1:-1;bool t=f.z<.9;float4 r=t?TORCH:BOWL;float2 o=float2(tx+s*f.x-r.z*.5,t?228:520);[branch]if(b.x>o.x&&b.x<o.x+r.z)c=over(c,flame(b,o,r,1,j,s<0));}
        c=lit(c,fires(b,tx,b.y>655));}
    if(b.y>746){float3 f=ground(b,STONE,746,300)*float3(.74,.71,.70);f=lit(f,fires(b,tx,true));float y=b.y-746;
        if(y<89){float2 q=float2(b.x,745-y);f+=lit(wall(q+float2(ox,0),l+2.3),fires(q,tx,q.y>655))*.13*lerp(1,.2,y/89);}c=b.y<747?lerp(c,f,b.y-746):f;}
    [loop]for(int n=0;n<4;++n){static const float AT[4]={158,367,795,1007};float2 q=float2(b.x-(AT[n]*4-.78*w-104),high(b.y));[branch]if(q.x>0&&q.x<PILLAR[n].z&&q.y<PILLAR[n].w)c=over(c,art(PILLAR[n].xy+q,l));}
    float2 v=b/float2(2136,1016)-.5;return lin(sat(c*(1.10-.55*dot(v,v))));}
)HLSL";
inline constexpr char kPalacePlate[] = R"HLSL(// PALACE GATES, a cold night and the lions' fires (the user's picture of 24/12/2026): the far palace, the wall with its Buddha, lions, braziers and gate, the guards, mist low on the paving
#define WET 1.9
#define GLOW(x) (sm(.72,1.,x)*.5)
static const float4 FRONT=float4(8,8,4660,840),NIGHT=float4(8,864,2640,640),STONE=float4(8,1520,2400,270);static const float4 FLAME[3]={float4(2664,864,64,80),float4(2744,864,40,68),float4(2800,864,44,68)};static const float4 GUARD[4]={float4(2424,1520,364,411),float4(2804,1520,364,411),float4(3184,1520,364,411),float4(3564,1520,364,411)};static const float2 STAND[4]={{756,395},{1876,395},{2539.2,395},{3699.2,395}};
static const float4 BURN[18]={{2156,618,1,0},{2572,618,1,0},{968,618,1,0},{3200,618,1,0},{3760,618,1,0},{216,544,1,2},{1192,544,1,1},{1328,544,1,2},{1748,544,1,1},{1884,544,1,2},{2872,544,1,1},{3008,544,1,2},{3428,544,1,1},{3564,544,1,2},{698,117.8,1.7,1},{4034,117.8,1.7,1},{4415,-12.6,2.1,1},{4155,179.4,2.1,1}};   // the flames: their corner, size, picture
static const float3 FIRE[17]={{2188,690,1},{2604,690,1},{1000,690,1},{3232,690,1},{3792,690,1},{100,592,.42},{236,592,.42},{1212,592,.42},{1348,592,.42},{1768,592,.42},{1904,592,.42},{2892,592,.42},{3028,592,.42},{3448,592,.42},{3584,592,.42},{728,232,.6},{4064,232,.6}};    // their light: where from, how strong
static const float3 WARM=float3(1.5,.72,.24);
float3 scene(float2 p,M m){float2 b=p*4;float w=(cam-105)*4,l=LV();float GL=0,AR=0,fg=0;
    [loop]for(int i=0;i<17;++i){float3 f=FIRE[i];float2 d=b-float2(f.x-w,f.y);[branch]if(abs(d.x)<1000){float k=f.z*lerp(1,flick(i),.5);float2 e=d/float2(250,190);float r=length(d);GL+=k*exp(-pow(max(dot(e,e),1e-6),.75));AR+=k*(exp(-r/62)*.8+exp(-r/190)*.22);
        if(b.y>690){float y=b.y-(f.z>.5?770:765);if(f.z>.9){float s=170+.7*clamp(b.y-760,0,300);fg+=k*exp(-(d.x*d.x/(s*s)+y*y/3844));}else if(f.z<.5)fg+=k*.8*exp(-(d.x*d.x/22500+y*y/2304));}}}
    float3 c=drift(NIGHT.xy+float2(clamp(b.x+.2*w,.5,NIGHT.z-.5),min(high(b.y),NIGHT.w-1.5)),30,13);if(b.y>640)c*=.4;
    if(b.y>745.5)c=ground(b,STONE,746,300)*float3(.70,.84,.95)*(.72+fg*WARM*.85);
    float x=b.x+w;[branch]if(b.y<840&&x<FRONT.z)c=over(c,art(FRONT.xy+float2(max(x,.5),high(b.y)),l));
    [loop]for(int j=0;j<18;++j){float4 f=BURN[j];float4 r=FLAME[int(f.w)];float2 o=f.xy-float2(w,0);[branch]if(b.x>o.x&&b.x<o.x+r.z*f.z&&b.y>o.y&&b.y<o.y+r.w*f.z)c=over(c,flame(b,o,r,f.z,j,(j&1)!=0&&f.w<.5));}
    if(b.y<640){float2 d=float2(b.x+w-4452,b.y-120),e=float2(b.x+w-4192,b.y-312);c+=(exp(-length(d)/120)*flick(31)+exp(-length(e)/120)*flick(32))*.30*float3(1,.46,.14)*(.25+c);}
    [loop]for(int g=0;g<4;++g){float2 q=b-STAND[g]+float2(w,0);[branch]if(all(q>0)&&all(q<GUARD[g].zw))c=over(c,art(GUARD[g].xy+q,l));}
    c+=AR*float3(.34,.155,.045)*.42;
    [branch]if(b.y>590&&b.y<960){float n=fbm(float2(x/330-tim*.035,b.y/95+tim*.012),4)*.65+fbm(float2(x/140-tim*.075,b.y/48),3)*.35;float y=(b.y-748)/52;float k=sat(.45+3.3*(n-.5))*exp(-y*y);c=c*(1-.42*k)+(float3(.155,.19,.225)+GL*float3(.16,.07,.02))*k*.62;}
    float2 v=b/float2(2136,1016)-.5;return lin(sat(c*(1.12-.55*dot(v,v))));}
)HLSL";
inline constexpr char kPalace[] = R"HLSL(// From the arcade's own picture: an ink-wash morning with red maples
#define BLOOM .09
#define EXPO .95
#define SATU 1.02
static const float2 SUN=float2(150,74);static const float SR=17;
static const float HZ=157;
float3 skyc(float2 p){float t=sat(p.y/HZ);float d=length((p-SUN)*float2(1,AS));float3 c;float2 q=float2(p.x/110+tim*.01,p.y/38);
    c=lerp(rgb(84,95,104),rgb(184,186,180),sm(0,.9,t));
    // the sun through morning mist: forward scattering in three widths, a disc hotter than the screen, reddened and flattened towards the horizon
    float2 sd=(p-SUN)*float2(1,AS*1.035);float sr=length(sd)+(fbm(float2(p.x/9,p.y/1.7+tim*.4),3)-.5)*.55;float low=sat((p.y-SUN.y)/SR*.5+.5);float mu=sqrt(sat(1-sr*sr/(SR*SR)));
    float3 warm=rgb(255,176,112);c+=rgb(255,138,72)*.95*exp(-max(d-SR,0)/5.)+rgb(255,140,78)*.36*exp(-max(d-SR,0)/22)+rgb(255,138,96)*.19*exp(-d/92);
    float3 disc=mix3(rgb(255,206,140)*5.,rgb(255,122,52)*2.5,rgb(240,54,28)*1.5,sat(low*.72+(1-mu)*.42-.10));[branch]if(sr<SR+.7){float veil=sm(.44,.60,fbm(float2(p.x/40+tim*.015+3.3,p.y/3.1),5))*sm(.12,.55,low);
    c=lerp(c,disc*(1-.74*veil)+rgb(214,120,84)*.34*veil,sm(SR+.7,SR-1.1,sr));}
    float2 k=clouds(q*float2(.8,2.2)+11,normalize(SUN-p+.01),.50);float thin=k.x*(1-k.x)*4;float near=exp(-d/34);float3 cl=lerp(rgb(74,84,94),rgb(210,211,206),k.y)+rgb(255,170,104)*(near*1.3*k.y+thin*near*1.5)+rgb(255,150,110)*.16*exp(-d/100)*k.y;
    c=lerp(c,cl,k.x*lerp(.6,.86,near)*(1-.45*aa(sr-SR)));
    [loop]for(int i=0;i<4;++i){float x=p.x+cam*.03*(i+1)+i*83+40;float hh=92-i*17,base=HZ+4;float a=ridgeline(p,base,hh,x,11.+i*7,74-i*11);[branch]if(a>0||band_(p.y,base-34+i*9,15)||i==1){float f=.12+.24*i;float3 m;
        float lit=sat((fbm(float2(x/6,p.y/9),4)-.42)*3)*.5;
        m=lerp(rgb(158,166,166),rgb(38,48,56),f)+lit*.05;m+=rgb(255,168,112)*(.34-.07*i)*exp(-d/46)+rgb(255,150,100)*lit*.35*exp(-d/80);
        // a pagoda on a far ridge
        if(i==1&&abs(p.x-120+cam*.06)<16){float ox=120-cam*.06;float oy=base-karst(120+83+40,11.+7,63)*hh+3;float3 g=pagoda(p,float2(ox,oy),7.5,5);c=lerp(c,m*.72,g.x);
        }
        float mist=sm(base-2,base-58+i*9,p.y);c=lerp(c,m,a*(.22+.78*mist));
        float fog=sat(fbm(float2(x/60+tim*.02,p.y/9+i*5),4)*2.1-.72)*exp(-pow((p.y-base+34-i*9)/15,2));
        c=lerp(c,rgb(212,214,208)*.95+rgb(255,166,110)*.42*exp(-d/58),fog*.85);}
    }
    return c;}
static const float2 T0=float2(1158-cam,66),T1=float2(1250-cam,22);
float3 light(float2 p,float3 N,M m,float o){float3 L;float2 dir=normalize(SUN-p);float d=length((p-SUN)*float2(1,AS));
    L=rgb(150,160,166)*.62*(.8+.6*sat(-N.y))+rgb(214,212,204)*sat(dot(N,float3(-.3,-.8,.4)))*.66+rgb(255,178,118)*sat(dot(N,float3(dir*.9,.25)))*(o*1.5+.25)*1.15*exp(-d/170);
    if(cam>560)L+=lamp(p,N,float3(T0,20),rgb(255,138,56)*8.,44,.4)+lamp(p,N,float3(T1,20),rgb(255,138,56)*9.,46,.4);return L;}
// Falling leaves of one depth: x the world column at that depth, fall and wind in rows a second. x coverage, y how much of its face it shows
float2 leaves(float x,float y,float s,float W,float H,float fall,float wind,float size,float many,float land){x-=wind*tim;float2 o=0;[loop]for(int j=-1;j<=1;++j){float c=floor(x/W)+j;float2 r=h22(float2(c,s));float v=fall*(.75+.5*r.x);float yy=(y-v*tim)/H+r.y*17;float k=floor(yy);float2 e=h22(float2(c*1.7+k*31.3,s+k));if(e.x>many)continue;
        float ph=e.x*97+e.y*41,w=1.2+r.x*.9,sw=sin(tim*w+ph);float2 d=float2(x-(c+.5+(e.y-.5)*.3)*W-sw*W*.30,((frac(yy)-.2-.6*e.y)*H+cos(2*(tim*w+ph))*1.6)*AS);float a=ph+sw*1.1+tim*(r.y-.5);d=float2(d.x*cos(a)-d.y*sin(a),d.x*sin(a)+d.y*cos(a));float flip=abs(cos(tim*(1.5+r.y)+ph));
        float z=size*(.7+.6*h11(ph));d/=z;d.y/=.18+.46*flip;float q=length(d)-1+.35*sat(d.x)*(1-abs(d.y));float cov=aa(q*z*.5)*step(y,land+3*e.y);if(cov>o.x)o=float2(cov,flip);}return o;}
float3 maple(float v){return mix3(rgb(26,2,6),rgb(176,18,14),rgb(255,96,44),sat(v*1.25));}
float3 scene(float2 p,M m){float open=m.sky+m.cloud+m.far,d=length((p-SUN)*float2(1,AS)),t2=m.temple;float2 dir=normalize(SUN-p);float3 c=0,flame=alb(p,0)*5,hz=rgb(150,156,156);[branch]if(open<1){float3 a=alb(p,0);float3 N=bump(p,3.4,.35,p+float2(cam*(1-.844*m.temple-.656*m.trees),0));float o=masks(p+dir*5,3).sky*.6+masks(p+dir*14,4).sky*.6;float v=al(p,0);
    a=lerp(a,lum(a)*float3(.96,1,1.04),.62*(1-m.flags));a=lerp(a,maple(v),m.trees);
    float3 L=light(p,N,m,o);c=a*L;
    // moss and age on the stone
    float ms=sat(fbm((p+float2(cam,0))/float2(15,9),5)*3-1.55)*(m.solid+m.sp1)*sat(.5-N.y);
    c=lerp(c,c*float3(.55,1.0,.5)*1.15,ms*.55);
    // the palace is lived in: light behind its shutters
    float3 rc=rgb(255,206,158)*.80;float hzk=.32;
    float r=sat(masks(p+dir*1.5,1).sky-masks(p,0).sky)*exp(-d/220);c+=rc*r*(1-open);
    c=lerp(c,hz,t2*hzk*sm(60,150,p.y)+t2*.12);}
    [branch]if(open>0)c=lerp(c,skyc(p),sat(open));
    [branch]if(band_(p.y,148,16)){float f=sat(fbm(float2(p.x/64+cam*.35/64+tim*.03,p.y/13),5)*2.1-.72)*exp(-pow((p.y-148)/16,2));c=lerp(c,hz*1.25,f*.62*(t2*.6+m.trees*.7+open));}
    c+=rgb(255,184,128)*.15*pow(shafts(p,SUN,.9),1.4)*exp(-d/120);
    c=lerp(c,flame,m.sp2);if(cam>560){c+=rgb(255,130,44)*(.5*halo(p,T0,18)+.5*halo(p,T1,24));}
    return c;}
float3 floorp(float2 p,M m,float3 c){[branch]if(m.flr<=0)return c;
    G g=slabs(p,110,100,float2(46,38),.9,.62,5);float3 al0=rgb(92,96,96);float rough=.22;
    // a carved band of squared spirals where the paving meets the terrace
    float2 pn=persp(p,110,100);float bz=pn.y;float b0=239,b1=211;float inb=step(bz,b0)*step(b1,bz);float fr=fret(float2(g.w.x/14,(b0-bz)/14.01));float fr2=fret(float2(g.w.x/14,(b0-bz)/14.01-.06));
    float3 n=g.n;float tone=g.tone;float jt=g.joint;if(inb>0){jt=0;n=normalize(float3(0,-1.6,(fr-fr2)*1.4));tone=(.62+.55*fr)*(.8+.4*fbm(g.w*.4,4));g.wet*=.55;}
    float edge=max(aa(abs(bz-b0)*.4-.5),aa(abs(bz-b1)*.4-.5));jt=max(jt,edge*.8);
    float3 V=normalize(float3((p.x-267)/400,-.42,1));float3 a=al0*tone*(1-.72*jt);float mos=jt*sm(.45,.7,fbm(g.w*.06+4,4));a=lerp(a,al0*float3(.5,1.05,.45)*.7,mos);
    float3 L;float2 pp=float2(p.x,SUN.y);float dx=(p.x-SUN.x);
    L=rgb(166,173,177)*.92*(.7+.5*sat(-n.z+.4))+rgb(255,176,116)*.95*exp(-dx*dx/9000)*sat(-n.y*.5-n.z*.9+.3);
    if(cam>560){float3 l=float3(1208-cam-p.x,-60,-30);float dd=length(l);L+=rgb(255,132,50)*3.2*sat(dot(n,l/dd))/(1+pow(dd/90,3));}
    float3 k=a*L;float w=g.wet;float3 rn=lerp(n,float3(0,-1,0),.86*w);rn+=w*.02*float3(vn(g.w*.2+tim*2)-.5,0,vn(g.w*.2+9-tim*2)-.5);float fres=lerp(.10,.62,w)*lerp(1,.55,sat((p.y-186)/68));
    float3 rf=reflect2(p,187.,1.95,rn,lerp(.62,rough,w),1);k=k*(1-.55*w)+rf*fres;float4 ft=feet(p,rn,lerp(.7,.2,w),1,239);k=lerp(k,ft.rgb*.42+k*.25,ft.a*(.25+.5*w));
    float2 lq=g.w/11;float2 li=floor(lq);float2 lr=h22(li+3);float leaf=step(lr.x,.12)*aa((length((frac(lq)-.25-.5*lr.yx)*9*float2(1,1.0))-1.5)/g.z);k=lerp(k,maple(.35+.5*h21(li))*.62,leaf*(1-m.solid));
    return lerp(c,k,m.flr);}
float3 air(float2 p,float3 c){
    [branch]if(band_(p.y,176,18)){float f=sat(fbm(float2(p.x/80+cam/80+tim*.03,p.y/14),5)*2-.72);c=lerp(c,rgb(196,200,196)*.8,f*exp(-pow((p.y-176)/18,2))*.6);}
    // three depths, each on its own plane's scroll: among the trees, over the terrace, before the fighters
    M m=masks(p,0);float2 l=leaves(p.x+cam*.35,p.y,5,19,46,15,5,1.05,.62,163);c=lerp(c,maple(.40+.25*l.y)*.75,l.x*sat(m.sky+m.far+m.cloud+m.trees+m.temple)*.9);
    l=leaves(p.x+cam*.92,p.y,11,34,74,25,8,1.6,.55,206);c=lerp(c,maple(.48+.28*l.y)*.9,l.x);l=leaves(p.x+cam*1.04,p.y,23,71,118,37,11,2.5,.55,262);c=lerp(c,maple(.55+.25*l.y),l.x);
    return c;}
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
inline constexpr char kThrone[] = R"HLSL(// Today's black lacquer and gold, cut like a jewel under silk lanterns
#define BLOOM .09
#define EXPO 1.12
#define SATU 1.04
static const float FY=158;
// Columns of the back wall (uWall: 0 with the throne in the middle), which repeats its windows each 487.
static const float TX=262-uWall;
#define NC 2
static const float CW[NC]={23.,504.};static const float CD[NC]={CW[0]-uWall,CW[1]-uWall};
#define NL 8
static const float3 LW[NL]={float3(-136.5,66,10.5),float3(24.5,62,10.5),float3(162.5,62,10.5),float3(185.5,86,8.5),float3(346.5,86,8.5),float3(369.5,62,10.5),float3(507.5,62,10.5),float3(668.5,66,10.5)};
float4 lant(int i){return float4(LW[i].x-uWall,LW[i].yz,0);}
static const float2 BN[2]={float2(166,0),float2(358,0)};static const float2 MO=float2(436,40);
float fl(int i){return .86+.28*vn(float2(tim*3.3+i*9,2));}
float3 vista(float2 p){float x=p.x+cam*.35;float y=p.y;float2 d=(p-MO)*float2(1,AS);float r=length(d);
    float3 c=mix3(rgb(8,12,40),rgb(26,44,96),rgb(92,112,160),sat(y/140));c+=stars(p)*rgb(210,220,255);float disc=aa(r-19);c+=rgb(120,150,220)*.5*halo(p,MO,34);c=lerp(c,rgb(240,236,214)*2.3*(.72+.5*fbm(p*.16+4,4)),disc);float3 k1=rgb(54,72,120),k2=rgb(14,20,44);float3 win=rgb(255,170,80)*2.;
    float2 cl=clouds(float2(x/70+tim*.01,y/20),float2(.5,-.4),.50);c=lerp(c,c*.45+k1*(.4+1.3*cl.y),cl.x*.6);float h1=140-karst(x+90,3,58)*88,h2=150-karst(x+200,8,74)*62;c=lerp(c,k1*(.75+.5*fbm(float2(x/7,y/16),4)),aa(h1-y));c=lerp(c,lerp(k1,c,.4)*1.15,sm(84,142,y)*.6*fbm(float2(x/40+tim*.03,y/9),4));
    float3 pg=pagoda(p,float2(MO.x-24,132),9,5);c=lerp(c,k2*(.5+pg.z*.8)+win*pg.y,pg.x);c=lerp(c,k2*(.7+.6*fbm(float2(x/5,y/12),4)),aa(h2-y));return c;}
// Light that comes through the lattice: in the air, and laid on the floor with the window's own pattern
float beam(float2 p,float sl){float a=0,j=h21(p*res.y/SZ.y);[loop]for(int i=0;i<24;++i){float t=(i+j)*5.2;float2 q=p+float2(t*sl,-t);if(q.y<2)break;a+=masks(q,2.5).sky;}return a/24*sm(20,70,p.y);}
float cast(float2 p,float sl){float t=p.y-FY;float2 q=float2(p.x+t*sl*1.25,146-t*1.35);if(t<0||q.y<3)return 0;return SMP(tM0,UV(q),2.2).x*sm(0,8,t);}
static const float SL=0==1?.50:.42;
static const float3 SUN=0==0?rgb(130,164,236)*2.4:0==1?rgb(255,160,80)*4.2:rgb(120,214,190)*1.8;
static const float3 FIRE=0==2?rgb(70,255,160):rgb(255,140,52);
float3 light(float2 p,float3 N){
    float3 L=rgb(104,100,122)*1.0*(.75+.4*sat(-N.y));[loop]for(int i=0;i<NL;++i){float4 l=lant(i);if(abs(p.x-l.x)<170)L+=lamp(p,N,float3(l.xy,22),rgb(255,120,58)*3.6*fl(i),38,.4);}[loop]for(int j=0;j<NC;++j)if(abs(p.x-CD[j])<180)L+=lamp(p,N,float3(CD[j],114,24),FIRE*4.2*fl(j+5),36,.35);
    L+=(0==0?rgb(255,170,80)*1.1:0==1?rgb(255,170,80)*1.2:rgb(80,255,170)*.6)*lamp(p,N,float3(TX,44,20),1,50,.5)*.8;return L;}
// Xiangyun, the lucky clouds, as inlaid wire: rings of the first disc that covers the point
float cloudw(float2 p,float s){float2 q=p/float2(58,36)/s;float row=floor(q.y);q.x+=frac(row*.5);float2 id=floor(q);float2 f=(q-id-.5)*float2(58,36);if(h21(id+3)<.18)return 0;f.x*=h21(id)<.5?-1:1;f.y*=AS;static const float3 D[5]={float3(-3,4,7.5),float3(7,5,6),float3(-12,7,5),float3(2,-3,6.5),float3(14,8,4)};
    float w=.42/s;[loop]for(int i=0;i<5;++i){float2 d=f-D[i].xy;float r=length(d);if(r<D[i].z&&f.y<10.){float a=atan2(d.y,d.x)/6.2832;float g=(r/D[i].z)*2.6+a*(i&1?1:-1);float l=abs(frac(g)-.5)*D[i].z/2.6;return max(aa((l-w)*s),aa((abs(r-D[i].z+.5)-w)*s));}}
    float tail=max(abs(f.y-10.2-.8*sin(f.x*.22))-w,abs(f.x-3)-20);float t2=max(abs(f.y-12.6-.8*sin(f.x*.22+1))-w,abs(f.x+4)-13);return aa(min(tail,t2)*s);}
float3 gild(float2 p,float3 n,float3 L){float s=pow(sat(dot(n,normalize(float3(.15,-.55,.8)))),12);return rgb(226,158,58)*L*(.62+2.6*s);}
float3 wall(float2 p,float3 a,float3 N,M m,float force){float2 w=float2(p.x+uWall+240,p.y);float rd=max(force,sat((a.r-max(a.g,a.b)*2.2)*16));
    float3 base=rgb(26,20,26);float ge=1;
    float pan=sm(.8,.2,abs(p.y-26))+sm(.8,.2,abs(p.y-37))+sm(.8,.2,abs(p.y-132))+sm(.8,.2,abs(p.y-143))+sm(.6,.1,abs(p.y-153));float fb=fret(float2(w.x/8.4,(p.y-133.6)/8.))*step(133.6,p.y)*step(p.y,141.6);float cl=cloudw(w+float2(0,-6),1.)*step(39,p.y)*step(p.y,130);float g=max(max(sat(pan),fb*.85),cl*.8);
    float3 n=normalize(float3((fbm(w*.5,3)-.5)*.10,(fbm(w*.5+9,3)-.5)*.10-.12,1));float3 L=light(p,n);float grain=.75+.5*fbm(float2(w.x*.35,w.y*.05),4);float3 lac=base*grain*L*1.6;
    float sp=0;float3 rs=0;[loop]for(int i=0;i<NL;++i){float2 d=(p-lant(i).xy)*float2(1.9,.55);rs+=1/(1+dot(d,d)/30);}lac+=(0==0?rgb(255,120,56)*.16*rs:0)+L*.020*fbm(float2(w.x/9,w.y/40),4);
    float worn=.55+.6*sm(.35,.6,fbm(w*.12,4));float3 r=lerp(lac,gild(p,normalize(n+float3(0,-.35*(h21(floor(w*1.5))-.3),0)),L)*worn,g*ge);r*=lerp(1,.62,sm(146,158,p.y));
    float3 fr=(0==0?rgb(92,74,48):0==1?rgb(112,60,34):rgb(58,104,84));float3 LN2=light(p,N);float ed=sat(SMP(tM0,UV(p+float2(.9,-.7)),1).x-m.sky);float3 st=fr*(.18+2.4*lum(a))*LN2*2.2+(0==0?rgb(220,156,66):0==1?rgb(255,176,84):rgb(150,240,190))*pow(sat(dot(N,normalize(float3(.2,-.6,.9)))),16)*LN2*.55+SUN*ed*.55;   // the dragon lattice, cast in bronze
    return lerp(st,r,rd);}
// The painted beam and its brackets under the ceiling
float3 beamtop(float2 p,float3 c,float on){if(p.y>27)return c;float x=p.x+uWall+240;float3 n=normalize(float3(0,-.1+(p.y-7)*.05,1));float3 L=light(p,n)+rgb(120,110,120)*.35;float3 b1=0==2?rgb(20,84,74):rgb(22,66,96),b2=0==1?rgb(150,26,18):rgb(118,22,18);float seg_=abs(frac(x/92)-.5)*92;float3 k=lerp(b2,b1,aa(abs(seg_)-22+abs(p.y-7)*.9));float ln=min(abs(p.y-1.2),abs(p.y-12.8))-.5;ln=min(ln,abs(abs(seg_)-22+abs(p.y-7)*.9)-.55);float fr=fret(float2(x/6.6,(p.y-3.6)/6.8))*step(3.6,p.y)*step(p.y,10.4)*step(seg_,17);float g=max(aa(ln),fr*.9);
    float3 col=lerp(k*L*1.5,gild(p,n,L),g);float cov=aa(p.y-13.6);float bx=abs(frac(x/23)-.5)*23;float by=p.y-13.6;float br=min(max(bx-3.2-floor(by/3.2)*-1.0-2,max(-by,by-9.6)),max(bx-1.6,max(-by,by-12)));float stp=frac(by/3.2);float3 bc=lerp(b1,rgb(206,146,60),step(stp,.22))*(1-.5*stp)*L*1.5;c*=1-.45*on*sm(27,13,p.y);c=lerp(c,bc,aa(br)*on);return lerp(c,col,cov*on);}
float flame(float2 f,float s,int i){f/=s;if(f.y<-1||f.y>.92||abs(f.x)>.8)return 0;float w=.30*sqrt(sat((f.y+.12)*4))*(1-pow(sat(f.y),.8));float wx=(vn(float2(f.y*2.2-tim*3,i))-.5)*.35*sat(f.y);return sat((1-abs(f.x+wx)/max(w,.02))*1.6)*step(-.12,f.y);}
float3 stand(float2 p,float3 c,int j,float on){float x=CD[j];float2 q=float2(p.x-x,p.y);float ax=abs(q.x);float3 hl=FIRE*(0==2?.24:.20)*halo(p,float2(x,0==2?100:112),24);if(ax>40||p.y<70||p.y>196)return c+hl;float3 n=normalize(float3(sin(q.x*.9)*.6,-.35,.8));float3 L=light(p,n)+FIRE*.25;
    float d=max(ax-1.1-.7*pow(abs(sin(p.y*.16)),8),max(138-p.y,p.y-154));d=min(d,max(ax-9.5+(157-p.y)*1.25,max(p.y-157.2,149-p.y)));d=min(d,box(float2(ax,p.y-157),float2(9.8,.9)));float cv=abs(p.y-139-4.6*(1-pow(ax/15,2)))-1.;d=min(d,max(cv,ax-15.5));d=min(d,length(float2(ax,p.y-150)*float2(1,AS))-3.);c=lerp(c,gild(p,n,L)*.9,aa(d)*on);
    [loop]for(int i=-2;i<=2;++i){float cx=i*6.7,top=115+abs(i)*5.4;float bd=max(abs(q.x-cx)-1.45,max(top-p.y,p.y-139-4.6*(1-pow(cx/15,2))));float3 wx=rgb(214,40,24)*(.35+1.9*exp(-(p.y-top)/5));c=lerp(c,wx*(1-.35*abs(q.x-cx)/1.45),aa(bd)*on);float f=flame(float2(q.x-cx,top-p.y),9.5,i+j*7);c=lerp(c,lerp(rgb(255,110,20)*2.6,rgb(255,230,160)*7,f),sat(f*1.6)*on);}
    return c+hl;}
// A silk lantern on its cord: the cord goes up to an eye under a bracket of the beam (row HK), and the whole swings from there.
#define HK 26.2
float3 hung(float2 p,float3 c,int i,float on){float4 l=lant(i);float r=l.z;float3 h0=rgb(255,84,32)*.13*fl(i)*halo(p,l.xy,24)*sm(90,60,abs(p.x-l.x));if(abs(p.x-l.x)>30||p.y>l.y+34)return c+h0;float an=.016*sin(tim*.8+i*1.9);float2 q=float2(p.x-l.x-(p.y-HK)*an,(p.y-l.y)*AS);float f=fl(i);float R=r*.84;float3 w=0;
    float near_=exp(-max(-q.y-R,0)/11.);float yt=-R-4.4;                                                             // the cord, braided, warm where the light reaches it
    float br=.55+.45*step(.5,frac((q.y+q.x*1.4)/2.3));float cd=max(abs(q.x)-.62,max(q.y-yt,(HK+1.6-l.y)*AS-q.y));c=lerp(c,(rgb(150,92,44)*(.35+.4*light(p,float3(0,0,1)))+rgb(255,120,50)*.55*near_*f)*br,aa(cd)*on);
    float2 k=float2(p.x-l.x,(p.y-HK)*AS);float3 n=normalize(float3(k.x*.25,-.3,.8));float3 G=gild(p,n,light(p,n)+rgb(150,120,100)*.5);float hk=min(box(k-float2(0,-1.2),float2(3.4,.9)),abs(length(k-float2(0,1.6))-1.5)-.48);c=lerp(c,G,aa(hk)*on);
    float ring=abs(length(q-float2(0,-R-3.6))-1.35)-.42;c=lerp(c,rgb(226,150,60)*(.5+.7*f),aa(ring)*on);
    float2 d=q/float2(r,R);float e=length(d);float b=aa((e-1)*R);if(b>0){float th=asin(clamp(d.x/sqrt(max(1-d.y*d.y,.02)),-1,1));float rb=abs(frac(th/PI*8+.5)-.5)*PI/8*r*cos(th);float rib=sm(.12,.62,rb);float path=sqrt(sat(1-e*e));
        float g=exp(-dot(d-float2(0,.22),d-float2(0,.22))*2.1),core=exp(-dot((d-float2(0,.26))*float2(1.25,.9),(d-float2(0,.26))*float2(1.25,.9))*9.);float cloth=.86+.28*vn(q*float2(3.1,1.2)+i*9);
        float3 s=lerp(rgb(150,14,8),rgb(255,92,26),g)*(.22+1.25*g)*cloth+rgb(255,176,92)*1.35*core;s*=(.50+.50*rib)*(.62+.38*path)*f;float hoop=min(abs(d.y+.66),abs(d.y-.66))*R;s*=.6+.4*sm(.15,.55,hoop);s+=rgb(150,170,230)*.10*pow(sat(1-length(d-float2(-.45,-.55))*1.6),2);c=lerp(c,s,b*on);}
    [unroll]for(int v=-1;v<=1;v+=2){float y=(q.y*v-R+.6);float cap=max(abs(q.x)-r*(v<0?.44:.36)+max(y,0)*.9,max(-y-.5,y-2.2));float3 m=lerp(rgb(26,12,10),rgb(230,160,62),sm(.9,.4,abs(y-.2)))*(.45+.8*f*(v>0?1:.6));c=lerp(c,m,aa(cap)*on);}
    float ty=q.y-R-2.;float sw=sin(tim*1.1+i)*.02*ty;float bead=length(q-float2(sw,R+3.4))-1.25;float tw=.75+.75*sat(ty*.35)*(1+.05*ty);float ts=max(abs(q.x-sw)-tw*(ty<3?.45:1),max(-ty,ty-14.5));float3 tc=rgb(196,26,14)*(.35+.8*exp(-ty/9))*f*(.55+.45*step(.35,frac((q.x-sw)*1.6)));c=lerp(c,tc,aa(ts)*on);c=lerp(c,rgb(236,170,70)*(.5+.6*f),aa(bead)*on);
    return c+h0;}
float3 banner(float2 p,float3 c,int i,float on){float2 q=float2(p.x-BN[i].x,p.y);float sw=sin(q.y*.05+tim*.7+i)*1.2*sat((q.y-40)/90);q.x-=sw;float b=max(abs(q.x)-13,max(26-q.y,q.y-128+abs(q.x)*-.75));if(b>3)return c;float fold=sin(q.x*.55+q.y*.02)*.35;float3 n=normalize(float3(fold,-.1,.9));float3 L=light(p,n);float3 col=rgb(118,12,14)*(.65+.5*fold+.5*fbm(p*float2(1.6,.7),3));float bd=abs(b+2.2)-.5;float fr=fret(float2(q.x/4.3+.5,q.y/4.3))*step(abs(q.x),8.6)*(step(abs(q.y-47),4.3)+step(abs(q.y-109),4.3));
    float2 e=(q-float2(0,78))*float2(1,AS);float r=length(e);float em=aa(abs(r-9.6)-.6);em=max(em,yin(e/7.4)*step(r,7.4));em=max(em,aa(abs(r-7.6)-.4));float g=max(max(aa(bd),fr*.9),em);float3 k=lerp(col*L*1.9,gild(p,n,L)*.9,g*.92);return lerp(c,k,aa(b)*on);}
float3 souls(float2 p,float3 c,float on){
    return c;}
float3 scene(float2 p,M m){float3 a=alb(p,0);float3 s=tAlb.SampleLevel(S,UV(p),0).rgb;float3 N=bump(p,3.6,.22,p+float2(cam,0));float gold=sat((s.r-s.b-.14)*4.5)*sat((s.g-s.r*.40)*9);gold=max(gold,m.flags*sat((s.r-s.b-.05)*8)*sat((s.g-.42)*5));float metal_=(m.flags+m.cloud+m.sp2)*gold;
    float3 L=light(p,N);float3 c=0;
    [branch]if(m.sky>0)c+=vista(p)*m.sky*(0==1?1.:1.25);float inh=aa(length((p-float2(TX,46))*float2(1,AS))-45);float wl=m.temple+m.moon*(1-inh);[branch]if(wl>0)c+=wall(p,a,N,m,m.moon)*wl;
    // the sun disc behind the throne becomes a gilded halo of rays and clouds
    [branch]if(m.moon*inh>0){float2 d=(p-float2(TX,46))*float2(1,AS);float r=length(d),an=atan2(d.y,d.x);float ray=sm(.18,.42,abs(frac(an/6.2832*32)-.5));float ring=aa(abs(r-40)-.7)+aa(abs(r-44)-.4)+aa(abs(r-30)-.5);float3 disc=(0==2?rgb(40,150,110):0==1?rgb(236,120,36):rgb(196,116,34))*(.30+.75*ray*sm(30,40,r)*1.+.6*cloudw(p-float2(TX,0)+float2(29,2),.8))*(.45+1.2*exp(-r/26));disc+=ring*rgb(255,190,90)*.55;disc*=0==2?.75:.85;c+=disc*(.45+.55*L)*m.moon*inh;}
    float3 obj=a*L*2.7;float3 gl=lerp(obj,gild(p,N,L)*(.25+1.7*lum(a)),.72*gold);float3 dark=0==0?float3(.42,.40,.46):0==1?float3(1.05,.9,.85):float3(.30,.62,.58);
    c+=lerp(obj*dark,gl*1.15,gold)*m.flags;c+=gl*1.12*m.cloud;c+=lerp(obj*.8,gl,gold)*m.sp2;c+=a*(.75+.9*lerp(lum(L).xxx,L,.45))*(0==2?float3(.80,1.05,.95):1)*m.sp1*1.5;c+=a*L*2.2*(0==0?float3(1,.86,.62):0==1?float3(1.05,.92,.72):float3(.6,1.,.85))*m.far;c+=obj*.6*m.solid;
    float col=m.flags+m.cloud+m.sp1+m.sp2;float rimb=sat(SMP(tM0,UV(p+float2(1.6,0)),2).x+SMP(tM1,UV(p+float2(0,-1.6)),2).w-.1)*col;c+=(SUN*.10+rgb(255,190,90)*(0==2?0:.06))*rimb;
    float on=sat(m.temple+m.sky+m.far+m.moon);c=beamtop(p,c,on);
    [loop]for(int i=0;i<NL;++i)if(abs(p.x-lant(i).x)<90){c=hung(p,c,i,on);}
    float fr=sat(1-m.flags-m.sp1-m.sp2);
    [loop]for(int j=0;j<NC;++j)c=stand(p,c,j,fr);
    float bm=beam(p,SL);c+=SUN*bm*(0==1?.17:.13)*(.55+.9*fbm(float2(p.x/26+p.y/50,p.y/34-tim*.06),4));c+=SUN*motes(p+float2(uWall,0),5,11,.35)*bm*2.;return souls(p,c,sat(1-m.sp1));}
float3 floorp(float2 p,M m,float3 c){float fm=sat(m.flr+m.trees);if(fm<=0)return c;float2 w=persp(p,92,150);float3 r;float ao=1-.6*sat(SMP(tM1,UV(p-float2(0,3)),4).y+SMP(tM1,UV(p-float2(0,3)),4).z)*.9;float cs=cast(p,SL);float3 up=float3(0,-1,.25);
    float3 L=rgb(255,150,84)*.42+light(float2(p.x,min(p.y,150)+(p.y-FY)*.15),normalize(float3(0,-.3,.9)))*.8+SUN*cs*(0==1?.55:.80);[loop]for(int j=0;j<NC;++j){float2 d=(p-float2(CD[j],164))*float2(1,1.8);L+=FIRE*.9*fl(j+5)/(1+dot(d,d)/1500);}
    G g=slabs(p,92,150,float2(58,44),.25,0,5);float2 v=w/60;float vein=pow(sat(1-abs(fbm(v*2.2+fbm(v*3,4)*1.6,5)-.5)*9),3);float3 mb=0==0?rgb(24,20,26):0==1?rgb(74,40,34):rgb(18,42,42);float3 ve=0==0?rgb(196,140,70):0==1?rgb(214,150,100):rgb(110,190,150);float3 st=lerp(mb*(.7+.7*fbm(v*4,4)),ve*.55,vein*.22)*(1-.6*g.joint);st=lerp(st,ve*.5,g.joint*.25);
    float3 n=normalize(float3((fbm(w*.05,2)-.5)*.018,-1,(fbm(w*.05+7,2)-.5)*.018));float3 rf=reflect2(max(p,float2(0,FY+1)),FY,1.55,n,.03+.10*sm(160,205,p.y),1.);float far_=sm(253,160,p.y);float3 marble=st*L*1.7+rf*lerp(.42,.62,far_)*(1-.6*g.joint)*(0==0?1.:.75);
    // the carpet: woven field, clouds and medallions, a squared-spiral border in gold thread
    float2 rq=float2(w.x,w.y);float e=min(p.y-202,245-p.y);float weave=.80+.22*sin(p.x*7.+sin(p.y*5))*sin(p.y*6.5)+.25*(fbm(w*.30,4)-.5);float3 rb=0==0?rgb(132,16,14):0==1?rgb(96,18,20):rgb(16,74,66);float3 dk=0==2?rgb(6,26,28):rgb(60,6,10);float bf=fret(float2(w.x/6.4,(p.y<224?p.y-204.2:242.8-p.y)/4.8))*step(1.9,e)*step(e,6.9);float line_=sm(.55,.15,abs(e-1.1))+sm(.55,.15,abs(e-7.9))+sm(.35,.1,abs(e-9.3));
    float mx=frac(w.x/170)*170-85;float2 md=float2(mx,(w.y-226)*1.0);float mr=length(md);float med=aa((abs(mr-22)-.55)*.8)+aa((abs(mr-19.4)-.35)*.8);float lot=abs(sin(atan2(md.y,md.x)*4));med+=aa((abs(mr-10-6*lot)-.6)*.8)+aa((abs(mr-6)-.5)*.8);float cw=cloudw(float2(w.x,w.y-226+18),1.)*step(9.6,e)*step(25,mr);float g2=sat(max(max(sat(line_),bf),max(sat(med)*step(9.6,e),cw*.55)));
    float3 rug=lerp(lerp(rb,dk,sm(1.5,2.2,e)*sm(7.4,6.8,e)*.8),rgb(224,160,64),g2*.85)*weave*L*(1.15+.35*g2);rug+=min(rf,.5)*.05;r=lerp(marble,rug,m.trees/max(fm,.001));r*=ao;return lerp(c,r,fm);}
float3 air(float2 p,float3 c){float f=sat(fbm(float2(p.x/70+cam/70+tim*.03,p.y/14),5)*2.1-.85);float3 fc=0==0?rgb(110,82,84):0==1?rgb(190,104,62):rgb(60,140,116);return lerp(c,fc*.5,f*(exp(-pow((p.y-162)/13,2))*.30+exp(-pow((p.y-20)/26,2))*.12));}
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
inline constexpr char kShrine[] = R"HLSL(// WARRIOR SHRINE, from the arcade's own picture. 0 a thousand candles, 1 cherry trees under the moon, 2 the eclipse ritual
#define ND 7
static const float WX[ND]={346.,456.,566.,705.,843.,953.,1066.};static const float SX[ND]={WX[0]-cam,WX[1]-cam,WX[2]-cam,WX[3]-cam,WX[4]-cam,WX[5]-cam,WX[6]-cam};
static const float2 SUN=float2(195,60);static const float HZ=163;
#define BLOOM .13
#define EXPO 1.25
#define SATU 1.03
static const float MR=38;
float3 blossom(float v){return mix3(rgb(38,10,34),rgb(196,86,130),rgb(255,206,222),sat(v*1.75));}
float3 skyc(float2 p){float t=sat(p.y/HZ);float2 dv=(p-SUN)*float2(1,AS);float d=length(dv);float3 c;float2 q=float2(p.x/105+tim*.01,p.y/38);
    float2 mq=dv/MR;float mr=length(mq);float cr=0;[branch]if(d-MR<px())cr=.62+.5*fbm(mq*3.2+3,5)-.42*sm(.47,.62,fbm(mq*1.5+7,4));
    c=lerp(rgb(4,8,26),rgb(26,46,92),sm(0,1.05,t));float mw=exp(-pow((p.y-52+(p.x-300)*.30)/30,2))*pow(fbm(p/float2(34,24)+5,5),2.);c+=rgb(120,130,210)*mw*1.3+stars(p)*(1+3*mw)*sm(MR,MR+30,d)+stars(p*1.7+40)*.6*(mw*3+.3)*sm(MR,MR+30,d);
    c+=rgb(150,180,230)*(.34*exp(-max(d-MR,0)/18)+.14*exp(-d/100));c=lerp(c,rgb(226,232,240)*1.05*cr*(1-.25*mr*mr),aa(d-MR));float2 k=clouds(q*float2(.8,2.4)+3,normalize(SUN-p),.55);c=lerp(c,lerp(rgb(8,12,34),rgb(150,172,214),k.y*exp(-d/120)),k.x*.75);
    [loop]for(int i=0;i<3;++i){float base=HZ+6,hh=84-i*22,w=70-i*13,x=p.x+cam*.03*(i+1)+i*77+12;float a=ridgeline(p,base,hh,x,21.+i*7,w);float f=.2+.3*i;float3 m;
        m=lerp(rgb(48,72,124),rgb(8,14,36),f+.1)+rgb(120,150,210)*.10*exp(-d/70);float3 fg=rgb(66,92,146)*.7;
        if(i==1){[unroll]for(int j=0;j<2;++j){float ox=(j?372.6:122.6)-cam*.06;if(abs(p.x-ox)>24)continue;float3 g=pagoda(p,float2(ox,152+j*4),j?11:15,j?5:6);float3 pc=m*.42;c=lerp(c,pc,g.x);c+=rgb(255,150,64)*1.6*g.y*g.x;}}
        c=lerp(c,m,a*(.2+.8*sm(base-2,base-50+i*8,p.y)));[branch]if(band_(p.y,base-30+i*8,14)){float fog=sat(fbm(float2(x/60+tim*.02,p.y/9+i*5),4)*2.1-.75)*exp(-pow((p.y-base+30-i*8)/14,2));c=lerp(c,fg,fog*.55);}}
    return c;}
float fire(int i){return .85+.3*vn(float2(tim*3+i*9.1,i*3.3));}
float3 light(float2 p,float3 N,float o){float2 dir=normalize(SUN-p);float d=length((p-SUN)*float2(1,AS));float3 L;
    L=rgb(52,74,124)*.62*(1+.5*sat(-N.y))+rgb(170,196,240)*sat(dot(N,float3(dir*.9,.3)))*(o*1.3+.25)*.8*exp(-d/240);
    [loop]for(int i=0;i<ND;++i)if(abs(p.x-SX[i])<190)L+=lamp(p,N,float3(SX[i]-13,190,15),rgb(255,120,40)*6.5*fire(i),36,.30)+lamp(p,N,float3(SX[i]+13,190,15),rgb(255,120,40)*5.*fire(i+7),32,.30);
    return L;}
float3 scene(float2 p,M m){float open=sat(m.sky+m.far+m.moon),d=length((p-SUN)*float2(1,AS));float2 dir=normalize(SUN-p);float3 rc=rgb(190,214,250)*1.1,hz=rgb(40,62,112),c=0;[branch]if(open<1){float3 a=alb(p,0);float v=al(p,0);float3 N=bump(p,3.4,.35,p+float2(cam*(1-.62*m.trees),0));float o=masks(p+dir*5,3).sky*.6+masks(p+dir*14,4).sky*.6;
    a=lerp(a,mix3(rgb(6,10,14),rgb(44,74,76),rgb(150,180,160),sat(v*1.5)),m.trees);
    c=a*light(p,N,o);float ms=sat(fbm((p+float2(cam,0))/float2(13,17),5)*3-1.6)*(m.solid+m.temple)*.7;c=lerp(c,c*float3(.55,.95,.55)*1.1,ms*.6);
    float r=sat(masks(p+dir*1.5,1).sky+masks(p+dir*1.5,1).moon-open)*exp(-d/200)*(1-open);
    c+=rc*r;c=lerp(c,hz,m.trees*(0==1?.08:.25));}[branch]if(open>0)c=lerp(c,skyc(p),open);[branch]if(band_(p.y,154,15)){float f=sat(fbm(float2(p.x/64+cam*.38/64+tim*.03,p.y/13),5)*2.1-.75)*exp(-pow((p.y-154)/15,2));c=lerp(c,hz*1.4,f*.7*sat(open+m.trees));}
    c+=rc*.22*pow(shafts(p,SUN,.9),1.4)*exp(-d/190);
    return c;}
// The offering before each pedestal: a low stone step on the ground, candles standing on it, a censer in the middle
float3 offering(float2 p,float3 c){int s=-1;[loop]for(int i=0;i<ND;++i)if(abs(p.x-SX[i])<50)s=i;if(s<0||p.y<165||p.y>232)return c;float x=p.x-SX[s];float ax=abs(x);
    c*=1-.6*sm(38,33,ax)*sm(209,205,p.y)*sm(194,196,p.y);float top=195.4,edge=202.6,foot=206.6;float half_=34.5+(p.y-top)*.12;float in_=aa(max(ax-half_,max(top-p.y,p.y-foot)));
    float fl=fire(s);float2 w=float2(x,p.y);float st=.62+.55*fbm(w*float2(.8,1.4)+s*9,4);float up=aa(p.y-edge);float near_=0;[unroll]for(int g=-1;g<=1;g+=2)near_+=1/(1+dot((w-float2(g*14,199))*float2(1,2),(w-float2(g*14,199))*float2(1,2))/200);
    float3 stone=rgb(92,90,92)*st*(rgb(52,74,124)*.5+rgb(255,130,48)*fl*near_*(up>.5?1.15:.42));stone*=1-.5*sm(.9,.2,abs(p.y-edge-.5));c=lerp(c,stone,in_);
    c=censer(p,c,float2(SX[s],199.5),.82,rgb(255,150,70)*1.1,float3(x<0?-.8:.8,.1,.6),rgb(60,60,90)*.7);
    [loop]for(int k=0;k<3;++k){float yb=197.2+k*2.1;float cw=4.1;[unroll]for(int j=-1;j<=1;++j){float id=floor((x+k*1.4)/cw)+j;float h1=h21(float2(id+40,k*7+s*13));float cx=(id+.5+(h21(float2(id+9,k+s*5))-.5)*.5)*cw-k*1.4;float ac=abs(cx);if(ac>30.5||ac<7.5||h1>.80-ac*.006)continue;
        float h=3.+7.5*h21(float2(id+77,k*3+s*11))*(1-.35*ac/30)-k*.6;float r=.95+.25*h1;float dy=p.y-yb;c*=1-.35*sm(1.6,.6,length(float2((x-cx)/1.4,dy/.8)));c=lerp(c,lerp(rgb(120,60,34),rgb(214,150,92),.6)*.8,aa(max(abs(x-cx)-r*1.5,abs(dy)-.55)));
        float b=max(abs(x-cx)-r,max(dy,-dy-h));float t=sat(-dy/h);c=lerp(c,lerp(rgb(104,44,24)*.8,rgb(255,196,120)*1.25,t*t)*(.7+.3*cos((x-cx)*1.3)),aa(b));
        float f=fire(int(id*3+k*17+s*5));float2 q=float2(x-cx-sin(tim*5+id*2.1+k)*.13,p.y-(yb-h-1.9));q.y*=q.y<0?.48:1.;float ff=length(q/float2(.62,1.2))-1;c+=rgb(255,190,90)*5.*f*aa(ff*.6);c+=rgb(255,120,40)*.15*f*exp(-dot(x-cx,x-cx)/9-pow(p.y-(yb-h-1.5),2)/9);}}
    c+=rgb(255,130,48)*.55*fl*exp(-pow(ax/24,4))*exp(-max(p.y-207,0)/8)*step(foot,p.y)*(.55+.9*vn(float2(x*.35,p.y*1.6+tim*.8)));return c;}
float trigram(float2 q){float r=length(q),a=atan2(q.y,q.x)/(2*PI)*8+.5;float s=floor(a);float f=(frac(a)-.5)*2*PI/8*r;static const uint bits[8]={7,3,5,1,0,4,2,6};uint b=bits[(uint)((int)s+16)%8];float k=(r-.62)/.075;int i=int(floor(k));if(i<0||i>2||abs(f)>.155)return 0;float g=step(.16,frac(k))*step(frac(k),.80);if(!((b>>i)&1))g*=step(.028,abs(f));return g;}
float3 floorp(float2 p,M m,float3 c){[branch]if(m.flr<=0)return offering(p,c);
    G g=slabs(p,110,100,float2(46,36),.9,.56,4);float3 al0=rgb(70,72,82);float rough=.18;
    float zc=100./(234.-110.);float sx=g.w.x-uHome+2.4;sx-=403*floor(sx/403+.5);float2 mq=float2(sx,(g.z-zc)*200*1.9)/52;float r=length(mq);float ing=aa((r-1)*30);float ay=.4*tim*0;
    float yy=yin(mq/.52);float y1=sat(yy);float ring=max(max(sm(.022,.012,abs(r-.55)),sm(.022,.012,abs(r-.93))),sm(.03,.02,abs(r-.985)));float tr=trigram(mq);
    float3 n=g.n;float tone=g.tone,jt=g.joint;float n0=fbm(g.w*.5,4);if(ing>.5){jt=0;n=normalize(float3((vn(g.w*.8)-.5)*.10,-1.6,(vn(g.w*.8+7)-.5)*.10));tone=.85*(.7+.5*n0);g.wet=max(g.wet*.7,.25);}
    float3 a=al0*tone*(1-.72*jt);a=lerp(a,al0*float3(.5,1.05,.45)*.7,jt*sm(.45,.7,fbm(g.w*.06+4,4)));float3 em=0;float inl=max(ring,tr)*ing;
    a=lerp(a,lerp(rgb(24,24,30),rgb(150,120,70),y1),ing*step(r,.52)*.9);a=lerp(a,rgb(230,170,72)*1.1,inl);
    float3 L;float dx=p.x-SUN.x;
    L=rgb(56,78,130)*.7+rgb(170,196,240)*.5*exp(-dx*dx/16000);[loop]for(int i=0;i<ND;++i)if(abs(p.x-SX[i])<190){float3 l=float3(SX[i]-p.x,-15,-(4-(p.y-190)*1.1));float dd=length(l);L+=rgb(255,120,40)*5.*fire(i)*sat(dot(n,l/dd)+.15)/(1+pow(dd/30,2.6));}
    float3 k=a*L;float w=g.wet;float3 rn=lerp(n,float3(0,-1,0),.86*w);rn+=w*.02*float3(vn(g.w*.2+tim*2)-.5,0,vn(g.w*.2+9-tim*2)-.5);float fres=lerp(.12,.62,w)*lerp(1,.6,sat((p.y-190)/64));
    float3 rf=reflect2(p,190.,1.9,rn,lerp(.6,rough,w),1);k=k*(1-.55*w)+rf*fres;float4 ft=feet(p,rn,lerp(.7,.2,w),1,239);k=lerp(k,ft.rgb*.42+k*.25,ft.a*(.25+.5*w));k+=em;
    return offering(p,lerp(c,k,m.flr));}
float3 air(float2 p,float3 c){
    c+=rgb(255,160,70)*motes(p+float2(cam,0),3,31,.4)*1.6;
    [loop]for(int s=0;s<ND;++s){float2 o=float2(SX[s],199.5-CTOP*.82/AS);c=lerp(c,rgb(186,184,200)*.55,sat(smoke(p,o,s*7+4,118,24)*.42));}
    return c;}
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
