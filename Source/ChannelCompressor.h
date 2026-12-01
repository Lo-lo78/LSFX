#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

namespace lsfx {
// Stereo-linked, 1176-inspired digital parallel compressor. Parameter ranges
// and RMS detector/envelope model follow LJuno-116 0.99.67. No fixed gain or
// legacy attenuation in this new path. Mix zero is a bit-transparent bypass.
enum CompParam { compThreshold, compRatio, compAttack, compRelease, compMakeup, compMix, compCount };
struct CompSpec { const char* key; const char* name; float lo,hi,step,initial; const char* unit; };
inline constexpr CompSpec compSpecs[] = {
    {"threshold","Compressor threshold",-60,0,0.1f,-11," dB"},
    {"ratio","Compressor ratio",0,3,1,0,""},
    {"attack","Compressor attack",20,2000,10,1000," us"},
    {"release","Compressor release",20,2000,1,250," ms"},
    {"makeup","Compressor gain",-36,36,0.1f,7," dB"},
    {"mix","Compressor mix",0,100,0.1f,0," %"}
};
inline constexpr const char* compRatioNames[]={"4:1","8:1","12:1","20:1"};
using CompValues=std::array<float,compCount>;
// IEEE single precision tables with linear interpolation. Constructed before
// rendering (static storage); portable fallback on non-IEEE targets.
struct CompMath {
    static constexpr int size=256;
    std::array<float,size+1> log2table{},exp2table{};
    CompMath() noexcept {
        for(int i=0;i<=size;++i) {
            log2table[i]=std::log2(1.0f+float(i)/size);
            exp2table[i]=std::exp2(float(i)/size);
        }
    }
    float log2(float x) const noexcept {
        if constexpr(sizeof(float)==sizeof(uint32_t)&&std::numeric_limits<float>::is_iec559) {
            uint32_t bits;std::memcpy(&bits,&x,sizeof(bits));
            const int exponent=int((bits>>23)&255)-127;
            const uint32_t mantissa=bits&0x7fffff;
            const unsigned i=mantissa>>15;
            const float f=float(mantissa&0x7fff)*(1.0f/32768.0f);
            return float(exponent)+log2table[i]+(log2table[i+1]-log2table[i])*f;
        } else return std::log2(x);
    }
    float exp2(float x) const noexcept {
        if constexpr(sizeof(float)==sizeof(uint32_t)&&std::numeric_limits<float>::is_iec559) {
            // Valid compressor range is within [-30, 6]; fallback for other inputs.
            if(x<=-126||x>=127)return std::exp2(x);
            int exponent=int(x);if(float(exponent)>x)--exponent;
            const float position=(x-float(exponent))*size;
            const int i=(std::min)(size-1,int(position));
            const float f=position-float(i);
            const uint32_t bits=uint32_t(exponent+127)<<23;float scale;
            std::memcpy(&scale,&bits,sizeof(scale));
            return scale*(exp2table[i]+(exp2table[i+1]-exp2table[i])*f);
        } else return std::exp2(x);
    }
};
inline const CompMath compMath;
struct ChannelCompressor {
    double rate=44100;
    float average=0, over=0, rms=0, attack=1, release=1, ratio=0.75f, threshold=-11, makeup=7, mix=0;
    float thresholdPower=0.0794328f,makeupGain=2.23872f,makeupExponent=7*0.1660964047443681f;
    CompValues last{};
    bool configured=false;
    void prepare(double sr) noexcept {
        rate=(std::max)(1.0,sr); rms=float(std::exp(-1.0/(rate*.01))); configured=false; reset();
    }
    void reset() noexcept { average=over=0; }
    void disable() noexcept {if(mix>0){mix=0;configured=false;reset();}}
    inline float sampleGain(float peak) noexcept {
        const float limited=(std::min)(peak,1000.0f), squared=limited*limited;
        average=squared+rms*(average-squared);
        if(average<1e-18f)average=0;
        // Below threshold, the detector target is exactly zero; no logarithm.
        const float target=average>thresholdPower?(std::max)(0.0f,3.010299956639812f*compMath.log2(average)-threshold):0.0f;
        over+=(target-over)*(target>over?attack:release);
        if(over<1e-12f)over=0;
        const float wet=over==0?makeupGain:compMath.exp2(makeupExponent-over*ratio*0.1660964047443681f);
        return 1.0f+mix*(wet-1.0f);
    }
    void configure(CompValues p) noexcept {
        for(int i=0;i<compCount;++i) {
            const auto& s=compSpecs[i];
            p[i]=std::isfinite(p[i])?std::clamp(p[i],s.lo,s.hi):s.initial;
        }
        if(configured&&p==last) return;
        last=p; configured=true;
        if(p[compMix]==0||mix==0) reset();
        constexpr float ratios[]={4,8,12,20};
        ratio=1.0f-1.0f/ratios[int(std::lround(p[compRatio]))];
        attack=float(-std::expm1(-1.0/(rate*p[compAttack]*.000001)));
        release=float(-std::expm1(-1.0/(rate*p[compRelease]*.001)));
        threshold=p[compThreshold]; makeup=p[compMakeup]; mix=p[compMix]*.01f;
        thresholdPower=std::pow(10.0f,threshold*.1f);
        makeupExponent=makeup*0.1660964047443681f;
        makeupGain=std::exp(makeup*0.1151292546497023f);
    }
    // One detector for the sum of all outputs of the original MIDI channel;
    // apply the same gain to each stereo pair, preserving independent routing.
    void processSplit(float* const* left,float* const* right,int pairs,int n) noexcept {
        if(mix<=0||pairs<=0)return;
        if(pairs==1){process(left[0],right[0],n);return;}
        if(average==0&&over==0) {
            bool silent=true;
            for(int p=0;p<pairs&&silent;++p) for(int i=0;i<n;++i) if(left[p][i]!=0||right[p][i]!=0){silent=false;break;}
            if(silent)return;
        }
        for(int i=0;i<n;++i) {
            float l=0,r=0;
            for(int p=0;p<pairs;++p) {
                auto& a=left[p][i];auto& b=right[p][i];
                if(!std::isfinite(a))a=0;if(!std::isfinite(b))b=0;
                l+=a;r+=b;
            }
            const float scale=sampleGain((std::max)(std::abs(l),std::abs(r)));
            for(int p=0;p<pairs;++p){left[p][i]*=scale;right[p][i]*=scale;}
        }
    }
    void process(float* l,float* r,int n) noexcept {
        if(mix<=0) return;
        if(average==0&&over==0) {
            int i=0;while(i<n&&l[i]==0&&r[i]==0)++i;
            if(i==n)return;
        }
        for(int i=0;i<n;++i) {
            const float a=std::isfinite(l[i])?l[i]:0.0f, b=std::isfinite(r[i])?r[i]:0.0f;
            const float scale=sampleGain((std::max)(std::abs(a),std::abs(b)));
            l[i]=a*scale; r[i]=b*scale;
        }
    }
};
}
