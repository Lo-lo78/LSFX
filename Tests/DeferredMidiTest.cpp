#include "../Source/DeferredMidi.h"
#include <cassert>
#include <vector>
#include <iostream>
int main() {
    lsfx::DeferredMidi q;
    const uint8_t on[]={0x90,60,100}, off[]={0x80,60,0}, bank[]={0xb0,0,1}, program[]={0xc0,5}, clock[]={0xf8}, sysex[]={0xf0,0x7e,0xf7};
    assert(q.push(on,3,true));assert(q.push(program,2,false));assert(q.push(bank,3,false));
    assert(q.push(clock,1,true));assert(q.push(off,3,true));
    std::vector<int> order;
    q.replay([](const auto& m){return m.data[0]==0xb0?1:m.data[0]==0xc0?2:4;},[&](const auto& m){order.push_back(m.data[0]);});
    assert((order==std::vector<int>{0xb0,0xc0,0x90,0x80}));assert(q.size()==0);
    // Preserve group order across missed callbacks, regardless of timestamp.
    assert(q.push(on,3,true));assert(q.push(off,3,true));assert(q.push(bank,3,false));
    order.clear();q.replay([](const auto& m){return m.data[0]==0xb0?1:4;},[&](const auto& m){order.push_back(m.data[0]);});
    assert((order==std::vector<int>{0x90,0xb0,0x80}));
    assert(!q.push(sysex,3,true));assert(q.size()==0);
    for(size_t i=0;i<q.capacity;++i)assert(q.push(on,3,true));
    assert(!q.push(on,3,true));q.clear();assert(q.size()==0);
    std::cout<<"PASS: bounded deferred MIDI, timestamp ordering, realtime skip and overflow fallback\n";
}
