#pragma once
#include "Scan.hpp"
#include <sstream>
#include <charconv>
namespace fsrec {
namespace disk=std::filesystem;
inline std::string fileStem(std::string_view name){
    std::string out;
    for(unsigned char c:name)
        if(c>32 && std::string_view("<>:\"/\\|?*.").find(c)==std::string_view::npos)out+=char(c);
    if(out.empty())return "Level";
    if(out.size()>120){
        size_t n=120;
        while(n && (out[n]&192)==128)--n;
        out.resize(n);
    }
    if(out.size()==3){
        auto upper=out;for(char& c:upper)if(c>='a'&&c<='z')c-=32;
        if(upper=="COM"||upper=="LPT")out="_"+out;
    }
    return out;
}
// FSR1 stores only game time and jump transitions. Timing is in 240 Hz steps.
inline Macro readFsr(disk::path const& path){
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    auto size=in.tellg();
    if(size<=0||size>8388608)throw std::runtime_error("Unreadable replay or over 8 MB");
    in.seekg(0);in.imbue(std::locale::classic());
    std::string tag;Macro m;Scan t;int rate;unsigned count;
    if(!(in>>tag>>rate>>m.level>>std::quoted(m.name)>>t.stop>>count) ||
        tag!="FSR1"||rate!=240||m.name.size()>256||t.stop<2||t.stop>3456000||
        t.stop%2||!count||count%2||count>250000)throw std::runtime_error("Invalid FSR header");
    for(unsigned char c:m.name)if(c<32)throw std::runtime_error("Invalid level name");
    for(unsigned i=0;i<count;++i){
        double at;int down;
        if(!(in>>at>>down)||down!=int(i%2==0)||!std::isfinite(at)||at<1||
           at>=t.stop/2+1||(!t.events.empty()&&at<t.events.back()))
            throw std::runtime_error("Invalid FSR input");
        t.events.push_back(at);
    }
    if(!(in>>tag))throw std::runtime_error("Missing FSR ending");
    if(tag=="ORIGIN"){
        m.clip.origin=true;
        if(!(in>>tag))throw std::runtime_error("Missing FSR ending");
    }else if(tag=="START"){
        if(!(in>>m.clip.startX>>m.clip.startY>>tag)||!std::isfinite(m.clip.startX)||!std::isfinite(m.clip.startY))
            throw std::runtime_error("Invalid Start Pos");
        m.clip.positioned=true;
    }
    if(tag=="FPS"){
        if(!(in>>m.rate>>tag)||!std::isfinite(m.rate)||m.rate<1||m.rate>100000)
            throw std::runtime_error("Invalid recording FPS");
    }
    if(tag!="END"||(in>>tag))throw std::runtime_error("Invalid FSR ending");
    auto meta=m.clip;t.build(m.clip,m.schedule);
    m.clip.origin=meta.origin;m.clip.positioned=meta.positioned;m.clip.startX=meta.startX;m.clip.startY=meta.startY;m.clip.nativeFile=true;
    return m;
}
inline disk::path saveFsr(disk::path dir,std::string name,unsigned id,Clip const& c,std::vector<Part> const& parts,double fps=0){
    Scan t;
    if(!t.begin(c,parts,false)||t.events.size()>250000||c.last>3456000)
        throw std::runtime_error("Check overlapping inputs or replay length");
    disk::create_directories(dir);
    auto stem=fileStem(name);
    unsigned num=0;
    for(auto const& entry:disk::directory_iterator(dir)){
        auto n=entry.path().filename().u8string();std::string s(n.begin(),n.end());
        if(!s.starts_with(stem)||!s.ends_with(".fsr")||s.size()<=stem.size()+4)continue;
        unsigned v=0;auto end=s.data()+s.size()-4;
        auto r=std::from_chars(s.data()+stem.size(),end,v);
        if(r.ec==std::errc{}&&r.ptr==end)num=std::max(num,v);
    }
    disk::path path,tmp;
    do{
        if(num>=999999999)throw std::runtime_error("Replay number limit");
        path=dir/disk::u8path(stem+std::to_string(++num)+".fsr");tmp=path;tmp+=".partial";
    }while(disk::exists(path)||disk::exists(tmp));
    try{
        std::ofstream out(tmp,std::ios::binary);
        out.imbue(std::locale::classic());
        out<<"FSR1 240 "<<id<<" "<<std::quoted(name)<<" "<<c.last<<" "<<t.events.size()<<"\n"<<std::setprecision(17);
        for(size_t i=0;i<t.events.size();++i)out<<t.events[i]<<" "<<(i%2==0)<<"\n";
        if(c.origin)out<<"ORIGIN\n";
        else if(c.positioned)out<<"START "<<c.startX<<" "<<c.startY<<"\n";
        if(fps!=0)out<<"FPS "<<fps<<"\n";
        out<<"END\n";out.close();
        if(!out)throw std::runtime_error("Cannot write replay");
        auto check=readFsr(tmp);
        if(check.rate!=fps||check.clip.edges.size()!=c.edges.size())throw std::runtime_error("Replay verification failed");
        disk::rename(tmp,path);
    }catch(...){std::error_code ec;disk::remove(tmp,ec);throw;}
    return path;
}
}


