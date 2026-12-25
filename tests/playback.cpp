#include "../core/Playback.hpp"
#include <iostream>
#define REQUIRE(c) if(!(c)){std::cerr<<"Failed line "<<__LINE__<<"\n";return 1;}
int main(){
    using namespace fsrec;
    REQUIRE(lostFlatContact(.00082799f,105,105,-.001,false));
    REQUIRE(lostFlatContact(.00082799f,105,105,.001,true));
    REQUIRE(!lostFlatContact(.00082799f,105,104.99999f,-.001,false));
    REQUIRE(!lostFlatContact(.00082799f,105,105,.001,false));
    REQUIRE(!lostFlatContact(.25f,105,105,-.001,false));
    REQUIRE(!lostFlatContact(.001f,105,105,-.4,false));
    Recorder r;Stamp s{2};s.mode="cube";r.start(1,s);
    s.tick=4;r.begin(s);r.end(false,s);
    r.input(s,1,true,true);r.input(s,1,true,false);
    s.tick=6;r.begin(s);r.end(false,s);r.stop("stop",s);
    Clip c;std::vector<Point> pts{{4,10,20},{6,11,21}};
    c.capture(r,pts,false);REQUIRE(c.ready() && c.edges.size()==2);
    Playback p;p.start();REQUIRE(p.match(c,{2,0,0}));REQUIRE(p.match(c,pts[0]));
    int seq=0;p.dispatch(c,2,[&](bool down){seq=seq*10+(down?1:2);});
    REQUIRE(seq==0 && p.cursor==0);
    p.dispatch(c,4,[&](bool down){seq=seq*10+(down?1:2);});
    REQUIRE(seq==12 && !p.held && p.cursor==2);
    REQUIRE(!p.match(c,{6,11,24}));
    p.start();REQUIRE(!p.match(c,{4,0,0}));
    c.capture(r,pts,true);REQUIRE(!c.ready());
    c.capture(r,{{4,10,20}},false);REQUIRE(!c.ready());
    r.events.back().epoch=1;c.capture(r,pts,false);REQUIRE(!c.ready());
    Recorder pr; s.practice=true;s.tick=0;pr.start(1,s);
    s.tick=2;pr.begin(s);pr.input(s,1,true,true);pr.end(false,s);
    auto cp=pr.snapshot(1,2);
    for(int i=0;i<3;i++){
        s.tick=4;pr.begin(s);pr.input(s,1,true,false);pr.end(true,s);
        pr.boundary("checkpoint",s);pr.rewindPractice(cp,s);
        REQUIRE(pr.events.back().held==1 && pr.events.back().state.tick==2);
    }
    s.tick=4;pr.begin(s);pr.input(s,1,true,false);pr.end(false,s);pr.stop("stop",s);
    c.capture(pr,{{2,1,1},{4,2,2}},false);
    REQUIRE(c.ready() && c.edges.size()==2 && c.edges[0].down && !c.edges[1].down);
    REQUIRE(c.resumeAfter==2);
    r.events.back().epoch=0;
    for(auto& e:r.events){e.state.mode="other";e.state.between=true;}
    Clip normal;normal.capture(r,pts,false);REQUIRE(normal.ready());
    r.events.back().state.warp=.5f;normal.capture(r,pts,false);REQUIRE(!normal.ready());
    p.start();REQUIRE(!p.match(c,{2,1,1.25f}));
    p.start();REQUIRE(p.match(c,{2,1,1}) && p.match(c,{4,2,2.25f}) && p.firstDrift==4);
    REQUIRE(!p.match(c,{8,2,2}));
    Clip sample;sample.resumeAfter=4254;sample.first=4274;
    sample.samples={{4276,3536.9202f,511.78088f}};
    p.start();p.previous=4274;
    REQUIRE(p.match(sample,{4276,3536.9202f,512.0245f}) && p.firstDrift==4276);
    sample.resumeAfter=-1;p.start();p.previous=4274;
    REQUIRE(!p.match(sample,{4276,3536.9202f,512.0245f}));
    // Record in Normal, enter Practice before the first jump, then retry 32 times.
    Recorder mixed;Stamp ms{98};mixed.start(1,ms);ms.practice=true;mixed.mark("resume",ms);
    ms.tick=100;mixed.begin(ms);mixed.input(ms,1,true,true);mixed.end(false,ms);
    auto mark=mixed.snapshot(1,2);
    for(int i=0;i<32;++i){
        ms.tick=102;mixed.begin(ms);mixed.input(ms,1,true,false);mixed.end(true,ms);
        mixed.boundary("checkpoint",ms);mixed.rewindPractice(mark,ms);
    }
    ms.tick=102;mixed.begin(ms);mixed.input(ms,1,true,false);mixed.end(false,ms);
    mixed.stop("stop",ms);c.capture(mixed,{{100,1,1},{102,2,2}},false);
    REQUIRE(c.ready() && c.edges.size()==2 && c.resumeAfter==100);
    c.capture(mixed,{{100,1,1},{104,2,2}},false);REQUIRE(!c.ready());
    std::cout<<"Playback ordering, bounds, drift and reset checks OK\n";
}



