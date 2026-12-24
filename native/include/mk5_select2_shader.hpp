#pragma once
// MK2 Remastered's select screen (mk2_select.hpp; the user's reference of 24/12/2026): the same passes as MK1's
// (mk5_select_shader.hpp, whose kHead comes first), a wall of its own: great blocks, carved strips, bronze medals, the grid's
// dark frame, corner pillars in the wide picture, a paved floor.
namespace mk5select {
inline constexpr char kShader2[] = R"HLSL(// ---- the grid: twelve portraits where the arcade has them
#define SHEET float2(5280,1648)   // twelve portraits of 440 x 560 a row, plain and confirmed, then three bands of letters 176 high and, to their right, the medal
#define LETTERS 1120
static const float2 G0=float2(-.297963,.232283),GP=float2(.199752,.295276);
float2 at(int i){return G0+GP*float2(uint(i)%4,uint(i)/4);}
float2 hb(){return float2(.091553,.137795);}
float cell(float2 p,out int id){int2 c=clamp(int2(floor((p-G0)/GP+.5)),0,int2(3,2));id=c.y*4+c.x;return box(p-at(id),hb());}
uint mode(int i){return cells>>(2*i)&3;}   // how the arcade shows it: 0 plain, 1 confirmed, 2 the flash between
float3 port(int i,float2 p){float2 u=(p-at(i))/hb()*.5+.5;u=clamp(u,.004,.996);return tP.SampleLevel(S,(float2(i,mode(i)==1)+u)*float2(440,560)/SHEET,max(0,log2(560/(.27559*res.y)))).rgb;}
#define C1 rgb(46,255,52)
#define C2 rgb(255,30,22)
float pulse(){return .80+.20*sin(tim*5.);}
float3 curs(float2 p,int i){bool a=cur.z>0&&cur.x==i,b=cur.w>0&&cur.y==i;if(!a&&!b)return 0;if(a&&b){float2 q=(p-at(i))/hb();return lerp(C1,C2,sm(-.03,.03,q.x+q.y));}return a?C1:C2;}
float3 curslight(float2 p,float w){if(cur.z>0&&cur.w>0&&cur.x==cur.y){float2 q=(p-at(cur.x))/hb();return lerp(C1,C2,sm(-.5,.5,q.x+q.y))*exp(-max(box(p-at(cur.x),hb()),0)/w)*pulse();}float3 L=0;if(cur.z>0)L+=C1*exp(-max(box(p-at(cur.x),hb()),0)/w);if(cur.w>0)L+=C2*exp(-max(box(p-at(cur.y),hb()),0)/w);return L*pulse();}
static const float FX=.535,FEET=.945;
float fighter(int s,float2 p){return (p.x<0)==(s==0)?tF.SampleLevel(S,Q(p),1).a:0;}
bool on(int s){return s?cur.w>0:cur.z>0;}
float2 vor(float2 p){float2 i=floor(p),f=p-i;float a=9,b=9,id=0;[loop]for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){float2 g=float2(x,y),r=g+h22(i+g)*.8+.1-f;float d=dot(r,r);if(d<a){b=a;a=d;id=h21(i+g+5);}else if(d<b)b=d;}return float2(sqrt(b)-sqrt(a),id);}
#define FL .852                                    // the floor's line
#define TX (hw>.8?.752:.612)                       // the torches
static const float TY=.405;
#define FIRE rgb(255,150,72)
#define SEAM .806                                  // where the wide picture's corner pillars start
static const float2 MED=float2(.527,.146);static const float MR=.114;   // the medals
float fk(int i){return .86+.28*vn(float2(tim*4+i*9.1,i*3.3));}
float crack(float2 p,float s,float seed,float gate){float2 w=float2(fbm(p*7+seed,4),fbm(p*7+seed+31,4))-.5;float2 v=vor(p*s+w*1.15+seed);float g=sm(gate,gate+.16,fbm(p*2.3+seed*3.1,3));return (1-sm(0,.012+.020*g,v.x))*g;}
float seg(float2 p,float2 a,float2 b){float2 q=p-a,d=b-a;return length(q-d*sat(dot(q,d)/dot(d,d)));}
// An old sign, no alphabet's: strokes on a lattice of three by four, and a bow
float sign_(float2 q,float n){float d=9;[loop]for(int i=0;i<6;++i){float2 r=h22(float2(n*7.3+i,i*3.1+n)),t=h22(float2(i*5.7+n,n*2.9+i));float2 a=float2(floor(r.x*3)-1,floor(r.y*4)*.62-.93);float2 v=t.x<.42?float2(1,0):t.x<.80?float2(0,.62):float2(t.y<.5?1:-1,.62);v*=t.y>.55?2:1;float2 b=clamp(a+v,float2(-1,-.93),float2(1,.93));if(any(a!=b))d=min(d,seg(q,a*float2(.72,.95),b*float2(.72,.95)));}
    float2 c=(h22(float2(n,n+4))-.5)*float2(.8,1.0),k=q-c;float e=abs(length(k)-.36);if(h11(n+2)<.6)d=min(d,(h11(n+9)<.5?k.x:k.y)>-.12?e:9);return d;}
float2 medal(float2 p){p.x=abs(p.x);return (p-MED)/MR;}
float4 emblem(float2 p){float2 u=medal(p);if(dot(u,u)>1.02)return 0;return tP.SampleLevel(S,(float2(3328,1120)+(u*float2(.4982,.4979)+.5)*float2(552,480))/SHEET,max(0,log2(480/(2*MR*res.y))));}   // the program's own emblem: x where it stands, y how thick
// The stone once: colour in rgb, height in a (screen heights; the wall's face 0)
float4 Scene(float4 sp:SV_Position):SV_Target{float2 p=P(sp.xy);float n1=fbm(p*3.1,5),n2=fbm(p*15+7,5),n3=fbm(p*88,4),n4=fbm(p*260,2);float ax=abs(p.x);
    if(p.y>FL&&!(ax<.4052&&p.y<.976)){   // the floor: flags in perspective
        float t=(p.y-FL)/(1-FL);float z=1/(t*.80+.50);float2 w=float2(p.x*z*2.05+.27,z*2.15);w+=(float2(fbm(w*1.5,3),fbm(w*1.5+9,3))-.5)*.13;float r=floor(w.y);float2 b=float2(w.x+.5*fmod(abs(r),2)+.4*h11(r),w.y);float2 f=frac(b);float2 fe=min(f,1-f);float id=h21(floor(b)+3);float2 g=float2(p.x*7.5,p.y*15);float m=fbm(g+3,5),m2=fbm(g*4.1,4),m3=fbm(g*15,3);
        float j=min(sm(.0,.030,fe.x+(m2-.5)*.03),sm(.0,.060,fe.y+(m2-.5)*.06));float k=crack(float2(p.x*.9,p.y*2.1),2.9,4,.50);float h=-.03+(j*.011+(id-.5)*.006+m*.009+m2*.0055+m3*.0022)*(.55+.6*t)-.006*k;float3 a=rgb(80,79,77)*(.66+.46*id)*(.42+.95*m)*(.60+.78*m2)*(.72+.5*m3)*(.16+.84*j)*(1-.55*k);return float4(a,h);}
    // the wall: great old blocks under one worn face
    float3 a;float h;{float r=floor((p.y+.03)/.271);float2 b=float2(p.x/.47+.5*fmod(abs(r),2)+.3*h11(r+2),(p.y+.03)/.271);b+=(float2(fbm(p*9,3),fbm(p*9+5,3))-.5)*.07;float2 f=frac(b);float e=min(min(f.x,1-f.x)*.47,min(f.y,1-f.y)*.271);float id=h21(floor(b)+11);float j=sm(.0,.010,e+(n2-.5)*.008);
        h=(j-1)*.009+(id-.5)*.008+(n1-.5)*.020+(n2-.5)*.0115+(n3-.5)*.0030+(n4-.5)*.0008;a=rgb(84,82,79)*(.62+.35*id)*(.52+.85*n1)*(.50+.95*n2)*(.74+.52*n3)*(.92+.16*n4)*(.45+.55*j);a=lerp(a,a*float3(1.10,1.,.86),sm(.45,.7,fbm(p*4+19,4)));}
    float pit=sm(.60,.76,fbm(p*47+3,3))*.8;h-=pit*.0024;a*=1-.32*pit;
    float free=sm(.0,.02,length(medal(p))*MR-MR*1.10);
    {float k1=crack(p,2.3,3,.50),k2=crack(p,5.1,11,.55),k3=crack(p,13.,23,.52);k1*=free;k2*=free;k3*=free;h-=k1*.0105+k2*.0060+k3*.003;a*=(1-.66*k1)*(1-.48*k2)*(1-.3*k3);}
    // the carved strips: two lines and the signs between them, worn away here and there
    {float x=ax-.4800,y0=.318,y1=FL-.040;float wob=(fbm(p*34+13,4)-.5)*.0030;float rim=abs(max(abs(x)-.0440,max(y0-p.y,p.y-y1)))-.0016+wob;float g=1-sm(0,.0024,rim);
        float ch=.0625;float2 c=float2(x/.030,(p.y-y0-.012)/ch);float k=floor(c.y);if(k>=0&&k<7&&abs(x)<.041){float d=sign_(float2(c.x,(c.y-k-.5)*2.25),k*3.7+(p.x>0?41:5));g=max(g,1-sm(.070,.165,d+wob*14+(n3-.5)*.08));}
        g*=.62+.38*sm(.36,.52,fbm(p*13+29,4));h-=g*.0092;a*=1-.58*g;}
    // the wide picture's corner pillars
    {float d=SEAM-ax+(n2-.5)*.006;float in_=sm(.004,-.010,d);if(d<.01){float f=ax-SEAM;float fl2=abs(frac(f/.030+.15)-.5)*2;float band=min(abs(p.y-.085),min(abs(p.y-.110),min(abs(p.y-.715),abs(p.y-.740))));float cap=(p.y<.110||p.y>.715)?1:0;float s=.034+(cap?.010:-.010*sm(.25,.8,fl2))-.008*(1-sm(.0,.0045,band+(n3-.5)*.002));
        s+=(n1-.5)*.012+(n2-.5)*.009+(n3-.5)*.0026;float3 c=a*1.06;h=lerp(h,s,in_);a=lerp(a,c,in_);}}
    // the medals: bronze let into the stone
    {float2 u=medal(p);float R=length(u);float ring=exp(-pow((R-1.075)/.028,2));h-=ring*.0080;a*=1-.62*ring;if(R<1.05){float4 m=emblem(p);float w=sm(1.035,1.0,R);float rim=sm(.90,.955,R);float body=max(m.x*(.45+.55*m.y),rim);
        float s=-.0080+body*.0150+(fbm(p*60+3,4)-.5)*.0040+(n3-.5)*.0018-.0022*sm(.62,.75,fbm(p*39+8,3));float3 c=lerp(rgb(40,30,25),rgb(140,102,74),body)*(.50+.80*fbm(p*24+5,4))*(.80+.4*n3);c=lerp(c,rgb(70,74,62)*.7,.35*sm(.56,.74,fbm(p*17+31,4))*(1-body*.6));h=lerp(h,s,w);a=lerp(a,c,w);}}
    // the grid's frame: dark dressed stone, a bevelled bar between the pictures
    {float2 g=p-float2(0,.527559);float d=box(g,float2(.3912+.0150,.433071+.0150))+(fbm(p*31+2,4)-.5)*.0035;if(d<.012){int id;float cl=cell(p,id);float q=fbm(p*42+13,4)-.5;float bar=sm(.0,.0045,cl+q*.0010);float s=.024+.0075*bar-.004*(1-sm(.0,.010,abs(cl-.0085)))*0+(n2-.5)*.0062+(n3-.5)*.0026+(n4-.5)*.0009;
        float2 e=abs(frac((p-G0)/GP)-.5)*GP;float groove=min(e.x,e.y);bool inside=abs(g.x)<.392&&abs(g.y)<.434;if(inside)s-=.0042*(1-sm(.0006,.0022,groove+q*.0010));float k=crack(p,6.7,17,.50);s-=.0050*k*sm(.001,.004,cl);
        float3 c=rgb(86,82,78)*(.55+.70*n1)*(.60+.75*n2)*(.80+.42*n3);c*=1-.45*k;if(inside)c*=1-.40*(1-sm(.0006,.0022,groove));float edge=sm(.001,-.004,d);s-=(1-sm(.0,-.010,d))*.012;h=lerp(h,s,edge);a=lerp(a,c,edge);}}
    return float4(a,h);}
float hh(float2 p,float l){return tA.SampleLevel(S,Q(p),l).a;}
float shade(float2 p,float h,float3 l,float far,float j){float o=1;[loop]for(int i=0;i<14;++i){float t=far*pow((i+.35+j*.6)/14,1.6);float2 q=p+l.xy*t;o=min(o,1-sat((hh(q,.5)-h-l.z*t-.0004)/(.0016+t*.055)));}return o;}
bool ground(float2 p){return p.y>FL&&!(abs(p.x)<.4062&&p.y<.976);}
)HLSL"
    R"HLSL(#define KEY rgb(222,216,206)*.86
#define AMB rgb(118,122,136)*.30
float3 flame(float2 p,int i){float2 q=(p-float2(i?TX:-TX,TY-.006))/float2(.034,.138);float y=-q.y;if(y<-.08||y>1.25||abs(q.x)>1.7)return 0;
    float bend=(fbm(float2(y*2.6-tim*1.6,i*7+1),4)-.5)*1.5*sat(y+.1);float n=fbm(float2(q.x*2.4+i*5,y*4.2-tim*2.4),5),n2=fbm(float2(q.x*6+i*3,y*9-tim*4.2),4);float w=.42*(1-y)+.10;float x=abs(q.x-bend);
    float d=w*2.1*sm(-.06,.10,y)-x+(n-.5)*1.25*(.35+y)+(n2-.5)*.45-pow(sat(y),2.2)*.55;float k=sm(0,.62,d),core=sm(.35,1.05,d)*(1-.6*y);return (rgb(255,70,14)*2.4*k+rgb(255,150,46)*3.*k*k+rgb(255,226,150)*4.*core)*fk(i);}
// an iron basket on an arm from the wall
float3 torch(float2 p,float3 c){[unroll]for(int i=0;i<2;++i){float2 q=p-float2(i?TX:-TX,TY);float ax=abs(q.x),y=q.y;if(ax>.06||y<-.045||y>.205)continue;
    float w=y<.030?.0275-.012*sm(-.02,.03,y):y<.050?.0155-.45*(y-.030):y<.185?.0066-.016*(y-.050):0;float d=max(ax-w,max(.004-y,y-.185));
    [unroll]for(int b=0;b<3;++b){float yy=b==0?-.022:b==1?-.004:.012;float ww=b==0?.0300:b==1?.0290:.0262;d=min(d,box(q-float2(0,yy),float2(ww,.0024)));}
    float bars=max(abs(abs(fmod(ax+.0052,.0118)-.0059))-.0015,max(-y-.034+.010*sat(ax/.03),y-.012));bars=max(bars,ax-.0290);d=min(d,bars);
    d=min(d,box(q-float2(0,.034),float2(.0170,.0032)));d=min(d,box(q-float2(0,.104),float2(.0135,.0062)));d=min(d,length(q-float2(0,.190))-.0082);
    float nx=clamp(q.x/max(w,.006),-1,1);float nz=sqrt(1-nx*nx*.9);
    c*=1-.70*exp(-pow(max(ax-w,0)/.014,2))*step(0,y)*step(y,.196);float3 k=rgb(50,43,40)*(.5+.8*fbm(p*190,3));float3 L=AMB*1.4+FIRE*2.7*fk(i)*exp(-max(y,0)/.055)*(.22+.78*nz);c=lerp(c,k*L*2+FIRE*.40*pow(nz,14)*exp(-max(y,0)/.10),aa(d));}return c;}
struct Baked{float4 still:SV_Target0;float4 torches:SV_Target1;float4 stone:SV_Target2;};
Baked Bake(float4 sp:SV_Position){float2 p=P(sp.xy);float4 g=tA.SampleLevel(S,Q(p),0);float h=g.a;float3 a=g.rgb;bool fl=ground(p);float e=1/res.y;float ax=abs(p.x);
    float2 G=float2(hh(p+float2(e,0),0)-hh(p-float2(e,0),0),hh(p+float2(0,e),0)-hh(p-float2(0,e),0))/(2*e);float e2=3.*e;float2 G2=float2(hh(p+float2(e2,0),1.6)-hh(p-float2(e2,0),1.6),hh(p+float2(0,e2),1.6)-hh(p-float2(0,e2),1.6))/(2*e2);float2 D=clamp(G*.60+G2*.80,-3.5,3.5);bool line_=ax>.4062&&abs(p.y-FL)<e2*2;if(line_)D=0;
    float3 N=normalize(fl?float3(-D.x,-1.05-D.y*.6,.62):float3(-D,1));float cav=clamp((h-hh(p,5.2))*52,-1,1);if(ax>.40&&abs(p.y-FL)<.03)cav=0;a*=1+cav*(cav<0?.66:.50);
    float bronze=!fl?sm(1.035,1.0,length(medal(p))):0;
    float jit=h21(sp.xy);float3 l=normalize(float3(-.30*sign(p.x)*sat(ax*6),-.80,.52));l=normalize(float3(-.34,-.76,.55));float sh=shade(p,h,l,.060,jit);
    float top=exp(-pow(max(length((p-float2(0,.20))*float2(.72,.62))-.12,0)/.46,2));   // a soft light from above the grid
    float3 L=AMB*(.62+.38*N.z-.25*N.y)+KEY*sat(dot(N,l))*sh*(.30+.85*top)*(fl?.62:1);float3 sp3=0;float2 torches[2];float m=1;
    [unroll]for(int i=0;i<2;++i){float3 T=float3((i?TX:-TX)-p.x,TY-.060-p.y,.125-(!fl?h:-.02));if(fl)T=float3((i?TX:-TX)-p.x,-(FL-TY)*.85,.26-(p.y-FL)*1.6);float d=length(T);float3 t=T/d;float s=fl?1:shade(p,h,t,min(d*.5,.07),jit);float w=(fl?1.7:3.3)/(1+pow(d/(fl?.26:.118),2.5));float3 H=normalize(t+float3(0,0,1));torches[i]=w*s*float2(sat(dot(N,t)*.92+.08)*2.1,pow(sat(dot(N,H)),bronze>.5?26:18)*(bronze>.5?.30:.05));}
    sp3+=KEY*sh*pow(sat(dot(N,normalize(l+float3(0,0,1)))),bronze>.5?22:24)*(bronze>.5?rgb(220,160,104)*.42:.026);
    if(!fl){if(ax>.4062)m*=1-.70*exp(-(FL-p.y)/.030)-.18*exp(-(FL-p.y)/.012);float2 q=p-float2(0,.527559);float o=box(q-float2(.006,.012),float2(.4062,.448));if(box(q,float2(.4062,.448))>0)m*=1-.66*exp(-max(o,0)/.016);m*=lerp(1,.55,sm(.05,.0,p.y));if(ax>.55)m*=1-.55*exp(-max(SEAM-ax,0)/.022)*step(ax,SEAM);}
    else{m*=lerp(.28,1,sm(0,.045,p.y-FL));float o=ax-.4062;m*=o>0?1-.62*exp(-o/.030):.40+.6*sm(.0,.02,p.y-.976);}
    Baked o_;o_.still=float4((a*L*2.1+sp3)*m,1);o_.torches=float4(torches[0],torches[1])*m;o_.stone=float4(a,1);return o_;}
)HLSL"
    R"HLSL(float4 Floor(float4 sp:SV_Position):SV_Target{float2 p=P(sp.xy),q0=sp.xy/res;bool fl=ground(p);float3 a=tI.SampleLevel(S,q0,0).rgb,c=tG.SampleLevel(S,q0,0).rgb;float4 lamps=tH.SampleLevel(S,q0,0);
    c+=FIRE*(fk(0)*(a*lamps.x+lamps.y)+fk(1)*(a*lamps.z+lamps.w));
    c+=a*curslight(p,.020)*3.*(fl?0:1);if(fl){if(cur.z>0)c+=a*C1*.7*pulse()*exp(-pow((p.x-at(cur.x).x)/.20,2))*(at(cur.x).y>.7?1:.12);if(cur.w>0)c+=a*C2*.7*pulse()*exp(-pow((p.x-at(cur.y).x)/.20,2))*(at(cur.y).y>.7?1:.12);}
    int id;float cd=cell(p,id);if(cd<0)c=lin(port(id,p))*.42;
    [unroll]for(int q=0;q<2;++q)if(on(q)){float x=q?FX:-FX;float2 d2=(p-float2(x,FEET-.004))/float2(.095,.013);if(fl)c*=1-.82*exp(-dot(d2,d2));float2 d3=(p-float2(x+(q?-.05:.05),FEET-.020))/float2(.16,.026);if(fl)c*=1-.50*exp(-dot(d3,d3));if(!fl&&cd>.016){float f=0;[loop]for(int j2=0;j2<5;++j2)f+=fighter(q,p-float2((q?-1:1)*(.026+.005*j2),.010+.004*j2));c*=1-.50*f/5;}}
    // smoke low over the floor, lit by the fire
    {float s=fbm(float2(p.x*2.6-tim*.035,p.y*6.5+tim*.02),5);float v=exp(-pow((p.y-.80)/.15,2))*sm(.42,.78,s);float2 g=float2(length(p-float2(-TX,TY)),length(p-float2(TX,TY)));c+=(rgb(96,92,92)*.20+FIRE*.16*(exp(-g.x/.32)+exp(-g.y/.32)))*v*(cd<.016?0:1);}
    float3 k=curs(p,id);
    c=torch(p,c);c+=flame(p,0)+flame(p,1);[unroll]for(int j3=0;j3<2;++j3)c+=FIRE*.13*fk(j3)*exp(-length(p-float2(j3?TX:-TX,TY-.06))/.062);
    if(any(k>0)){float r=abs(cd-.0050)-.0042;c=lerp(c,k*2.6*pulse()+k*.0,aa(r));c+=k*1.6*exp(-max(r,0)/.0042)*pulse()*(cd>0?1:.0);c+=rgb(190,255,170)*(k.g>k.r?1:0)*1.0*pulse()*aa(abs(cd-.0050)-.0012)+rgb(255,190,170)*(k.r>k.g?1:0)*1.0*pulse()*aa(abs(cd-.0050)-.0012);}
    [unroll]for(int e=0;e<2;++e){float s=e?19.:34.;float2 u=p*s+float2(sin(tim*.7+p.y*7+e*3)*.55,tim*(e?.9:1.5));float2 fi=floor(u),r=h22(fi+e*57);float near=e?.055*sm(.42,.55,abs(p.x)):.24*exp(-pow((abs(p.x)-TX)/.10,2));
        if(r.x<near){float2 o=frac(u)-.2-.6*r.yx;float d=length(o*float2(1,.62))/s;c+=rgb(255,128,40)*7*sat(1-d/.0017)*sm(.0,.25,p.y)*(.5+.5*sin(tim*3+r.y*40));}}
    return float4(max(c,0),1);}
float4 Post(float4 sp:SV_Position):SV_Target{float2 u=sp.xy/res,p=P(sp.xy);float3 c=tB.SampleLevel(S,u,0).rgb;float3 b=0;float w=0;[loop]for(int i=2;i<8;++i){float k=pow(.72,i-2);float2 o=exp2(i)/res*.5;b+=k*.25*(tB.SampleLevel(S,u+o,i).rgb+tB.SampleLevel(S,u-o,i).rgb+tB.SampleLevel(S,u+float2(o.x,-o.y),i).rgb+tB.SampleLevel(S,u+float2(-o.x,o.y),i).rgb);w+=k;}b/=w;
    float hot=max(c.r,max(c.g,c.b));c=lerp(c,b,.10);float2 v=u-.5;c*=1-dot(v,v)*.95;c=pow(aces(c*1.12),1/2.2);
    int id;float d=cell(p,id);if(d<0){bool h=(cur.z>0&&cur.x==id)||(cur.w>0&&cur.y==id);hot=0;float3 a=port(id,p);if(mode(id)==2)a=lerp(a,1,.92);float2 q=p-at(id)+hb();float s1=sm(0,.012,q.y),s2=sm(0,.009,q.x),s3=sm(0,.0035,-d);a*=(h?1.03:.95)*(.45+.55*s1)*(.62+.38*s2)*(.50+.50*s3);float3 ks=curs(p,id);if(any(ks>0))a+=pow(ks,1/2.2)*.55*exp(d/.0055)*pulse();c=a;}
    c+=(h21(sp.xy)-.5)/255;float4 t=tT.SampleLevel(S,u,0);uint row=min(uint(u.y*254),253u);return float4((c*(1-t.a)+t.rgb)*light*((rows[row>>7][(row>>5)&3]>>(row&31))&1),1-sm(1.5,5.,hot)*(1-t.a));}
)HLSL"
    R"HLSL(float ink(float2 q,int b){return any(q<0)||q.x>=400||q.y>=22?0:tP.SampleLevel(S,(q*8+float2(0,LETTERS+176*b))/SHEET,0).r;}
float soft(float2 q,int b,float2 w){float s=0;[unroll]for(int y=0;y<2;++y)[unroll]for(int x=0;x<2;++x)s+=ink(q+(float2(x,y)-.5)*w,b);return s*.25;}
// the title: gold hewn out of rock, chipped at its edges, with a dark thickness to the lower right
float4 stoneletters(float2 p,int b,float2 mid,float2 at_,float k){
    float2 W=float2(.0033292,.0039370)*k,q=(p-mid)/W+at_;if(any(q<-3)||q.x>403||q.y>25)return 0;float ph=16*W.y;float2 px=1/(res.y*W)*.5;
    float2 chip=(float2(fbm(p*22/ph*.10+3,3),fbm(p*22/ph*.10+37,3))-.5)*1.5+(float2(fbm(p*9/ph+3,3),fbm(p*9/ph+17,3))-.5)*1.1;float2 qc=q+chip*float2(.9,.8);
    float a=soft(qc,b,px);float ex=a;[loop]for(int i=1;i<=10;++i)ex=max(ex,soft(qc-float2(.085,.135)*ph/W*i*.1,b,px));
    float e=ex;[unroll]for(int j=0;j<8;++j){float2 d=float2(cos(j*.7854),sin(j*.7854));e=max(e,soft(qc+d*.55,b,px));}
    float sh=0;[loop]for(int n=0;n<24;++n){float r=sqrt((n+.5)/24.)*.20*ph,t=n*2.39996;sh+=ink(q-(float2(.10,.20)*ph+r*float2(cos(t),sin(t)))/W,b);}sh=sat(sh/24*1.3);
    float tx=(fbm(p*3/ph+3,3)*.35+fbm(p*10/ph+5,3)*.35+fbm(p*28/ph+9,3)*.30-.5)*5;
    float2 g=0;[unroll]for(int m=0;m<8;++m){float2 d=float2(cos(m*.7854),sin(m*.7854));g+=d*(ink(qc+d*.060*ph/W,b)+ink(qc+d*.030*ph/W,b)+ink(qc+d*.014*ph/W,b));}
    float2 rg=float2(fbm(p*16/ph+float2(.09,0),3)-fbm(p*16/ph-float2(.09,0),3),fbm(p*16/ph+float2(0,.09),3)-fbm(p*16/ph-float2(0,.09),3));
    float hi=clamp(-(g.x*.45+g.y)*-.20+(rg.x*.5+rg.y)*1.6,-.55,.65);
    float y=sat((q.y-3)/16);float3 c0=float3(1,.86,.38),c1=float3(1,.71,.20),c2=float3(.84,.47,.09);float3 c=y<.5?lerp(c0,c1,y*2):lerp(c1,c2,y*2-1);c*=1+.17*tx;c=c*(1+hi*.75)+max(hi,0)*float3(.34,.28,.14);c*=1-.28*sm(.58,.74,fbm(p*13/ph+51,3));c=sat(c);
    float3 s=float3(.20,.115,.045)*(1+.35*tx);float al=max(e,sh*.86);return float4(lerp(0,s*(1-a)+c*a,e/max(al,1e-3))*al,al);}
float4 number(float2 p,int s){float2 W=float2(.0033292,.0039370)*1.0,q=(p-at(s?cur.y:cur.x)-float2(s?.0117:.0083,s?.0669:-.0590))/W+float2(16,11);if(any(q<0)||q.x>=32||q.y>=22)return 0;q.x+=32*s;float2 px=1/(res.y*W)*.5;
    float a=soft(q,2,px),e=a,sh=0;[unroll]for(int j=0;j<8;++j){float2 d=float2(cos(j*.7854),sin(j*.7854));e=max(e,soft(q+d*.75,2,px));sh+=ink(q-float2(.8,1.4)+d*1.1,2)*.125;}
    float2 g=0;[unroll]for(int m=0;m<8;++m){float2 d=float2(cos(m*.7854),sin(m*.7854));g+=d*(ink(q+d*.9,2)+ink(q+d*.45,2));}float hi=clamp((g.x*.5+g.y)*.16,-.35,.5);
    float y=sat((q.y-3)/16);float3 c0=s?float3(1,.55,.45):float3(.45,1,.36),c1=s?float3(1,.16,.10):float3(.12,.93,.14),c2=s?float3(.72,.04,.03):float3(.03,.62,.06);float3 c=y<.5?lerp(c0,c1,y*2):lerp(c1,c2,y*2-1);c=sat(c*(1+hi*.6)+max(hi,0)*.5);
    float al=max(e,sh*.75);return float4((float3(.02,.03,.02)*(1-a)+c*a)*e,al);}
float4 Text(float4 sp:SV_Position):SV_Target{float2 p=P(sp.xy);float4 o=stoneletters(p,0,float2(0,.0455),float2(200,11),1.0);
    [unroll]for(int s=0;s<2;++s)if(on(s)){float4 n=number(p,s);o=o*(1-n.a)+n;}return o;}
)HLSL";
}  // namespace mk5select
