#pragma once
#include "Recorder.hpp"
#include <cmath>
#include <string>
namespace fsrec {
// A tiny split can clear grounded while the downward displacement
// is smaller than one representable float at the current height.
inline bool lostFlatContact(float dt,float y0,float y1,double vy,bool inverted){
    double falling=inverted?vy:-vy;
    return dt>0 && dt<=.004f && y0==y1 && falling>0 && falling<=.006;
}
struct Point { int tick; float x,y; };
struct Edge { int tick; bool down; bool inside; };
struct Clip {
    bool nativeFile=false, positioned=false, origin=false;
    float startX=0,startY=0;
    int first=0, last=0, resumeAfter=-1;
    std::vector<Edge> edges;
    std::vector<Point> samples;
    std::string issue="Record a segment first";
    bool ready() const { return issue.empty(); }
    void capture(Recorder const& r,std::vector<Point> points,bool prior) {
        *this=Clip{};
        if(r.events.size()<2) return;
        first=r.events.front().state.tick; last=r.events.back().state.tick;
        if(prior || r.events.front().held) {issue="Start before your first jump";return;}
        if(last<=first || points.empty()) {issue="Empty segment";return;}
        bool held=false;
        for(auto const& e:r.events) {
            auto k=std::string_view(e.kind);
            if(e.epoch || k=="death" || k=="before_reset" || k=="irregular_step") {
                issue=k=="irregular_step"?"Physics step changed":k=="death"?"Stopped after death": "Recording crossed a restart";return;
            }
            // Normal -> Practice can keep the same physics timeline.
            // Reject discontinuities via epochs and sample ticks, not UI mode.
            if(e.state.warp!=1){issue="Time warp is unsupported";return;}
            // Between-step transitions are timed by the substeps in Part.
            // Every single-player vehicle uses the same jump channel.
            if(k=="practice_resume" && e.state.practice && resumeAfter<0)resumeAfter=e.state.tick;
            if(k!="input") continue;
            if(e.player!=1 || e.button!=1){issue="Single player jump only";return;}
            if(e.state.tick<first || e.state.tick>last || (!edges.empty() && e.state.tick<edges.back().tick)){
                issue="Invalid input order";return;
            }
            if(!held && !e.down && edges.empty()) continue;
            held=e.down;
            // Replay at the end of the recorded command pass.
            int due=e.state.tick;
            if(due>last){issue="Record longer after release";return;}
            edges.push_back({due,held,e.inside});
        }
        if(edges.empty()){issue="No input recorded";return;}
        if(held){issue="Release jump before stopping";return;}
        int expected=first;
        for(auto p:points) {
            expected+=2;
            if(p.tick!=expected || !std::isfinite(p.x) || !std::isfinite(p.y)){issue="Discontinuous ticks";return;}
        }
        if(expected!=last){issue="Incomplete segment";return;}
        samples=std::move(points);issue.clear();
    }
};
class Playback {
public:
    bool armed=false,running=false,held=false;
    size_t cursor=0,checked=0;
    int previous=0, firstDrift=-1;
    void reset(){*this=Playback{};}
    void start(){reset();running=true;}
    bool match(Clip const& c,Point p) {
        if(p.tick!=previous+2) return false;
        previous=p.tick;
        if(p.tick<=c.first) return true;
        if(checked>=c.samples.size()) return false;
        auto ref=c.samples[checked];
        if(p.tick!=ref.tick || !std::isfinite(p.x) || !std::isfinite(p.y))return false;
        if(std::abs(p.x-ref.x)>.001f || std::abs(p.y-ref.y)>.001f){
            // After a practice respawn the recorded path may depend on temporary
            // immunity. Keep the input clock intact and let live physics decide.
            if(c.resumeAfter<0 || p.tick<=c.resumeAfter)return false;
            if(firstDrift<0)firstDrift=p.tick;
        }
        ++checked;return true;
    }
    template<class F> void dispatch(Clip const& c,int tick,F emit) {
        while(cursor<c.edges.size() && c.edges[cursor].tick==tick){
            held=c.edges[cursor++].down;emit(held);
        }
    }
};
}





