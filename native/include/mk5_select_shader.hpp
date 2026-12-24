#pragma once
// The select screen's passes (mk5_select.hpp; the user's pick of 22/12/2026, "Pedra talhada"). p: x from the middle, y from
// the top, both in the picture's heights. Scene: the stone, its colour and height, once a size; Bake: the light on it,
// once too (nine tenths of the screen's GPU time while it was every frame's); Floor: the torches, the cursors, every frame; Text: the letters, when they change; Post: the finished picture, under the fighters.
namespace mk5select {
// Both games' (kHead, then the game's own: this one or mk5_select2_shader.hpp's).
inline constexpr char kHead[] = R"HLSL(cbuffer U:register(b0){float2 res;float tim;float hw;int4 cur;float light;uint cells;uint2 spare;uint4 rows[2];}   // hw: half the picture's width in its heights; cur: P1's and P2's portrait, P1's and P2's state (0 out, 1 choosing, 2 confirmed); cells: two bits a portrait (mk5select::Cell)
Texture2D tP:register(t0);Texture2D tF:register(t1);Texture2D tT:register(t2);Texture2D tA:register(t3);Texture2D tB:register(t4);Texture2D tG:register(t5);Texture2D tH:register(t6);Texture2D tI:register(t7);SamplerState S:register(s0);Texture2D<float> tN:register(t8);SamplerState SWr:register(s1);
static const float PI=3.14159265;
float4 VS(uint i:SV_VertexID):SV_Position{return float4(i==1?3.:-1.,i==2?-3.:1.,0,1);}
#define sat saturate
#define sm smoothstep
float3 lin(float3 c){return pow(max(c,0),2.2);} float3 rgb(float r,float g,float b){return lin(float3(r,g,b)/255.);} float lum(float3 c){return dot(c,float3(.2126,.7152,.0722));}
float aa(float d){return sat(.5-d*res.y);}
float h11(float n){return frac(sin(n*127.1)*43758.5453);}
float h21(float2 p){float3 q=frac(p.xyx*.1031);q+=dot(q,q.yzx+33.33);return frac((q.x+q.y)*q.z);}
float2 h22(float2 p){float3 q=frac(p.xyx*float3(.1031,.1030,.0973));q+=dot(q,q.yzx+33.33);return frac((q.xx+q.yz)*q.zy);}
float vn(float2 p){float2 i=floor(p),f=p-i;f=f*f*f*(f*(f*6-15)+10);float4 g=tN.Gather(SWr,(i+257)/1024);float2 a=lerp(g.wx,g.zy,f.x);return lerp(a.x,a.y,f.y);}
static const float2x2 RO=float2x2(.8,.6,-.6,.8);
float fbm(float2 p,int o){float s=0,a=.5,t=0;[loop]for(int i=0;i<o;++i){s+=a*vn(p);t+=a;p=mul(RO,p)*2.03+17.3;a*=.5;}return s/t;}
float box(float2 p,float2 b){float2 d=abs(p)-b;return length(max(d,0))+min(max(d.x,d.y),0);}
float2 P(float2 sp){return float2((sp.x/res.x-.5)*2*hw,sp.y/res.y);}
float2 Q(float2 p){return float2(p.x/(2*hw)+.5,p.y);}
float3 aces(float3 x){return sat((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14));}
)HLSL";
inline constexpr char kShader[] = R"HLSL(#define SHEET float2(3776,1712)   // the sheet: eight cells of 472 x 592 a row, two rows, then three bands of letters 176 high
// ---- the grid: seven portraits and the medal, where the arcade has them
static const float TOP=.3268;   // the upper row's middle
static const float2 CELL[8]={float2(-2,0),float2(-1,0),float2(-1,1),float2(0,1),float2(1,1),float2(1,0),float2(2,0),float2(0,0)};
float2 at(int i){return CELL[i]*float2(.2230,.3228)+float2(0,TOP);}
float2 hb(){return float2(.0982,.1457);}
float cell(float2 p,out int id){float d=9;id=0;[unroll]for(int i=0;i<7;++i){float e=box(p-at(i),hb());if(e<d){d=e;id=i;}}return d;}
float tee(float2 p,float g){float2 h=hb();float w=.2230,v=.3228;return min(box(p-float2(0,TOP),float2(2*w+h.x+g,h.y+g)),box(p-float2(0,TOP+v*.5),float2(w+h.x+g,v*.5+h.y+g)));}
uint mode(int i){return cells>>(2*i)&3;}   // how the arcade shows it: 0 plain, 1 confirmed, 2 the flash between
float3 port(int i,float2 p){float2 u=(p-at(i))/hb()*.5+.5;u=clamp(u,.004,.996);return tP.SampleLevel(S,(float2(i,mode(i)==1)+u)*float2(472,592)/SHEET,max(0,log2(592/(.2914*res.y)))).rgb;}
#define C1 rgb(60,255,90)
#define C2 rgb(255,34,26)
float pulse(){return .72+.28*sin(tim*5.);}
// a cursor's colour at p (both on one portrait: a half each, cut on the slant)
float3 curs(float2 p,int i){bool a=cur.z>0&&cur.x==i,b=cur.w>0&&cur.y==i;if(!a&&!b)return 0;if(a&&b){float2 q=(p-at(i))/hb();return lerp(C1,C2,sm(-.03,.03,q.x+q.y));}return a?C1:C2;}
float3 curslight(float2 p){if(cur.z>0&&cur.w>0&&cur.x==cur.y){float2 q=(p-at(cur.x))/hb();return lerp(C1,C2,sm(-.5,.5,q.x+q.y))*exp(-max(box(p-at(cur.x),hb()),0)/.022)*pulse();}float3 L=0;if(cur.z>0)L+=C1*exp(-max(box(p-at(cur.x),hb()),0)/.022);if(cur.w>0)L+=C2*exp(-max(box(p-at(cur.y),hb()),0)/.022);return L*pulse();}
// The fighters' picture (the presenter draws them over this one): their coverage, for the shadows
static const float FX=.507,FEET=.975;
float fighter(int s,float2 p){return (p.x<0)==(s==0)?tF.SampleLevel(S,Q(p),1).a:0;}
bool on(int s){return s?cur.w>0:cur.z>0;}

// voronoi: distance to the nearest border between cells, and the cell's number
float2 vor(float2 p){float2 i=floor(p),f=p-i;float a=9,b=9,id=0;[loop]for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){float2 g=float2(x,y),r=g+h22(i+g)*.8+.1-f;float d=dot(r,r);if(d<a){b=a;a=d;id=h21(i+g+5);}else if(d<b)b=d;}return float2(sqrt(b)-sqrt(a),id);}
#define FL .868                                    // the floor's line
#define SW (hw>.8?.655:.612)                       // the slab's half width
#define TX (hw>.8?.785:.6405)                      // the torches
static const float TY=.395;
#define FIRE rgb(255,140,58)
float fk(int i){return .86+.28*vn(float2(tim*4+i*9.1,i*3.3));}
float crack(float2 p,float s,float seed,float gate){float2 w=float2(fbm(p*7+seed,4),fbm(p*7+seed+31,4))-.5;float2 v=vor(p*s+w*1.15+seed);float g=sm(gate,gate+.16,fbm(p*2.3+seed*3.1,3));return (1-sm(0,.030+.030*g,v.x))*g;}
float slabd(float2 p){float d=box(p-float2(0,(FL+.012+.024)*.5),float2(SW,(FL+.012-.024)*.5)-.012)-.012;return d+(fbm(p*6+2,4)-.5)*.026+(fbm(p*31,4)-.5)*.010;}
// The stone once: colour in rgb, height in a (screen heights; the slab's face 0, the wall behind it -.09)
float4 Scene(float4 sp:SV_Position):SV_Target{float2 p=P(sp.xy);float n1=fbm(p*3.1,5),n2=fbm(p*15+7,5),n3=fbm(p*88,4),n4=fbm(p*260,2);float3 a;float h;
    if(p.y>FL){   // the floor: flags in perspective
        float t=(p.y-FL)/(1-FL);float z=1/(t*.95+.42);float2 w=float2(p.x*z*1.45+.31,z*2.05);w+=(float2(fbm(w*2,3),fbm(w*2+9,3))-.5)*.14;float r=floor(w.y);float2 b=float2(w.x+.5*fmod(abs(r),2)+.4*h11(r),w.y);float2 f=frac(b);float e=min(min(f.x,1-f.x),min(f.y,1-f.y)*1.1);float id=h21(floor(b)+3);float m=fbm(w*3.,5),m2=fbm(w*14,4);
        float j=sm(.0,.055,e+(m2-.5)*.04);h=-.2+(j*.012+(id-.5)*.006+m*.010+m2*.005+n3*.0016)*(.45+.8*t);h-=.006*crack(w*.25,3.1,4,.50);a=rgb(74,70,66)*(.60+.5*id)*(.35+1.1*m)*(.75+.5*m2)*(.22+.78*j);return float4(a,h);}
    // the wall behind
    {float r=floor(p.y/.098);float2 b=float2(p.x/.175+.5*fmod(abs(r),2)+.35*h11(r+2),p.y/.098);b+=(float2(fbm(p*11,3),fbm(p*11+5,3))-.5)*.10;float2 f=frac(b);float e=min(min(f.x,1-f.x)*.175,min(f.y,1-f.y)*.098);float id=h21(floor(b)+11);float j=sm(.0,.013,e+(n2-.5)*.010);h=-.09+j*.013+(id-.5)*.010+n1*.004+n2*.009+n3*.0022;a=rgb(74,69,65)*(.50+.6*id)*(.5+.9*n2)*(.35+.65*j);}
    float d=slabd(p);if(d<.004){
        float s=0;float3 c=
            rgb(92,91,88);
        c*=(.55+.75*n1)*(.62+.72*n2)*(.80+.40*n3)*(.92+.16*n4);c=lerp(c,c*float3(1.12,1.,.84),sm(.45,.7,fbm(p*4+19,4)));
        s+=(n1-.5)*.016+(n2-.5)*.0075+(n3-.5)*.0020+(n4-.5)*.0006;                                   // rough hewn
        float md=sm(.96,1.10,length(p-at(7))/hb().x);float pit=sm(.60,.76,fbm(p*47+3,3))*(.25+.75*md);s-=pit*.0022;c*=1-.30*pit;
        float t=tee(p,.052),q=fbm(p*36+13,4)-.5;float cl;int i;cl=cell(p,i);
        float inn=sm(.004,-.004,t+.013+q*.004);s=lerp(s,s*.45-.0065,inn);                              // the dressed panel, sunk
        float gr=1-sm(.0022,.0050,abs(t+q*.0035));s-=gr*.0070;c*=1-.45*gr;
        float lip=exp(-pow((cl-.0125)/.0042,2));s+=lip*.0036*sat(.6+q*2.6);                             // the lip round each picture, worn
        s-=.0140*sm(.0085,.0005,cl+q*.0022*step(.002,cl));
        float k1=crack(p,2.7,3,.50),k2=crack(p,6.3,11,.56);k1*=md;k2*=md;k1*=sm(.0,.016,cl);k2*=sm(.0,.012,cl);s-=k1*.0085+k2*.0042;c*=1-.62*k1-.40*k2;
        // the medal: the arcade's own relief, its light already in it
        float2 mu=(p-at(7))/hb();float R=length((p-at(7))/hb().x);if(all(abs(mu)<.97)){float g=lum(tP.SampleLevel(S,(float2(7,0)+mu*.5+.5)*float2(472,592)/SHEET,1.1).rgb);float v=(g-0.384)/0.384;v=sign(v)*max(abs(v)-.10,0);float w=sm(.90,.86,R);c*=1+clamp(v*(v<0?2.9:2.3),-.90,1.7)*w;s+=clamp(v,-1,1)*.0012*w;float rg=max(1-sm(.018,.045,abs(R-1.0)),.75*(1-sm(.012,.034,abs(R-.91))));s-=rg*.0075;c*=1-.50*rg;}
        float ed=sm(.002,-.020,d);s-=(1-ed)*(1-ed)*.030;c=lerp(c*1.18,c,sm(0,-.012,d));h=lerp(h,s,sm(.004,-.001,d));a=lerp(a,c,sm(.003,-.001,d));}
    return float4(a,h);}
float hh(float2 p,float l){return tA.SampleLevel(S,Q(p),l).a;}
// light from l (towards it, xy on the screen, z out) kept off by the stone in between
float shade(float2 p,float h,float3 l,float far,float j){float o=1;[loop]for(int i=0;i<14;++i){float t=far*pow((i+.35+j*.6)/14,1.6);float2 q=p+l.xy*t;o=min(o,1-sat((hh(q,.5)-h-l.z*t-.0004)/(.0016+t*.055)));}return o;}
#define KEY rgb(214,214,222)*1.20
#define AMB rgb(120,126,146)*.42
#define TOR 1.0
float3 flame(float2 p,int i){float2 q=(p-float2(i?TX:-TX,TY-.004))/float2(.029,.118);float y=-q.y;if(y<-.08||y>1.25||abs(q.x)>1.7)return 0;
    float bend=(fbm(float2(y*2.6-tim*1.6,i*7+1),4)-.5)*1.5*sat(y+.1);float n=fbm(float2(q.x*2.4+i*5,y*4.2-tim*2.4),5),n2=fbm(float2(q.x*6+i*3,y*9-tim*4.2),4);float w=.42*(1-y)+.10;float x=abs(q.x-bend);
    float d=w*2.1*sm(-.06,.10,y)-x+(n-.5)*1.25*(.35+y)+(n2-.5)*.45-pow(sat(y),2.2)*.55;float k=sm(0,.62,d),core=sm(.35,1.05,d)*(1-.6*y);return (rgb(255,70,14)*2.4*k+rgb(255,150,46)*3.*k*k+rgb(255,226,150)*4.*core)*fk(i);}
float3 torch(float2 p,float3 c){[unroll]for(int i=0;i<2;++i){float2 q=p-float2(i?TX:-TX,TY);float ax=abs(q.x),y=q.y;if(ax>.05||y<-.03||y>.19)continue;
    float w=y<.034?.0205-.10*max(y,0)*.9:y<.150?.0062-.018*(y-.034):0;float d=max(ax-w,max(-y,y-.150));d=min(d,box(q-float2(0,.004),float2(.0235,.0038)));d=min(d,box(q-float2(0,.030),float2(.0190,.0030)));d=min(d,box(q-float2(0,.090),float2(.0165,.0055)));d=min(d,length(q-float2(0,.152))-.0065);
    float cage=max(abs(abs(fmod(ax+.0045,.0125)-.0062))-.0016,max(-y-.016,y-.004));cage=max(cage,ax-.0225);d=min(d,cage);float nx=clamp(q.x/max(w,.006),-1,1);float nz=sqrt(1-nx*nx*.9);
    c*=1-.65*exp(-pow(max(ax-w,0)/.012,2))*step(0,y)*step(y,.16);float3 k=rgb(52,46,44)*(.6+.7*fbm(p*190,3));float3 L=AMB*1.2+FIRE*2.6*fk(i)*exp(-max(y,0)/.050)*(.25+.75*nz);c=lerp(c,k*L*2+FIRE*.35*pow(nz,14)*exp(-max(y,0)/.09),aa(d));}return c;}
// The light that stays, on the stone once: the finished colour without the torches; what each torch adds as it flickers (times
// the stone's colour, and alone); the stone's colour, for the cursors' light.
struct Baked{float4 still:SV_Target0;float4 torches:SV_Target1;float4 stone:SV_Target2;};
Baked Bake(float4 sp:SV_Position){float2 p=P(sp.xy);float4 g=tA.SampleLevel(S,Q(p),0);float h=g.a;float3 a=g.rgb;bool fl=p.y>FL;float e=1/res.y;
    float2 G=float2(hh(p+float2(e,0),0)-hh(p-float2(e,0),0),hh(p+float2(0,e),0)-hh(p-float2(0,e),0))/(2*e);float e2=3.*e;float2 G2=float2(hh(p+float2(e2,0),1.6)-hh(p-float2(e2,0),1.6),hh(p+float2(0,e2),1.6)-hh(p-float2(0,e2),1.6))/(2*e2);float2 D=clamp(G*.55+G2*.75,-3.5,3.5);if(abs(p.y-FL)<e2*2)D=0;
    float3 N=normalize(fl?float3(-D.x,-1.05-D.y*.6,.62):float3(-D,1));float cav=clamp((h-hh(p,5.2))*52,-1,1);if(abs(p.y-FL)<.03)cav=0;a*=1+cav*(cav<0?.62:.42);
    float jit=h21(sp.xy);float3 l=normalize(float3(-.42,-.74,.52));float sh=shade(p,h,l,.060,jit);float sd=slabd(p);
    float3 L=AMB*(.62+.38*N.z-.25*N.y)+KEY*sat(dot(N,l))*sh*(1-.42*sm(.1,.75,abs(p.x)/.889))*(fl?.75:1)*(1.10-.38*p.y);float3 sp3=0;float2 torches[2];float m=1;
    [unroll]for(int i=0;i<2;++i){float3 T=float3((i?TX:-TX)-p.x,TY-.055-p.y,.115-(h<-.05&&!fl?-.02:h));if(fl)T=float3((i?TX:-TX)-p.x,-(FL-TY)*1.0,.30-(p.y-FL)*2.);float d=length(T);float3 t=T/d;float s=fl?1:shade(p,h,t,min(d*.5,.07),jit);float w=TOR*2.7/(1+pow(d/(fl?.30:.155),2.3));torches[i]=w*s*float2(sat(dot(N,t)*.92+.08)*2.1,pow(sat(dot(N,normalize(t+float3(0,0,1)))),18)*.05);}
    sp3+=KEY*sh*pow(sat(dot(N,normalize(l+float3(0,0,1)))),24)*.028;
    if(!fl){float o=sm(-.002,.05,sd);if(sd>0)m*=lerp(.22,1,o);m*=1-.72*exp(-(FL-p.y)/.020)*step(0,sd+.03)-.25*exp(-(FL-p.y)/.012);m*=lerp(1,.38,sm(.16,.0,p.y)*step(0,sd));}
    else m*=lerp(.20,1,sm(0,.030,p.y-FL));
    Baked o;o.still=float4((a*L*2.1+sp3)*m,1);o.torches=float4(torches[0],torches[1])*m;o.stone=float4(a,1);return o;}
float4 Floor(float4 sp:SV_Position):SV_Target{float2 p=P(sp.xy),q0=sp.xy/res;bool fl=p.y>FL;float3 a=tI.SampleLevel(S,q0,0).rgb,c=tG.SampleLevel(S,q0,0).rgb;float4 lamps=tH.SampleLevel(S,q0,0);
    c+=FIRE*(fk(0)*(a*lamps.x+lamps.y)+fk(1)*(a*lamps.z+lamps.w));
    // the cursors' light on the stone and, below them, on the floor
    c+=a*curslight(p)*2.2*(fl?0:1);if(fl){if(cur.z>0)c+=a*C1*.9*pulse()*exp(-pow((p.x-at(cur.x).x)/.13,2))*exp(-(p.y-FL)/.10)*(at(cur.x).y>.5?1:.25);if(cur.w>0)c+=a*C2*.9*pulse()*exp(-pow((p.x-at(cur.y).x)/.13,2))*exp(-(p.y-FL)/.10)*(at(cur.y).y>.5?1:.25);}
    // the pictures, in their recess; the fighters' shadows
    int id;float cd=cell(p,id);if(cd<0)c=lin(port(id,p))*.55;
    [unroll]for(int q=0;q<2;++q)if(on(q)){float x=q?FX:-FX;float2 d2=(p-float2(x,FEET-.004))/float2(.085,.013);c*=1-.82*exp(-dot(d2,d2));float2 d3=(p-float2(x+.045,FEET-.016))/float2(.15,.022);if(fl)c*=1-.45*exp(-dot(d3,d3));if(!fl){float f=0;[loop]for(int j2=0;j2<5;++j2)f+=fighter(q,p-float2(.022+.004*j2,.012+.003*j2));c*=1-.42*f/5;}}
    float3 k=curs(p,id);if(any(k>0)){c+=k*2.1*pulse()*aa(abs(cd-.0022)-.0022);}
    c=torch(p,c);c+=flame(p,0)+flame(p,1);[unroll]for(int j3=0;j3<2;++j3)c+=FIRE*.10*fk(j3)*exp(-length(p-float2(j3?TX:-TX,TY-.05))/.055);
    float2 u=p*30+float2(sin(tim+p.y*9)*.4,tim*1.4);float2 fi=floor(u),r=h22(fi);float near=exp(-pow((abs(p.x)-TX)/.10,2));
    if(r.x<.22*near){float d=length(frac(u)-.2-.6*r.yx)/30;c+=rgb(255,140,50)*6*sat(1-d/.0016)*sm(.95,.35,p.y);}
    return float4(max(c,0),1);}
float4 Post(float4 sp:SV_Position):SV_Target{float2 u=sp.xy/res,p=P(sp.xy);float3 c=tB.SampleLevel(S,u,0).rgb;float3 b=0;float w=0;[loop]for(int i=2;i<8;++i){float k=pow(.72,i-2);float2 o=exp2(i)/res*.5;b+=k*.25*(tB.SampleLevel(S,u+o,i).rgb+tB.SampleLevel(S,u-o,i).rgb+tB.SampleLevel(S,u+float2(o.x,-o.y),i).rgb+tB.SampleLevel(S,u+float2(-o.x,o.y),i).rgb);w+=k;}b/=w;
    float hot=max(c.r,max(c.g,c.b));c=lerp(c,b,.09);float2 v=u-.5;c*=1-dot(v,v)*.75;c=pow(aces(c*1.08),1/2.2);float3 bl=pow(aces(b),1/2.2);
    int id;float d=cell(p,id);if(d<0){bool h=(cur.z>0&&cur.x==id)||(cur.w>0&&cur.y==id);hot=0;float3 a=port(id,p);if(mode(id)==2)a=lerp(a,1,.92);float2 q=p-at(id)+hb();float s1=sm(0,.017,q.y),s2=sm(0,.012,q.x),s3=sm(0,.004,-d);a*=(h?1.:.88)*(.42+.58*s1)*(.60+.40*s2)*(.55+.45*s3);float3 ks=curs(p,id);if(any(ks>0))a+=pow(ks,1/2.2)*.42*exp(d/.0065)*pulse();c=a;}
    c+=(h21(sp.xy)-.5)/255;float4 t=tT.SampleLevel(S,u,0);uint row=min(uint(u.y*254),253u);return float4((c*(1-t.a)+t.rgb)*light*((rows[row>>7][(row>>5)&3]>>(row&31))&1),1-sm(1.5,5.,hot)*(1-t.a));}   // alpha: how little of it is a light (as the stages')
// The letters: the title and the credits as rough metal with a dark thickness to the lower right, the players' numbers in
// their portraits' corners. Drawn when they change; colour times coverage.
float ink(float2 q,int b){return any(q<0)||q.x>=472||q.y>=22?0:tP.SampleLevel(S,(q*8+float2(0,1184+176*b))/SHEET,0).r;}
)HLSL"
    R"HLSL(float soft(float2 q,int b,float2 w){float s=0;[unroll]for(int y=0;y<2;++y)[unroll]for(int x=0;x<2;++x)s+=ink(q+(float2(x,y)-.5)*w,b);return s*.25;}
float4 metal(float2 p,int b,float2 mid,float2 at_,float k,float3 c0,float3 c1,float3 c2,float3 side){
    float2 W=float2(.0033292,.0039370)*k,q=(p-mid)/W+at_;if(any(q<-3)||q.x>403||q.y>25)return 0;float ph=16*W.y;float2 px=1/(res.y*W)*.5;
    float a=soft(q,b,px),ex=a;[loop]for(int i=1;i<=10;++i)ex=max(ex,soft(q-float2(.104,.13)*ph/W*i*.1,b,px));
    float e=ex;[unroll]for(int j=0;j<4;++j)e=max(e,soft(q+float2(j==0?1:j==1?-1:0,j==2?1:j==3?-1:0)*px*2,b,px));
    float sh=0;[loop]for(int n=0;n<24;++n){float r=sqrt((n+.5)/24.)*.17*ph,t=n*2.39996;sh+=ink(q-(float2(.14,.17)*ph+r*float2(cos(t),sin(t)))/W,b);}sh=sat(sh/24*1.15);
    float tx=(fbm(p*3/ph+3,2)*.35+fbm(p*9/ph+5,2)*.35+fbm(p*24/ph+9,2)*.30-.5)*5;
    float2 g=0;[unroll]for(int m=0;m<8;++m){float2 d=float2(cos(m*.7854),sin(m*.7854));g+=d*(ink(q+d*.034*ph/W,b)+ink(q+d*.017*ph/W,b));}float hi=clamp(-(g.x*.6+g.y)*-.30,-.30,.45);
    float y=sat((q.y-3)/16);float3 c=y<.5?lerp(c0,c1,y*2):lerp(c1,c2,y*2-1);c=sat(c*(1+.10*tx)+hi*float3(.9,.8,.5));float3 s=side*(1+.25*tx);
    float al=max(e,sh*.8);return float4(lerp(0,s*(1-a)+c*a,e/max(al,1e-3))*al,al);}
float4 number(float2 p,int s){float2 W=float2(.0033292,.0039370)*.635,q=(p-at(s?cur.y:cur.x)-float2(s?.074:-.074,s?.112:-.112))/W+float2(16,11);if(any(q<0)||q.x>=32||q.y>=22)return 0;q.x+=32*s;float2 px=1/(res.y*W)*.5;
    float a=soft(q,2,px),e=a,sh=0;[unroll]for(int j=0;j<8;++j){float2 d=float2(cos(j*.7854),sin(j*.7854));e=max(e,soft(q+d*.6,2,px));sh+=ink(q-float2(.8,1.4)+d*.9,2)*.125;}
    float y=sat((q.y-3)/16);float3 c0=s?float3(1,.804,.745):float3(.784,1,.745),c1=s?float3(.941,.275,.196):float3(.275,.863,.314),c2=s?float3(.627,.078,.07):float3(.078,.549,.157);float3 c=y<.5?lerp(c0,c1,y*2):lerp(c1,c2,y*2-1);
    float al=max(e,sh*.75);return float4((float3(.04,.03,.03)*(1-a)+c*a)*e,al);}
float4 Text(float4 sp:SV_Position):SV_Target{float2 p=P(sp.xy);
    float4 o=metal(p,0,float2(0,.080),float2(200,11),.889,float3(1,.808,.329),float3(.98,.627,.173),float3(.91,.439,.094),float3(.329,.102,.031));
    float4 c=metal(p,1,float2(0,.935),float2(200,11),.864,float3(.588,1,.51),float3(.235,.886,.275),float3(.094,.588,.157),float3(.024,.173,.055));o=o*(1-c.a)+c;
    [unroll]for(int s=0;s<2;++s)if(on(s)){float4 n=number(p,s);o=o*(1-n.a)+n;}return o;}

)HLSL";
}  // namespace mk5select
