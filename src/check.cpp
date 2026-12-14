// Offline regression tests. Decode the emitted ANSI back into a second grid
// and check every glyph and colour including the cells erased during motion.
#include "terminal.hpp"
#include <cassert>
#include <cstring>
#include <cstdlib>
#include <set>

struct Audit {
    vector<Cell> state;
    int color=0;
    void check(const Diff& d,bool resized) {
        int x=0,y=0,clears=0;
        bool sync=false;
        const char* p=d.buffer.c_str();
        for(;*p;++p) {
            if(*p=='\x1b') {
                assert(*++p=='[');
                ++p;
                bool privateMode=*p=='?';
                if(privateMode)++p;
                int args[8]{},n=0;
                for(;(*p>='0' && *p<='9') || *p==';';++p) {
                    if(*p==';'){++n;assert(n<8);}
                    else args[n]=10*args[n]+*p-'0';
                }
                if(privateMode) {
                    assert(args[0]==2026);
                    if(*p=='h'){assert(!sync);sync=true;}
                    else {assert(*p=='l' && sync);sync=false;}
                } else if(*p=='H') {
                    x=max(0,args[1]-1);y=max(0,args[0]-1);
                } else if(*p=='J') {
                    assert(args[0]==2);clears++;
                    state.assign(d.w*d.h,Cell{});
                } else {
                    assert(*p=='m' && sync);
                    if(args[0]==0) {
                        assert(args[1]==48 && args[2]==2 && !(args[3]+args[4]+args[5]));
                        color=0;
                    } else {
                        assert(args[0]==38 && args[1]==2 && n==4 && args[2]==args[3] && args[3]==args[4]);
                        for(color=1;color<levels && grey(color)!=args[2];color++){}
                        assert(color<levels);
                    }
                }
            } else {
                assert(sync && x<d.w && y<d.h && *p>=32 && *p<=126);
                state[y*d.w+x++]={*p,(u8)(*p==' '?0:color)};
            }
        }
        assert(!sync && x==0 && y==0 && clears==int(resized));
        assert(state==d.old);
    }
};
int main() {
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    Plate plate;
    if(!plate.open())return 1;
    CoUninitialize();
    Art a(plate);
    printf("Source mask %zu px, %zu patches, %zu debris sprites, %zu intro points.\n",
           plate.parts[plate.mainID].size(),a.tiles.size(),a.loose.size(),a.seeds.size());
    Canvas c(a);Diff d;Audit audit;
    for(auto sz:vector<std::pair<int,int>>{{80,25},{120,30},{4,3},{17,8},{96,110},{241,73},{320,88},{480,150},{768,216},{384,133}}) {
        c.size(sz.first,sz.second,sz.first==384?5.f/9.f:.5f);
        for(int f=0;f<16;f++) {
            c.draw(f*.583);
            d.frame(c);audit.check(d,f==0);
        }
        c.draw(6.125);
        auto copy=c.front;
        c.draw(54.125);
        assert(copy==c.front);
        c.draw(0,false);
        copy=c.front;
        c.draw(48);
        assert(copy==c.front);
        d.frame(c);audit.check(d,false);
        c.draw(48);d.frame(c);audit.check(d,false);
        assert(d.buffer.empty());
        printf("%d x %d frame diffs and 48 s loop pass.\n",c.w,c.h);
    }
    int minX=10000,minY=10000,maxX=0,maxY=0;
    size_t n=0,total=0,peak=0;
    vector<size_t> deltas;
    auto begin=Clock::now();
    for(int f=0;f<2881;f++) {
        c.draw(48+f/60.);
        d.frame(c);
        audit.check(d,false);
        n+=d.changed;total+=d.buffer.size();peak=max(peak,d.buffer.size());
        deltas.push_back(d.changed);
        for(auto& t:a.tiles)for(auto z:t.points) {
            auto q=&c.knots[t.id];
            V P=mix(mix(q[0].pos,q[1].pos,z.u),mix(q[a.stride].pos,q[a.stride+1].pos,z.u),z.v);
            minX=min(minX,int(P.x));minY=min(minY,int(P.y));
            maxX=max(maxX,int(ceilf(P.x)));maxY=max(maxY,int(ceilf(P.y)));
        }
    }
    printf("Entire loop verified in %.2f s. Figure bounds x %d..%d, y %d..%d. %zu cells and %zu bytes/frame, peak %zu.\n",
           seconds(begin),minX,maxX,minY,maxY,n/2881,total/2881,peak);
    printf("Frame changes across wrap %zu, %zu, %zu, %zu. Max %zu.\n",
           deltas[2879],deltas[2880],deltas[1],deltas[2],*std::max_element(deltas.begin(),deltas.end()));
    assert(minX>0 && minY>0 && maxX<c.w-1 && maxY<c.h-1);
    return 0;
}
