#pragma once
// Experimental GigaSampler v1/v2 PCM importer. Non-velocity performance
// dimensions are deliberately fixed to their default position, not layered.
#include "InstrumentSourceImport.h"
namespace lsfx::instrument {
class GigReader {
    std::ifstream in; U64 size=0;
    struct Node {std::string id; U64 pos=0,n=0;};
    Bytes read(U64 p,size_t n){require(p<=size&&n<=size-p,"Truncated GIG");Bytes b(n);in.clear();in.seekg(std::streamoff(p));if(n)in.read(reinterpret_cast<char*>(b.data()),std::streamsize(n));require(bool(in),"Cannot read GIG");return b;}
    std::vector<Node> children(Node a){std::vector<Node> out;for(U64 p=a.pos;p<a.pos+a.n;){require(a.pos+a.n-p>=8,"Truncated GIG chunk");auto h=read(p,8);U64 n=u32(h,4);require(n+(n&1)<=a.pos+a.n-p-8,"Invalid GIG chunk length");auto id=sf2export::Source::str(h,0);if(id=="LIST"){require(n>=4,"Invalid GIG list");out.push_back({sf2export::Source::str(read(p+8,4),0),p+12,n-4});}else out.push_back({id,p+8,n});p+=8+n+(n&1);}return out;}
    Node find(Node p,const std::string& id,bool needed=true){for(auto x:children(p))if(x.id==id)return x;if(needed)throw std::runtime_error("Missing GIG chunk: "+id);return {};}
    Bytes readMetadata(Node n,size_t min=0){require(n.n>=min&&n.n<=1048576,"Invalid GIG metadata length");return read(n.pos,size_t(n.n));}
    std::string name(Node n,std::string fallback){auto i=find(n,"INFO",false);if(i.n){auto b=readMetadata(find(i,"INAM",false));std::string s;for(auto c:b){if(!c)break;s+=char(c);}s=asciiName(s);if(!s.empty())return s.substr(0,256);}return fallback;}
    Node instruments; std::map<size_t,Sample> cache;
    std::map<size_t,Node> waveOffsets;
    bool partialFrame=false;
    std::vector<uint32_t> offsets;
    // GIG 16-bit EWAV uses independently coded channels and 2048-frame blocks.
    // Format reference: libgig (Christian Schoenebeck), gig.cpp, GPL-2.0-or-later.
    // https://github.com/svn2github/linuxsampler/blob/master/linuxsampler/trunk/libgig/libgig/src/gig.cpp
    static void decodeEwav16(const Bytes& src,int channels,Blob& wav){
        size_t pos=0;
        while(pos<src.size()){
            require(src.size()-pos>=size_t(channels),"Truncated GIG compression flags");
            unsigned width[2]={},value[2]={},slope[2]={};size_t stride=0;
            for(int c=0;c<channels;++c){unsigned mode=src[pos++];require(mode<=1,"Unsupported GIG 16-bit compression mode");width[c]=2-mode;stride+=width[c];}
            for(int c=0;c<channels;++c)if(width[c]==1){require(src.size()-pos>=4,"Truncated GIG predictor");value[c]=u16(src,pos);slope[c]=u16(src,pos+2);pos+=4;}
            const size_t remaining=src.size()-pos;
            const size_t frames=std::min<size_t>(2048,remaining/stride);
            require(frames>0&&(remaining>=2048*stride||remaining%stride==0),"Invalid GIG compressed final frame");
            require(frames*size_t(channels)*2<=maxSampleBytes-wav.size(),"Decoded GIG sample too large");
            for(size_t i=0;i<frames;++i)for(int c=0;c<channels;++c){
                unsigned word;
                if(width[c]==2){word=u16(src,pos);pos+=2;}
                else {const int delta=src[pos]<128?int(src[pos]):int(src[pos])-256;++pos;slope[c]=(slope[c]-unsigned(delta))&65535u;value[c]=(value[c]-slope[c])&65535u;word=value[c];}
                add16(wav,uint16_t(word));
            }
        }
    }
    const Sample& sample(size_t id){
        auto it=cache.find(id);if(it!=cache.end())return it->second;
        require(id<offsets.size(),"Invalid GIG wave reference");auto w=waveOffsets.at(offsets[id]);auto f=readMetadata(find(w,"fmt "),16);auto d=find(w,"data");auto ew=find(w,"ewav",false);
        int ch=u16(f,2),bits=u16(f,14),rate=int(u32(f,4));
        require(u16(f,0)==1&&(ch==1||ch==2)&&(bits==16||bits==24)&&rate>=400&&rate<=384000,"GIG requires mono/stereo PCM16 or PCM24");
        int align=ch*(bits/8);require(u16(f,12)==align&&d.n>0&&d.n+45<=maxSampleBytes,"Invalid GIG PCM size");
        auto b=std::make_shared<Blob>();tag(*b,"RIFF");add32(*b,0);tag(*b,"WAVE");tag(*b,"fmt ");add32(*b,16);append(*b,slice(f,0,16));tag(*b,"data");add32(*b,0);
        if(ew.n){require(bits==16,"Compressed 24-bit GIG is not yet supported");auto meta=readMetadata(ew,4);require(u32(meta,0)==1||u32(meta,0)==2||u32(meta,0)==3,"Unsupported GIG compression version");auto compressed=read(d.pos,size_t(d.n));b->reserve(size_t(std::min<U64>(maxSampleBytes,d.n*2+44)));decodeEwav16(compressed,ch,*b);}
        else {if(d.n%align)partialFrame=true;d.n-=d.n%align;b->reserve(size_t(d.n+45));for(U64 pos=0;pos<d.n;){auto n=size_t(std::min<U64>(1048576,d.n-pos));append(*b,read(d.pos+pos,n));pos+=n;}}
        const size_t pcm=b->size()-44;require(pcm>0&&pcm%align==0&&pcm+45<=maxSampleBytes,"Invalid decoded GIG PCM size");if(pcm&1)b->push_back(0);
        for(unsigned j=0;j<4;++j){(*b)[4+j]=uint8_t((b->size()-8)>>(8*j));(*b)[40+j]=uint8_t(pcm>>(8*j));}
        int root=60;auto sm=readMetadata(find(w,"smpl",false));if(sm.size()>=16&&u32(sm,12)<=127)root=int(u32(sm,12));
        return cache.emplace(id,Sample{name(w,"Wave "+std::to_string(id)),"wav",b,fingerprint(*b),root,int(pcm/align)}).first->second;
    }
    Address address(Node n){auto h=readMetadata(find(n,"insh"),12);auto bank=u32(h,4),pr=u32(h,8);require(pr<=127,"Invalid GIG program");int b=(bank&0x80000000u)?128:int(bank&127);return {b,int(pr)};}
    void wsmp(SourceImport& out,Zone& z,Node n){auto b=readMetadata(n,20);auto header=u32(b,0);require(header>=20&&header<=b.size(),"Invalid GIG wsmp");z.root=bounded(out,u16(b,4),0,127);z.pitch=bounded(out,signed16(u16(b,6)),-4800,4800);if(u32(b,16)){require(b.size()-header>=16,"Truncated GIG loop");auto start=u32(b,header+8),len=u32(b,header+12);if(len>=2&&U64(start)+len<=U64(out.project.samples.at(z.sample).frames)){z.loopMode=1;z.loopStart=int(start);z.loopEnd=int(U64(start)+len-1);}else out.warnings.insert("Invalid GIG loop omitted");}}
    // GIG EG1 articulation: signed exponential seconds, sustain in permille.
    // Layout reference: libgig gig.cpp DimensionRegion (3ewa).
    static int egMillis(const Bytes& b,size_t offset){
        const auto raw=u32(b,offset);
        const double exponent=raw<=0x7fffffffu?double(raw):double(raw)-4294967296.0;
        return sfzexport::clampRound(1000.0*std::pow(1.000000008813822,exponent),0,100000);
    }
    void amplitudeEnvelope(SourceImport& out,Zone& z,Node articulation){
        auto n=find(articulation,"3ewa",false);
        if(!n.n){out.warnings.insert("Missing GIG EG1; fallback envelope used");return;}
        auto b=readMetadata(n,44);
        z.ampAttack=egMillis(b,28);
        z.ampDecay=egMillis(b,32);
        z.ampSustain=sfzexport::clampRound(u16(b,38)/10.0,0,100);
        z.ampRelease=egMillis(b,40);
        if(b.size()>=88){
            // SF2 has only one decay stage. When the first stage stays at full
            // amplitude and decay2 is finite, map that decay to zero sustain.
            if(u32(b,80)!=0x7fffffffu){
                if(z.ampSustain==100 && z.ampDecay==0){z.ampDecay=egMillis(b,80);z.ampSustain=0;}
                else if(z.ampSustain!=0)out.warnings.insert("GIG EG1 second decay approximated by SF2 single decay");
            }
            if(u16(b,86))out.warnings.insert("GIG EG1 preattack not supported by SF2");
        }
    }
    SourceImport program(Node n){SourceImport out;auto& p=out.project;p.name=name(n,"GIG instrument");p.format=Format::sf2;out.warnings.insert("Experimental GIG: filters, gain curves and modulation use editor defaults; non-velocity dimensions use default positions");std::map<size_t,int> ids;
        for(auto r:children(find(n,"lrgn"))){if(r.id!="rgn "&&r.id!="rgn2")continue;auto h=readMetadata(find(r,"rgnh"),12);auto link=readMetadata(find(r,"3lnk",false));auto regions=find(r,"3prg",false);std::vector<Node> arts;if(regions.n)for(auto x:children(regions))if(x.id=="3ewl")arts.push_back(x);
            auto add=[&](size_t id,int lo,int hi,Node settings,Node articulation){auto it=ids.find(id);if(it==ids.end()){int ix=int(p.samples.size());p.samples.push_back(sample(id));it=ids.emplace(id,ix).first;}Zone z;z.sample=it->second;z.low=u16(h,0);z.high=u16(h,2);z.lowVel=std::max(1,lo);z.highVel=hi;z.root=p.samples[z.sample].root;z.ampRelease=150;require(z.low<=z.high&&z.high<=127&&z.lowVel<=z.highVel,"Invalid GIG zone range");if(settings.n)wsmp(out,z,settings);if(articulation.n)amplitudeEnvelope(out,z,articulation);fitImportedZone(out,z);p.zones.push_back(z);};
            if(link.empty()){auto l=readMetadata(find(r,"wlnk"),12);add(u32(l,8),u16(h,4),u16(h,6),find(r,"wsmp",false),r);continue;}
            require(link.size()==172,"TEST1 supports only the 32-entry GIG dimension table (GIG 1/2)");const size_t slots=5;const size_t base=4+slots*8;const auto count=u32(link,0);require(count>0&&count<=((link.size()-base)/4)&&arts.size()>=count,"Invalid GIG dimensions");unsigned shift=0,velShift=0,velBits=0,velZones=1;int stereoShift=-1;
            for(size_t i=0;i<slots;++i){auto at=4+8*i;unsigned type=link[at],bits=link[at+1];if(!type)continue;require(bits>0&&bits<=8&&shift+bits<=8,"Invalid GIG dimension bits");if(type==0x82){velShift=shift;velBits=bits;velZones=1u<<bits;}else if(type==0x80){require(bits==1,"Unsupported GIG stereo dimension");stereoShift=int(shift);}else out.warnings.insert("GIG controller, release or other performance dimension fixed to its first zone");shift+=bits;}
            require((1u<<shift)==count,"Invalid GIG dimension count");std::vector<int> limits;bool custom=false;
            if(velBits){for(unsigned v=0;v<velZones;++v){auto a=readMetadata(find(arts[v<<velShift],"3ewa",false));int hi=a.size()>124?a[124]:0;limits.push_back(hi);}custom=!limits.empty()&&limits.front()!=0;if(custom){int prev=-1;for(int hi:limits){if(hi<prev||hi>127){custom=false;break;}prev=hi;}if(limits.back()!=127)custom=false;if(!custom)out.warnings.insert("Invalid custom GIG velocity boundaries: uniform splits used");}}
            for(unsigned v=0;v<velZones;++v){unsigned ix=velBits?v<<velShift:0;require(ix<count,"Invalid GIG velocity index");auto id=u32(link,base+4*ix);if(id==0xffffffffu){out.warnings.insert("Unassigned GIG dimension zone omitted");continue;}if(stereoShift>=0){auto right=ix|(1u<<stereoShift);require(right<count&&u32(link,base+4*right)==id,"Separate GIG stereo wave references not supported in TEST1");}int lo=custom?(v?limits[v-1]+1:0):int(v*128/velZones),hi=custom?limits[v]:int((v+1)*128/velZones)-1;if(hi>=std::max(1,lo))add(id,lo,hi,find(arts[ix],"wsmp",false),arts[ix]);}
        }if(partialFrame)out.warnings.insert("Incomplete trailing PCM frame discarded");p.validate(true);return out;}
public:
    explicit GigReader(const Path& path):in(path,std::ios::binary){require(bool(in),"Cannot open GIG");in.seekg(0,std::ios::end);auto end=in.tellg();require(end>=12,"Invalid GIG header");size=U64(end);auto h=read(0,12);require(sf2export::Source::str(h,0)=="RIFF"&&sf2export::Source::str(h,8)=="DLS ","Not a GIG RIFF/DLS file");U64 limit=8+U64(u32(h,4));require(limit>=12&&limit<=size,"Truncated GIG RIFF");Node root{"DLS ",12,limit-12};instruments=find(root,"lins");auto pool=find(root,"wvpl");auto pt=readMetadata(find(root,"ptbl"),8);auto start=u32(pt,0),count=u32(pt,4);require(start>=8&&start<=pt.size()&&count<=(pt.size()-start)/4,"Invalid GIG wave table");for(size_t i=0;i<count;++i)offsets.push_back(u32(pt,start+4*i));for(auto w:children(pool))if(w.id=="wave")waveOffsets.emplace(size_t(w.pos-12-pool.pos),w);}
    std::map<Address,std::string> catalog(){std::map<Address,std::string> out;for(auto n:children(instruments))if(n.id=="ins ")require(out.emplace(address(n),name(n,"GIG instrument")).second,"Duplicate GIG program");return out;}
    SourceImport one(Address a){for(auto n:children(instruments))if(n.id=="ins "&&address(n)==a)return program(n);throw std::runtime_error("GIG program not found");}
    LibraryImport all(){Library p;std::set<std::string> w;for(auto n:children(instruments))if(n.id=="ins "){auto r=program(n);w.insert(r.warnings.begin(),r.warnings.end());require(p.emplace(address(n),std::move(r.project)).second,"Duplicate GIG program");}require(!p.empty(),"No GIG programs");auto first=p.begin()->second;return {std::move(first),std::move(p),std::move(w)};}
};
inline LibraryImport importGigLibrary(const Path& p){return GigReader(p).all();}
}
