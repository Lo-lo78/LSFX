#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace lsfx {
// LJuno-116 0.99.69 SynthEngine::makeLowPass and lowPassSlope topology:
// RBJ low-pass, Q = 0.5 + 11.5 * resonance^2; two identical sections for 24 dB.
// LSFX adaptation: post-voice stereo channel filter with absolute Hz, double
// precision transposed direct form II and independently routed stereo states.
// Native sampler filters remain in the instrument, including its modulation.
enum SynthFilterParam { synthFilterType, synthFilterCutoff, synthFilterResonance, synthFilterHpCutoff, synthFilterHpResonance, synthFilterCount };
struct SynthFilterSpec { const char* key; const char* name; float lo,hi,step,initial; const char* unit; };
inline constexpr SynthFilterSpec synthFilterSpecs[] = {
    {"type","Filter type",0,2,1,0,""},
    {"cutoff","LJuno filter cutoff",20,20000,1,18000," Hz"},
    {"resonance","LJuno filter resonance",0,100,1,0," %"},
    {"hpCutoff","LJuno HP cutoff",0,100,1,0," %"},
    {"hpResonance","LJuno HP resonance",0,100,1,0," %"}
};
inline constexpr const char* synthFilterNames[]={"Native (original)","LJuno low pass 12 dB/oct", "LJuno low pass 24 dB/oct"};
struct SynthFilterCoefficients {
    double b0=1,b1=0,b2=0,a1=0,a2=0;
    static SynthFilterCoefficients design(double rate,double hz,double resonance,bool highPass=false) noexcept {
        constexpr double pi=3.14159265358979323846;
        const double w=2*pi*std::clamp(hz,1.0,rate*.45)/rate;
        const double r=std::clamp(resonance*.01,0.0,1.0), q=.5+(highPass?7.5:11.5)*r*r;
        const double c=std::cos(w),alpha=std::sin(w)/(2*q), inv=1/(1+alpha);
        const double b=(1+(highPass?c:-c))*.5*inv;
        return {b,highPass?-2*b:2*b,b,-2*c*inv,(1-alpha)*inv};
    }
};
template<int Pairs,bool HighPass=false> class ChannelFilterSection {
    struct State {double l1=0,l2=0,r1=0,r2=0;};
    struct Pair { std::array<State,HighPass?1:2> stages{}; uint64_t generation=0; };
    std::array<Pair,Pairs> states{};
    SynthFilterCoefficients coeff{};
    double rate=44100;
    float hz=-1,res=-1;
    uint64_t generation=1;
    int mode=0;
public:
    void prepare(double sr) noexcept {rate=std::max(100.0,sr);mode=0;hz=res=-1;reset();}
    void reset() noexcept {++generation;}
    void resetPair(int pair) noexcept {states[pair].generation=0;}
    bool active() const noexcept {return mode!=0;}
    void disable() noexcept {if(mode){mode=0;reset();}}
    void configure(int type,float cutoff,float resonance) noexcept {
        if(type<=0){disable();return;}
        type=std::min(type,HighPass?1:2);
        if(mode!=type){mode=type;reset();}
        if(hz!=cutoff||res!=resonance){hz=cutoff;res=resonance;coeff=SynthFilterCoefficients::design(rate,hz,res,HighPass);}
    }
    void process(int pair,float* l,float* r,int n) noexcept {
        if(!mode||n<=0)return;
        auto& p=states[pair];
        if(p.generation!=generation){p.stages={};p.generation=generation;}
        bool tail=false;
        for(int s=0;s<mode;++s){const auto& z=p.stages[s];if(z.l1||z.l2||z.r1||z.r2){tail=true;break;}}
        if(!tail){int i=0;while(i<n&&l[i]==0&&r[i]==0)++i;if(i==n)return;}
        const auto c=coeff;
        for(int s=0;s<mode;++s){
            auto& z=p.stages[s];double l1=z.l1,l2=z.l2,r1=z.r1,r2=z.r2;
            for(int i=0;i<n;++i){
                const double x=l[i],y=r[i];const double a=c.b0*x+l1,b=c.b0*y+r1;
                l1=c.b1*x-c.a1*a+l2;l2=c.b2*x-c.a2*a;
                r1=c.b1*y-c.a1*b+r2;r2=c.b2*y-c.a2*b;
                l[i]=float(a);r[i]=float(b);
            }
            const auto clean=[](double v){return std::isfinite(v)&&std::abs(v)>1e-20?v:0.0;};
            z={clean(l1),clean(l2),clean(r1),clean(r2)};
        }
    }
};
// LJuno global HP: one resonant section; logarithmic cutoff (20–6000 Hz),
// Q=.5+7.5*r^2. Zero cutoff disables it, even with resonance above zero.
// Independent states ensure toggling HP cannot reset a running LP or vice versa.
template<int Pairs> class ChannelSynthFilter {
    ChannelFilterSection<Pairs> low;
    ChannelFilterSection<Pairs,true> high;
    double rate=44100;
    float hpControl=-1, hpHz=20;
public:
    void prepare(double sr) noexcept {rate=std::max(100.0,sr);hpControl=-1;low.prepare(sr);high.prepare(sr);}
    void reset() noexcept {low.reset();high.reset();}
    void resetPair(int pair) noexcept {low.resetPair(pair);high.resetPair(pair);}
    bool active() const noexcept {return low.active()||high.active();}
    void disable() noexcept {low.disable();high.disable();}
    void configure(int type,float cutoff,float resonance,float hpCutoff=0,float hpResonance=0) noexcept {
        low.configure(type,cutoff,resonance);
        if(hpCutoff<=0){high.disable();return;}
        if(hpControl!=hpCutoff){
            hpControl=hpCutoff;
            const double maximum=std::min(6000.0,rate*.45);
            hpHz=float(std::min(20*std::pow(maximum/20,std::clamp(double(hpCutoff)*.01,0.0,1.0)),rate*.225));
        }
        high.configure(1,hpHz,hpResonance);
    }
    void process(int pair,float* l,float* r,int n) noexcept {
        if(low.active())low.process(pair,l,r,n);
        if(high.active())high.process(pair,l,r,n);
    }
};
}
