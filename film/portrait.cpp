// Turn the camera for a portrait crop, then fit every pose in the shot.
#include "../src/art.hpp"

int main() {
    constexpr double rate=86., beginning=1.04;
    constexpr int frames=720;
    constexpr float angle=-18.f;
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    Plate img;
    bool loaded=img.open();
    CoUninitialize();
    if(!loaded)return 2;
    Art art(img);
    Canvas c(art);
    c.size(216,192,.5f);
    c.ca=cosf(angle*tau/360);
    c.sa=sinf(angle*tau/360);
    float lo=1e6,hi=-1e6,top=1e6,bottom=-1e6;
    c.ox=0;c.oy=0;c.sx=1;c.sy=1;
    for(int frame=0;frame<frames;frame++){
        Motion m(beginning+frame/rate);
        for(int i:art.active)c.knots[i]=m.eval(art.knots[i],7);
        for(auto& t:art.tiles) {
            auto* knots=c.knots.data()+t.id;
            V A=knots[0].pos,B=knots[1].pos,C=knots[art.stride].pos,D=knots[art.stride+1].pos;
            for(auto z:t.points){
                V p=c.screen(mix(mix(A,B,z.u),mix(C,D,z.u),z.v));
                lo=min(lo,p.x);hi=max(hi,p.x);
                top=min(top,p.y);bottom=max(bottom,p.y);
            }
        }
    }
    // One constant scale keeps the framing still even as the feathers move.
    float scale=min(990.f/(hi-lo),1590.f/(bottom-top));
    c.sx=scale/5;c.sy=scale/10;c.flux=c.sx*c.sy;
    c.ox=(c.w-1-(lo+hi)*c.sx)*.5f;
    c.oy=(c.h-1-(top+bottom)*c.sy)*.5f-3.f;
    FILE* f=fopen("build/portrait.bin","wb");
    if(!f)return 3;
    for(int i=0;i<frames;i++) {
        c.draw(beginning+i/rate);
        if(fwrite(c.front.data(),2,c.front.size(),f)!=c.front.size()){
            fclose(f);
            return 4;
        }
    }
    return fclose(f);
}
