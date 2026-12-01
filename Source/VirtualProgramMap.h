#pragma once
#include <map>
#include <vector>
#include <utility>
#include <algorithm>
#include <cstddef>
namespace lsfx {
constexpr int programCount=128;
constexpr int melodicBankCount=128;
constexpr int percussionBank=melodicBankCount;
constexpr int maxBank=16383;
constexpr int address(int bank,int program) noexcept {return bank*programCount+program;}
constexpr bool validAddress(int bank,int program) noexcept {
    return bank>=0&&bank<=maxBank&&program>=0&&program<programCount;
}
// Quick bank navigation skips empty banks. Retain the current program number
// when mapped in the destination bank; otherwise choose its first program.
template<class Presets> int adjacentMappedBank(const Presets& presets,int current,int delta) {
    if(delta!=1&&delta!=-1) return -1;
    const int bank=current/programCount, program=current%programCount;
    int nextBank=-1, firstProgram=programCount; bool sameProgram=false;
    for(const auto& p:presets) {
        if((delta>0&&p.bank<=bank)||(delta<0&&p.bank>=bank)) continue;
        if(nextBank<0||(delta>0?p.bank<nextBank:p.bank>nextBank)) {
            nextBank=p.bank;firstProgram=programCount;sameProgram=false;
        }
        if(p.bank==nextBank) {firstProgram=std::min(firstProgram,p.program);sameProgram=sameProgram||p.program==program;}
    }
    return nextBank<0?-1:address(nextBank,sameProgram?program:firstProgram);
}
// Alt+O SFZ batch allocation uses the standard SF2-compatible address space.
constexpr int openMapCapacity=(percussionBank+1)*programCount;
template<class Occupied> std::vector<int> freeOpenAddresses(size_t requested,Occupied occupied) {
    std::vector<int> result;result.reserve(std::min(requested,size_t(openMapCapacity)));
    for(int code=0;code<openMapCapacity&&result.size()<requested;++code)if(!occupied(code))result.push_back(code);
    return result;
}
// All sample data and source coordinates remain unchanged. Only the virtual
// address of the metadata entry is changed. Called on the loader, never RT.
template<class Preset> void assignProgram(std::map<int,Preset>& map,Preset p,int bank,int program) {
    p.bank=bank;p.program=program;map[address(bank,program)]=std::move(p);
}
template<class Preset> bool replaceBank(std::map<int,Preset>& map,const std::vector<Preset>& source,int bank,int sourceBank) {
    bool found=false;
    for(const auto& p:source) if(p.bank==sourceBank) {found=true;break;}
    if(!found) return false;
    auto it=map.lower_bound(address(bank,0));
    while(it!=map.end()&&it->first/programCount==bank) it=map.erase(it);
    for(const auto& p:source) if(p.bank==sourceBank) assignProgram(map,p,bank,p.program);
    return true;
}
// A deletion is an overlay operation: it must also hide any program in the base SF2.
template<class Map> void clearAddress(Map& map,int bank,int program) {
    if(!validAddress(bank,program<0?0:program)||program<-1) return;
    if(program>=0) {map.erase(address(bank,program)); return;}
    auto it=map.lower_bound(address(bank,0));
    while(it!=map.end()&&it->first/programCount==bank) it=map.erase(it);
}
// Trims belong to the virtual address, not the MIDI channel or source file.
// A successful replacement clears only the replaced location(s).
template<class GainMap> void eraseInstrumentGains(GainMap& gains,int bank,int program) {
    if(bank<0) return;
    if(program>=0) {gains.erase(address(bank,program)); return;}
    auto it=gains.lower_bound(address(bank,0));
    while(it!=gains.end()&&it->first/programCount==bank) it=gains.erase(it);
}
}
