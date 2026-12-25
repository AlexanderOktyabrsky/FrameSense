#include "../core/Recorder.hpp"
#include <iostream>
#include <sstream>
#include <chrono>
#define CHECK(x) if(!(x)){std::cerr<<"Failed line "<<__LINE__<<"\n";return 1;}
int main(){
    {
        fsrec::Recorder probe;probe.start(1,{});
        auto mark=probe.snapshot(4,8);
        if(!probe.canRestore(mark,4,8)||probe.canRestore(mark,3,8)||probe.canRestore(mark,4,7))return 98;
        probe.mark("later",{});probe.mark("later",{});
        auto future=probe.snapshot(4,8);
        probe.rewindPractice(mark,{});
        if(probe.canRestore(future,4,8))return 99;
    }
    using namespace fsrec;
    Recorder r;
    Stamp s{};
    r.input(s,1,true,true);
    r.start(42,s);
    CHECK(r.events.front().held==1);
    for(int i=1;i<=20000;++i){
        s.tick=2*i;r.begin(s);r.input(s,1,true,false);r.end(false,s);
    }
    r.begin(s);r.end(true,s);r.begin(s);r.end(true,s);
    CHECK(r.events.size()==20002 && r.events.back().frame==20000);
    r.boundary("reset",{});r.stop("quit",{});
    CHECK(r.events.back().epoch==1);
    auto path=std::filesystem::path("test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".csv");
    CHECK(r.write(path) && !r.write(path));
    std::ifstream saved(path);std::string line;int n=0;while(getline(saved,line))++n;
    CHECK(n==20005);saved.close();std::filesystem::remove(path);
    for(auto name:{"clock-keys.txt","clock-reset.txt","clock-first.txt"}){
        std::ifstream in(name);CHECK(in.good());getline(in,line);
        Recorder t; t.start(1,{});
        int presses=0,resets=0;size_t rows=0;
        while(getline(in,line)){
            std::istringstream row(line);std::array<std::string,5> v;
            for(auto& col:v) getline(row,col,',');
            Stamp x{std::stoi(v[1])};
            if(v[0]=="B")t.begin(x);
            if(v[0]=="E")t.end(false,x);
            if(v[0]=="S"){t.boundary("reset",x);++resets;}
            if(v[0]=="I"){
                bool down=v[3]=="1";
                t.input(x,std::stoi(v[2]),v[4]=="1",down);
                if(down)++presses;
            }
            ++rows;
        }
        auto& e=t.events;
        if(std::string_view(name)=="clock-keys.txt"){
            CHECK(rows==497 && presses==2 && e.size()==7);
            CHECK(e[3].frame==66 && e[4].frame==66 && e[3].down==1 && e[4].down==0);
            CHECK(e[5].frame==166 && e[6].frame==166 && !e[5].inside);
        }
        if(std::string_view(name)=="clock-reset.txt"){
            CHECK(resets==2 && e.back().frame==392);
        }
        std::cout<<name<<" OK "<<rows<<" rows\n";
    }
}
