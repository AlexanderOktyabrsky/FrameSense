#include <Geode/modify/MenuLayer.hpp>
#include <commdlg.h>
#include <thread>
#pragma comment(lib,"comdlg32.lib")
#pragma comment(lib,"ole32.lib")

namespace {
auto ink=ccc3(237,241,245),muted=ccc3(192,202,214),mint=ccc3(109,230,197),bg=ccc3(19,22,27),tile=ccc3(36,41,49);
ccColor3B backgrounds[]={bg,ccc3(12,26,47),ccc3(39,20,45),ccc3(12,33,30),ccc3(255,255,255),ccc3(0,0,0)};
ccColor3B tiles[]={tile,ccc3(26,52,80),ccc3(69,41,75),ccc3(27,61,53),ccc3(231,231,231),ccc3(34,34,34)};
ccColor3B accents[]={mint,ccc3(119,193,255),ccc3(195,159,255),ccc3(255,131,172),ccc3(255,190,103),ccc3(186,237,113)};
bool paper=false,mono=false,photoMode=false;
void alignLeft(CCLabelBMFont* t){
    t->setAnchorPoint({0,.5f});
    if(auto shadow=t->getUserObject()?typeinfo_cast<CCLabelBMFont*>(t->getUserObject()):nullptr)shadow->setAnchorPoint({0,.5f});
}
auto caption(CCNode* n,std::string s,float x,float y,float scale,ccColor3B col,float width){
    auto t=CCLabelBMFont::create(s.c_str(),"chatFont.fnt");
    t->setColor(col);t->limitLabelWidth(width,scale,.12f);t->setPosition({x,y});if(photoMode && typeinfo_cast<CCMenu*>(n)){
        auto shadow=CCLabelBMFont::create(s.c_str(),"chatFont.fnt");
        shadow->setColor(paper?ccc3(255,255,255):ccc3(0,0,0));shadow->setScale(t->getScale());
        shadow->setPosition({x+.35f,y-.55f});shadow->setOpacity(210);n->addChild(shadow,-1);
        t->setUserObject(shadow);
    }
    n->addChild(t);return t;
}
auto surface(float w,float h,ccColor3B col){
    auto n=CCNode::create();n->setContentSize({w,h});n->setAnchorPoint({.5f,.5f});
    auto pill=CCScale9Sprite::create("square02b_001.png");
    pill->setContentSize({w*1.65f,h*1.65f});pill->setScale(1.f/1.65f);
    pill->setPosition({w/2,h/2});pill->setColor(col);
    n->addChild(pill);return n;
}
template<class F> auto action(CCMenu* menu,float x,float y,float w,float h,std::string name,F fn,bool primary=false){
        bool link=name.empty();
    auto n=link?CCNode::create():surface(w,h,primary?mint:mono?tile:ccc3(tile.r/2+6,tile.g/2+6,tile.b/2+9));
    n->setContentSize({w,h});n->setAnchorPoint({.5f,.5f});
    if(!link){
        caption(n,name,w/2,h/2,.72f,mono?(primary?bg:ink):(primary?ccc3(8,18,24):ccc3(255,255,255)),w-13);
    }
    auto b=CCMenuItemExt::createSpriteExtra(n,[fn](auto){fn();});
    b->setPosition({x,y});menu->addChild(b);return b;
}
template<class F> void launcher(CCNode* layer,bool home,F fn){
    auto sz=CCDirector::get()->getWinSize();
    auto menu=CCMenu::create();menu->setID("framesense-launcher");
    menu->setContentSize({80,22});
    menu->setPosition({sz.width-98,sz.height-(home?43.f:83.f)});
    auto n=surface(80,22,bg);
    for(int i=0;i<3;i++){
        auto bar=CCLayerColor::create(ccc4(mint.r,mint.g,mint.b,255),2,i==1?11:6);
        bar->setPosition({8.f+i*4,i==1?5.5f:8.f});n->addChild(bar);
    }
    caption(n,"FrameSense",48,11,.65f,ink,54);
    auto b=CCMenuItemExt::createSpriteExtra(n,[fn](auto){fn();});
    b->setPosition({40,11});menu->addChild(b);layer->addChild(menu,100);
}
class Desk : public Popup {
public:
    std::function<void(int)> run;
    std::function<void(std::filesystem::path)> load;
    std::vector<std::filesystem::path> paths;
    size_t page=0;
    CCMenu* body=nullptr;
        inline static bool picking=false;
    static CCSprite* imageSprite(std::filesystem::path const& path){
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        auto len=in.tellg();if(len<8||len>16777216)return nullptr;
        std::vector<char> bytes(static_cast<size_t>(len));
        if(!in.seekg(0).read(bytes.data(),len))return nullptr;
        auto img=new CCImage();img->autorelease();
        if(!img->initWithImageData(bytes.data(),int(bytes.size())))return nullptr;
        auto tex=new CCTexture2D();tex->autorelease();
        if(!tex->initWithImage(img))return nullptr;
        return CCSprite::createWithTexture(tex);
    }
    CCLayerGradient* wash=nullptr; CCSprite* photo=nullptr;
    std::string shown;
    int pref(const char* k,int max,int def=0){
        return std::clamp(Mod::get()->getSavedValue<int>(k,def),0,max);
    }
    void style(){
        int t=pref("skin",5),a=pref("accent",5),opacity=pref("opacity",4,4);
        bg=backgrounds[t];tile=tiles[t];paper=t==4;mono=t>=4;
        ink=paper?ccc3(0,0,0):mono?ccc3(255,255,255):ccc3(237,241,245);
        muted=mono?ink:ccc3(211,219,228);mint=mono?ink:accents[a];
        m_bgSprite->setColor(bg);m_bgSprite->setOpacity(opacity*255/4);
        auto file=Mod::get()->getSavedValue<std::string>("wall");
        if(file!=shown){
            if(photo){photo->removeFromParent();photo=nullptr;}
            shown=file;
            std::error_code ec;
            if(!file.empty() && std::filesystem::file_size(std::filesystem::u8path(file),ec)<=16777216 && !ec){
                photo=imageSprite(std::filesystem::u8path(file));
                if(photo){
                    auto s=photo->getContentSize();
                    float k=std::max(304.f/s.width,202.f/s.height);
                    auto r=photo->getTextureRect();
                    photo->setTextureRect({r.origin.x+(s.width-304/k)/2,r.origin.y+(s.height-202/k)/2,304/k,202/k});
                    photo->setScale(k);photo->setPosition({156,105});
                    photo->setColor(ccc3(255,255,255));m_mainLayer->addChild(photo,2);
                }
            }
            if(!file.empty()&&!photo)Notification::create("Use PNG / JPG under 16 MB",NotificationIcon::Error)->show();
        }
                if(photo)photo->setOpacity(opacity*255/4);
        if(wash){wash->removeFromParent();wash=nullptr;}
        photoMode=photo && opacity>0;
        if(photo)m_bgSprite->setOpacity(0);
        if(photo||mono)return;
        wash=CCLayerGradient::create(ccc4(mint.r,mint.g,mint.b,opacity*8),
            ccc4(bg.r/2,bg.g/2,bg.b/2,opacity*52),{.82f,-1.f});
        wash->setContentSize({304,202});wash->setPosition({4,4});
        m_mainLayer->addChild(wash,3);
    }
    void appearance(){
        reset("Appearance");auto mod=Mod::get();
        auto label=[&](const char* text,float y){caption(body,text,44,y,.63f,muted,58);};
        auto choice=[this,mod](const char* key,int i){mod->setSavedValue<int>(key,i);appearance();};
        label("Theme",153);
        const char* names[]={"Slate","Ocean","Plum","Forest","White","Black"};
        for(int i=0;i<6;i++)action(body,93+i*37,153,35,22,names[i],[choice,i]{choice("skin",i);},pref("skin",5)==i);
        if(mono)caption(body,"Monochrome   /   Select a color theme to use accents",156,121,.58f,ink,277);
        else {
        label("Accent",121);
        for(int i=0;i<6;i++){
            auto b=action(body,94+i*37,121,33,22,"",[choice,i]{choice("accent",i);});
            auto dot=surface(pref("accent",5)==i?26:14,12,accents[i]);dot->setPosition({16.5f,11});b->addChild(dot,3);
        }
        }
        label("Opacity",90);
        for(int i=0;i<5;i++)action(body,98+i*44,90,40,22,fmt::format("{}%",25*i),[choice,i]{choice("opacity",i);},pref("opacity",4,4)==i);
        label("Image",59);
        action(body,141,59,126,22,"Choose PNG / JPG",[this]{choose(true);},true);
        action(body,252,59,84,22,"Remove",[this,mod]{mod->setSavedValue<std::string>("wall","");appearance();});
        action(body,45,22,58,22,"Back",[this]{settings();});
        action(body,249,22,90,22,"Defaults",[mod,this]{
            mod->setSavedValue<int>("skin",0);mod->setSavedValue<int>("accent",0);mod->setSavedValue<int>("opacity",4);
            mod->setSavedValue<std::string>("wall","");appearance();
        });
    }
    void guideRow(int j,std::string title,std::string note){
        auto panel=surface(282,40,tile);
        panel->setPosition({156,151.f-45*j});body->addChild(panel);
        auto badge=surface(20,20,mint);badge->setPosition({17,20});panel->addChild(badge);
        caption(badge,fmt::format("{:02}",j+1),10,10,.56f,mono?bg:ccc3(8,18,24),17);
        alignLeft(caption(panel,title,34,27,.68f,mint,239));
        alignLeft(caption(panel,note,34,12,.58f,ink,239));
    }
    void about(){

        if(!Popup::init(312,210,"square02b_001.png"))return;
        m_closeBtn->setVisible(false);reset("FrameSense");
        caption(body,Mod::get()->getVersion().toVString(),208,188,.60f,muted,58);
        guideRow(0,"Record a run","Pause a classic level and open FrameSense to record.");
        guideRow(1,"Replay a section","Load an FSR or GDR2. Select the same Start Pos.");
        guideRow(2,"Measure timing windows","Analyze shifts each jump. Fewer frames mean less room.");
        action(body,156,21,92,22,"Open help",[this]{help();},true);
        show();
    }
    void help(int i=0){
        static const char* pages[][7]={
            {"Recording","Empty segment / No input recorded","Start before jumping. Play, then Stop & save.","Recording crossed a restart / Death","Retry from the selected start. Stay in one mode.","Checkpoint expired / Incomplete segment","Use new practice marks made during recording."},
            {"Saving","Stop recording first / Retry saving","Stop & save. Check disk space, then press Retry.","Input order / Overlapping inputs","Release jump. Record again with one input source.","Cannot write / Verification failed / Number limit","Check replays/FrameSense, disk space and names."},
            {"Playback","Replay out of sync / Scan drift","Use the same level revision and Start Pos. Try 1x.","Unexpected tick / Step or input mismatch","Disable speed changes and other playback tools.","Manual input / Paused / Restarted / Checkpoint","Restart Playback without touching jump."},
            {"Analysis","Baseline died during hold","Test Repair hold. Reload the file to undo the edit.","Timing changed / Irregular step / Time warp","Use normal game speed and standard physics.","Single player only / Classic levels only","Use one player, jump only. Avoid dual and platformer."},
            {"Files","Invalid FSR header, input, name or ending","Get a fresh .fsr. Keep input order and paired clicks.","GDR data, version, deaths, FPS or extension","Export standard Mega Hack GDR2 without deaths.","Unreadable / Too long / Invalid count","Limit to 8 MB, 2 hours and 250000 transitions."},
            {"Start Pos","Early finish / Select matching Start Pos","Pick the saved marker before Play or Analyze.","Start Pos not applied / Replay hit obstacle","Reselect the marker. Verify the run at 1x.","Record a section","Pick a marker, Record, then Stop & save at the end."},
            {"Sound & art","Audio device unavailable","Check Windows output, then press Test tone.","Tone volume is zero","Raise Tone volume here. Game SFX is independent.","Image missing / Unsupported image","Choose a local PNG or JPG under 16 MB again."}
        };
        reset(pages[i][0]);
        constexpr int count=sizeof(pages)/sizeof(pages[0]);
        auto list=surface(276,119,tile);
        list->setPosition({156,105});body->addChild(list);
        for(int j=0;j<3;++j){
            float y=103.f-38*j;
            caption(list,fmt::format("{:02}",3*i+j+1),17,y,.49f,muted,15);
            alignLeft(caption(list,pages[i][2*j+1],32,y,.56f,mint,233));
            alignLeft(caption(list,pages[i][2*j+2],32,y-13,.49f,ink,233));
        }
        action(body,43,23,50,19,"Back",[this]{if(run)dashboard();else onClose(nullptr);});
        action(body,164,23,44,19,"Prev",[this,i]{help((i+count-1)%count);});
        caption(body,fmt::format("{} / {}",i+1,count),215,23,.54f,muted,39);
        action(body,270,23,48,19,"Next",[this,i]{help((i+1)%count);},true);
    }
    void glyph(float y){
        auto n=CCDrawNode::create();n->setPosition({22,y});body->addChild(n);
        auto c=ccc4f(mint.r/255.f,mint.g/255.f,mint.b/255.f,1);
        auto line=[&](float a,float b,float x,float z){n->drawSegment({a,b},{x,z},.83f,c);};
        if(y==156){for(int i=-1;i<=1;i++){line(i*4-2,-4,i*4+1,0);line(i*4+1,0,i*4-2,4);}}
        else if(y==128){for(int i=-2;i<=2;i++){float h=i==0?6:std::abs(i)==1?3:1;line(i*3,-h,i*3,h);}}
        else if(y==101){for(int i=-1;i<=1;i++)line(-5,i*4,4-i*2,i*4);}
        else {for(int j=0;j<16;j++)line(5*cosf(j*.392699f),5*sinf(j*.392699f),5*cosf((j+1)*.392699f),5*sinf((j+1)*.392699f));
            if(y==51){line(0,0,0,3);line(0,0,2,-1);line(-1,7,1,7);}else line(0,0,0,.2f);}
    }
    void reset(std::string title){
        style();
        if(body)body->removeFromParent();
        body=CCMenu::create();body->setContentSize({312,210});body->setPosition({0,0});
        m_mainLayer->addChild(body,101);
        auto h=caption(body,title,18,188,.90f,ink,114);alignLeft(h);
        action(body,280,188,42,21,"Close",[this]{onClose(nullptr);});
    }
    void choose(bool picture){
        if(picking)return;
        picking=true;
        WeakRef<Desk> weak(this);
        auto dir=dirs::getGameDir()/"replays";
        if(picture)if(auto home=_wgetenv(L"USERPROFILE"))dir=std::filesystem::path(home)/L"Downloads";
        auto owner=GetActiveWindow();
        std::thread([weak,picture,dir,owner]{
            auto hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
            std::vector<wchar_t> buf(32768);
            OPENFILENAMEW dialog{};
            dialog.lStructSize=sizeof(dialog);dialog.hwndOwner=owner;
            dialog.lpstrTitle=picture?L"FrameSense - Background":L"FrameSense - Import replay";
            dialog.lpstrFilter=picture?L"Pictures (*.png, *.jpg, *.jpeg)\0*.png;*.jpg;*.jpeg\0":
                L"Mega Hack (*.gdr2)\0*.gdr2\0FrameSense (*.fsr)\0*.fsr\0";
            dialog.lpstrInitialDir=dir.c_str();dialog.lpstrFile=buf.data();dialog.nMaxFile=DWORD(buf.size());
            dialog.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_DONTADDTORECENT|OFN_HIDEREADONLY;
            bool ok=GetOpenFileNameW(&dialog);
            auto error=ok?0:CommDlgExtendedError();
            if(SUCCEEDED(hr))CoUninitialize();
            Loader::get()->queueInMainThread([weak,picture,ok,error,path=std::filesystem::path(buf.data())]{
                picking=false;
                auto view=weak.lock();if(!view||!view->getParent())return;
                if(!ok){
                    log::info("File dialog closed code={}",error);
                    if(error)Notification::create("Cannot open file dialog",NotificationIcon::Error)->show();
                    return;
                }
                auto ext=path.extension().wstring();
                auto is=[&](auto s){return !_wcsicmp(ext.c_str(),s);};
                if(picture){
                    auto u=path.u8string();std::string value(u.begin(),u.end());
                    if(!(is(L".png")||is(L".jpg")||is(L".jpeg"))||!imageSprite(path)){
                        Notification::create("Use PNG / JPG under 16 MB",NotificationIcon::Error)->show();return;
                    }
                    Mod::get()->setSavedValue<std::string>("wall",value);
                    view->shown.clear();view->appearance();
                    log::info("Background loaded={}",view->photo!=nullptr);
                }else if(is(L".fsr")||is(L".gdr2")){
                    auto f=view->load;view->onClose(nullptr);f(path);
                }else Notification::create("Select GDR2 or FSR",NotificationIcon::Error)->show();
            });
        }).detach();
    }
    void browse(){
        paths.clear();page=0;std::error_code ec;
        for(std::filesystem::directory_iterator it(replayDir(),ec),end;!ec&&it!=end;it.increment(ec)){
            auto ext=it->path().extension().wstring();std::error_code e;
            if((!_wcsicmp(ext.c_str(),L".fsr")||!_wcsicmp(ext.c_str(),L".gdr2"))&&it->is_regular_file(e))paths.push_back(it->path());
        }
        std::sort(paths.begin(),paths.end());
        library();
    }
    void library(){
        reset("Replays");
        action(body,201,188,100,21,"Import Mega Hack",[this]{choose(false);},true);
        for(size_t i=page*5;i<paths.size() && i<page*5+5;i++){
            auto path=paths[i];auto u=path.filename().u8string();
            action(body,156,158-26*(i%5),280,23,std::string(u.begin(),u.end()),[this,path]{auto f=load;onClose(nullptr);f(path);});
        }
        if(paths.empty())caption(body,"No saved replays",156,108,.68f,muted,273);
        if(page)action(body,38,23,44,23,"Prev",[this]{--page;library();});
        caption(body,fmt::format("{} / {}",page+1,std::max<size_t>(1,(paths.size()+4)/5)),90,23,.6f,muted,48);
        if((page+1)*5<paths.size())action(body,140,23,44,23,"Next",[this]{++page;library();});
        action(body,260,23,72,23,"Back",[this]{dashboard();});
    }
    std::string keys;
    void settings(){
        reset("Settings");
        action(body,210,188,86,21,"Appearance",[this]{appearance();});
        auto mod=Mod::get();
        auto title=[this](const char* s,float y){
            glyph(y);auto t=caption(body,s,34,y,.67f,ink,78);alignLeft(t);
        };
        title("Analysis speed",156);
        bool turbo=mod->getSettingValue<bool>("turbo");
        for(int i=0;i<4;i++){
            int speed=i==3?5:1<<i;
            action(body,135+44*i,156,42,21,speed==5?"Turbo":fmt::format("{}x",speed),[this,mod,speed]{
                mod->setSettingValue<bool>("turbo",speed==5);
                if(speed!=5)mod->setSettingValue<int64_t>("scan-speed",speed);
                settings();
            },turbo?speed==5:speed==mod->getSettingValue<int64_t>("scan-speed"));
        }
        title("Tone volume",128);
        int level=int(mod->getSettingValue<int64_t>("timing-sound"));
        caption(body,fmt::format("{}%",level),222,128,.68f,mint,48);
        for(int dir:{-1,1})action(body,222+51*dir,128,34,21,dir<0?"-":"+",[this,mod,level,dir]{
            mod->setSettingValue<int64_t>("timing-sound",std::clamp(level+dir*10,0,100));settings();
        });
        auto toggle=[&](const char* label,const char* id,int y){
            title(label,y);bool on=mod->getSettingValue<bool>(id);
            action(body,260,y,68,20,on?"On":"Off",[this,mod,id,on]{
                mod->setSettingValue<bool>(id,!on);settings();
            },on);
        };
        toggle("Left counter","show-board",101);
        toggle("Jump circles","show-dots",76);
        toggle("Milliseconds","show-ms",51);
        action(body,40,20,50,21,"Back",[this]{dashboard();});
        action(body,107,20,68,21,"Test tone",[level]{
            auto voice=playTone(4);
            log::info("Test tone level={} voice={}",level,voice);
            if(voice<=0)Notification::create(level?"Audio device unavailable":"Tone volume is zero",NotificationIcon::Info)->show();
        });
        int pack=int(mod->getSettingValue<int64_t>("tone-pack"));
        action(body,222,20,140,21,fmt::format("Sounds  /  {}",packs[pack]),[this]{sounds();},true);
    }
    inline static constexpr const char* packs[]={"Bell","Wood","Glass","Bruh","Bonk","Vine Boom","8-bit Coin","Laser","Boing","Bubble","Anime","Sigh"};
    void sounds(){
        reset("Sound library");
        auto mod=Mod::get();
        int pack=int(mod->getSettingValue<int64_t>("tone-pack"));
        for(int i=0;i<12;i++){
            action(body,62+94*(i%3),153-32*(i/3),88,24,packs[i],[this,mod,i]{
                mod->setSettingValue<int64_t>("tone-pack",i);playTone(4);sounds();
            },pack==i);
        }
        action(body,40,20,50,21,"Back",[this]{settings();});
        for(int i=0;i<4;i++)action(body,101+54*i,20,49,21,i==0?"11+":i==1?"4 f":i==2?"1 f":"<1 f",
            [i]{playTone(i==0?0:i==1?4:i==2?7:8);});
    }
    void open(std::string controls){
        keys=std::move(controls);
        if(!Popup::init(312,210,"square02b_001.png"))return;
        m_bgSprite->setColor(bg);m_closeBtn->setVisible(false);
        dashboard();show();
    }
    void dashboard(){
        reset("FrameSense");
        bool practice=PlayLayer::get() && PlayLayer::get()->m_isPracticeMode;
        action(body,158,188,46,21,"Help",[this]{help();});
        action(body,219,188,66,21,"Settings",[this]{settings();});
        alignLeft(caption(body,fmt::format("{}  /  {}  /  240 Hz",rec.active()?(practice?"Practice REC":"Recording"):editedHold?"Edited replay":clip.nativeFile?"FrameSense":externalClip?"Mega Hack":clip.ready()?"Ready":"Local",rateLabel(rec.active()||clip.ready()?recordedFPS:gameFPS())),21,149,.86f,mint,269));
        alignLeft(caption(body,clip.ready()?fmt::format("{} inputs    /    {:.2f} s",clip.edges.size(),(clip.last-clip.first)/480.):practice?(rec.active()?"Respawn rewinds your inputs":clip.issue=="Record a segment first"?"Record restarts at the selected start":clip.issue):rec.active()?"Autosaves at the finish":clip.issue,21,129,.64f,muted,269));
        const char* names[]={rec.active()?"Stop & save":rec.events.empty()?(practice||hadInput?"Record from start":"Record"):"Retry","Playback","Analyze","Replays"};
                int mainAction=clip.ready()&&!rec.active()?(scan.done?1:2):0;
        if(failedTick && clip.ready() && !rec.active()){
            action(body,233,91,120,27,"Repair hold",[this]{
                auto f=run;onClose(nullptr);
                createQuickPopup("Test earlier release","Try releasing jump 100 ms before the crash? This changes the replay in memory. Reload the file to undo.","Cancel","Test",[f](FLAlertLayer*,bool yes){if(yes)f(4);});
            });
        }
        int slot=0;
        for(int i=0;i<4;i++){
            bool main=i==mainAction;
            action(body,main?86.f:62.f+94.f*slot++,main?91.f:54.f,main?134.f:89.f,main?27.f:22.f,names[i],[this,i]{
            if(i==3){
                if(rec.active()||!rec.events.empty()){Notification::create("Stop recording first",NotificationIcon::Error)->show();return;}
                browse();return;
            }
            auto f=run;onClose(nullptr);f(i);
        },main); }
        caption(body,practice?"Playback and Analyze reset checkpoints":keys,156,24,.58f,muted,276);
    }
};
}
class $modify(FSHome,MenuLayer){
    bool init(){if(!MenuLayer::init())return false;launcher(this,true,[]{auto d=new Desk();d->autorelease();d->about();});return true;}
};
