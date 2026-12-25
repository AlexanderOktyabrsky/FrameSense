fsrec::Counts counts;
ccColor3B tint(int i){
    auto b=fsrec::bands[i];return ccc3(b.r,b.g,b.b);
}
void clearBoard(PlayLayer* l){
    counts={};
    if(!l)return;
    if(auto old=l->getChildByID("framesense-live"))old->removeFromParent();
    if(l->m_objectLayer)if(auto old=l->m_objectLayer->getChildByID("framesense-markers"))old->removeFromParent();
}
fsrec::ToneOutput tones;
int playTone(int note){
    int level=int(Mod::get()->getSettingValue<int64_t>("timing-sound"));
    if(!level)return 0;
    if(!tones.prepare(Mod::get()->getResourcesDir()))return -1;
    return tones.play(note+9*int(Mod::get()->getSettingValue<int64_t>("tone-pack")),level);
}
void board(PlayLayer* l){
    if(!scan.done||scan.active||!l->m_objectLayer)return;
    auto world=CCNode::create();world->setID("framesense-markers");l->m_objectLayer->addChild(world,5000);
    auto panel=CCNode::create();panel->setID("framesense-live");l->addChild(panel,94);
    auto size=CCDirector::get()->getWinSize();
    panel->setPosition({9,size.height*.33f});
    panel->setVisible(Mod::get()->getSettingValue<bool>("show-board"));
    auto text=[&](std::string str,float x,float y,float anchor,float scale,ccColor3B color){
        auto t=CCLabelBMFont::create(str.c_str(),"bigFont.fnt");
        t->setAnchorPoint({anchor,.5f});t->setPosition({x,y});t->setScale(scale);
        t->setColor(color);panel->addChild(t);return t;
    };
    for(int row=0;row<9;++row){
        int i=row==8?9:row;
        float y=17.f*(4-row);
        text(std::string(i==9?"0-1":fsrec::bands[i].title)+":",0,y,0,.49f,tint(i));
        text("0",76,y,1,.49f,tint(i))->setTag(310+i);
    }
    auto footer=text("",0,-85,0,.3f,tint(0));footer->setTag(325);
    footer->setVisible(Mod::get()->getSettingValue<bool>("show-ms"));
    if(Mod::get()->getSettingValue<int64_t>("timing-sound")&&!tones.prepare(Mod::get()->getResourcesDir()))
        log::warn("FrameSense audio output unavailable");
}
void timingHit(PlayLayer* l,size_t idx){
    if(!scan.done||scan.active||idx>=scan.rows.size()||!l->m_objectLayer)return;
    auto panel=l->getChildByID("framesense-live");
    auto world=l->m_objectLayer->getChildByID("framesense-markers");
    if(!panel||!world)return;
    auto w=scan.rows[idx];
    int i=counts.add(idx,w.width(),w.limited);
    if(i<0)return;
    auto value=static_cast<CCLabelBMFont*>(panel->getChildByTag(310+i));
    if(value){
        value->setString(std::to_string(counts.totals[i]).c_str());
        value->limitLabelWidth(31,.49f,.2f);float scale=value->getScale();
        value->stopAllActions();value->setScale(scale*1.14f);
        value->runAction(CCScaleTo::create(.15f,scale));
    }
    auto ms=static_cast<CCLabelBMFont*>(panel->getChildByTag(325));
    ms->setString(fmt::format("{}{:.1f} ms",w.limited?">=":"",w.seconds()*1000.).c_str());
    ms->setColor(tint(i));ms->limitLabelWidth(76,.30f,.19f);
    if(Mod::get()->getSettingValue<bool>("show-dots")){
    auto p=l->m_player1;
    auto pos=world->convertToNodeSpace(p->getParent()->convertToWorldSpace(p->getPosition()));
    auto marker=CCNode::create();marker->setPosition(pos);world->addChild(marker);
    auto shape=CCDrawNode::create();marker->addChild(shape);
    auto rgb=tint(i);ccColor4F color={rgb.r/255.f,rgb.g/255.f,rgb.b/255.f,1.f};
    auto diskAt=[&](float radius,ccColor4F fill){
        CCPoint ring[64];
        for(int j=0;j<64;++j){
            float a=j*6.2831853f/64;
            ring[j]=CCPoint{radius*std::cos(a),radius*std::sin(a)};
        }
        shape->drawPolygon(ring,64,fill,0.f,fill);
    };
    diskAt(13.f,{.015f,.02f,.04f,1.f});
    diskAt(11.9f,color);
    diskAt(9.4f,{.035f,.045f,.075f,1.f});
    auto number=CCLabelBMFont::create((i==9?fmt::format("{}/8",int(w.width()*8)):fmt::format("{}{}",w.width(),w.limited?"+":"")).c_str(),"bigFont.fnt");
    number->limitLabelWidth(16.5f,.39f,.15f);
    marker->addChild(number);
    marker->setScale(.7f);marker->runAction(CCSequence::create(CCScaleTo::create(.065f,1.f),
        CCDelayTime::create(1.45f),CCScaleTo::create(.12f,.01f),CCRemoveSelf::create(),nullptr));
    }
    int channel=playTone(i==9?8:i==8?0:i);
    if(idx<3)log::info("Timing click={} width={} row={} count={} voice={}",idx+1,w.width(),fsrec::bands[i].title,counts.totals[i],channel);
}









