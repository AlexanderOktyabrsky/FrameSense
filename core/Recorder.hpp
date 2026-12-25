#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <locale>
#include <string_view>

namespace fsrec {
struct Stamp {
    int tick{};
    unsigned progress{};
    double time{};
    float warp{1};
    int attempt{};
    bool practice{}, between{};
    const char* mode{"unknown"};
};
struct Event {
    Stamp state;
    std::uint64_t frame;
    unsigned epoch;
    const char* kind;
    int player, button, down;
    bool inside;
    unsigned held;
};
class Recorder {
    bool active_=false, inside_=false, death_=false;
    int last_=0;
    unsigned epoch_=0, held_=0;
    std::uint64_t frame_=0;
    void append(const char* type, Stamp s, int player=0,int button=0,int down=-1) {
        if(active_) events.push_back({s,frame_,epoch_,type,player,button,down,inside_,held_});
    }
public:
    std::vector<Event> events;
    int level=0;
    bool active() const { return active_; }
    void start(int id, Stamp s) {
        if(active_ || !events.empty()) return;
        level=id; active_=true; frame_=0; epoch_=0; last_=s.tick; death_=false;
        append("start",s);
    }
    struct Snapshot { size_t events, points, parts; int tick; unsigned held; std::uint64_t frame; };
    Snapshot snapshot(size_t points,size_t parts) const {
        return {events.size(),points,parts,last_,held_,frame_};
    }
    bool canRestore(Snapshot cp,size_t points,size_t parts) const {
        return active_ && cp.events && cp.events<=events.size() && cp.points<=points && cp.parts<=parts;
    }
    void rewindPractice(Snapshot cp,Stamp s){
        events.resize(cp.events);last_=s.tick=cp.tick;held_=cp.held;frame_=cp.frame;
        death_=inside_=false;epoch_=0;
        append("practice_resume",s);
    }
    void mark(const char* kind,Stamp s) { append(kind,s); }
    void begin(Stamp s) {
        inside_=true;
        if(!active_) return;
        if(s.tick<last_) boundary("rewind",s);
        if(s.tick!=last_) {
            ++frame_;
            if(s.tick-last_!=2) append("irregular_step",s);
            last_=s.tick;
        }
    }
    void end(bool dead, Stamp s) {
        inside_=false;
        if(dead && !death_) append("death",s);
        death_=dead;
    }
    void input(Stamp s,int b,bool p1,bool down) {
        if(b>=1 && b<=3) {
            unsigned mask=1u<<((p1?0:3)+b-1);
            if(down) held_|=mask; else held_&=~mask;
        }
        append("input",s,p1?1:2,b,down);
    }
    void boundary(const char* type,Stamp s) {
        ++epoch_; held_=0; last_=s.tick; death_=false;
        append(type,s);
    }
    void stop(const char* reason,Stamp s) { append(reason,s); active_=false; }
    bool write(std::filesystem::path const& path) const {
        if(active_ || events.empty()) return false;
        namespace f=std::filesystem;
        std::error_code ec;
        auto tmp=path; tmp+=".partial";
        if(f::exists(path,ec)||ec||f::exists(tmp,ec)||ec) return false;
        std::ofstream out(tmp,std::ios::binary);
        if(!out) return false;
        out.imbue(std::locale::classic());
        out<<"schema,level_id,seq,epoch,frame,event,tick,progress,level_time,warp,attempt,practice,mode,inside_commands,between,player,button,down,held_mask\n"<<std::setprecision(17);
        size_t seq=0;
        for(auto const& e:events) {
            auto const& s=e.state;
            out<<1<<','<<level<<','<<seq++<<','<<e.epoch<<','<<e.frame<<','<<e.kind<<','
               <<s.tick<<','<<s.progress<<','<<s.time<<','<<s.warp<<','<<s.attempt<<','
               <<s.practice<<','<<s.mode<<','<<e.inside<<','<<s.between<<','<<e.player<<','
               <<e.button<<','<<e.down<<','<<e.held<<'\n';
        }
        out.close();
        if(!out) return false;
        f::rename(tmp,path,ec);
        return !ec;
    }
};
}
