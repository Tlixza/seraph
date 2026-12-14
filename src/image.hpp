#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincodec.h>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>
#include <algorithm>
#include <array>
#include <numeric>
#include <utility>
using std::vector;
using std::string;
using std::min;
using std::max;
using u8 = uint8_t;

// Decode the included JPEG at its native size. No conversion step or cached frames.
constexpr int S = 736;
struct Plate {
    vector<u8> luma;
    vector<int> label;
    vector<vector<int>> parts;
    int mainID = 0;
    template<class T> struct Com {
        T* p = nullptr;
        ~Com(){if (p) p->Release();}
        T* operator->() const {return p;}
    };
    bool open() {
        wchar_t path[32768];
        if(!GetModuleFileNameW(nullptr,path,32768)) return false;
        std::wstring file(path);
        file.resize(file.find_last_of(L"\\/")+1);
        file+=L"art\\original.jpg";
        Com<IWICImagingFactory> wic;
        Com<IWICBitmapDecoder> dec;
        Com<IWICBitmapFrameDecode> frame;
        Com<IWICFormatConverter> conv;
        UINT w=0,h=0;
        luma.resize(S*S);
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                  IID_IWICImagingFactory, (void**)&wic.p))
            || FAILED(wic->CreateDecoderFromFilename(file.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&dec.p))
            || FAILED(dec->GetFrame(0,&frame.p)) || FAILED(frame->GetSize(&w,&h)) || w!=S || h!=S
            || FAILED(wic->CreateFormatConverter(&conv.p))
            || FAILED(conv->Initialize(frame.p,GUID_WICPixelFormat8bppGray,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))
            || FAILED(conv->CopyPixels(nullptr,S,S*S,luma.data()))) return false;
        // Separate the existing floating fragments from the character. Small JPEG
        // ringing and the baked black haze should never become floating text.
        label.assign(S*S,0);
        parts.emplace_back();
        for(int i=S;i<S*(S-1);++i) if (!label[i] && luma[i]>=64) {
            int id=(int)parts.size();
            parts.emplace_back(1,i);
            auto& q = parts.back();
            label[i]=id;
            for(size_t n=0;n<q.size();n++) {
                for(int j:{-S-1,-S,-S+1,-1,1,S-1,S,S+1}) {
                    int k=q[n]+j;
                    if(k>=0 && k<S*S && !label[k] && luma[k]>=64) {
                        label[k]=id;
                        q.push_back(k);
                    }
                }
            }
            if (q.size()>parts[mainID].size()) mainID=id;
        }
        return parts[mainID].size()>30000;
    }
    float at(int x,int y)const{return luma[y*S+x]*(1.f/255);}
};

constexpr float tau=6.28318530718f;
inline float sat(float x){return min(1.f,max(0.f,x));}
inline float mix(float a,float b,float t){return a+(b-a)*t;}
inline float sm(float a,float b,float x){float t=sat((x-a)/(b-a));return t*t*(3-2*t);}
inline float sq(float x){return x*x;}
inline float gauss(float x){return expf(-x*x);}
struct V {
    float x=0,y=0;
    V operator+(V b) const { return {x+b.x,y+b.y}; }
    V operator-(V b) const { return {x-b.x,y-b.y}; }
    V operator*(float q) const {return {x*q,y*q};}
    V turn(float c,float s) const {return {x*c-y*s,y*c+x*s};}
    float dot(V b) const {return x*b.x+y*b.y;}
    float len() const {return sqrtf(dot(*this));}
};
inline V mix(V p,V q,float f){return p+(q-p)*f;}
struct Rand {
    uint32_t seed;
    float operator()() {
        seed ^= seed << 13;seed ^= seed >> 17;seed ^= seed << 5;
        return (seed>>8)*(1.f/16777216);
    }
};
inline float wrap(float phase){return phase-floorf(phase);}
inline float ease(float t){return t*t*(3-2*t);}

