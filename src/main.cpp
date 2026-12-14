#include "terminal.hpp"

struct Options {
    int w=480,h=120,frames=0;
    double fps=60,limit=0,start=0;
    float aspect=0;
    const char *dump=nullptr,*log=nullptr;
    bool opening=true;
    bool parse(int n,char** argv) {
        for(int i=1;i<n;i++) {
            string k=argv[i];
            if(k=="--skip-intro")opening=false;
            else if(i+1==n)return false;
            else if(k=="--aspect")aspect=(float)atof(argv[++i]);
            else if(k=="--fps")fps=atof(argv[++i]);
            else if(k=="--seconds")limit=atof(argv[++i]);
            else if(k=="--start")start=atof(argv[++i]);
            else if(k=="--stats")log=argv[++i];
            else if(k=="--frames")frames=atoi(argv[++i]);
            else if(k=="--width")w=atoi(argv[++i]);
            else if(k=="--height")h=atoi(argv[++i]);
            else if(k=="--dump")dump=argv[++i];
            else return false;
        }
        return (aspect==0 || (aspect>=.2f && aspect<=1.2f)) && fps>=1 && fps<=240 &&
          start>=0 && start<1e7 && limit>=0 && w>=4 && h>=3 && (long long)w*h<=6000000 &&
          frames>=0 && (!dump || frames>0);
    }
};
struct Stats {
    double compute=0,write=0;
    unsigned long long bytes=0,edits=0;
    int n=0,resizes=0;
    vector<float> costs;
    void update(Diff& d,double cpu,double io) {
        n++;compute+=cpu;write+=io;bytes+=d.buffer.size();edits+=d.changed;
        if(costs.size()<60000)costs.push_back(float((cpu+io)*1000));
    }
    void report(FILE* f,Canvas& canvas,double elapsed) {
        if(!f||!n)return;
        std::sort(costs.begin(),costs.end());
        fprintf(f,"grid %dx%d | cell ratio %.4f | %d resizes | %d frames in %.4f s | %.2f fps\n"
            "compute %.3f ms | VT write %.3f ms | p95 total work %.3f ms | %.1f changes/frame | %.1f bytes/frame\n",
            canvas.w,canvas.h,canvas.aspect,resizes,n,elapsed,n/elapsed,compute*1e3/n,
            write*1e3/n,costs[(size_t)(.95*costs.size())],edits/double(n),bytes/double(n));
        fflush(f);
    }
};
int run(const Art& art,const Options& opt) {
    Canvas c(art);
    Diff d;Stats stats;
    if(opt.frames>0) {
        FILE* stream=opt.dump?fopen(opt.dump,"wb"):nullptr;
        if(opt.dump && !stream)return 3;
        c.size(opt.w,opt.h,opt.aspect?opt.aspect:.5f);
        auto t0=Clock::now();
        for(int i=0;i<opt.frames;i++) {
            auto begin=Clock::now();
            c.draw(opt.start+i/opt.fps,opt.opening);
            d.frame(c);
            stats.update(d,seconds(begin),0);
            if(stream && fwrite(d.old.data(),2,d.old.size(),stream)!=d.old.size()){fclose(stream);return 4;}
        }
        if(stream)fclose(stream);
        stats.report(stderr,c,seconds(t0));
        return 0;
    }
    SetProcessDPIAware();
    Terminal term;
    if(!term.ready){fprintf(stderr,"Run Seraph in an interactive Windows terminal.\n");return 2;}
    float aspect=opt.aspect?opt.aspect:term.aspect();
    bool paused=false,replay=false,opening=opt.opening;
    double elapsed=opt.start,deadline=0;
    auto start=Clock::now(),last=start;
    while(!quitting) {
        term.keys(paused,replay);
        if(quitting)break;
        auto stamp=Clock::now();
        if(!paused)elapsed+=std::chrono::duration<double>(stamp-last).count();
        last=stamp;
        if(replay) {elapsed=0;opening=true;replay=false;}
        int w,h;
        if(!term.dimensions(w,h)) {
            if(opt.limit && seconds(start)>=opt.limit)break;
            term.wait(.08);continue;
        }
        if(w!=c.w || h!=c.h) {
            if(c.w)stats.resizes++;
            if(!opt.aspect)aspect=term.fit(w,h,aspect);
            c.size(w,h,aspect);
        } else if(paused) {
            if(opt.limit && seconds(start)>=opt.limit)break;
            term.wait(.035);continue;
        }
        c.draw(elapsed,opening);
        d.frame(c);
        double cpu=seconds(stamp);
        term.write(d.buffer);
        if(opt.log)stats.update(d,cpu,seconds(stamp)-cpu);
        double now=seconds(start);
        if(opt.limit && now>=opt.limit)break;
        deadline+=1.0/opt.fps;
        if(deadline<now-1.0/opt.fps)deadline=now;
        term.wait(deadline-now);
    }
    if(opt.log) {
        FILE* f=fopen(opt.log,"wt");
        if(f){stats.report(f,c,seconds(start));fclose(f);}
    }
    return 0;
}
int main(int argc,char** argv) {
    Options opt;
    if(!opt.parse(argc,argv)) {
        fprintf(stderr,"Seraph.exe [--skip-intro] [--fps 60] [--aspect 0.5] [--seconds N] [--start N] [--stats file]\n"
                "Offline: --frames N [--width W --height H] [--dump cells.bin]\n");return 1;
    }
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    Plate im;
    if(!im.open()) {
        fprintf(stderr,"Cannot read the supplied 736 x 736 art\\original.jpg next to Seraph.exe.\n");
        CoUninitialize();return 1;
    }
    Art art(im);
    CoUninitialize();
    return run(art,opt);
}
