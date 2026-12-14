#pragma once
#include "image.hpp"

// Sample-space landmarks on the original. These are hinges and highlights.
// All silhouettes, including vane edges, come exclusively from the supplied artwork.
struct Vane {V base,tip;float width,curve;};
constexpr Vane vanes[] = {
    {{498,207},{598,70},12,-5}, {{513,194},{644,58},15,-9},
    {{509,201},{600,110},10,-3}, {{488,227},{612,127},14,-7},
    {{479,240},{590,152},12,-5}, {{477,253},{582,170},11,-3},
    {{469,270},{583,191},14,-9}, {{465,286},{589,200},12,-9},
    {{462,301},{581,217},16,-3}, {{448,325},{562,241},11,-3},
    {{444,338},{608,243},16,-10},{{441,341},{597,257},12,-5},
    {{434,357},{556,285},14,-8}, {{416,368},{550,321},13,-8},
    {{414,385},{525,340},12,-7}, {{409,391},{511,358},9,-7},
    {{401,400},{508,376},10,-5}, {{399,401},{497,389},9,-3},
    {{393,401},{481,406},8,-5}
};
constexpr int feathers = sizeof(vanes)/sizeof(Vane);
struct FeatherMap {
    float shadow=0,shaft=0,weight=0;
    int id=0;
    FeatherMap(V p) {
        for(int i=0;i<feathers;i++) {
            auto f=vanes[i];
            V axis=f.tip-f.base;
            float len=axis.len();
            V d=axis*(1/len);
            V offset=p-f.base;
            float t=offset.dot(d)/len;
            if (t<-.06f || t>1.13f) continue;
            float v=offset.dot({-d.y,d.x})-4*t*(1-t)*f.curve;
            float radius=f.width*(1.f-.63f*sm(.54f,1.06f,t));
            float end=sm(.01f,.26f,t)*sm(1.06f,.82f,t);
            float w=sm(.28f,1.02f,t)*sm(1.14f,1.f,t)*gauss(v/(radius+3));
            if (w>weight) {weight=w;id=i;}
            // Convex vanes separated by thin occlusion grooves.
            shadow=max(shadow,end*gauss((v-.62f*radius)/(radius*.32f+1)));
            shaft=max(shaft,end*gauss((v+.1f*radius)/(radius*.36f)));
        }
    }
};

struct Binding {
    V p, flutter;
    float wing,span,arm,hair,skirt,foot,chest,delay;
    int feather;
    explicit Binding(V q):p(q) {
        float x=q.x,y=q.y;
        wing=sm(389,426,x)*sm(430,402,y);
        span=sat((q-V{399,398}).len()/421);
        arm=sm(351,298,x)*sm(370,402,y)*sm(455,429,y+.42f*(x-290));
        hair=max(sm(366,413,x)*sm(352,374,y)*sm(415,390,y),
                 sm(369,393,x-.39f*(y-419))*sm(400,421,y)*sm(504,470,y));
        skirt=sm(420,533,y)*(1-hair)*sm(280,333,x);
        foot=gauss((x-365)/12)*sm(492,530,y);
        chest=gauss((x-366)/27)*gauss((y-402)/31);
        feather=0;
        if(wing>0) {
            FeatherMap a(q);
            feather=a.id;
            V d=vanes[feather].tip-vanes[feather].base;
            flutter=V{-d.y,d.x}*(a.weight/d.len());
        }
        delay=1.10f+.0078f*(q-V{364,394}).len()+.1f*sinf(x*.073f+y*.034f)
            +.13f*sinf(y*.049f-x*.029f)+wing*.10f;
    }
};
struct Pose {V pos;float light;};

// All frequencies are integer harmonics. The rig, light, wake and debris have
// a common 48 s period, with no blend frame or reset of velocities at the seam.
constexpr double loopSeconds=48.;
struct Motion {
    float a,breath,roll,glint,bodyGlow,armSwing;
    V drift;float fan[feathers];
    explicit Motion(double t):a(float(t*(tau/loopSeconds))) {
        drift={3.7f*sinf(5*a+.4f)+1.8f*sinf(9*a),
              -8.2f*sinf(8*a-.9f)-2.7f*sinf(13*a+.6f)};
        breath=sinf(11*a+.2f);
        roll=.011f*sinf(6*a)+.006f*breath;
        glint=333.f-306.f*wrap(8*a/tau+.26f);
        armSwing=.022f*sinf(8*a-.32f)+.013f*sinf(5*a-1.7f);
        bodyGlow=1+.042f*breath+.033f*sinf(7*a-1);
        for(int i=0;i<feathers;i++)
            fan[i]=3.7f*sinf(9*a-.69f*i)+2.4f*sinf(14*a+.85f*i);
    }
    Pose eval(const Binding& b,float intro) const {
        float x=b.p.x,y=b.p.y, r=x-365,v=y-404;
        V d=drift+V{-v*roll,r*roll};
        d=d+V{.047f*r,-.044f*(18-v)}*(b.chest*breath);
        d.y-=sm(395,349,y)*(1-b.wing)*1.4f*breath;
        float light=bodyGlow;
        if(b.arm>0) {
            float ar=armSwing;
            d=d+V{-(y-410)*ar,(x-310)*ar}*b.arm;
            light+=b.arm*(1.64f*gauss((x-glint)/11)+.22f*gauss((x-glint)/29));
        }
        if(b.wing>0) {
            float l=b.span;
            float p=6*a-1.5f*l;
            float open=.077f*sinf(p)+.023f*sinf(10*a-2.1f*l+.5f);
            float ca=cosf(open),sa=sinf(open);
            V w=b.p-V{399,398};
            V q=w.turn(ca,sa)-w;
            q.x+=l*(10.f*sinf(6*a-.9f*l)+4*sinf(8*a-2.3f*l));
            q.y+=l*(5.f*cosf(p)+3*sinf(10*a-2.3f*l));
            q=q+b.flutter*fan[b.feather];
            d=d+q*b.wing;
            float ray=sinf(6*a-l*8.4f+.56f);
            light+=b.wing*(.055f+.080f*ray+.065f*sinf(11*a-15*l-.029f*y)+.16f*sq(sq(max(0.f,ray))));
        }
        if(b.hair>0) {
            float f=x-369+.56f*(y-404);
            float u=13*a-.045f*f;
            float wind=sinf(u)+.55f*sinf(18*a-.058f*f+.042f*y);
            d=d+V{5*wind,4*sinf(u+.9f)+2.8f*cosf(16*a-.13f*y)}*(b.hair*sm(4,67,f+12));
            light+=.1f*b.hair*wind;
        }
        if(b.skirt>0) {
            float u=9*a-v*.027f-.009f*r;
            float billow=sinf(u)+.52f*sinf(13*a-v*.056f+r*.026f);
            float weight=1-.9f*b.foot;
            d=d+V{weight*(8.2f*billow+3.7f*sinf(12*a-.089f*r-v*.048f)),
                  weight*(3.9f*cosf(u+.02f*r)+.055f*r*sinf(u))}*b.skirt;
            light+=.125f*b.skirt*cosf(u+2.1f-.09f*r);
        }
        light+=.045f*sinf(12*a-.056f*x+.091f*y);
        if(intro<6) {
            float t=intro-b.delay;
            light*=sm(-.28f,.70f,t)*(1+.59f*gauss((t-.56f)/.28f));
        }
        return {b.p+d,light};
    }
};
