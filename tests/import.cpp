#include "../core/Fsr.hpp"
#include <chrono>
#include <iostream>
#include "../core/Timing.hpp"
int main(int argc,char** argv){
 using namespace fsrec;
 Agreement votes;
 for(bool a:{true,false})for(bool b:{true,false}){
    if(votes.observe(a)!=Agreement::Repeat)return 110;
    if(votes.observe(b)!=(a==b?Agreement::Confirmed:Agreement::Conflict))return 111;
 }
 {
    auto root=disk::temp_directory_path()/("fsr-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Clip c;c.issue.clear();c.last=100;c.edges={{4,true,true},{6,false,true}};
    std::vector<Part> schedule={{4,.0625f,-1},{4,0,1},{4,.1875f,-1},{6,0,0},{6,.25f,-1}};
    {
        Clip sp=c;sp.positioned=sp.nativeFile=true;sp.startX=4395;sp.startY=525;
        Scan test;if(!test.begin(sp,schedule,true,960))return 112;
        std::vector<Part> shifted;
        while(test.next(true)){
            test.build(sp,shifted);
            if(!sp.positioned||sp.origin||!sp.nativeFile||sp.startX!=4395||sp.startY!=525||sp.last!=100)return 113;
        }
    }
    auto a=saveFsr(root,"Stereo Madness",1,c,schedule);
    auto b=saveFsr(root,"Stereo Madness",1,c,schedule,960);
    if(readFsr(a).rate!=0||readFsr(b).rate!=960)return 80;
    for(int rate:{60,240,480,960}){
        Scan grid;
        if(!grid.begin(c,schedule,false,rate)||!grid.next(true)||grid.offset()!=(rate==60?4.:-240./rate))return 81;
        if(rate==960){
            Clip shifted;std::vector<Part> parts;grid.build(shifted,parts);
            if(shifted.edges[0].tick!=4||parts.front().edge!=1)return 82;
        }
        Window w{1.,0,rate/60-1,false,8,double(rate)};
        if(std::abs(w.seconds()-1./60)>1e-10)return 83;
        if(std::abs(precision({w})-precision({Window{1.,0,3}}))>1e-9)return 84;
    }
    if(a.filename()!="StereoMadness1.fsr"||b.filename()!="StereoMadness2.fsr")return 60;
    auto m=readFsr(a);Scan s;
    if(m.name!="Stereo Madness"||m.level!=1||!m.clip.nativeFile||!s.begin(m.clip,m.schedule,true)||
       s.stop!=100||s.events!=std::vector<double>{2.25,3})return 61;
    std::ofstream(b)<<"FSR1 240 1 x 100 2 2 1 1 0 END";
    try{readFsr(b);return 62;}catch(std::runtime_error const&){}
    c.positioned=true;c.startX=800.5;c.startY=40;c.edges[1].tick=4;
    auto d=saveFsr(root,"Section",0,c,{{4,0,1},{4,0,0},{4,.25f,-1}});
    auto z=readFsr(d);
    if(!z.clip.positioned||z.clip.startX!=800.5||z.clip.startY!=40||!s.begin(z.clip,z.schedule,true)||s.events!=std::vector<double>{2,2})return 63;
    // Long practice-style segment, including a release during the finish tick.
    Scan longRun;longRun.stop=41064;
    for(int i=0;i<242;i++){
        longRun.events.push_back(1+i*84+.25);
        longRun.events.push_back(1+i*84+(i%7?3.:.25));
    }
    longRun.events.push_back(20532.);longRun.events.push_back(20532.);
    longRun.build(c,schedule);c.origin=true;
    auto full=saveFsr(root,"Practice",0,c,schedule);
    auto loaded=readFsr(full);
    if(!loaded.clip.origin||loaded.clip.positioned||!s.begin(loaded.clip,loaded.schedule,true)||
        s.events!=longRun.events||s.events.size()!=486)return 64;
    disk::remove(full);
    disk::remove(d);disk::remove(a);disk::remove(b);disk::remove(root);
 }
 for(int n=1;n<=8;n++){
    Scan s;s.active=true;s.events={20.25,24.25,60.,70.};s.stop=200;s.rows={{.1},{.25}};
    int runs=0;
    while(s.active){
        if(++runs>30)return 70;
        Clip dst;std::vector<Part> schedule;s.build(dst,schedule);
        if(s.fine && dst.edges.front().tick!=int(20.25+s.delta)*2)return 71;
        s.next(!s.delta || (s.index==0 && s.delta>0 && s.delta<n/8.));
    }
    if(!s.done || s.rows[0].width()!=n/8. || s.rows[1].width()!=.125 ||
       group(s.rows[0].width(),false)!=(n==8?7:9))return 72;
 }
 Counts wide;
 if(wide.add(0,11,false)!=0||wide.add(1,21,true)!=0||wide.add(1,21,true)!=-1||
    wide.add(2,10,false)!=1||wide.totals[0]!=2||wide.totals[1]!=1)return 63;
 Counts check;
 int want[]={9,7,6,5,4,3,3,2,2,1,1,0};
 for(int i=0;i<12;i++){
    if(check.add(i,i,false)!=want[i]||check.add(i,i,false)!=-1)return 17;
 }
 if(check.totals[7]!=1||check.totals[9]!=1||check.totals[1]!=2||group(1,true)!=8||group(21,true)!=0)return 18;
 for(int f:{60,120,240,480,960,980})if(physicsFrame(f,f)!=240)return 1;
 for(auto b:{"","GDR","GDR\2\0"}){try{parseGdr(b);return 2;}catch(std::runtime_error const&){}}
 for(int hz:{60,240,480,960,980}){
    std::string b="GDR";auto var=[&](unsigned v){while(v>=128){b+=char((v&127)|128);v>>=7;}b+=char(v);};
    var(2);b.append(7,0);var(22081);
    auto bits=std::bit_cast<uint64_t>(double(hz));for(int i=7;i>=0;i--)b+=char(bits>>(8*i));
    b.append(4,0);var(4);b+="MEGA";var(300);var(1);var(0);var(0);var(0);var(2);var(0);var(hz*2+1);var(2);
    auto m=parseGdr(b);
    Scan a;
    if(!a.begin(m.clip,m.schedule,true)||!a.next(true))return 10;
    Clip test;std::vector<Part> schedule;
    a.build(test,schedule);
    if(test.edges.front().tick!=478||test.edges.back().tick!=m.clip.edges.back().tick-2)return 11;
    while(a.active)a.next(a.delta>=-2&&a.delta<=3);
    if(!a.done||a.rows.front().width()!=6||a.rows.front().limited)return 12;
    if(std::abs(expected(a.rows,precision(a.rows))-86400)>0.001)return 13;
    if(!a.begin(m.clip,m.schedule,true))return 14;
    while(a.active)a.next(true);
    if(!a.rows.front().limited||a.rows.front().width()!=21)return 15;
    if(!a.begin(m.clip,m.schedule,true)||a.next(false)||a.done)return 16;
    if(m.clip.edges.size()!=2||m.clip.edges.front().tick!=480||m.clip.edges.back().down)return 4;
    if(hz>240 && (m.collapsed!=1 || m.schedule.size()<5))return 5;
    for(size_t i=0;i<b.size();++i){try{parseGdr(std::string_view(b).substr(0,i));return 6;}catch(std::runtime_error const&){}}
 }
 if(argc>1 && std::filesystem::path(argv[1]).extension()==".fsr"){
    auto macro=readFsr(argv[1]);Scan scan;
    if(!scan.begin(macro.clip,macro.schedule,true,macro.rate))return 114;
    if(macro.clip.startX==4395 && macro.clip.last==5714 && scan.events.size()==68){
        auto fix=scan;
        if(fix.shortenHold(58,4270)||!fix.shortenHold(59,4270)||fix.events[59]!=2111)return 118;
        Clip trial;std::vector<Part> steps;fix.build(trial,steps);
        if(trial.edges[59].tick!=4222||trial.startX!=4395||trial.last!=5714)return 119;
        for(size_t i=0;i<68;i++)if(i!=59 && fix.events[i]!=scan.events[i])return 120;
        std::cout<<"repair trial release tick 4222, remaining 67 events unchanged\n";
    }
    Clip dst;std::vector<Part> schedule;int trials=0;
    while(scan.next(true)){
        scan.build(dst,schedule);++trials;
        if(dst.startX!=macro.clip.startX||dst.startY!=macro.clip.startY||dst.positioned!=macro.clip.positioned||
           dst.last!=macro.clip.last||dst.edges.size()!=macro.clip.edges.size())return 115;
        for(size_t k=0;k<dst.edges.size();++k)if(k/2!=scan.index && dst.edges[k].tick!=macro.clip.edges[k].tick)return 116;
    }
    std::cout<<trials<<" shifts, start "<<dst.startX<<" "<<dst.startY<<" end "<<dst.last<<"\n";
    return trials?0:117;
 }
 if(argc>1)for(auto const& f:std::filesystem::directory_iterator(argv[1])){
 if(f.path().extension()!=".gdr2")continue;
 try{auto m=readGdr(f.path());std::cout<<m.name<<" "<<m.rate<<" "<<m.clip.edges.size()<<" "<<m.collapsed<<" "<<m.clip.last<<"\n";}
 catch(std::exception const& e){std::cout<<"ERR "<<e.what()<<"\n";return 3;}
 }
}
