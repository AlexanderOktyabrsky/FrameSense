#pragma once
#include <xaudio2.h>
#include <array>
#include <filesystem>
#include <fstream>
#include <cstring>
#pragma comment(lib,"xaudio2.lib")
namespace fsrec {
class ToneOutput {
    IXAudio2* engine=nullptr;
    IXAudio2MasteringVoice* master=nullptr;
    std::array<IXAudio2SourceVoice*,12> voices{};
    std::array<std::array<BYTE,23040>,108> samples{};
    bool open(std::filesystem::path const& dir){
        for(size_t i=0;i<samples.size();++i){
            std::ifstream file(dir/("timing"+std::to_string(i)+".wav"),std::ios::binary);
            char head[44];
            if(!file.read(head,44)||std::memcmp(head,"RIFF",4)||std::memcmp(head+8,"WAVEfmt ",8)||
               std::memcmp(head+20,"\x01\0\x01\0\x80\xbb\0\0",8)||
               std::memcmp(head+34,"\x10\0data",6)||
               !file.read(reinterpret_cast<char*>(samples[i].data()),samples[i].size()))return false;
        }
        if(FAILED(XAudio2Create(&engine))||FAILED(engine->CreateMasteringVoice(&master)))return false;
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,48000,96000,2,16,0};
        for(auto& voice:voices){
            if(FAILED(engine->CreateSourceVoice(&voice,&fmt))||FAILED(voice->Start()))return false;
        }
        return true;
    }
public:
    // Called on the game thread on level exit, outside DLL teardown.
    void close(){
        for(auto& v:voices)if(v){v->DestroyVoice();v=nullptr;}
        if(master){master->DestroyVoice();master=nullptr;}
        if(engine){engine->Release();engine=nullptr;}
    }
    bool prepare(std::filesystem::path const& dir){
        if(master||open(dir))return true;
        close();return false;
    }
    int play(unsigned note,int level){
        if(level<=0)return 0;
        if(!master||note>=samples.size())return -1;
        for(size_t i=0;i<voices.size();++i){
            XAUDIO2_VOICE_STATE state{};
            voices[i]->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
            if(state.BuffersQueued)continue;
            XAUDIO2_BUFFER buf{};
            buf.AudioBytes=static_cast<UINT32>(samples[note].size());
            buf.pAudioData=samples[note].data();
            buf.Flags=XAUDIO2_END_OF_STREAM;
            if(FAILED(voices[i]->SetVolume(level/100.f))||
               FAILED(voices[i]->SubmitSourceBuffer(&buf)))return -1;
            return int(i)+1;
        }
        return -2;
    }
};
}




