#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace lsfx {
// Four stereo RBJ biquads, independent state for each dry stereo group.
// A flat band is not processed, and bypassed/flat channels never calculate
// coefficients or visit sample buffers. No heap allocation in the audio path.
enum EqParam { eqBypass, eqLowType, eqLowFreq, eqLowGain, eqLowQ, eqLowSlope,
    eqMid1Freq, eqMid1Gain, eqMid1Q, eqMid2Freq, eqMid2Gain, eqMid2Q,
    eqHighType, eqHighFreq, eqHighGain, eqHighQ, eqHighSlope, eqCount };
struct EqSpec { const char* key; const char* name; float lo,hi,step,initial; const char* unit; };
inline constexpr EqSpec eqSpecs[] = {
    {"bypass","EQ bypass",0,1,1,0,""},
    {"lowType","EQ low type",0,1,1,0,""},
    {"lowFreq","EQ low frequency",20,20000,1,100," Hz"},
    {"lowGain","EQ low gain",-24,24,.1f,0," dB"},
    {"lowQ","EQ low Q",.1f,18,.1f,1,""},
    {"lowSlope","EQ low shelf slope",.1f,1,.1f,1,""},
    {"mid1Freq","EQ low mid frequency",20,20000,1,500," Hz"},
    {"mid1Gain","EQ low mid gain",-24,24,.1f,0," dB"},
    {"mid1Q","EQ low mid Q",.1f,18,.1f,1,""},
    {"mid2Freq","EQ high mid frequency",20,20000,1,2500," Hz"},
    {"mid2Gain","EQ high mid gain",-24,24,.1f,0," dB"},
    {"mid2Q","EQ high mid Q",.1f,18,.1f,1,""},
    {"highType","EQ high type",0,1,1,0,""},
    {"highFreq","EQ high frequency",20,20000,1,8000," Hz"},
    {"highGain","EQ high gain",-24,24,.1f,0," dB"},
    {"highQ","EQ high Q",.1f,18,.1f,1,""},
    {"highSlope","EQ high shelf slope",.1f,1,.1f,1,""}
};
static_assert(sizeof(eqSpecs)/sizeof(eqSpecs[0])==eqCount);
inline constexpr bool eqChoice(int i) noexcept {return i==eqBypass||i==eqLowType||i==eqHighType;}
inline constexpr std::array<int,4> eqGainIndices{eqLowGain,eqMid1Gain,eqMid2Gain,eqHighGain};
using EqValues=std::array<float,eqCount>;
inline EqValues defaultEQ() noexcept {EqValues p{};for(int i=0;i<eqCount;++i)p[i]=eqSpecs[i].initial;return p;}
struct EQCoefficients {
    double b0=1,b1=0,b2=0,a1=0,a2=0;
    // type: 0 bell, 1 low shelf, 2 high shelf. S is RBJ shelf shape,
    // not a fixed dB/octave rolloff; S=1 is the steepest monotonic shelf.
    static EQCoefficients design(double rate,int type,double freq,double gain,double q,double slope) noexcept {
        constexpr double pi=3.14159265358979323846;
        const double w=2*pi*std::clamp(freq,1.0,rate*.475)/rate,c=std::cos(w),s=std::sin(w);
        const double a=std::pow(10.0,gain/40.0);
        double b0,b1,b2,a0,a1,a2;
        if(type==0) {
            const double alpha=s/(2*q);
            b0=1+alpha*a;b1=-2*c;b2=1-alpha*a;
            a0=1+alpha/a;a1=-2*c;a2=1-alpha/a;
        } else {
            const double alpha=s*.5*std::sqrt((a+1/a)*(1/slope-1)+2), t=2*std::sqrt(a)*alpha;
            if(type==1) {
                b0=a*((a+1)-(a-1)*c+t);b1=2*a*((a-1)-(a+1)*c);b2=a*((a+1)-(a-1)*c-t);
                a0=(a+1)+(a-1)*c+t;a1=-2*((a-1)+(a+1)*c);a2=(a+1)+(a-1)*c-t;
            } else {
                b0=a*((a+1)+(a-1)*c+t);b1=-2*a*((a-1)+(a+1)*c);b2=a*((a+1)+(a-1)*c-t);
                a0=(a+1)-(a-1)*c+t;a1=2*((a-1)-(a+1)*c);a2=(a+1)-(a-1)*c-t;
            }
        }
        return {b0/a0,b1/a0,b2/a0,a1/a0,a2/a0};
    }
};
// Split SF2 groups share settings but must not share filter delay memories.
// Last slot is reserved for SFZ. Generations invalidate stale memories lazily.
template<int PairCount> struct ChannelEQ {
    struct State {double l1=0,l2=0,r1=0,r2=0;uint32_t generation=0;};
    struct Band {EQCoefficients c;uint32_t generation=1;bool active=false;int type=0;};
    double rate=44100;
    std::array<Band,4> bands{};
    std::array<std::array<State,4>,PairCount> states{};
    EqValues last{};
    bool configured=false;
    unsigned mask=0;
    void prepare(double sr) noexcept {rate=(std::max)(100.0,sr);configured=false;disable();reset();}
    void reset() noexcept {for(auto& b:bands)++b.generation;}
    void resetPair(int pair) noexcept {states[pair]={};}
    void disable() noexcept {
        if(!mask) return;
        for(auto& b:bands) if(b.active){b.active=false;++b.generation;}
        mask=0;configured=false;
    }
    void configure(EqValues p) noexcept {
        for(int i=0;i<eqCount;++i) {const auto& s=eqSpecs[i];p[i]=std::isfinite(p[i])?std::clamp(p[i],s.lo,s.hi):s.initial;}
        if(p[eqBypass]>=.5f||std::all_of(eqGainIndices.begin(),eqGainIndices.end(),[&](int i){return std::abs(p[i])<.0001f;})){disable();return;}
        if(configured&&p==last)return;
        const int freqs[]={eqLowFreq,eqMid1Freq,eqMid2Freq,eqHighFreq},qs[]={eqLowQ,eqMid1Q,eqMid2Q,eqHighQ};
        const int types[]={p[eqLowType]<.5f?1:0,0,0,p[eqHighType]<.5f?2:0};
        const double slopes[]={p[eqLowSlope],1,1,p[eqHighSlope]};
        mask=0;
        for(int i=0;i<4;++i) {
            auto& b=bands[i];const auto gain=p[eqGainIndices[i]];const bool active=std::abs(gain)>=.0001f;
            if(b.active!=active||b.type!=types[i])++b.generation;
            b.active=active;b.type=types[i];
            if(active) {mask|=1u<<i;b.c=EQCoefficients::design(rate,b.type,p[freqs[i]],gain,p[qs[i]],slopes[i]);}
        }
        last=p;configured=true;
    }
    void process(int pair,float* l,float* r,int n) noexcept {
        if(!mask)return;
        bool hasMemory=false;
        for(int i=0;i<4;++i) if(mask&(1u<<i)) {
            const auto& state=states[pair][i];
            if(state.generation==bands[i].generation&&(state.l1!=0||state.l2!=0||state.r1!=0||state.r2!=0)){hasMemory=true;break;}
        }
        if(!hasMemory) {
            int i=0;while(i<n&&l[i]==0&&r[i]==0)++i;
            if(i==n)return;
        }
        for(int i=0;i<4;++i) if(mask&(1u<<i)) {
            const auto& b=bands[i];const auto c=b.c;auto& state=states[pair][i];
            if(state.generation!=b.generation){state={};state.generation=b.generation;}
            double l1=state.l1,l2=state.l2,r1=state.r1,r2=state.r2;
            for(int j=0;j<n;++j) {
                const double x=l[j],y=r[j];
                const double a=c.b0*x+l1,d=c.b0*y+r1;
                l1=c.b1*x-c.a1*a+l2;l2=c.b2*x-c.a2*a;
                r1=c.b1*y-c.a1*d+r2;r2=c.b2*y-c.a2*d;
                l[j]=float(a);r[j]=float(d);
            }
            // Avoid denormal tails and recover from nonfinite source data.
            auto clean=[](double v){return std::isfinite(v)&&std::abs(v)>1e-20?v:0.0;};
            state.l1=clean(l1);state.l2=clean(l2);state.r1=clean(r1);state.r2=clean(r2);
        }
    }
};
}
