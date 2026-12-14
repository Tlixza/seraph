#pragma once
#include "art.hpp"
#include <charconv>
#include <chrono>

struct Diff {
    vector<Cell> old;
    string buffer;
    string palette[levels];
    int h=0,w=0;
    int color=-1;
    size_t changed=0;
    Diff() {
        for(int t=1;t<levels;t++) {
            string s=std::to_string(grey(t));
            palette[t]="\x1b[38;2;"+s+";"+s+";"+s+"m";
        }
        buffer.reserve(65536);
    }
    void number(int n) {
        char t[16];
        buffer.append(t,std::to_chars(t,t+16,n).ptr);
    }
    void jump(int r,int c) {
        buffer+="\x1b[";number(r+1);buffer+=';';number(c+1);buffer+='H';
    }
    void glyph(Cell c){
        if(c.tone && c.tone!=color){buffer+=palette[c.tone];color=c.tone;}
        buffer+=c.ch;
    }
    void frame(Canvas& canvas) {
        changed=0;
        auto& cells=canvas.front;
        buffer.clear();
        buffer+="\x1b[?2026h";
        if(w!=canvas.w || h!=canvas.h) {
            buffer+="\x1b[0;48;2;0;0;0m\x1b[2J\x1b[H";
            color=-1;
            w=canvas.w;h=canvas.h;
            old.assign(w*h,Cell{});
        }
        for(int row=0;row<h;row++) {
            int end=(row+1)*w,x=-100;
            for(int i=row*w;i<end;i++) {
                Cell c=cells[i];
                if (c==old[i])continue;
                changed++;
                if(i!=x) {
                    // Bridge short unchanged gaps only when it saves bytes.
                    bool bridge=i-x<=5;
                    if(bridge)for(int j=x;j<i;j++)
                        if(cells[j].tone && cells[j].tone!=color) {bridge=false;break;}
                    if(bridge)for(int j=x;j<i;j++)glyph(cells[j]);
                    else jump(row,i-row*w);
                }
                glyph(c);x=i+1;
            }
        }
        old.swap(cells);
        if(changed || buffer.size()>8) buffer+="\x1b[H\x1b[?2026l";
        else buffer.clear();
    }
};
using Clock=std::chrono::steady_clock;
inline double seconds(Clock::time_point t) {return std::chrono::duration<double>(Clock::now()-t).count();}
inline volatile LONG quitting=0;
inline BOOL WINAPI stopConsole(DWORD ev) {
    if(ev==CTRL_C_EVENT || ev==CTRL_BREAK_EVENT) { InterlockedExchange(&quitting,1);return TRUE; }
    return FALSE;
}
struct Terminal {
    HANDLE in=GetStdHandle(STD_INPUT_HANDLE),out=GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE timer=nullptr;
    DWORD om=0,im=0;
    bool ready=false;
    Terminal() {
        if(!GetConsoleMode(in,&im)||!GetConsoleMode(out,&om)) return;
        if(!SetConsoleMode(out,om|ENABLE_PROCESSED_OUTPUT|ENABLE_VIRTUAL_TERMINAL_PROCESSING))return;
        SetConsoleCtrlHandler(stopConsole,TRUE);
        SetConsoleMode(in,(im|ENABLE_EXTENDED_FLAGS|ENABLE_WINDOW_INPUT|ENABLE_PROCESSED_INPUT)&
                   ~(ENABLE_QUICK_EDIT_MODE|ENABLE_ECHO_INPUT|ENABLE_LINE_INPUT|ENABLE_VIRTUAL_TERMINAL_INPUT));
        ready=true;
        timer=CreateWaitableTimerExW(nullptr,nullptr,0x2,TIMER_ALL_ACCESS);
        if(!timer)timer=CreateWaitableTimerW(nullptr,FALSE,nullptr);
        write("\x1b[?1049h\x1b[?25l\x1b[?7l");
    }
    ~Terminal(){
        if(!ready)return;
        write("\x1b[?2026l\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l");
        if(timer)CloseHandle(timer);
        SetConsoleMode(in,im);SetConsoleMode(out,om);
        SetConsoleCtrlHandler(stopConsole,FALSE);
    }
    void wait(double s) {
        if(s<=0)return;
        LARGE_INTEGER t;t.QuadPart=-max(1LL,(long long)(s*10000000));
        if(timer && SetWaitableTimer(timer,&t,0,nullptr,nullptr,FALSE))WaitForSingleObject(timer,INFINITE);
        else Sleep((DWORD)(1000*s));
    }
    void write(const string& s) {
        size_t n=0;
        while(n<s.size()){
            DWORD done=0;
            if(!WriteFile(out,s.data()+n,(DWORD)(s.size()-n),&done,nullptr)||!done){quitting=1;break;}
            n+=done;
        }
    }
    // Infer physical cell dimensions from a padding-free full screen. Keep
    // that calibration when a smaller window no longer fills the monitor.
    struct Grid {int cols,rows;float ratio;};
    static BOOL CALLBACK screen(HMONITOR,HDC,LPRECT r,LPARAM data) {
        auto& m=*reinterpret_cast<Grid*>(data);
        int W=r->right-r->left,H=r->bottom-r->top;
        int x=W/m.cols,y=H/m.rows;
        if(x>1 && y>2 && x<=40 && y<=80 && W/x==m.cols && H/y==m.rows &&
           x>=.32f*y && x<=.85f*y) {
            m.ratio=float(x)/y;return FALSE;
        }
        return TRUE;
    }
    float fit(int w,int h,float previous) {
        Grid g{w,h,previous};
        EnumDisplayMonitors(nullptr,nullptr,screen,(LPARAM)&g);
        return g.ratio;
    }
    float aspect() {
        // A ConPTY font query describes the hidden console host, not the
        // terminal frontend. Use a calibrated ratio or the native console font.
        if(GetEnvironmentVariableW(L"WT_SESSION",nullptr,0))return .5f;
        CONSOLE_FONT_INFOEX f{}; f.cbSize=sizeof f;
        if(GetCurrentConsoleFontEx(out,FALSE,&f) && f.dwFontSize.Y>0 && f.dwFontSize.X>0)
            return std::clamp(float(f.dwFontSize.X)/f.dwFontSize.Y,.25f,1.f);
        return .5f;
    }
    bool dimensions(int& width,int& height) {
        CONSOLE_SCREEN_BUFFER_INFO b;
        if(!GetConsoleScreenBufferInfo(out,&b)){quitting=1;return false;}
        width=b.srWindow.Right-b.srWindow.Left+1;
        height=b.srWindow.Bottom-b.srWindow.Top+1;
        return width>=4 && height>=3 && (long long)width*height<=6000000;
    }
    void keys(bool& pause,bool& replay) {
        INPUT_RECORD events[64];
        DWORD count=0;
        while(GetNumberOfConsoleInputEvents(in,&count) && count) {
            if(!ReadConsoleInputW(in,events,min(count,64ul),&count))break;
            for(DWORD i=0;i<count;i++) {
                auto& k=events[i].Event.KeyEvent;
                if(events[i].EventType!=KEY_EVENT || !k.bKeyDown)continue;
                switch(k.wVirtualKeyCode) {
                    case VK_ESCAPE: case 'Q': quitting=1;break;
                    case VK_SPACE: pause=!pause;break;
                    case 'R': replay=true;pause=false;break;
                }
            }
        }
    }
};
