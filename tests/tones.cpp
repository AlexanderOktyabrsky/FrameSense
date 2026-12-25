#include "../core/ToneOutput.hpp"
#include <iostream>
int main(){
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    static fsrec::ToneOutput output;
    if(!output.prepare("recorder/resources"))return 1;
    for(int volume:{0,10,30}){
        int id=output.play(4,volume);
        std::cout<<"Volume "<<volume<<" voice "<<id<<"\n";
        if(volume? id<=0:id!=0)return 2;
        Sleep(230);
    }
    output.close();
    CoUninitialize();
}
