#pragma once
#include "Gdr.hpp"
namespace fsrec {
struct Window{
    double time;
    int early=0,late=0;
    bool limited=false;
    int eighths=8;
    double fps=240;
    double seconds()const{return width()/fps;}
    double width()const{return early+late+eighths/8.;}
};
// Divide the expected duration of one attempt by its completion probability.
// Backward suffix products avoid underflow for long runs.
inline double expected(std::vector<Window> const& rows,double L){
    double suffix=1,seconds=rows.back().time;
    for(auto it=rows.rbegin();it!=rows.rend();++it){
        double p=std::erf(it->seconds()*L/(2.*std::sqrt(2.)));
        suffix*=p;
        if(suffix<1e-300)return HUGE_VAL;
        seconds+=it->time*(1-p)/suffix;
    }
    return seconds;
}
inline double precision(std::vector<Window> const& rows){
    if(rows.empty()||rows.back().time<=0)return 0;
    double lo=0,hi=8192;
    for(int i=0;i<64;i++){
        double mid=(lo+hi)*.5;
        if(expected(rows,mid)>86400)lo=mid;else hi=mid;
    }
    return hi;
}
struct Agreement {
    enum Verdict { Repeat, Confirmed, Conflict };
    int first=-1;
    Verdict observe(bool survived){
        if(first<0){first=int(survived);return Repeat;}
        bool same=first==int(survived);
        first=-1;
        return same?Confirmed:Conflict;
    }
};
struct Scan {
    std::vector<double> events;
    std::vector<Window> rows;
    bool positioned=false,origin=false,nativeFile=false;
    float startX=0,startY=0;
    int limit=10,stop=0;
    double delta=0, fps=240;
    // Search in replay frames. Convert only at the physics schedule boundary.
    double offset()const{return delta*240./fps;}
    bool fine=false;
    size_t index=0;
    bool active=false,done=false;
    bool begin(Clip const& src,std::vector<Part> const& parts,bool imported,double rate=240){
        *this=Scan{};
        if(!std::isfinite(rate)||rate<1||rate>100000)return false;
        fps=rate;
        positioned=src.positioned;origin=src.origin;nativeFile=src.nativeFile;
        startX=src.startX;startY=src.startY;
        if(!src.ready()||src.edges.empty()||src.edges.size()%2)return false;
        int tick=-1;double phase=0;
        for(auto part:parts){
            if(tick!=part.tick){phase=0;tick=part.tick;}
            if(part.edge==-1)phase+=part.dt*4.;
            if(part.edge<0)continue;
            size_t i=events.size();
            if(i>=src.edges.size()||src.edges[i].tick!=tick||part.edge!=int(i%2==0)||phase>1.00001)return false;
            double t=tick==0?1.:tick/2.+std::clamp(phase,0.,.999999);
            if(!events.empty()&&events.back()>t)return false;
            events.push_back(t);
            if(i%2==0)rows.push_back({t/240.,0,0,false,8,fps});
        }
        if(src.edges.size()!=events.size())return false;
        stop=src.last+(imported&&!src.nativeFile?360:0);
        active=true;return true;
    }
    // Optional repair of a hold spanning a practice respawn. Never edit the source file.
    bool shortenHold(size_t cursor,int death,int lead=48){
        if(!active || !cursor || !(cursor%2) || cursor>=events.size() || death>stop || death<=0 || lead<=0)return false;
        double release=(death-lead)/2.;
        if(release<=events[cursor-1] || death/2.>=events[cursor])return false;
        events[cursor]=release;
        return true;
    }
    bool next(bool survived){
        if(!delta){
            if(!survived){active=false;return false;}
            delta=-1;
        }else if(fine){
            auto& w=rows[index];
            if(survived)++w.eighths;
            if(w.eighths==8 || (!survived && delta>0)){
                fine=false;++index;delta=-1;
            }else if(!survived)delta=.125;
            else delta+=delta<0?-.125:.125;
        }else if(survived){
            auto& w=rows[index];
            if(delta<0)++w.early;else ++w.late;
            delta+=delta<0?-1:1;
        }else if(delta==1 && rows[index].width()==1 && !rows[index].limited){
            // Only refine isolated hits with confirmed failures at both +/-1.
            fine=true;rows[index].eighths=1;delta=-.125;
        }else advance();
        while(index<rows.size()){
            size_t i=2*index;
            if(std::abs(delta)<=limit&&events[i]+offset()>=1&&
               (!i||events[i]+offset()>events[i-1])&&
               (i+2>=events.size()||events[i+1]+offset()<events[i+2])&&
               int(events[i+1]+offset())*2<=stop)return true;
            rows[index].limited=true;
            advance();
        }
        active=false;done=true;return false;
    }
    void advance(){if(delta<0)delta=1;else{++index;delta=-1;}}
    void build(Clip& dst,std::vector<Part>& out)const{
        dst={};dst.issue.clear();dst.last=stop;out.clear();
        dst.positioned=positioned;dst.origin=origin;dst.nativeFile=nativeFile;
        dst.startX=startX;dst.startY=startY;
        int tick=-1;float phase=0;
        auto finish=[&]{if(tick>0&&phase<.25f)out.push_back({tick,.25f-phase,-1});};
        for(size_t i=0;i<events.size();++i){
            double t=events[i]+(i/2==index?offset():0);
            if(int(t)*2!=tick){finish();tick=int(t)*2;phase=0;}
            float at=float((t-int(t))*.25);
            if(at>phase){out.push_back({tick,at-phase,-1});out.push_back({tick,0,-2});}
            phase=at;bool down=i%2==0;
            out.push_back({tick,0,int(down)});dst.edges.push_back({tick,down,false});
        }
        finish();
    }
};
}
