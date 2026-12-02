#include "../Source/ChannelSynthFilter.h"
#include <cassert>
#include <iostream>
#include <vector>
using namespace lsfx;
static constexpr double pi=3.14159265358979323846;
static double response(double rate,int mode,double hz,double cutoff,double res,double hp=0,double hpres=0){
    ChannelSynthFilter<2> f; f.prepare(rate);f.configure(mode,float(cutoff),float(res),float(hp),float(hpres));
    constexpr int n=256;std::array<float,n> l{},r{};double sum=0,in=0;
    int blocks=int(rate*1.5/n);
    for(int b=0;b<blocks;++b){for(int i=0;i<n;++i) l[i]=r[i]=float(.01*std::sin(2*pi*hz*(b*n+i)/rate));auto original=l;f.process(0,l.data(),r.data(),n);
        if(b>blocks/2)for(int i=0;i<n;++i){assert(std::isfinite(l[i]));assert(l[i]==r[i]);sum+=double(l[i])*l[i];in+=double(original[i])*original[i];}}
    return std::sqrt(sum/in);
}
int main(){
    ChannelSynthFilter<3> f;f.prepare(48000);
    std::array<float,256> l{},r{};l[0]=.5f;r[0]=-.25f;auto left=l,right=r;f.process(0,l.data(),r.data(),int(l.size()));assert(l==left&&r==right);
    f.configure(1,1000,0);f.process(0,l.data(),r.data(),int(l.size()));assert(l!=left&&r!=right);
    for(int i=0;i<256;++i)assert(std::abs(l[i]+2*r[i])<1e-7f);
    l.fill(0);r.fill(0);f.process(1,l.data(),r.data(),256);assert(l==r&&l[0]==0);for(auto x:l)assert(x==0);
    f.resetPair(0);f.process(0,l.data(),r.data(),256);for(auto x:l)assert(x==0);
    f.configure(2,1000,0);l=left;r=right;f.process(0,l.data(),r.data(),256);assert(l!=left);
    f.disable();l=left;r=right;f.process(0,l.data(),r.data(),256);assert(l==left&&r==right);
    // HP off is bit-identical even if resonance is raised. Toggling HP must
    // not reset the running LP, and its states cannot leak to a split pair.
    f.configure(0,1000,0,0,100);assert(!f.active());l=left;r=right;f.process(0,l.data(),r.data(),256);assert(l==left&&r==right);
    f.configure(0,1000,0,80,40);assert(f.active());f.process(0,l.data(),r.data(),256);assert(l!=left);for(int i=0;i<256;++i)assert(std::abs(l[i]+2*r[i])<1e-7f);
    l.fill(0);r.fill(0);f.process(1,l.data(),r.data(),256);for(auto x:l)assert(x==0);for(auto x:r)assert(x==0);
    f.resetPair(0);f.process(0,l.data(),r.data(),256);for(auto x:l)assert(x==0);
    f.configure(0,1000,0,0,100);assert(!f.active());l=left;r=right;f.process(0,l.data(),r.data(),256);assert(l==left&&r==right);
    ChannelSynthFilter<3> reference;reference.prepare(48000);f.prepare(48000);
    f.configure(2,1000,20);reference.configure(2,1000,20);l=left;r=right;auto refL=l,refR=r;
    f.process(0,l.data(),r.data(),256);reference.process(0,refL.data(),refR.data(),256);assert(l==refL&&r==refR);
    f.configure(2,1000,20,80,0);f.configure(2,1000,20,0,0);l.fill(0);r.fill(0);refL=l;refR=r;
    f.process(0,l.data(),r.data(),256);reference.process(0,refL.data(),refR.data(),256);assert(l==refL&&r==refR);
    for(double rate:{22050.,44100.,48000.,96000.,192000.}){
        const double a=response(rate,1,1000,1000,0),b=response(rate,2,1000,1000,0);
        assert(std::abs(a-.5)<.001);assert(std::abs(b-.25)<.001);
        const double c=response(rate,1,4000,1000,0),d=response(rate,2,4000,1000,0);assert(c<.065&&d<.005);assert(std::abs(d-c*c)<.0001);
        const double e=response(rate,1,1000,1000,100),g=response(rate,2,1000,1000,100);assert(std::abs(e-12)<.02);assert(std::abs(g-144)<.2);
        const double hp=100*std::log(1000.0/20)/std::log(6000.0/20);
        assert(std::abs(response(rate,0,1000,1000,0,hp,0)-.5)<.001);
        assert(std::abs(response(rate,0,1000,1000,0,hp,100)-8)<.02);
        assert(response(rate,0,100,1000,0,hp,0)<.011);
        assert(response(rate,0,4000,1000,0,hp,0)>.93);
        const auto combined=response(rate,2,1000,1000,0,hp,0);
        assert(std::abs(combined-.125)<.001);
        for(float hpc:{1.f,50.f,100.f})for(float hpr:{0.f,100.f}){
            f.prepare(rate);f.configure(2,1000,100,hpc,hpr);l=left;r=right;
            for(int j=0;j<100;++j){f.process(0,l.data(),r.data(),256);for(float x:l)assert(std::isfinite(x));for(float x:r)assert(std::isfinite(x));l.fill(0);r.fill(0);}
        }
        for(int mode=1;mode<=2;++mode)for(float hz:{20.f,1000.f,20000.f})for(float res:{0.f,100.f}){
            f.prepare(rate);f.configure(mode,hz,res);l=left;r=right;
            for(int j=0;j<100;++j){f.process(0,l.data(),r.data(),256);for(float x:l)assert(std::isfinite(x));for(float x:r)assert(std::isfinite(x));l.fill(0);r.fill(0);}
        }
    }
    std::cout<<"PASS: native bit-exact bypass, 12/24 dB response, LJuno LP/HP resonance, HP-only and combined response, independent bypass, stereo/split independence, reset, extreme values and sample rates\n";
}
