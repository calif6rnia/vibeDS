    // ---- connects the modules (included inside main())
    auto pushSettings=[&]{ const Settings s=store.snapshot(); session.setSettings(s); pad.setSettings(s); layout.setSettings(s); mic.setSettings(s); };
    pushSettings(); QObject::connect(&store,&SettingsStore::snapshotChanged,&app,pushSettings);
    // profile runtime handed to the render thread
    std::mutex profMx; ProfilePtr profRt; auto currentProfile=[&]{ std::lock_guard l(profMx); return profRt; };
    auto applyProfile=[&]{ const bool on=store.snapshot().profile_enabled; ProfilePtr p=on?profiles.runtime():nullptr; { std::lock_guard l(profMx); profRt=p; }
        store.setProfileValues(on&&p?profiles.settingsMap():QVariantMap{}); pad.setGameMap(on&&p?profiles.controlMap():QVariantMap{});
        CheatsModel::Codes codes=cheats.active(); if(p) codes.insert(codes.begin(),p->arCodes.begin(),p->arCodes.end()); session.setPatches(codes); };
    cheats.apply=[&](const CheatsModel::Codes&){ applyProfile(); };
    QObject::connect(&profiles,&ProfileManager::runtimeChanged,&app,applyProfile);
    QObject::connect(&profiles,&ProfileManager::enabledChanged,&app,[&]{ if(store.snapshot().profile_enabled!=profiles.enabled()) store.map()->insert("profile_enabled",profiles.enabled()),store.write("profile_enabled",profiles.enabled()); QTimer::singleShot(0,&app,applyProfile); });
    QObject::connect(&store,&SettingsStore::changed,&app,[&](const QString& k){ if(k=="profile_enabled"){ if(profiles.enabled()!=store.snapshot().profile_enabled) profiles.setEnabled(store.snapshot().profile_enabled); applyProfile(); } });
    library.hasProfile=[&](const QString& code,int rev){ return profiles.hasProfile(code,rev); }; library.profilesChanged();
    // per-frame input
    session.setInputProvider([&]{ auto in=pad.current(); mic.fill(in,pad.blowing()); return in; });
    QObject::connect(&mic,&MicInput::fileChosen,&app,[&](const QString& p){ store.map()->insert("snd_mic_file",p); store.write("snd_mic_file",p); }); QObject::connect(&mic,&MicInput::notice,&session,&SessionController::notice);
    QObject::connect(&session,&SessionController::stateChanged,&app,[&]{ mic.setGameRunning(session.state()=="running"); });
    session.onRumble=[&](int ms){ if(store.snapshot().in_rumble) pad.rumble(0.5,0.7,ms); };
    QObject::connect(&ctl,&AppController::menuOpenChanged,&app,[&]{ pad.setMenuOpen(ctl.menuOpen()); }); pad.setMenuOpen(ctl.menuOpen());
    // launch
    session.romCheck=[](const QString& rom){ RomInfo i; QString why; return parseRom(rom,i,&why)?QString():why.isEmpty()?QStringLiteral("This file is not a Nintendo DS game."):why; };
    session.savePathProvider=[&](const QString& rom){ return library.savePathFor(rom); };
    // the GBA slot
    gba.gameKey=[&](const QString& rom){ const auto m=library.infoForPath(rom); const QString c=m.value("gameCode").toString(); return m.value("homebrew").toBool()||c.size()!=4||c.contains('#')?QString():c; };
    session.gbaCardProvider=[&](const QString& rom){ return gba.cardFor(rom); }; g_findGbaCard=[&](GbaCard& c,std::string* e){ return gba.find(c,e); }; QObject::connect(&gba,&GbaSlot::notice,&session,&SessionController::notice);
    session.beforeBoot=[&](const QString& rom,std::function<void(float,const char*)> pg){ return profiles.prepare(rom,pg); };
    QElapsedTimer playClock; QString playing;
    auto endPlay=[&]{ if(!playing.isEmpty()&&playClock.isValid()) library.addPlayTime(playing,playClock.elapsed()/1000.0); playing.clear(); };
    QObject::connect(&session,&SessionController::stateChanged,&app,[&]{ const QString st=session.state();
        if(st=="loading"){ endPlay(); const QString rom=session.romPath(); const QVariantMap m=library.infoForPath(rom); session.setMeta(m.value("title").toString(),m.value("subtitle").toString(),m.value("icon").toString()); const QString code=m.value("gameCode").toString(); store.setGame(code.isEmpty()?QStringLiteral("####"):code); /* small programs without a code share one set of settings */ cheats.setGame(code); profiles.identify(rom); applyProfile(); }
        if(st=="idle"||st=="error"){ endPlay(); store.setGame({}); cheats.setGame({}); profiles.unload(); ctl.setMenuOpen(true); } });   // no game: no profile, and none of its settings
    QObject::connect(&session,&SessionController::launched,&app,[&]{ playing=session.romPath(); library.recordLaunch(playing); playClock.start(); states.refresh(); applyProfile(); if(store.snapshot().emu_autoresume&&states.hasResume()) states.loadResume(); });
    // replay
    replay.settingsProvider=[&]{ return store.snapshot(); }; replay.profileProvider=[&]{ return currentProfile(); };
    replay.romResolver=[&](const QString& code,const QString&){ for(int i=0;i<library.rowCount();++i){ auto m=library.info(i); if(m.value("gameCode").toString()==code) return m.value("path").toString(); } return QString(); };
    // a clip opened without a running game is identified too (its pack loads in the background); closing it forgets the game again
    std::jthread clipPack; bool clipGame=false;
    QObject::connect(&replay,&ReplayController::activeChanged,&app,[&]{ if(clipPack.joinable()){ profiles.stopSearch(true); clipPack.join(); profiles.stopSearch(false); } const QString st=session.state(); const bool noGame=st=="idle"||st=="error";
        if(replay.active()&&noGame){ clipGame=true; const QString rom=replay.romPath(); const QString code=library.infoForPath(rom).value("gameCode").toString(); store.setGame(code.isEmpty()?QStringLiteral("####"):code); profiles.identify(rom); applyProfile(); clipPack=std::jthread([&profiles,rom]{ profiles.prepare(rom,nullptr); }); }
        else if(!replay.active()&&clipGame){ clipGame=false; if(noGame){ store.setGame({}); profiles.unload(); } } });
    // view
    auto& vs=ViewSources::get(); vs.settings=[&]{ return store.snapshot(); }; vs.profile=currentProfile; vs.camera=[&]{ return replay.active()?replay.effectiveCamera():CameraParams{}; };
    std::atomic<int> flags3D{-1}; uint64_t skyFrame=~0ull,skyGen=0; int skyRun=0; bool skyOn=false,skyWant=false; uint64_t plainFrame=~0ull,plainGen=~0ull; int plainRun=0; bool plainOn=false,plainWant=false; std::atomic<bool> held{false}; QObject::connect(&session,&SessionController::stateChanged,&app,[&]{ held=session.state()=="paused"; }); // sky*, plain*: render thread only
    vs.packets=[&](PacketPtr& a,PacketPtr& b,double& ph,PacketPtr& ahead){ session.latestPackets(a,b,ph,&ahead); session.reportPresented(); if(b){ static PictureHold hold[2]; static uint64_t hf=~0ull,hg=~0ull; static int f=0; if(b->generation!=hg){ hg=b->generation; hold[0].drop(); hold[1].drop(); hf=~0ull; } if(b->frame!=hf){ hf=b->frame; f=(hold[0].follow(b->top)?1:0)|(hold[1].follow(b->bottom)?2:0); } // a frozen, dimmed 3D picture keeps its shape
         if(flags3D.exchange(f)!=f) QMetaObject::invokeMethod(&layout,[&,f=f]{ layout.setHas3DTop(f&1); layout.setHas3DBottom(f&2); });
        // joined screens: look at each new frame once; join after 3 frames of sky (at once when just switched on, also in a pause), part at the first frame of anything else
        const bool want=store.snapshot().disp_join>0; if(b->frame!=skyFrame||b->generation!=skyGen||want!=skyWant){ if(want&&!skyWant) skyRun=2; skyWant=want; skyFrame=b->frame; skyGen=b->generation; bool y=false; if(want) if(auto p=currentProfile()) y=p->showsSkyAbove(*b); skyRun=y?skyRun+1:0; const bool on=skyRun>=3; if(on!=skyOn){ skyOn=on; QMetaObject::invokeMethod(&layout,[&,on]{ layout.setSkyAbove(on); }); } }
        static int flatRun=0; // automatic second screen: away after 10 frames of plain sky, back after 4 frames of anything else, so a fade or a single odd frame does not make it blink.
        // A loaded state counts at once, but its first frame may still be half drawn: only in a pause, where no other frame follows, does that one bring the screen back
        const bool wantA=store.snapshot().disp_pip_auto; if(b->frame!=plainFrame||b->generation!=plainGen||wantA!=plainWant){ const bool fresh=b->generation!=plainGen,first=wantA!=plainWant; plainWant=wantA; plainFrame=b->frame; plainGen=b->generation; int y=0; if(wantA) if(auto p=currentProfile()) y=p->plainSky(*b); flatRun=y<0?flatRun+1:0; if(flatRun>=40) y=1; // one colour for longer than a fade: nothing to show
            if(y>=0){ if((y==1)==plainOn) plainRun=0; else if(first||(fresh&&(y==1||held))||++plainRun>=(y?10:4)){ plainRun=0; plainOn=y==1; const bool on=plainOn; QMetaObject::invokeMethod(&layout,[&,on]{ layout.setPlainSky(on); }); } } } } };
    QObject::connect(&app,&QGuiApplication::applicationStateChanged,&app,[&](Qt::ApplicationState s){ if(test) return; if(s!=Qt::ApplicationActive){ pad.releaseAll(); if(store.snapshot().emu_pause_unfocused&&session.state()=="running") session.setPaused(true); } });
    auto shutdown=[&]{ endPlay(); vs.packets=nullptr; if(replay.recording()) replay.stopRecording(QString()); if(replay.active()) replay.close(); if(session.running()) states.saveResume(); session.stop(); pad.stop(); store.flush(); };
