#pragma once
#include <array>
namespace fsrec {
struct Band {int maxFrames;const char* title;unsigned char r,g,b;};
inline constexpr std::array<Band,10> bands{{
    {100000,"11+",161,176,194},{10,"9-10",132,126,255},{8,"7-8",115,197,255},
    {6,"5-6",131,252,144},{4,"4",255,255,255},{3,"3",255,246,109},
    {2,"2",255,178,80},{1,"1",255,79,84},{0,"?",161,176,194},{0,"<1",255,34,113}
}};
constexpr int group(double frames,bool limited){
    if(frames<0||(limited&&frames<=10))return 8;
    if(frames<1)return 9;
    for(int i=7;i>0;--i)if(frames<=bands[i].maxFrames)return i;
    return 0;
}
struct Counts {
    std::array<unsigned,10> totals{};
    size_t cursor=0;
    int add(size_t index,double width,bool limited){
        if(cursor!=index)return -1;
        ++cursor;
        int g=group(width,limited);++totals[g];return g;
    }
};
}

