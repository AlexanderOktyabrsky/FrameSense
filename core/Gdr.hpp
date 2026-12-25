#pragma once
#include "Playback.hpp"
#include <algorithm>
#include <bit>
#include <stdexcept>
namespace fsrec {
struct Part {int tick; float dt; int edge;};
struct Macro {
    double rate{};
    unsigned level{};
    std::string name;
    Clip clip;
    std::vector<Part> schedule;
    unsigned collapsed=0;
    bool closed=false;
};
struct Reader {
    std::string_view data;
    unsigned byte(){if(data.empty())throw std::runtime_error("Truncated replay");unsigned char b=data[0];data.remove_prefix(1);return b;}
    unsigned number(){
        unsigned n=0;
        for(int i=0;i<=28;i+=7){auto b=byte();if(i==28 && b>15)break;n|=(b&127)<<i;if(b<128)return n;}
        throw std::runtime_error("Invalid GDR integer");
    }
    std::string_view take(unsigned n){if(n>data.size())throw std::runtime_error("Missing GDR data");auto v=data.substr(0,n);data.remove_prefix(n);return v;}
    std::string_view field(){return take(number());}
};
inline double physicsFrame(uint64_t f,double rate){return double(f)*240.0/rate;}
inline Macro parseGdr(std::string_view bytes){
    Reader r{bytes}; Macro m;
    if(r.take(3)!="GDR" || r.number()!=2 || !r.field().empty())throw std::runtime_error("Expected standard GDR2");
    r.field();r.field();r.take(4);r.number();
    uint64_t bits=0;for(int i=0;i<8;i++)bits=(bits<<8)|r.byte();
    m.rate=std::bit_cast<double>(bits);
    if(!std::isfinite(m.rate)||m.rate<1||m.rate>100000)throw std::runtime_error("Invalid replay FPS");
    r.number();r.number();r.byte();
    if(r.byte())throw std::runtime_error("Platformer not supported");
    if(r.field()!="MEGA")throw std::runtime_error("Expected Mega Hack GDR2");
    r.number();m.level=r.number();m.name=std::string(r.field());
    if(m.name.size()>256)throw std::runtime_error("Invalid level name");
    r.field();if(r.number())throw std::runtime_error("Replay contains deaths");
    unsigned n=r.number(),split=r.number();
    if(!n||n>250000||split>n)throw std::runtime_error("Invalid input count");
    struct Raw{uint64_t frame;bool down;int track;};
    std::vector<Raw> inputs;uint64_t frame=0;
    for(unsigned i=0;i<n;++i){
        if(i==split)frame=0;
        auto v=r.number();frame+=v>>1;
        if(physicsFrame(frame,m.rate)>240*7200)throw std::runtime_error("Replay exceeds two hours");
        inputs.push_back({frame,bool(v&1),i>=split});
    }
    if(!r.data.empty())throw std::runtime_error("Unknown GDR2 extension");
    std::stable_sort(inputs.begin(),inputs.end(),[](auto a,auto b){return a.frame<b.frame;});
    bool held[2]={};int prev=-1;float phase=0;
    auto finishStep=[&](){if(prev>0 && phase<0.25f)m.schedule.push_back({2*prev,0.25f-phase,-1});phase=0;};
    for(auto e:inputs){
        bool before=held[0]||held[1];held[e.track]=e.down;
        bool after=held[0]||held[1];if(before==after)continue;
        double exact=physicsFrame(e.frame,m.rate);
        int step=std::max(1,int(std::floor(exact)));
        float offset=exact<1?0.f:float((exact-step)*0.25);
        if(step==prev)++m.collapsed;else finishStep();
        if(offset>phase){
            m.schedule.push_back({step*2,offset-phase,-1});
            m.schedule.push_back({step*2,0,-2});
        }
        phase=offset;prev=step;
        m.schedule.push_back({step*2,0,after?1:0});
        m.clip.edges.push_back({step*2,after,false});
    }
    finishStep();    if(prev<0)throw std::runtime_error("No jump inputs");
    if(held[0]||held[1]){m.closed=true;m.schedule.push_back({2*(prev+1),0,0});m.schedule.push_back({2*(prev+1),0.25f,-1});m.clip.edges.push_back({2*(prev+1),false,false});}
    m.clip.last=m.clip.edges.back().tick;m.clip.issue.clear();
    return m;
}
inline Macro readGdr(std::filesystem::path const& path){
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    auto size=in.tellg();if(size<=0||size>8388608)throw std::runtime_error("Unreadable file or over 8 MB");
    std::string bytes(size_t(size),'\0');if(!in.seekg(0).read(bytes.data(),size))throw std::runtime_error("Read failed");
    return parseGdr(bytes);
}
}

