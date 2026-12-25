#include "core/Fsr.hpp"
#include "core/ToneOutput.hpp"
#include "core/Timing.hpp"
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <chrono>
#include <Geode/modify/PlayerObject.hpp>
using namespace geode::prelude;
namespace {
using fsrec::Part;
bool externalClip=false;
double recordedFPS=0;
double gameFPS(){
    double dt=CCDirector::sharedDirector()->getAnimationInterval();
    double fps=dt>0?1./dt:0.;
    if(!std::isfinite(fps)||fps<1||fps>100000)return 0;
    return std::abs(fps-std::round(fps))<.001?std::round(fps):fps;
}
std::string rateLabel(double fps){
    return fps>0?fmt::format("{:.6g} FPS",fps):"FPS unknown";
}
bool jumpHeld[2]={};
bool single(GJBaseGameLayer* l){
    return l && !l->m_isPlatformer && !l->m_gameState.m_isDualMode &&
        !(l->m_levelSettings && l->m_levelSettings->m_twoPlayerMode);
}
std::vector<Part> parts;
size_t partIdx=0;
fsrec::Recorder rec;
using Snap=fsrec::Recorder::Snapshot;
std::unordered_map<CheckpointObject*,Snap> practiceMarks;
std::optional<Snap> loadedMark;
bool unknownMark=false;
int practiceOffset=0;
int resumeTick=-1;
bool practiceRecording(){auto p=PlayLayer::get();return rec.active() && p && p->m_isPracticeMode;}
int recordTick(GJBaseGameLayer* l){return l->m_tickIndex+(rec.active()?practiceOffset:0);}
fsrec::Clip clip;
fsrec::Playback bot;
std::vector<fsrec::Point> points;
bool prior=false, hadInput=false, injecting=false;
void sendJump(GJBaseGameLayer* l,bool down){
    injecting=true;l->handleButton(down,1,true);injecting=false;
}
fsrec::Scan scan;
int failedTick=0;
size_t failedCursor=0;
bool editedHold=false;
void noteHoldFailure(int tick){
    failedTick=0;
    if(bot.held && bot.cursor && bot.cursor<clip.edges.size() &&
       clip.edges[bot.cursor-1].tick+48<tick && tick<clip.edges[bot.cursor].tick){
        failedTick=tick;failedCursor=bot.cursor;
        log::warn("Hold spans failure tick={} down={} up={}",tick,clip.edges[bot.cursor-1].tick,clip.edges[bot.cursor].tick);
    }
}
int scanSpeed=1;
fsrec::Agreement agreement;
double scanBudget=0;
std::chrono::steady_clock::time_point started;
std::vector<fsrec::Point> reference;
#include "Live.hpp"
fsrec::Clip original;
std::vector<Part> sourceParts;
bool originalExternal=false,pending=false;
unsigned generation=0;
void restore(){
    ++generation;pending=false;
    clip=std::move(original);parts=std::move(sourceParts);externalClip=originalExternal;
    partIdx=0;scan.active=false;
}
void hud(CCNode* l){
    if(!l)return;
    if(auto old=l->getChildByID("framesense-count"))old->removeFromParent();
    if(!scan.active&&!scan.done)return;
    std::string text;
    if(scan.active)text=scan.delta?fmt::format("Scan  {} / {}    {:+} f",scan.index+1,scan.rows.size(),scan.delta):"Scan   /   Baseline";
    else{
        auto rows=scan.rows;
        auto limited=std::any_of(rows.begin(),rows.end(),[](auto w){return w.limited;});
        text=fmt::format("24h   {}{:.4g} sigma/s",limited?"<= ":"",fsrec::precision(rows));
        std::stable_sort(rows.begin(),rows.end(),[](auto a,auto b){return a.width()<b.width();});
        for(size_t i=0;i<std::min<size_t>(8,rows.size());++i){
            auto w=rows[i];text+=fmt::format("\n{:.2f}s     {}{} f",w.time,w.limited?">=":"",w.width());
        }
        if(rows.size()>8)text+=fmt::format("\n+{} more",rows.size()-8);
    }
    auto size=CCDirector::get()->getWinSize();
    auto label=CCLabelBMFont::create(text.c_str(),"chatFont.fnt");label->limitLabelWidth(106,.68f,.4f);
    label->setAnchorPoint({1,1});label->setPosition({size.width-17,size.height-96});
    auto box=CCScale9Sprite::create("square02b_001.png");
    float w=label->getScaledContentWidth()+12,h=label->getScaledContentHeight()+10;
    box->setContentSize({w*3,h*3});box->setScale(1.f/3);
    box->setColor(ccc3(19,22,27));box->setOpacity(217);
    box->setAnchorPoint({1,1});box->setPosition({size.width-12,size.height-92});
    box->setID("framesense-count");l->addChild(box,95);
    label->setScale(label->getScale()*3);label->setPosition({(w-6)*3,(h-5)*3});
    label->setColor(ccc3(148,238,216));box->addChild(label);
}
bool stepScan(PlayLayer* l,bool success){
    if(!success && !scan.delta)noteHoldFailure(l->m_tickIndex);
    if(success && !scan.delta && bot.firstDrift>=0){
        // Verify a complete surviving run from zero before testing any shifts.
        auto start=size_t(clip.first/2);
        if(reference.size()!=start+clip.samples.size() || bot.checked!=clip.samples.size() ||
           bot.cursor!=clip.edges.size() || bot.held)success=false;
        else{
            log::info("Practice drift at {} - verifying uninterrupted path",bot.firstDrift);
            clip.samples.assign(reference.begin()+start,reference.end());
            clip.resumeAfter=-1;
            reference.clear();pending=false;++generation;
            bot.reset();bot.armed=true;
            return true;
        }
    }
    if(scan.delta){
        auto verdict=agreement.observe(success);
        if(verdict!=fsrec::Agreement::Confirmed){
            bool held=bot.held;
            ++generation;pending=false;bot.reset();
            if(held)sendJump(l,false);
            if(verdict==fsrec::Agreement::Conflict){
                log::warn("Unstable scan click={} shift={} second={}",scan.index+1,scan.delta,success);
                restore();hud(l);
                Notification::create("Inconsistent trials - no score",NotificationIcon::Error)->show();
                return false;
            }
            bot.armed=true;
            return true;
        }
    }
    log::info("Scan click={} shift={} survived={}",scan.index+1,scan.delta,success);
    bool release=bot.held;bot.reset();if(release)sendJump(l,false);
    pending=false;++generation;
    if(!scan.next(success)){
        restore();hud(l);
        if(scan.done)log::info("Scan complete clicks={} precision={} speed={} ms={} firstWidth={}",scan.rows.size(),fsrec::precision(scan.rows),scanSpeed,std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-started).count(),scan.rows.front().width());
        Notification::create(scan.done?"Analysis complete":failedTick?"Baseline died during hold - try Repair":"Baseline died - check replay",NotificationIcon::Info)->show();
        return false;
    }
    scan.build(clip,parts);externalClip=true;bot.armed=true;hud(l);return true;
}
void queueTrial(PlayLayer* l){
    if(pending)return;
    pending=true;
    Loader::get()->queueInMainThread([l,id=generation]{
        if(id!=generation||!scan.active||PlayLayer::get()!=l)return;
        if(!l->m_player1||l->m_player1->m_isDead)return;
        if(stepScan(l,true))l->resetLevel();
        else if(l->canPauseGame())l->pauseGame(false);
    });
}
void cancel(GJBaseGameLayer* l,const char* why){
    if(!bot.running && !bot.armed)return;
    bool release=bot.held;
    log::info("Playback {} tick={} inputs={}/{} positions={}/{}",why,l->m_tickIndex,bot.cursor,clip.edges.size(),bot.checked,clip.samples.size());
    bot.reset();
    if(scan.active){restore();hud(PlayLayer::get());}
    if(release)sendJump(l,false);
    Notification::create(why,NotificationIcon::Info)->show();
}
const char* mode(PlayerObject* p) {
    if(!p) return "unknown";
    if(p->m_isShip) return "ship";
    if(p->m_isDart) return "wave";
    if(p->m_isBall||p->m_isRobot||p->m_isSpider||p->m_isBird||p->m_isSwing) return "other";
    return "cube";
}
fsrec::Stamp stamp(GJBaseGameLayer* l) {
    auto const& s=l->m_gameState;
    return {recordTick(l),s.m_currentProgress,s.m_levelTime,s.m_timeWarp,l->m_attempts,
            l->m_isPracticeMode,l->m_isBetweenSteps,mode(l->m_player1)};
}
auto replayDir(){return dirs::getGameDir()/"replays"/"FrameSense";}
bool save() {
    if(rec.events.empty()) return true;
    auto dir=Mod::get()->getSaveDir()/"segments";
    std::error_code ec;
    std::filesystem::create_directories(dir,ec);
    auto id=std::chrono::system_clock::now().time_since_epoch().count();
    auto name=fmt::format("level-{}-{}.csv",rec.level,id);
    if(ec||!rec.write(dir/name)) {
        log::error("Recorder save failed, retaining data in memory");
        return false;
    }
    log::info("Saved {} events to {}",rec.events.size(),name);
    rec.events.clear();
    return true;
}
void finish(PlayLayer* p,const char* why) {
    if(rec.active()){
        // Manual restart can split the first physics step into respawn-only
        // substeps. Replay an ordinary step only if it contains no input.
        for(auto const& e:rec.events){
            if(std::string_view(e.kind)!="practice_resume")continue;
            int tick=e.state.tick+2;
            auto begin=std::lower_bound(parts.begin(),parts.end(),tick,[](auto const& a,int t){return a.tick<t;});
            auto end=begin;float total=0;bool input=false;
            while(end!=parts.end()&&end->tick==tick){
                if(end->edge==-1)total+=end->dt;
                if(end->edge>=0)input=true;
                ++end;
            }
            if(!input && begin!=end && std::abs(total-.25f)>.00001f){
                *begin={tick,.25f,-1};parts.erase(begin+1,end);
                log::info("Practice normalized respawn tick={} dt={}",tick,total);
            }
        }
        auto end=stamp(p);
        if(!points.empty() && std::string_view(why)=="complete")end.tick=points.back().tick;
        if(!points.empty() && !rec.events.empty() && (rec.events.back().held&1) &&
           (std::string_view(why)=="complete" || std::string_view(why)=="stop")){
            auto tick=points.back().tick;
            end.tick=tick;
            rec.input(end,1,true,false);
            parts.push_back({tick,0,0});
        }
        rec.stop(why,end);
        practiceMarks.clear();practiceOffset=0;
        clip.capture(rec,std::move(points),prior);
        if(clip.ready() && !parts.empty() && parts.front().tick==0){
            for(auto& part:parts){if(part.tick!=0)break;part.tick=2;}
            for(auto& e:clip.edges){if(e.tick!=0)break;e.tick=2;}
        }
        if(clip.ready() && p->m_level){
            if(auto sp=p->m_startPosObject){
                clip.positioned=true;clip.startX=sp->getPositionX();clip.startY=sp->getPositionY();
            }else clip.origin=true;
            try{
                auto file=fsrec::saveFsr(replayDir(),p->m_level->m_levelName.c_str(),std::max(0,rec.level),clip,parts,recordedFPS);
                auto u=file.filename().u8string();std::string name(u.begin(),u.end());
                log::info("Saved macro {}",name);
                Notification::create("Saved "+name,NotificationIcon::Success)->show();
            }catch(std::exception const& ex){
                log::error("FSR save failed {}",ex.what());
                Notification::create(ex.what(),NotificationIcon::Error)->show();
            }
        }else Notification::create(clip.issue,NotificationIcon::Error)->show();
        log::info("Clip ticks {}..{}, edges {}, samples {}, status {}",clip.first,clip.last,clip.edges.size(),clip.samples.size(),clip.ready()?"ready":clip.issue);
    }
    if(!save()) Notification::create("Save failed - retry in pause",NotificationIcon::Error)->show();
}
}
class $modify(FSInput,GJBaseGameLayer) {
    void update(float dt){
        auto l=PlayLayer::get();
        auto id=generation;
        auto ready=[&]{
            return scan.active && bot.running && !pending && id==generation &&
                l && l==PlayLayer::get() && static_cast<GJBaseGameLayer*>(this)==l &&
                !l->m_isPaused && !m_levelEndAnimationStarted && m_player1 && !m_player1->m_isDead;
        };
        if(clip.positioned || !ready() || !(dt>0))return GJBaseGameLayer::update(dt);
        // Wall time controls throughput only. Every trial uses the same step size.
        bool turbo=scanSpeed==5;
        if(!turbo)scanBudget+=std::min(dt,.1f)*240.0*scanSpeed;
        auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(24);
        for(int i=0;i<32768 && ready();++i){
            if(!turbo){
                if(scanBudget<1.)break;
                scanBudget-=1.;
            }
            GJBaseGameLayer::update(1.f/240.f);
            if((i&31)==31 && std::chrono::steady_clock::now()>=until)break;
        }
    }
    int checkCollisions(PlayerObject* pl,float dt,bool ignoreDamage){
        if(rec.active() && static_cast<GJBaseGameLayer*>(this)==PlayLayer::get() && pl==m_player1 && !parts.empty() && parts.back().tick==recordTick(this)){
            if(parts.back().dt!=0.25f && parts.size()<500)log::info("Collision tick={} dt={} ignore={}",m_tickIndex,dt,ignoreDamage);
            parts.push_back({recordTick(this),dt,ignoreDamage?-3:-2});
        }
        return GJBaseGameLayer::checkCollisions(pl,dt,ignoreDamage);
    }
    void processCommands(float dt,bool half,bool last) {
        auto layer=static_cast<GJBaseGameLayer*>(this);
        bool enabled=rec.active() && layer==PlayLayer::get();
        if(enabled) rec.begin(stamp(layer));
        if(layer==PlayLayer::get() && bot.running){
            if(!scan.active && m_player1 && bot.cursor && clip.edges[bot.cursor-1].down &&
               m_tickIndex==clip.edges[bot.cursor-1].tick+2)
                log::info("After jump tick={} x={} y={}",m_tickIndex,m_player1->getPositionX(),m_player1->getPositionY());
            if(scan.active && m_player1 && m_player1->m_isDead)return GJBaseGameLayer::processCommands(dt,half,last);
            if(scan.active && m_tickIndex>scan.stop && bot.cursor==clip.edges.size()){
                queueTrial(PlayLayer::get());return GJBaseGameLayer::processCommands(dt,half,last);
            }
            if(!m_player1 || m_player1->m_isDead || half || m_gameState.m_isDualMode ||
               m_gameState.m_timeWarp!=1 || std::abs(dt-1.f/240.f)>0.000001f)
            {
                if(!scan.active && m_player1 && m_player1->m_isDead)noteHoldFailure(m_tickIndex);
                log::warn("Replay tick={} dead={} half={} dual={} warp={} dt={}",m_tickIndex,!m_player1||m_player1->m_isDead,half,m_gameState.m_isDualMode,m_gameState.m_timeWarp,dt);
                cancel(layer,!m_player1?"Player missing":m_player1->m_isDead?(failedTick?"Died during hold - try Repair":"Replay hit obstacle"):half?"Partial physics step":m_gameState.m_isDualMode?"Dual mode unsupported":m_gameState.m_timeWarp!=1?"Time warp unsupported":"Physics step changed");
            }
            else if(clip.positioned && m_tickIndex==2 && std::abs(m_player1->getPositionX()-clip.startX)>64.f)
                cancel(layer,"Start Pos not applied - reselect marker");
            else if(!single(layer))cancel(layer,"Single player only");
            else if(externalClip){
                if(m_tickIndex!=bot.previous+2)cancel(layer,"Unexpected tick");
                else bot.previous=m_tickIndex;
            }
            else if(!bot.match(clip,{m_tickIndex,m_player1->getPositionX(),m_player1->getPositionY()}))
            {
                if(bot.checked<clip.samples.size())log::info("Drift expected {} {} actual {} {} next {}",clip.samples[bot.checked].x,clip.samples[bot.checked].y,m_player1->getPositionX(),m_player1->getPositionY(),bot.cursor<clip.edges.size()?clip.edges[bot.cursor].tick:-1);
                cancel(layer,"Replay out of sync");
            }else if(bot.firstDrift==m_tickIndex){
                log::info("Practice path changed at tick={} - keeping original input times",m_tickIndex);
            }
        }
        if(scan.active&&bot.running&&layer==PlayLayer::get()&&m_player1&&m_tickIndex>0){
            if(!scan.delta)reference.push_back({m_tickIndex,m_player1->getPositionX(),m_player1->getPositionY()});
            else if(m_tickIndex<=std::min(original.edges[2*scan.index].tick,clip.edges[2*scan.index].tick)){
                auto i=size_t(m_tickIndex/2-1);
                if(i>=reference.size()||reference[i].tick!=m_tickIndex||
                    std::abs(reference[i].x-m_player1->getPositionX())>.001f||
                    std::abs(reference[i].y-m_player1->getPositionY())>.001f)
                    cancel(layer,"Scan drift - retry at 1x");
            }
        }
        if(enabled && m_player1){
            if(half || m_gameState.m_isDualMode || m_isPlatformer || std::abs(dt-1.f/240.f)>0.000001f)
                rec.mark("irregular_step",stamp(layer));
            points.push_back({recordTick(this),m_player1->getPositionX(),m_player1->getPositionY()});
        }
        GJBaseGameLayer::processCommands(dt,half,last);
        if(layer==PlayLayer::get() && bot.running){
            if(!scan.active && m_tickIndex==clip.last && (externalClip || bot.checked==clip.samples.size()) && bot.cursor==clip.edges.size()) cancel(layer,"Playback finished");
        }
        if(enabled && layer==PlayLayer::get()) rec.end(m_player1 && m_player1->m_isDead,stamp(layer));
    }
    void handleButton(bool down,int button,bool p1) {
        if(static_cast<GJBaseGameLayer*>(this)==PlayLayer::get() && !injecting){
            if(down){hadInput=true;cancel(this,"Manual input");}
            if(button==1 && single(this)){
                bool old=jumpHeld[0]||jumpHeld[1];
                jumpHeld[p1?0:1]=down;
                bool now=jumpHeld[0]||jumpHeld[1];
                if(old!=now){
                    if(rec.active() && (now || std::any_of(parts.rbegin(),parts.rend(),[](auto p){return p.edge==1;})))
                        parts.push_back({recordTick(this),0,now?1:0});
                    rec.input(stamp(this),1,true,now);
                }
            }else if(!single(this))rec.input(stamp(this),button,p1,down);
        }
        GJBaseGameLayer::handleButton(down,button,p1);
    }
};
class $modify(FSPlayer,PlayerObject) {
    static void onModify(auto& self){
        (void)self.setHookPriority("PlayerObject::update",100000);
    }
    void update(float dt){
        auto l=PlayLayer::get();
        if(!l || l->m_player1!=this)return PlayerObject::update(dt);
        int tick=recordTick(l);
        if(rec.active()){
            // A manual R during a split command can carry the leftover fraction
            // of the discarded attempt into the first new full physics step.
            if(practiceRecording() && tick==resumeTick && dt>.25f && dt<=.5f){
                log::info("Practice removed restart carry tick={} dt={}",tick,dt);
                dt=.25f;
            }
            if(practiceRecording() && tick==resumeTick){
                resumeTick=-1;
                // The checkpoint input mask can disagree with the restored player.
                auto held=m_holdingButtons.find(1);
                if(held!=m_holdingButtons.end() && !held->second && (jumpHeld[0]||jumpHeld[1])){
                    jumpHeld[0]=jumpHeld[1]=false;
                    parts.push_back({tick,0,0});
                    rec.input(stamp(l),1,true,false);
                    log::info("Practice release reconciled tick={}",tick);
                }
            }
            parts.push_back({tick,dt,-1});
            if(dt!=0.25f && parts.size()<500)log::info("Ground={} buffered={} vy={}",m_isOnGround,m_jumpBuffered,m_yVelocity);
            if(parts.size()<6 || (parts.size()>1 && parts[parts.size()-2].edge>=0) || std::abs(dt-0.25f)>0.00001f)
                if(parts.size()<500)log::info("Part tick={} dt={} prev={}",tick,dt,parts.size()>1?parts[parts.size()-2].edge:-1);
        }
        if(!bot.running || tick<=clip.first || partIdx>=parts.size())return PlayerObject::update(dt);
        if(externalClip && parts[partIdx].tick>tick)return PlayerObject::update(dt);
        auto end=partIdx;
        float total=0;
        while(end<parts.size() && parts[end].tick==tick){if(parts[end].edge==-1)total+=parts[end].dt;++end;}
        if(end==partIdx || !std::isfinite(total) || std::abs(total-dt)>0.00001f){
            log::info("Step {} expected tick={} dt={} actual={}",tick,parts[partIdx].tick,total,dt);
            cancel(l,"Step mismatch");return PlayerObject::update(dt);
        }
        auto y0=getPositionY();
        auto inverted=m_isUpsideDown;
        auto initial=partIdx;
        bool flat=m_isOnGround && !m_isOnSlope && !m_isDashing && !bot.held &&
            m_yVelocity==0 && std::string_view(mode(this))=="cube";
        while(partIdx<end){
            auto part=parts[partIdx++];
            if(!scan.active && part.dt!=0.25f && part.edge==-1)log::info("Replay ground={} buffered={} vy={}",m_isOnGround,m_jumpBuffered,m_yVelocity);
            if(part.edge<=-2){
                if(partIdx<end && bot.running)l->checkCollisions(this,part.dt,part.edge==-3);
            }
            else if(part.edge==-1)PlayerObject::update(part.dt);
            else if(bot.running && bot.cursor<clip.edges.size() && clip.edges[bot.cursor].tick==tick && clip.edges[bot.cursor].down==bool(part.edge)){
                if(part.edge==1 && flat && !m_isOnGround && !m_isDead && !m_isOnSlope &&
                   !m_isDashing && inverted==m_isUpsideDown && parts[initial].edge==-1 &&
                   partIdx<=initial+3 && (partIdx==initial+2 || parts[initial+1].edge<=-2) &&
                   fsrec::lostFlatContact(parts[initial].dt,y0,getPositionY(),m_yVelocity,inverted)){
                    if(!scan.active || !scan.delta)log::info("Flat contact tick={} dt={} y={} vy={}",tick,parts[initial].dt,y0,m_yVelocity);
                    m_isOnGround=true;
                    m_yVelocity=0;
                }
                bot.held=part.edge;++bot.cursor;sendJump(l,bot.held);
                if(bot.held)timingHit(l,(bot.cursor-1)/2);
            }
        }
        if(!scan.active && bot.running && tick==clip.last)cancel(l,bot.cursor==clip.edges.size()?"Playback finished":"Input mismatch");
    }
};
class $modify(FSPlay,PlayLayer) {
    void destroyPlayer(PlayerObject* player,GameObject* hazard){
        bool trial=scan.active && bot.running && !pending && player && player==m_player1 &&
            !player->m_isDead && !m_isPaused && !m_levelEndAnimationStarted && PlayLayer::get()==this;
        auto id=generation;
        PlayLayer::destroyPlayer(player,hazard);
        if(!trial || id!=generation || !scan.active || !bot.running || PlayLayer::get()!=this ||
           player!=m_player1 || !player->m_isDead || m_isPaused || m_levelEndAnimationStarted)return;
        // Only shorten the engine's queued respawn. Keep its callback and
        // run it outside collision processing, on the next action update.
        auto seq=typeinfo_cast<CCSequence*>(getActionByTag(16));
        if(!seq || !typeinfo_cast<CCDelayTime*>(seq->m_pActions[0])){
            log::info("Scan respawn: using game delay");
            return;
        }
        auto cb=typeinfo_cast<CCCallFunc*>(seq->m_pActions[1]);
        if(!cb || cb->getTargetCallback()!=this || seq->getDuration()<=.001f)return;
        log::info("Scan respawn skipped delay={}",seq->getDuration());
        seq->setDuration(.001f);
    }
    CheckpointObject* createCheckpoint(){
        auto cp=PlayLayer::createCheckpoint();
        if(cp && rec.active()){
            practiceMarks[cp]=rec.snapshot(points.size(),parts.size());
            log::info("Practice mark tick={} samples={}",recordTick(this),points.size());
        }
        return cp;
    }
    void storeCheckpoint(CheckpointObject* cp){
        // Some integrations store a checkpoint without calling our create hook.
        if(cp && practiceRecording())
            practiceMarks[cp]=rec.snapshot(points.size(),parts.size());
        PlayLayer::storeCheckpoint(cp);
    }
    void togglePracticeMode(bool enabled){
        if(rec.active() && enabled!=m_isPracticeMode){
            log::info("Recording switch practice={} tick={}",enabled,recordTick(this));
            if(!enabled && m_isPracticeMode && !points.empty() && !parts.empty()){
                // Leaving practice restarts from zero. Preserve the completed prefix.
                finish(this,"stop");
            }
        }
        PlayLayer::togglePracticeMode(enabled);
    }
    void resetLevel() {
        if(scan.active&&bot.running&&m_player1&&m_player1->m_isDead)stepScan(this,pending);
        if(bot.running)cancel(this,"Restarted");
        hadInput=false;jumpHeld[0]=jumpHeld[1]=false;
        loadedMark.reset();unknownMark=false;
        if(bot.armed && m_isPracticeMode)removeAllCheckpoints();
        rec.mark("before_reset",stamp(this));
        clearBoard(this);
        PlayLayer::resetLevel();
        if(practiceRecording() && m_isPracticeMode){
            if(unknownMark){
                // Never clear the player's checkpoints or recurse into another reset.
                log::warn("Untracked practice checkpoint - keeping the game checkpoint and diagnostic CSV");
                finish(this,"unknown_checkpoint");
                Notification::create("Old checkpoint - record from the selected start",NotificationIcon::Info)->show();
                return;
            }
            if(loadedMark){
                auto cp=*loadedMark;
                practiceOffset=cp.tick-m_tickIndex;
                resumeTick=cp.tick+2;
                points.resize(cp.points);parts.resize(cp.parts);
                rec.rewindPractice(cp,stamp(this));
                jumpHeld[0]=(cp.held&1)!=0;jumpHeld[1]=false;
                std::erase_if(practiceMarks,[&](auto const& kv){return kv.second.tick>cp.tick || kv.second.events>cp.events || kv.second.parts>cp.parts || kv.second.points>cp.points;});
                log::info("Practice rewind tick={} raw={} samples={} held={}",cp.tick,m_tickIndex,points.size(),cp.held);
            }else{
                practiceOffset=-m_tickIndex;resumeTick=-1;practiceMarks.clear();points.clear();parts.clear();prior=false;
                int id=rec.level;rec={};auto first=stamp(this);first.tick=0;rec.start(id,first);
                log::info("Practice fresh start tick={}",m_tickIndex);
            }
        }else if(rec.active() && !m_isPracticeMode){
            practiceOffset=-m_tickIndex;resumeTick=-1;practiceMarks.clear();
            int id=rec.level;points.clear();parts.clear();prior=false;
            rec={};auto first=stamp(this);first.tick=0;rec.start(id,first);
        }else rec.boundary("reset",stamp(this));
        if(bot.armed && clip.origin && m_startPosObject){cancel(this,"Select Start Pos 0");return;}
        if(bot.armed && clip.positioned && (!m_startPosObject ||
           std::abs(m_startPosObject->getPositionX()-clip.startX)>.01f ||
           std::abs(m_startPosObject->getPositionY()-clip.startY)>.01f)){
            cancel(this,"Select matching Start Pos");return;
        }
        if(bot.armed){scanBudget=0;partIdx=0;bot.start();board(this);log::info("Playback started");}
    }
    void loadFromCheckpoint(CheckpointObject* cp) {
        // A Start Pos restart restores the engine's initial checkpoint before
        // resetLevel returns. No input has been dispatched while armed.
        bool markerReset=bot.armed && m_startPosObject && (m_loadingStartPosition || !m_checkpointArray || !m_checkpointArray->count());
        if(!markerReset)cancel(this,"Checkpoint");
        if(practiceRecording()){
            loadedMark.reset();unknownMark=false;
            auto it=practiceMarks.find(cp);
            if(it!=practiceMarks.end() && rec.canRestore(it->second,points.size(),parts.size()))
                loadedMark=it->second;
            else if(m_loadingStartPosition || (m_startPosObject && (!m_checkpointArray || !m_checkpointArray->count()))){
                log::info("Practice Start Pos restored");
            }else{
                unknownMark=true;
                log::warn("Unknown practice checkpoint count={} start={}",m_checkpointArray?m_checkpointArray->count():0,m_startPosObject!=nullptr);
            }
        }
        PlayLayer::loadFromCheckpoint(cp);
        rec.boundary("checkpoint",stamp(this));
    }
    void resume() {
        rec.mark("resume",stamp(this));
        PlayLayer::resume();
        if(scan.done)hud(this);
    }
    void playEndAnimationToPos(CCPoint pos){
        if(rec.active())finish(this,"complete");
        if(bot.running && bot.cursor<clip.edges.size()){
            cancel(this,"Early finish - check Start Pos");
        }
        if(scan.active && bot.running && bot.cursor==clip.edges.size()){
            queueTrial(this);return;
        }
        PlayLayer::playEndAnimationToPos(pos);
    }
    void levelComplete() {
        cancel(this,"Level complete");finish(this,"complete");
        PlayLayer::levelComplete();
    }
    void onQuit() {
        cancel(this,"Quit");scan={};failedTick=0;editedHold=false;finish(this,"quit");externalClip=false;jumpHeld[0]=jumpHeld[1]=false;parts.clear();clip={};hadInput=false;points.clear();
        tones.close();
        PlayLayer::onQuit();
        if(rec.events.empty()) rec=fsrec::Recorder{};
    }
};
#include "Desk.hpp"
class $modify(FSPause,PauseLayer) {
    void toggleRecord(CCObject*) {
        auto p=PlayLayer::get();
        if(!p || !p->m_level) return;
        if(!rec.active() && !single(p)){Notification::create("Single player only",NotificationIcon::Error)->show();return;}
        if(!rec.active() && rec.events.empty()) {
            clearBoard(p);scan={};failedTick=0;editedHold=false;hud(this);hud(p);externalClip=false;clip={};parts.clear();points.clear();prior=hadInput;
            practiceOffset=0;resumeTick=-1;practiceMarks.clear();
            recordedFPS=gameFPS();
            rec.start(p->m_level->m_levelID.value(),stamp(p));
            log::info("Recorder started at tick {}",p->m_tickIndex);
            Notification::create(fmt::format("Recording / {} / 240 Hz",rateLabel(recordedFPS)),NotificationIcon::Success)->show();
            if(p->m_isPracticeMode && p->m_startPosObject){p->removeAllCheckpoints();PauseLayer::onRestart(nullptr);}
            else if(p->m_isPracticeMode)PauseLayer::onRestartFull(nullptr);
            else if(prior || p->m_startPosObject)PauseLayer::onRestart(nullptr);
        } else {
            finish(p,"stop");
            // finish reports the actual macro save result.
        }
    }
    void playClip(CCObject* sender){
        auto p=PlayLayer::get();
        if(!p)return;
        if(rec.active() || !rec.events.empty() || !clip.ready() || p->m_isPlatformer){
            auto msg=rec.active()?"Stop recording first":!clip.ready()?clip.issue:std::string("Classic levels only");
            Notification::create(msg,NotificationIcon::Error)->show();return;
        }
        auto sp=p->m_startPosObject;
        if((clip.origin && sp) || (clip.positioned && (!sp ||
            std::abs(sp->getPositionX()-clip.startX)>.01f || std::abs(sp->getPositionY()-clip.startY)>.01f))){
            if(scan.active){restore();hud(p);}
            Notification::create(clip.origin?"Select Start Pos 0":fmt::format("Select Start Pos X {:.0f}",clip.startX),NotificationIcon::Error)->show();
            return;
        }
        failedTick=0;
        bot.reset();bot.armed=true;
        log::info("Playback armed");
        if(p->m_isPracticeMode && !clip.positioned)PauseLayer::onRestartFull(sender);
        else PauseLayer::onRestart(sender);
    }

    void importReplay(std::filesystem::path path){
        auto p=PlayLayer::get();
        if(!single(p)||rec.active()||!rec.events.empty()){
            Notification::create("Stop recording first",NotificationIcon::Error)->show();return;
        }
        WeakRef<FSPause> weak(this);
        try{
                bool native=!_wcsicmp(path.extension().c_str(),L".fsr");
                auto m=std::make_shared<fsrec::Macro>(native?fsrec::readFsr(path):fsrec::readGdr(path));
                auto layer=PlayLayer::get();if(!layer||!layer->m_level)return;
                auto level=layer->m_level;
                bool mismatch=m->level && level->m_levelID.value()>0 ? m->level!=level->m_levelID.value() :
                    !m->name.empty() && m->name!=level->m_levelName.c_str();
                auto name=m->name.substr(0,40);
                for(auto& c:name)if(c<' '||c=='<'||c=='>')c='?';
                auto info=fmt::format("<cg>{}</c>\n<cy>{}</c>  /  Game target {}  /  240 Hz\n{} inputs  /  {:.2f} s replay{}{}",
                    name,rateLabel(m->rate),rateLabel(gameFPS()),m->clip.edges.size(),m->clip.last/480.,
                    m->closed?"\nFinal release added":"",
                    mismatch?"\n<cr>Different level - check before playing!</c>":"");
                if(m->clip.origin)info+="\nStart Pos  0";
                if(m->clip.positioned)info+=fmt::format("\nStart Pos  {:.1f}, {:.1f}",m->clip.startX,m->clip.startY);
                createQuickPopup(native?"FrameSense":"Mega Hack",info,"Cancel","Load",[weak,m](FLAlertLayer*,bool yes){
                    auto view=weak.lock();
                    if(!yes||!view||!view->getParent()||rec.active()||bot.running||bot.armed)return;
                    clearBoard(PlayLayer::get());scan={};failedTick=0;editedHold=false;hud(view.operator->());hud(PlayLayer::get());recordedFPS=m->rate;clip=std::move(m->clip);parts=std::move(m->schedule);externalClip=true;partIdx=0;
                    
                    log::info("Imported macro rate={} events={} same-step={}",m->rate,clip.edges.size(),m->collapsed);
                    Notification::create("Replay loaded - press Play",NotificationIcon::Success)->show();
                });
            }catch(std::exception const& e){Notification::create(e.what(),NotificationIcon::Error)->show();}
    }
    void customSetup(){
        if(auto p=PlayLayer::get())cancel(p,"Paused");
        PauseLayer::customSetup();
        if(auto p=PlayLayer::get())rec.mark("pause",stamp(p));
        if(scan.done){
            if(auto p=PlayLayer::get())if(auto h=p->getChildByID("framesense-count"))h->setVisible(false);
            hud(this);
        }
        launcher(this,false,[this]{openDesk();});
    }
    void openDesk(){

        std::string keys="LMB";
        if(auto bindings=Loader::get()->getLoadedMod("geode.custom-keybinds")){
            for(auto id:{"jump-p1","jump-p2"}){
                auto setting=cast::typeinfo_pointer_cast<KeybindSetting>(bindings->getSetting(id));
                if(!setting)continue;
                for(auto const& bind:setting->getValue()){
                    auto key=bind.toString();
                    if(key.find("Controller")==std::string::npos && key!="Unknown" && !key.empty())keys+="  "+key;
                }
            }
        }else keys="Game bindings";
        WeakRef<FSPause> weak(this);
        auto d=new Desk();d->autorelease();
        d->load=[weak](auto p){if(auto v=weak.lock();v&&v->getParent())v->importReplay(p);};
        auto execute=[weak](int i){
            if(auto v=weak.lock();v&&v->getParent()){
                if(!i)v->toggleRecord(nullptr);
                else if(i==1)v->playClip(nullptr);
                else if(i==4){
                    fsrec::Scan fix;
                    if(!failedTick || rec.active() || !rec.events.empty() ||
                       !fix.begin(clip,parts,externalClip,recordedFPS?recordedFPS:240.) ||
                       !fix.shortenHold(failedCursor,failedTick)){
                        Notification::create("No repairable hold",NotificationIcon::Info)->show();return;
                    }
                    fix.stop=clip.last;
                    fix.build(clip,parts);externalClip=true;editedHold=true;failedTick=0;
                    scan={};clearBoard(PlayLayer::get());hud(PlayLayer::get());
                    Notification::create("Testing edited replay - file unchanged",NotificationIcon::Info)->show();
                    v->playClip(nullptr);
                }
                else v->analyze();
            }
        };
        d->run=[execute](int i){
            double target=gameFPS();
            if(i && clip.ready() && !rec.active() && (!recordedFPS || !target || std::abs(recordedFPS-target)>.01)){
                auto msg=fmt::format("Replay   <cy>{}</c>\nGame target   {}\nPhysics   240 Hz\n{}",
                    rateLabel(recordedFPS),rateLabel(target),recordedFPS?"Check the FPS before continuing.":"Legacy replay. Analysis assumes 240 FPS.");
                createQuickPopup("Check FPS",msg,"Cancel",i==1?"Play anyway":"Analyze anyway",
                    [execute,i](FLAlertLayer*,bool yes){if(yes)execute(i);});
                return;
            }
            execute(i);
        };
        d->open(keys);
    }
    void analyze(){
        auto p=PlayLayer::get();
        if(!single(p)||rec.active()||!rec.events.empty()||!clip.ready()){
            std::string why=!single(p)?"Single player classic levels only":rec.active()?"Use Stop & save first":!rec.events.empty()?"Retry saving first":clip.issue;
            Notification::create(why,NotificationIcon::Error)->show();return;
        }
        if(!scan.begin(clip,parts,externalClip,recordedFPS?recordedFPS:240.)){
            log::warn("Scan rejected inputs={} parsed={} parts={}",clip.edges.size(),scan.events.size(),parts.size());
            Notification::create("Unsupported or overlapping inputs",NotificationIcon::Error)->show();return;
        }
        reference.clear();agreement={};started=std::chrono::steady_clock::now();
        scanSpeed=Mod::get()->getSettingValue<bool>("turbo")?5:int(Mod::get()->getSettingValue<int64_t>("scan-speed"));
        if(clip.positioned){
            scanSpeed=1;
            Notification::create("Start Pos / real-time analysis",NotificationIcon::Info)->show();
        }
        log::info("Starting scan speed={} startX={} end={}",scanSpeed,clip.startX,clip.last);
        original=clip;sourceParts=parts;originalExternal=externalClip;
        ++generation;pending=false;
        hud(p);playClip(nullptr);
    }
};
