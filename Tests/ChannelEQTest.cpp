#include "../Source/ChannelEQ.h"
#include <cassert>
#include <complex>
#include <iostream>
#include <limits>
using namespace lsfx;
static double response(EQCoefficients c,double freq,double rate) {
    const auto z=std::polar(1.0,-6.283185307179586*freq/rate);
    return 20*std::log10(std::abs((c.b0+c.b1*z+c.b2*z*z)/(1.0+c.a1*z+c.a2*z*z)));
}
int main() {
    for(double rate:{22050.,44100.,48000.,96000.,192000.}) {
        ChannelEQ<3> eq;eq.prepare(rate);
        auto p=defaultEQ();eq.configure(p);
        std::array<float,256> l{},r{},otherL{},otherR{};
        l.fill(.25f);r.fill(-.125f);auto originalL=l,originalR=r;
        eq.process(0,l.data(),r.data(),int(l.size()));
        assert(l==originalL&&r==originalR&&eq.mask==0);
        // Shelf endpoints, transition and bell peak are measured directly.
        for(double gain:{-24.,-12.,6.,24.}) {
            auto low=EQCoefficients::design(rate,1,100,gain,1,1);
            auto high=EQCoefficients::design(rate,2,2500,gain,1,1);
            auto bell=EQCoefficients::design(rate,0,500,gain,2,1);
            assert(std::abs(response(low,0,rate)-gain)<1e-5);
            assert(std::abs(response(low,rate*.5,rate))<1e-5);
            assert(std::abs(response(high,0,rate))<1e-5);
            assert(std::abs(response(high,rate*.5,rate)-gain)<1e-5);
            assert(std::abs(response(bell,500,rate)-gain)<1e-5);
            assert(std::abs(response(low,100,rate)-gain*.5)<1e-5);
        }
        p[eqLowGain]=12;p[eqHighGain]=-6;eq.configure(p);assert(eq.mask==9);
        l.fill(0);r.fill(0);l[0]=1;r[0]=.5f;
        eq.process(0,l.data(),r.data(),int(l.size()));
        assert(l[0]!=1.f);
        for(size_t i=0;i<l.size();++i)assert(std::abs(r[i]-.5f*l[i])<1e-6f);
        eq.process(1,otherL.data(),otherR.data(),int(otherL.size()));
        for(auto v:otherL)assert(v==0); // no filter tail leakage between note groups
        for(auto v:otherR)assert(v==0);
        p[eqLowType]=1;p[eqHighType]=1;p[eqMid1Gain]=4;p[eqMid2Gain]=-3;
        eq.configure(p);assert(eq.mask==15&&eq.bands[0].type==0&&eq.bands[3].type==0);
        // Full-band extreme sweeps, including frequencies above Nyquist.
        for(float f:{20.f,100.f,500.f,10000.f,20000.f})for(float g:{-24.f,24.f}) {
            for(int index:{eqLowFreq,eqMid1Freq,eqMid2Freq,eqHighFreq})p[index]=f;
            for(int index:eqGainIndices)p[index]=g;
            for(int index:{eqLowQ,eqMid1Q,eqMid2Q,eqHighQ})p[index]=18;
            p[eqLowType]=0;p[eqHighType]=0;p[eqLowSlope]=.1f;p[eqHighSlope]=1;
            eq.configure(p);
            for(int block=0;block<12;++block) {
                l.fill(0);r.fill(0);if(block==0)l[0]=r[0]=.0001f;
                eq.process(0,l.data(),r.data(),int(l.size()));
                for(size_t i=0;i<l.size();++i)assert(std::isfinite(l[i])&&std::isfinite(r[i]));
            }
        }
        p[eqBypass]=1;eq.configure(p);l=originalL;r=originalR;
        eq.process(0,l.data(),r.data(),int(l.size()));assert(l==originalL&&r==originalR&&eq.mask==0);
        p=defaultEQ();p[eqLowGain]=6;eq.configure(p);l.fill(0);r.fill(0);
        eq.process(0,l.data(),r.data(),int(l.size()));for(auto v:l)assert(v==0);
        // Reset a recycled group while retaining active coefficients.
        l[0]=1;eq.process(0,l.data(),r.data(),int(l.size()));eq.resetPair(0);
        l.fill(0);r.fill(0);eq.process(0,l.data(),r.data(),int(l.size()));for(auto v:l)assert(v==0);
        p[eqLowGain]=0;eq.configure(p);assert(eq.mask==0);
        l=originalL;r=originalR;eq.process(0,l.data(),r.data(),int(l.size()));assert(l==originalL&&r==originalR);
    }
    std::cout<<"PASS: channel EQ, exact flat/bypass, shelf/bell responses, stereo links, group isolation, range sweeps, 5 sample rates\n";
}
