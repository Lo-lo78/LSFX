// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
namespace lsfx {
// Audio-thread-only recovery of short MIDI messages when the engine swap lock
// is temporarily unavailable. Timestamp groups retain their setup ordering.
// A lost audio block cannot be restored; replay at the next block's start.
// No allocation, no blocking, bounded storage. Unsupported system messages
// and overflow request the caller's existing safety panic instead.
struct DeferredMidi {
    struct Event { std::uint8_t data[3]{}; int numBytes=0; bool newGroup=false; };
    static constexpr std::size_t capacity=1024;
    std::array<Event,capacity> events{};
    std::size_t used=0;
    void clear() noexcept {used=0;}
    std::size_t size() const noexcept {return used;}
    bool push(const std::uint8_t* data,int bytes,bool first) noexcept {
        if(bytes<=0||data[0]>=0xf8)return true;
        if(data[0]<0x80||data[0]>=0xf0||bytes<2||bytes>3||used>=capacity)return false;
        auto& e=events[used++];e.numBytes=bytes;e.newGroup=first||used==1;
        for(int i=0;i<bytes;++i)e.data[i]=data[i];
        return true;
    }
    template<class Priority,class Handler> void replay(Priority priority,Handler handle) {
        for(std::size_t first=0;first<used;) {
            auto end=first+1;while(end<used&&!events[end].newGroup)++end;
            if(end==first+1)handle(events[first]);
            else for(int pass=0;pass<5;++pass)
                for(auto i=first;i<end;++i)if(priority(events[i])==pass)handle(events[i]);
            first=end;
        }
        clear();
    }
};
}
