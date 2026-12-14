#pragma once
#include "rig.hpp"

struct Grain {float u,v,tone;};
constexpr int step=6;
struct Tile {int id;vector<Grain> points;};
struct Scrap { V center;vector<std::pair<V,float>> dust; };
struct Spark {
    V to;float delay,phase,rate,spread,seed;
};
struct Art {
    vector<Tile> tiles;
    vector<Binding> knots;
    vector<Scrap> loose;
    vector<Spark> seeds;
    int stride=(S+step-1)/step+1;
    // Only blend across the wing interior. Preserve the thin white lines
    // on the arm, shredded trailing edges and the silhouette of the head.
    float shade(const Plate& im,int x,int y) {
        V p{float(x),float(y)};
        float L=im.at(x,y);
        float cut=sat((L-.21f)/.79f);
        float tone=.46f*sqrtf(cut)+.54f*cut;
        if(x<289) return tone*1.33f;
        float local=0;
        for(int r:{2,5}) {
            local+=im.at(x+r,y)+im.at(x-r,y)+im.at(x,y-r)+im.at(x,y+r);
        }
        local*=.125f;
        float deep=sm(.56f,.95f,local), high=sm(.65f,.985f,L);
        float relief=.15f*sat((.981f-L)*11)*deep + .42f*sat((local-L)*5.6f)
               + .085f*sat((.96f-L)*4);
        float light=.995f-relief+.08f*sat((L-local)*5);
        if(x>=394 && y<418) {
            FeatherMap f(p);
            float weight=sm(394,430,p.x)*sm(418,399,p.y);
            light+=weight*(.155f*f.shaft-.53f*f.shadow+.026f);
        } else if(y>417 && x>=325 && y<552) {
            float crease=p.x-.0018f*sq(p.y-408)+2.3f*sinf(p.y*.053f);
            float fold=.5f+.5f*cosf(crease*.46f+.9f*sinf(crease*.132f));
            light-=.34f*sq(fold)*deep*sm(417,452,p.y);
        } else if(y<395 && x>340) {
            light-=.24f*deep*sq(.5f+.5f*cosf((x-.47f*y)*.98f));
        }
        return tone*max(.18f,light)+.05f*high*(1-deep);
    }
    int knot(V p) const {return int(p.y/step)*stride+int(p.x/step);}
    explicit Art(const Plate& im) {
        Rand rnd{9145807};
        vector<Tile> all(stride*stride);
        for(size_t id=1;id<im.parts.size();++id) {
            const auto& pts=im.parts[id];
            if (pts.size()<3) continue;
            V center{};
            for(int idx:pts) center=center+V{float(idx%S),float(idx/S)};
            center=center*(1.f/pts.size());
            // Keep the torn silk and the smaller connected locks attached.
            bool attached=center.x>318 && center.x<475 && center.y>335 && center.y<610
                       && !(center.x>450 && center.y>419 && center.y<485);
            if ((int)id!=im.mainID && !attached) {
                if (pts.size()<9) continue;
                Scrap s{center,{}};
                for(int idx:pts)
                    s.dust.emplace_back(V{float(idx%S),float(idx/S)}-center,im.luma[idx]/245.f);
                loose.push_back(std::move(s));
                continue;
            }
            for(int idx:pts) {
                int x=idx%S,y=idx/S;
                if(x<6 || x>=S-6 || y<6 || y>=S-6) continue;
                V p{float(x),float(y)};
                auto& tile=all[knot(p)];
                tile.id=knot(p);
                float q=shade(im,x,y);
                tile.points.push_back({(x%step)*(1.f/step),(y%step)*(1.f/step),q});
                if(rnd()<.095f) seeds.push_back({p,Binding(p).delay+.54f*(rnd()-.5f),rnd()*tau,1.05f+1.55f*rnd(),80+420*rnd(),rnd()});
            }
        }
        for(auto& t:all) if(!t.points.empty()) tiles.push_back(std::move(t));
        // Compact index for occupied patches only.
        for(int i=0;i<stride*stride;i++) knots.emplace_back(V{float(i%stride*step),float(i/stride*step)});
        for(auto& t:tiles) for(int k:{0,1,stride,stride+1}) active.push_back(t.id+k);
        std::sort(active.begin(),active.end());
        active.erase(std::unique(active.begin(),active.end()),active.end());
        std::sort(loose.begin(),loose.end(),[](const Scrap& a,const Scrap& b){return a.dust.size()>b.dust.size();});
    }
    vector<int> active;
};

// Luminosity, blade energy and vertical moment in the terminal cell.
struct Ink {float l=0,blade=0,my=0;};
struct Cell {char ch=' ';u8 tone=0;};
inline bool operator==(Cell a,Cell b){return a.ch==b.ch && a.tone==b.tone;}
inline bool operator!=(Cell a,Cell b){return !(a==b);}
static_assert(sizeof(Cell)==2);
constexpr int levels=32;
inline int grey(int tone){return tone==0?0:int(15+tone*240.f/(levels-1)+.5f);}
inline Cell paint(char c,float amount) {
    if(amount<.074f) return {};
    return {c,(u8)max(1,int(sat((amount-.059f)*1.063f)*31+.5f))};
}
struct Canvas {
    const Art& art;
    int w=0,h=0,bw=0,bh=0;
    float sx=0,sy=0,ox=0,oy=0,flux=0;
    float aspect=0;
    vector<Pose> knots;
    vector<Ink> ink;
    vector<Cell> front;
    vector<float> bloom,tmp;
    explicit Canvas(const Art& art):art(art),knots(art.knots.size()){}
    void size(int cols,int rows,float a) {
        if(w==cols && h==rows && a==aspect) return;
        w=cols;h=rows;aspect=a;
        // Framing reserves overscan for the moving wing and the loose streamers.
        sy=min((h-1)/635.f,(w-1)*a/701.f);
        sx=sy/a;
        flux=sx*sy;
        ox=(w-1)*.5f-366*sx;oy=(h-1)*.5f-320*sy;
        ink.resize(w*h);front.resize(w*h);
        bw=(w+3)/4+2;bh=(h+1)/2+2;
        tmp.resize(bw*bh);bloom.resize(bw*bh);
    }
    // Only the optional portrait export rotates the camera around the figure.
    float ca=1,sa=0;
    V screen(V p) const {
        if(sa!=0 || ca!=1) p=(p-V{366,320}).turn(ca,sa);
        return {p.x*sx+ox,p.y*sy+oy};
    }
    // Area integration with separable tent reconstruction. Source points follow
    // the continuous skin; no intermediate bitmap or frame-sized string of spaces.
    template<bool blade> inline void deposit(V p,float value) {
        if (p.x<0 || p.y<0 || p.x>=w-1 || p.y>=h-1 || value<=.000001f) return;
        int x=(int)p.x,y=(int)p.y;
        float ax=p.x-x,ay=p.y-y;
        auto* i=ink.data()+y*w+x;
        float lo=value*(1-ay),hi=value*ay;
        float q0=lo*(1-ax),q1=lo*ax,q2=hi*(1-ax),q3=hi*ax;
        i[0].l+=q0;i[1].l+=q1;i[w].l+=q2;i[w+1].l+=q3;
        if constexpr (blade) {
            i[0].blade+=q0; i[1].blade+=q1;i[w].blade+=q2;i[w+1].blade+=q3;
            i[0].my+=q0*ay;i[1].my+=q1*ay;
            i[w].my+=q2*(ay-1);i[w+1].my+=q3*(ay-1);
        }
    }
    void skin(const Motion& m,float intro) {
        for(int i:art.active) {
            auto q=m.eval(art.knots[i],intro);
            knots[i]={screen(q.pos),q.light};
        }
        for(const auto& t:art.tiles) {
            auto* n=&knots[t.id];
            auto A=n[0],B=n[1],C=n[art.stride],D=n[art.stride+1];
            V u=B.pos-A.pos,v=C.pos-A.pos,uv=D.pos-C.pos-u;
            // Correct splat density by the deformed patch's Jacobian.
            float area=fabsf(u.x*v.y-u.y*v.x)/(step*step);
            float gain=mix(flux,area,.86f);
            bool blade=art.knots[t.id].p.x<288 && art.knots[t.id].p.y>396;
            for (auto g:t.points) {
                V z=A.pos+u*g.u+(v+uv*g.u)*g.v;
                float light=mix(mix(A.light,B.light,g.u),mix(C.light,D.light,g.u),g.v);
                float mass=gain*g.tone*light;
                if(blade) deposit<true>(z,mass);
                else deposit<false>(z,mass);
            }
        }
    }
    void scrap(const Scrap& f,V to,float roll,float scale,float brightness) {
        float c=cosf(roll)*scale,s=sinf(roll)*scale;
        for(auto& p:f.dust) deposit<false>(screen(to+p.first.turn(c,s)),p.second*flux*brightness*scale);
    }
    void debris(const Motion& m,float intro) {
        float reveal=sm(2.4f,6.f,intro);
        if(art.loose.empty() || reveal<=0) return;
        Rand r{47653};
        // The small flecks already painted in the JPEG drift on different eddies.
        for(auto& a:art.loose) {
            float f=3+int(r()*5);
            float t=f*m.a+tau*r();
            float phase=r()*tau;
            V pos=a.center+V{15*sinf(t),23*cosf(t+.36f)+11*sinf(2*m.a+phase)};
            scrap(a,pos,.98f*sinf(t+.65f),1.03f,reveal*(.61f+.28f*sinf(t-.6f)));
        }
        // Extra falling feathers are instances of the source's own feather
        // fragments. Launch position and velocity follow the wing at release.
        for(int i=0;i<16;i++) {
            float t=wrap(m.a/tau+i*.618034f)*float(loopSeconds);
            float duration=6.4f+r()*5.f;
            int id=2+int(r()*(feathers-2));
            auto& f=art.loose[int(r()*min(5,(int)art.loose.size()))];
            float phase=tau*r(),sz=.88f+.62f*r();
            if(t>duration) continue;
            float p=t/duration;
            Motion release(m.a*loopSeconds/tau-t);
            V base=release.eval(Binding(vanes[id].tip),7).pos;
            V pos=base+V{t*(11+3*cosf(phase))+21*(sinf(t*1.26f+phase)-sinf(phase)),
                7*t+13*(t-.62f*(1-expf(-t/.62f)))+8*(cosf(phase)-cosf(t*1.41f+phase))};
            scrap(f,pos,phase+.67f*t+.82f*sinf(t*1.43f),sz,
                .99f*reveal*sm(.0f,.12f,p)*sm(1,.53f,p)*(.82f+.18f*cosf(phase+t*3.5f)));
        }
    }

    // Small light sources are distributed over the cells they cross. This
    // avoids the single-frame sparkle of nearest-cell particle rasterization.
    void spark(V p,float power,bool hot=false) {
        if (power<=.11f) return;
        V q=screen(p);
        int X=int(floorf(q.x)),Y=int(floorf(q.y));
        if (X<0 || X>=w-1 || Y<0 || Y>=h-1) return;
        for(int y=Y;y<=Y+1;y++) for(int x=X;x<=X+1;x++) {
            float l=power*(1-fabsf(q.x-x))*(1-fabsf(q.y-y));
            if(l<.089f) continue;
            char c=l<.22f?'.':l<.43f?'\'':l<.71f?'+':hot?'*':'o';
            Cell a=paint(c,.97f*sqrtf(l));
            auto& b=front[y*w+x];
            if(a.tone>b.tone) b=a;
        }
    }
    void sparks(const Motion& m,float intro) {
        if(intro<5.9f) {
            const float fraction=min(1.f,.16f+flux*7.4f);
            for(const auto& s:art.seeds) {
                if(s.seed>fraction) continue;
                float t=intro-s.delay;
                float appear=sm(-s.rate-.78f,-s.rate+.22f,t)*sm(.62f,.02f,t)*sm(0,.83f,intro);
                if(appear<.02f) continue;
                float u=sat((.32f-t)/(s.rate+.72f));
                float r=s.spread*powf(u,1.9f);
                float a=s.phase+u*1.82f+.13f*intro;
                // Curl inward around the actual destination. Slow at contact.
                V center=s.to+m.drift;
                if(t>-.4f)center=mix(center,m.eval(art.knots[art.knot(s.to)],7).pos + (s.to-art.knots[art.knot(s.to)].p),sm(-.4f,.12f,t));
                V p=center+V{cosf(a),.67f*sinf(a)}*r;
                float glow=appear*(.50f+.35f*sinf(s.phase*7.1f)+.84f*sq(1-u));
                spark(p,glow,true);
            }
        }
        float arrive=sm(1.4f,4.4f,intro);
        Rand rnd{73861};
        for(int i=0;i<132;i++) {
            int cycle=3+int(5*rnd());
            float t=wrap(cycle*m.a/tau+rnd()),seed=tau*rnd();
            float glow=(.32f+1.16f*sq(rnd()))*arrive*sm(0,.17f,t)*sm(1,.45f,t);
            float travel=80+190*rnd();
            if(i<78) {
                // Soft points suspended in the surrounding dark.
                V start{(rnd()-.5f)*min(1240.f,w/sx)+366,60+670*rnd()};
                V p=start+V{56*t+11*sinf(5*t+seed),-t*travel*.55f};
                spark(p,glow*(.53f+.34f*sinf(seed+11*t)));
            } else {
                const auto& s=art.seeds[int(rnd()*art.seeds.size())];
                V base=s.to+m.drift;
                V p=base+V{t*travel+13*(sinf(11*t+seed)-sinf(seed)),t*91*cosf(seed)+12*(sinf(8*t+seed)-sinf(seed))};
                spark(p,glow*(.84f+.16f*sinf(26*t+seed)),true);
            }
        }
    }

    void gleam(const Motion& m,float intro) {
        float x=m.glint;
        if(x<77 || x>290)return;
        // Follow the intensity-weighted centreline of the photographed blade.
        float y=424+(287-x)*.425f;
        auto q=m.eval(Binding({x,y}),intro);
        V tip=screen(q.pos);
        int col=std::clamp(int(tip.x+.5f),0,w-1);
        float light=0,center=0;
        for(int j=max(0,int(tip.y)-4);j<=min(h-1,int(tip.y)+4);j++) {
            auto s=ink[w*j+col];
            light+=s.blade;center+=j*s.blade+s.my;
        }
        if(light<.06f)return;
        tip.y=center/light;
        float gain=sm(77,109,x)*sm(290,261,x)*sm(.12f,.72f,q.light);
        int D=max(3,int(17*sx));
        for(int j=max(0,int(tip.y)-D);j<=min(h-1,int(tip.y)+D);j++)
            for(int i=max(0,col-D);i<=min(w-1,col+D);i++) {
                float u=fabsf(i-tip.x),v=fabsf(j-tip.y);
                float star=gain*(gauss(u/.75f)*gauss(v/(.43f*D))
                                 +.56f*gauss(v/.56f)*gauss(u/(.78f*D)));
                if(star<.07f)continue;
                auto& old=front[j*w+i];
                char c=star>.90f?'@':star>.63f?'*':star>.34f?'+':v>u?':':'-';
                Cell g=paint(c,sqrtf(star));
                if(g.tone>=old.tone)old=g;
            }
    }
    void scatter() {
        // Separable low-resolution PSF for a subtle penumbra, also printed
        // exclusively as ASCII. No changes to the background colour.
        std::fill(bloom.begin(),bloom.end(),0.f);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++) {
            float a=ink[y*w+x].l;
            if (a>.01f) bloom[(1+y/2)*bw+1+x/4]+=a*.125f;
        }
        float radius=std::clamp(sy*10.f,1.0f,6.0f);
        int K=int(ceilf(2.65f*radius));
        float weights[18],sum=0;
        for(int j=0;j<=K;j++) {weights[j]=gauss(.707f*j/radius);sum+=(j==0?1:2)*weights[j];}
        for(int j=0;j<=K;j++)weights[j]/=sum;
        std::fill(tmp.begin(),tmp.end(),0.f);
        for(int y=1;y<bh-1;y++) for(int x=1;x<bw-1;x++) {
            int at=y*bw+x;
            float a=bloom[at];
            if(a<=0) continue;
            for(int dx=max(-x,-K);dx<=min(bw-1-x,K);dx++)tmp[at+dx]+=a*weights[abs(dx)];
        }
        std::fill(bloom.begin(),bloom.end(),0.f);
        for(int y=1;y<bh-1;y++) for(int x=0;x<bw;x++) {
            int at=y*bw+x;
            float a=tmp[at];
            if(a<=0) continue;
            for(int dy=max(-y,-K);dy<=min(bh-1-y,K);dy++)bloom[at+dy*bw]+=a*weights[abs(dy)];
        }
    }
    void type() {
        float faint=max(.019f,.045f*min(1.f,sy*7));
        for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
            int i=y*w+x;
            float l=ink[i].l;
            float tx=x*.25f+.625f,ty=y*.5f+.75f;
            int j=(int)tx,k=(int)ty;
            auto b=bloom.data()+k*bw+j;
            float a=mix(mix(b[0],b[1],tx-j),mix(b[bw],b[bw+1],tx-j),ty-k);
            if(l<faint && a<.029f) {front[i]={};continue;}
            if (ink[i].blade>0 && ink[i].blade>.62f*l) {
                float z=ink[i].my/ink[i].blade;
                float scale=max(.067f,sy*3.64f);
                float t=l/scale;
                if(t<.088f) {front[i]={};continue;}
                char ch=z>.22f?'_':z<-.38f?'\'':z<-.16f?'-':'=';
                if(t>.87f)ch=z>.21f?'_':z<-.21f?'~':'+';
                if(t>1.32f)ch=t>1.75f?'#':'*';
                front[i]=paint(ch,min(1.f,.12f+sqrtf(t)*.91f));
                continue;
            }
            if(l<faint) {
                char c=a<.09f?'.':a<.19f?'\'':':';
                front[i]=paint(c,.035f+.50f*sqrtf(a));
                continue;
            }
            auto L=[&](int d){return ink[std::clamp(i+d,0,w*h-1)].l;};
            float dx=L(1)-L(-1),dy=L(w)-L(-w);
            float local=(L(1)+L(-1)+L(w)+L(-w))*.25f;
            float edge=l-local;
            // Preserve slim hair and tattered cloth at low row counts.
            float lifted=l+max(-.11f,edge)*.64f*sm(.08f,.65f,l)
                         +max(0.f,edge)*.46f*sm(.54f,.13f,l);
            lifted+=.076f*min(1.f,a*2)*sm(.34f,.85f,l);
            float e=max(.012f,lifted);
            char g;
            float value;
            if(e<.33f) {
                float t=sm(faint,.34f,e);
                g=e<.085f?'.':e<.145f?':':e<.21f?';':'+';
                if (e>.115f && fabsf(dx)+fabsf(dy)>.34f) {
                    if(fabsf(dx)<.18f*fabsf(dy))g=dy>0?'_':'~';
                    else if(fabsf(dy)<.22f*fabsf(dx))g='|';
                    else g=dx*dy>0?'/':'\\';
                }
                value=.20f+.54f*sqrtf(t)+min(.09f,a*.25f);
            } else {
                // Letterforms follow the gradient and the illumination. No
                // frame-index noise: a stationary sample is a stationary glyph.
                int index=int(std::clamp((e-.33f)*14.4f,0.f,10.f));
                const char* ramp=dx*dy>0?"i/txXS8B#M@":"i\\nkZA8W#M@";
                g=ramp[index];
                if(index<3 && fabsf(dx)>.53f)g=dx>0?'(' : ')';
                if(index<2 && fabsf(dy)>.38f)g=dx*dy>0?'/':'\\';
                value=min(1.f,.36f+.68f*e);
            }
            front[i]=paint(g,value);
        }
    }
    void draw(double time,bool open=true) {
        float intro=open && time<6 ? (float)time:7.f;
        Motion m(fmod(time,loopSeconds));
        std::fill(ink.begin(),ink.end(),Ink{});
        skin(m,intro);
        debris(m,intro);
        scatter();
        type();
        gleam(m,intro);
        sparks(m,intro);
    }
};
