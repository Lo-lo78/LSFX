#pragma once
/* LSFX voice LP, shared by the private FluidSynth and sfizz builds.
   C-compatible POD: FluidSynth allocates its voice structures from C. */
typedef struct { int mode; double rate, cutoff, resonance, ccCutoff, ccRes, cutoffScale; } lsfx_voice_lp_config;
typedef struct { double b,a1,a2; } lsfx_voice_lp_coeff;
typedef struct { double z1,z2; } lsfx_voice_lp_cell;
typedef struct {
    int mode; double hz,q,rate; lsfx_voice_lp_coeff current,target;
    lsfx_voice_lp_cell cells[2][2];
} lsfx_voice_lp_state;
#ifdef __cplusplus
#include <cmath>
namespace lsfx_voice_lp {
inline double clamp(double x,double lo,double hi) noexcept {return x<lo?lo:(x>hi?hi:x);}
inline double cents(double x) noexcept {return std::exp2(clamp(x,-24000.,24000.)/1200.);}
inline double ccNormalized(int v) noexcept {return v<0||v>127?0.:(v-64)/(v<64?64.:63.);}
// LJuno-116 0.99.69: raw control -1..1, step .01, base 40 Hz.
// Keep the instrument's original filter base and modulation: at +1 the
// multiplier is unity. The unfiltered SFZ path uses the LJuno reference maximum.
inline double referenceMaximum(double rate) noexcept {return rate*.45<18000.?rate*.45:18000.;}
inline double baseFrequency(double rate,double control,int mode) noexcept {
    const double base=40.*std::pow(referenceMaximum(rate)/40.,clamp(control,-1.,1.));
    return mode==2 && base<20.?20.:base;
}
inline double legacyCutoffControl(double hz) noexcept {
    return clamp(std::log(clamp(hz,20.,20000.)/40.)/std::log(450.),-1.,1.);
}
inline void configureCutoff(lsfx_voice_lp_config& c,int mode,double rate,double control) noexcept {
    if(mode && (c.mode!=mode || c.rate!=rate || c.cutoff!=control || c.cutoffScale<=0.))
        c.cutoffScale=control>=1.?1.:baseFrequency(rate,control,mode)/referenceMaximum(rate);
    c.mode=mode;c.rate=rate;c.cutoff=control;
}
inline double cutoff(const lsfx_voice_lp_config& c,double nativeHz,bool mapped) noexcept {
    return nativeHz*c.cutoffScale*(mapped?1.:c.ccCutoff);
}
inline double resonance(const lsfx_voice_lp_config& c,double nativeQ,bool mapped) noexcept {
    double r=clamp(c.resonance*.01+(mapped?0.:c.ccRes),0.,1.);
    return clamp(.5+11.5*r*r+clamp(nativeQ-.70710678,0.,11.5),.5,12.);
}
inline void target(lsfx_voice_lp_state& s,int mode,double rate,double hz,double q) noexcept {
    if(mode!=s.mode){s={};s.mode=mode;}
    if(!mode)return;
    // LJuno limits the coefficient frequency to 45% of Nyquist.
    hz=clamp(hz,20.,rate*.225>20.0001?rate*.225:20.0001); q=clamp(q,.5,12.);
    if(hz==s.hz&&q==s.q&&rate==s.rate)return;
    const double w=6.283185307179586*hz/rate, co=std::cos(w), a=std::sin(w)/(2*q), inv=1/(1+a);
    s.target={(1-co)*.5*inv,-2*co*inv,(1-a)*inv};
    if(s.rate==0)s.current=s.target;
    s.hz=hz;s.q=q;s.rate=rate;
}
template<class T> inline void process(lsfx_voice_lp_state& s,T* l,T* r,unsigned n) noexcept {
    if(!s.mode||!n)return;
    const auto t=s.target, start=s.current;
    const bool ramp=t.b!=start.b||t.a1!=start.a1||t.a2!=start.a2;
    const lsfx_voice_lp_coeff step={(t.b-start.b)/n,(t.a1-start.a1)/n,(t.a2-start.a2)/n};
    for(int stage=0;stage<s.mode;++stage) for(int ch=0;ch<(r?2:1);++ch){
        auto& z=s.cells[stage][ch]; double z1=z.z1,z2=z.z2; auto c=start; T* p=ch?r:l;
        if(ramp) for(unsigned i=0;i<n;++i){c.b+=step.b;c.a1+=step.a1;c.a2+=step.a2; const double x=p[i],y=c.b*x+z1;z1=2*c.b*x-c.a1*y+z2;z2=c.b*x-c.a2*y;p[i]=T(y);}
        else for(unsigned i=0;i<n;++i){const double x=p[i],y=t.b*x+z1;z1=2*t.b*x-t.a1*y+z2;z2=t.b*x-t.a2*y;p[i]=T(y);}
        z.z1=std::isfinite(z1)&&std::abs(z1)>1e-20?z1:0.;z.z2=std::isfinite(z2)&&std::abs(z2)>1e-20?z2:0.;
    }
    s.current=t;
}
}
#endif
