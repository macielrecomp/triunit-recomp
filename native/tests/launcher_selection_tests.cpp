#define TRIUNIT_LAUNCHER_TESTS   // launcher_main.cpp leaves main to this file off Windows
#include "../launcher/launcher_main.cpp"
#include <iostream>
#include <tuple>

void verify(bool value,const char* why){if(!value)throw std::runtime_error(why);}
void verifyFrameCadence(){
 for(unsigned fps:{30u,60u,120u,240u}){
  mk5timing::Cadence cadence;
  constexpr uint64_t start=1000000;
  const auto interval=(ticksPerSecond+fps-1)/fps;
  verify(frameDue(cadence,start,fps),"launcher draws the first frame immediately");
  verify(!frameDue(cadence,start+interval-1,fps),"launcher enforces its fractional frame period");
  verify(frameDue(cadence,start+2*interval+7000,fps),"launcher draws once after missing a slot");
  verify(cadence.next==start+3*interval,"late launcher frames retain phase");
  verify(frameDue(cadence,start+2*interval+8000,10),"launcher changes cadence immediately on losing focus");
 }
 // The SDL loop's wait (ms): a minimized window has no frame deadline and sleeps the whole delay, never 0 (a busy loop).
 verify(idleWaitMs(true,200,0)==200,"minimized launcher sleeps its delay");
 verify(idleWaitMs(false,100,0)==0,"a frame already due does not wait");
 verify(idleWaitMs(false,100,1)==1,"a deadline under 1 ms waits 1 ms");
 verify(idleWaitMs(false,100,250000)==25,"the frame deadline bounds the wait");
 verify(idleWaitMs(false,4,250000)==4,"the delay bounds the wait");
 verify(idleWaitMs(false,100,~uint64_t(0))==100,"a far deadline cannot wrap to 0");
}
auto videoValues(const VideoConfig& v){
 return std::tie(v.scanlines,v.filter,v.sync,v.color,v.brightness,v.scalefxAmount,v.scaleMode,
                 v.cas,v.bilateral,v.scalefx,v.bezel,v.highRefresh,v.smaa,v.fullscreen,
                 v.hdr,v.hdrPaper,v.hdrPeak,v.hdrHighlights,v.widescreen,v.fill);
}
// Keyboard: focus the row; Right walks its values (a list, segments or a switch wrap). Each step is saved at once (D3).
template<class T>
void cycleVideo(App& app,int id,T VideoConfig::*field,std::initializer_list<T> values){
 const auto actions=app.actions();const auto control=std::find(actions.begin(),actions.end(),id);
 verify(control!=actions.end(),"video control must be keyboard reachable");
 app.focus=int(control-actions.begin());
 for(auto expected:values){
  if(app.video().*field!=expected)throw std::runtime_error("unexpected value at video control "+std::to_string(id));
  app.key(VK_RIGHT);
 }
 verify(app.video().*field==*values.begin(),"video control must wrap to its first setting");
}
// A bar: Left down to its low end, then Right by its step up to the high end, where it stays.
void barVideo(App& app,int id,int VideoConfig::*field,int low,int high,int step){
 const auto actions=app.actions();const auto control=std::find(actions.begin(),actions.end(),id);
 verify(control!=actions.end(),"bar must be keyboard reachable");app.focus=int(control-actions.begin());
 for(int n=0;n<=(high-low)/step;++n)app.key(VK_LEFT);
 for(int value=low;value<=high;value+=step){verify(app.video().*field==value,"a bar walks by its step from its low end");app.key(VK_RIGHT);}
 verify(app.video().*field==high,"a bar stops at its high end");
}
void videoMatrix(App& app,int game){
 app.openGame();verify(app.settings&&app.editingGame&&app.category==0,"GAME opens the game's PICTURE");
 const bool launched=app.backend.config.remastered;
 for(bool edition:{false,true}){
  app.key('1');if(app.videoRemastered!=edition)app.act(videoProfile);
  verify(app.videoRemastered==edition,"PROFILE picks the profile the page edits");
  const auto inactive=app.draft.video(!edition);
  for(WPARAM section:{'1','2'}){app.key(section);app.act(211);app.act(272);}   // RESTORE DEFAULTS of PICTURE and DISPLAY, confirmed
  app.key('1');
  {const auto a=app.actions();app.focus=int(std::find(a.begin(),a.end(),200)-a.begin());}
  app.key(VK_RETURN);verify(app.listOpen==200,"Enter opens the CRT list");
  app.key(VK_DOWN);app.key(VK_RETURN);verify(app.listOpen<0&&app.video().scanlines==4,"Down and Enter choose the next CRT preset");
  app.act(App::part(200,29));verify(app.listOpen==200,"a click opens the list");
  app.act(App::part(200,0));verify(app.listOpen<0&&app.video().scanlines==0,"a click on an item chooses it");
  app.act(App::part(207,2));verify(app.video().color==2,"a click on a segment chooses it");app.act(App::part(207,0));
  // The SDL game window (macOS, Linux) draws the scale, the sampler, the CRT, the colours and the chain (stages 3a-3b),
  // so those rows keep their own help everywhere.
  for(int id:{int(videoScale),201,200,207,208,255,256,int(videoCas),int(videoSmaa),int(videoBilateral)}){   // drawn by the SDL window too
   App::Row row;verify(app.rowOf(id,row)&&row.text.rfind(L"WINDOWS ONLY",0)!=0,"a picture option the SDL game window draws keeps its help");
  }
  cycleVideo(app,videoScale,&VideoConfig::scaleMode,{0,1,2,3,4,5});
  cycleVideo(app,201,&VideoConfig::filter,{0,1,2,3});
  cycleVideo(app,200,&VideoConfig::scanlines,{0,4,5,6,7,8,9});   // 1..3: removed scanline levels
  cycleVideo(app,207,&VideoConfig::color,{0,1,2});
  barVideo(app,208,&VideoConfig::brightness,80,120,10);
  cycleVideo(app,255,&VideoConfig::scalefx,{false,true});
  barVideo(app,videoCas,&VideoConfig::cas,0,100,5);
  cycleVideo(app,videoSmaa,&VideoConfig::smaa,{false,true});
  barVideo(app,videoBilateral,&VideoConfig::bilateral,0,100,5);
  app.key('2');
  {App::Row row;verify(app.rowOf(250,row),"display row present");
   verify((row.text.rfind(L"WINDOWS ONLY FOR NOW",0)==0)==!windowsGameWindow,"the sync modes: the SDL game window has V-Sync alone, and says so off Windows");}
  {App::Row row;verify(app.rowOf(251,row)&&row.text.find(L"WINDOWS ONLY")==std::wstring::npos,"high refresh works in every game window");}
  for(int id:{int(hdrMode),int(hdrPaper),int(hdrPeak),int(hdrHighlights)}){   // HDR: Windows and macOS (EDR)
   App::Row row;verify(app.rowOf(id,row),"HDR row present");
   verify((row.text.rfind(L"WINDOWS AND MACOS ONLY FOR NOW",0)==0)==!hdrGameWindow,"HDR: the Linux game window says it has none");
   verify((row.text.rfind(L"MACOS:",0)==0)==(edrGameWindow&&(id==hdrPaper||id==hdrPeak)),"on macOS paper white and peak are the system's");
   verify(row.text.find(L"WINDOWS ONLY")==std::wstring::npos,"no HDR row says Windows only");
  }
  for(int id:{int(videoFullscreen),209}){App::Row row;verify(app.rowOf(id,row)&&row.text.find(L"WINDOWS ONLY")==std::wstring::npos&&row.text.find(L"Windows only")==std::wstring::npos,"fullscreen and the TV frame work in the SDL game window");}
  cycleVideo(app,250,&VideoConfig::sync,{1,2,0});
  cycleVideo(app,251,&VideoConfig::highRefresh,{false,true});
  if(app.widescreenAvailable()){   // MK1, native MK2 and MK3, Remastered profile: SCREEN is TV FRAME, 4:3, WIDE, STRETCH
   const auto actions=app.actions();app.focus=int(std::find(actions.begin(),actions.end(),209)-actions.begin());
   for(auto [bezel,wide,fill]:{std::tuple{true,false,false},{false,false,false},{false,true,false},{false,true,true}}){
    verify(app.video().bezel==bezel&&app.video().widescreen==wide&&app.video().fill==fill,"SCREEN must walk TV FRAME, 4:3, WIDE and STRETCH");app.key(VK_RIGHT);}
   verify(app.video().bezel&&!app.video().widescreen&&!app.video().fill,"SCREEN must wrap to the TV frame");
  }else{
   cycleVideo(app,209,&VideoConfig::bezel,{true,false});
   verify(!app.video().widescreen,"widescreen stays off outside the Remastered profiles");
  }
  cycleVideo(app,videoFullscreen,&VideoConfig::fullscreen,{true,false});
  cycleVideo(app,hdrMode,&VideoConfig::hdr,{1,0});
  cycleVideo(app,hdrPaper,&VideoConfig::hdrPaper,{0,80,120,160,200,240,280,320,400,480});
  cycleVideo(app,hdrPeak,&VideoConfig::hdrPeak,{0,400,600,800,1000,1500,2000,4000});
  if(edition)barVideo(app,hdrHighlights,&VideoConfig::hdrHighlights,0,100,5);
  else{App::Row row;verify(app.rowOf(hdrHighlights,row)&&!row.enabled,"HDR highlights stay off in the Original profile");}
  app.key('1');
  if(!app.video().scalefx)app.act(255);
  App::Row bar;verify(app.rowOf(256,bar)&&bar.enabled,"ScaleFX strength follows ScaleFX");const Rect box=app.valueBox(bar);
  for(int amount=0;amount<=100;++amount){
   app.pressed=256;app.mx=box.x+box.w*float(amount)/100.f;app.dragSlider();app.release(256);app.pressed=-1;
   verify(app.video().scalefxAmount==amount,"ScaleFX bar must reach every integer percent");
   const auto expected=app.video();
   Backend saved(app.backend.root());verify(saved.selectGame(game)&&saved.load(),"reopen the saved profile");
   verify(videoValues(saved.config.video(edition))==videoValues(expected),"every change is saved without SAVE (D3)");
   verify(videoValues(saved.config.video(!edition))==videoValues(inactive),"edits keep the other profile");
   verify(saved.config.remastered==launched,"PROFILE edits a profile; PLAY still starts the cabinet switch's edition (D6)");
  }
  app.act(255);
  verify(app.video().scalefxAmount==100&&!app.video().scalefx,"disabling ScaleFX preserves its strength");
 }
 app.act(212);
 verify(app.selected==game&&!app.settings,"BACK keeps the chosen game");
}
int wmain(int argc,wchar_t** argv){
 try{
  if(argc!=2)throw std::runtime_error("isolated root required");
  verifyFrameCadence();
  const auto root=fs::absolute(argv[1]);
  const auto stage=root/L"build/native/manual-temporary-8-20261025";
  {
   App controller(root);controller.mk1Available=true;controller.active=false;controller.act(10);
   verify(controller.page==pagePlay&&!controller.settings,"Play in the navigation opens the cabinets");
   verify(controller.padEdges(XINPUT_GAMEPAD_A)==0,"inactive controller cannot activate UI");
   controller.active=true;verify(controller.padEdges(XINPUT_GAMEPAD_A)==0,"held A after focus return must wait for release");
   verify(controller.padEdges(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_START)==0,"held action buttons remain blocked");
   verify(controller.padEdges(0)==0,"neutral state rearms controller without action");
   controller.padActions(controller.padEdges(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_START));
   verify(controller.chosen==0&&!controller.backend.config.remastered,"simultaneous A and Start produce one cabinet selection");
   controller.padActions(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B);
   verify(!controller.backend.config.remastered,"cancel consumes simultaneous confirmation");
  }
  App app(root);app.mk1Available=app.mk2Available=true;
  auto enabled=[&](int id){app.hitTargets();auto it=std::find_if(app.controls.begin(),app.controls.end(),[&](const Control& c){return c.id==id;});return it!=app.controls.end()&&it->enabled;};
  verify(app.page==pageOverview,"without a finished setup the launcher opens on Overview");
  for(int id:{40,41,42,10,11,43})verify(enabled(id),"every page of the navigation is reachable");
  app.key(VK_NEXT);verify(app.page==pageRoms,"PgDn walks the navigation");app.key(VK_PRIOR);verify(app.page==pageOverview,"PgUp walks back");
  app.act(43);verify(app.page==pageLegal&&!app.backend.romsAcknowledged(),"Legal page without confirmation");
  app.act(41);verify(!enabled(60)&&!enabled(70),"no verify or build before the confirmation");
  app.act(43);app.act(120);verify(app.backend.romsAcknowledged(),"confirmation from the Legal page");app.act(120);verify(!app.backend.romsAcknowledged(),"confirmation withdrawn");
  app.act(10);
  verify(!enabled(20),"Play disabled before explicit selection");
  app.act(1);
  verify(app.chosen==0&&app.selected==0&&!app.details&&!app.backend.running(),"first click selects without popup or launch");
  verify(!app.backend.config.remastered&&enabled(20)&&enabled(11),"first click preserves original and enables Play/Settings");
  app.act(1);verify(!app.backend.config.remastered,"a second click keeps the edition (D6)");
  app.act(App::quickId(0,1));verify(app.backend.config.remastered&&app.draft.remastered&&app.cabinets[0].remastered,"the REMASTERED switch saves the edition");
  Backend saved(root);verify(saved.load()&&saved.config.remastered,"version persisted");
  app.key(VK_RIGHT);verify(app.selected==0&&app.chosen==0,"keyboard navigation cannot silently switch selected game");
  app.key(VK_RETURN);verify(app.selected==1&&app.chosen==1&&!app.details&&!app.backend.config.remastered,"Enter selects keyboard focused MK2 without launch");
  app.act(App::quickId(1,1));verify(!app.backend.config.remastered&&!app.backend.running(),"unsupported remaster cannot toggle or start");
  app.act(1);verify(app.backend.config.remastered,"returning to MK1 loads saved version without toggling");
  app.act(App::quickId(0,0));verify(!app.backend.config.remastered&&!app.cabinets[0].remastered,"the ORIGINAL ARCADE switch returns to the original");
  app.act(3);verify(app.chosen==2&&!enabled(20)&&enabled(11)&&!app.details,"unavailable cabinet keeps collection Settings but cannot play");
  app.mk3Available=true;verify(app.chosen==2&&enabled(20)&&!app.backend.config.remastered&&!app.backend.running(),"available MK3 native cabinet can play");
  // The cabinets after the supported ones are drawn and take no action: mouse, quick row, keyboard and setup buttons.
  for(int game=supportedGames;game<gameCount;++game){
   app.hitTargets();const auto drawn=[&](int id){return std::any_of(app.controls.begin(),app.controls.end(),[&](const Control& c){return c.id==id;});};
   verify(drawn(game+1)&&!enabled(game+1),"a coming-soon cabinet is on the page, disabled");app.act(game+1);app.selectMachine(game);
   for(int k=0;k<App::quickCount;++k){const int id=App::quickId(game,k);verify(App::isQuick(id)&&drawn(id)&&!enabled(id),"its editions and toggles are shown disabled");
    app.act(id);verify(app.quickText(id).find(L"COMING SOON")!=std::wstring::npos,"the bar says why");}
   const auto a=app.actions();for(const int id:{game+1,App::quickId(game,0)})verify(std::find(a.begin(),a.end(),id)==a.end(),"the keyboard skips it");
   for(int page:{pageOverview,pageRoms,pageBuild}){app.page=page;for(const auto& b:app.pageButtons())for(int base:{50,60,70,80,90,95,100,110,130})verify(b.id!=base+game||b.id==buildAllControl,"no setup button for it");}
   app.page=pagePlay;verify(app.chosen==2&&app.selected==2&&!app.ready(game)&&!app.settings,"the selection stays");}
  for(int i=1;i<gameCount;++i)verify(positions[size_t(i-1)].x+positions[size_t(i-1)].w+wideCabinetShift[size_t(i-1)]<positions[size_t(i)].x+wideCabinetShift[size_t(i)]&&
   positions[size_t(i-1)].x+positions[size_t(i-1)].w<positions[size_t(i)].x,"cabinets do not overlap");
  verify(positions.back().x+positions.back().w<=baseWidth-20&&positions.back().x+positions.back().w+wideCabinetShift.back()<=wideWidth-20,"the last cabinet fits 3:2 and 16:9");
  app.mk3Available=false;
  app.act(1);verify(app.chosen==0&&!app.backend.config.remastered,"reselection keeps current saved version");
  const auto focused=[&]{return app.actions().at(size_t(app.focus));};
  app.key(VK_DOWN);verify(focused()==App::quickId(0,0),"Down focuses the cabinet's edition switch");
  app.key(VK_DOWN);verify(focused()==App::quickId(0,2),"then its quick toggles");
  app.key(VK_RIGHT);verify(focused()==App::quickId(0,3),"Right walks the toggles");
  app.key(VK_LEFT);app.key(VK_LEFT);verify(focused()==App::quickId(0,6),"Left wraps to GAME");
  app.key(VK_DOWN);verify(focused()==20,"Down focuses separate Play action");
  app.key(VK_UP);app.key(VK_UP);app.key(VK_UP);verify(focused()==1,"Up returns to cabinet activation");
  const auto ini=stage/L"profile/launcher.ini";
  fs::remove(ini);fs::create_directory(ini);
  app.act(App::quickId(0,1));verify(!app.backend.config.remastered&&!app.draft.remastered&&!app.cabinets[0].remastered,"failed version save rolls back all visible selection state");
  app.act(App::quickId(0,2));verify(app.backend.config.video().hdr==1&&app.cabinets[0].video().hdr==1,"a failed quick toggle rolls back");
  fs::remove(ini);
  app.act(App::quickId(0,1));verify(app.backend.config.remastered,"retry can save after failure");
  app.backend.config.video().scanlines=5;verify(app.backend.save(),"save MK1 custom settings");
  app.act(2);app.backend.config.video().filter=1;verify(app.backend.save(),"save MK2 custom settings");
  app.act(1);verify(app.backend.config.video().scanlines==5&&app.backend.config.remastered,"MK1 preferences isolated from MK2");
  app.act(2);verify(app.backend.config.video().filter==1&&!app.backend.config.remastered,"MK2 preferences isolated from MK1");
  // F4: each quick toggle saves its field in the edition of the switch; WIDE / HI-RES only in Remastered; MK2 v1 has no HDR / VRR.
  app.act(App::quickId(0,2));verify(app.chosen==0&&app.backend.config.remastered,"a quick toggle selects its cabinet first");
  app.act(App::quickId(0,3));app.act(App::quickId(0,4));app.act(App::quickId(0,5));
  {Backend check(root);verify(check.load(),"MK1 profile after the quick toggles");const auto& r=check.config.video(true);const auto& o=check.config.video(false);
   verify(r.hdr==0&&r.sync==0&&r.widescreen&&r.fighters8x&&o.hdr==1&&o.sync==1&&!o.widescreen,"each quick toggle saves its field in the Remastered profile only");}
  app.act(App::quickId(0,0));verify(!enabled(App::quickId(0,4))&&!enabled(App::quickId(0,5))&&enabled(App::quickId(0,2)),"WIDE and HI-RES are Remastered only");
  app.act(App::quickId(0,4));verify(app.backend.config.video(true).widescreen,"a Remastered toggle does not act on the Original");
  app.act(App::quickId(0,3));verify(app.backend.config.video(false).sync==0&&app.backend.config.video(true).sync==0,"VRR off in the Original too");
  verify(enabled(App::quickId(1,2))&&enabled(App::quickId(1,3))&&enabled(App::quickId(1,0)),"MK2 offers HDR and VRR as the other games");
  app.act(App::quickId(0,3));app.act(App::quickId(0,1));for(int k:{2,3,4,5})app.act(App::quickId(0,k));
  {Backend check(root);verify(check.load()&&check.config.remastered&&check.config.video(true).hdr==1&&check.config.video(true).sync==1&&!check.config.video(true).widescreen&&
   !check.config.video(true).fighters8x&&check.config.video(false).sync==1,"the toggles switch back");}
  app.act(2);
  const auto nativeManifest=root/L"build/native/mk2-native-v1/product/native-package.ini";
  fs::create_directories(nativeManifest.parent_path());std::ofstream(nativeManifest)<<"fixture";
  for(int game:{0,1}){
   app.act(3);app.act(game+1);app.openGame();
   verify(app.settings&&app.editingGame&&enabled(App::part(videoProfile,0))&&enabled(App::part(videoProfile,1))&&enabled(App::part(videoScale,29)),
          "each native game must expose both video profiles and scaling");
   const bool launchedVersion=app.draft.remastered;
   verify(app.videoRemastered==launchedVersion,"GAME opens on the profile of the edition the cabinet's switch shows");
   app.act(videoProfile);verify(app.videoRemastered!=launchedVersion&&app.backend.config.remastered==launchedVersion,"PROFILE does not change the edition PLAY starts (D6)");
   const auto picture=app.actions();
   app.act(videoProfile);verify(app.actions()==picture,"Original and Remastered must offer the same PICTURE choices");
   app.pressed=256;app.act(videoProfile);verify(app.pressed==-1,"switching profiles must cancel a ScaleFX drag");
   app.step(videoCas,5);app.act(videoSmaa);app.step(videoBilateral,5);
   Backend persisted(root);verify(persisted.selectGame(game)&&persisted.load(),"reopen video settings");
   const auto& edited=persisted.config.video(!launchedVersion);
   const auto& other=persisted.config.video(launchedVersion);
   verify(edited.cas==25&&edited.smaa&&edited.bilateral==25&&!other.cas&&!other.smaa&&!other.bilateral,
          "each change is saved at once, in the profile the page edits only");
   verify(persisted.config.remastered==launchedVersion,"editing a profile keeps the edition PLAY starts (D6)");
   app.act(videoProfile);app.act(211);verify(app.pending==211,"RESTORE DEFAULTS asks first");
   app.act(273);verify(!app.pending,"CANCEL answers no");app.act(211);app.key(VK_ESCAPE);verify(!app.pending&&app.settings,"Esc answers no and stays on the page");
   app.act(211);app.act(272);
   verify(app.draft.video(!launchedVersion).smaa&&app.draft.video(!launchedVersion).cas==25,"RESTORE DEFAULTS restores the open profile only");
   app.act(212);app.openGame();
   verify(app.draft.video(!launchedVersion).cas==25&&app.draft.video(!launchedVersion).smaa,"reopening the page shows the saved values");
   app.act(212);
   videoMatrix(app,game);
  }
  // CONTROLS (every game): capture a key, cancel with Esc, toggle SOCD; each change is saved; restore the original layout.
  app.openSettings();app.key('2');verify(app.category==controlsTab,"CONTROLS by key 2 in the launcher's Settings");
  const int highPunch=controlCell+mk5controls::HighPunch;
  app.act(highPunch);verify(app.capture==highPunch,"cell starts a capture");app.key('Q');
  verify(app.capture<0&&app.draftControls.keys[0][mk5controls::HighPunch]=='Q'&&app.backend.loadControls().keys[0][mk5controls::HighPunch]=='Q',"captured key bound to P1 high punch and saved");
  app.act(highPunch);app.key(VK_ESCAPE);verify(app.capture<0&&app.settings&&app.draftControls.keys[0][mk5controls::HighPunch]=='Q',"Esc cancels the capture only");
  app.act(controlCell+25+mk5controls::Up);verify(app.capture<0,"controller directions are not mappable");
  app.act(socdControl);verify(app.draftControls.socd==1,"SOCD steps to last input");
  app.act(App::part(socdControl,0));verify(app.draftControls.socd==0,"a click on NEUTRAL chooses it");app.act(App::part(socdControl,1));
  app.act(runAheadControl);verify(app.draftControls.runAhead==1,"run-ahead toggles to 1 frame");
  app.act(trainingControl);verify(app.draftControls.training==1,"training mode toggles on");
  const auto stored=app.backend.loadControls();
  verify(stored.keys[0][mk5controls::HighPunch]==81&&stored.socd==1&&stored.runAhead==1&&stored.training==1,"controls saved without SAVE and reloaded");
  app.act(211);app.act(272);verify(mk5controls::format(app.backend.loadControls())==mk5controls::format(mk5controls::Config{}),"original controls restored");
  app.act(212);verify(!app.settings,"BACK closes the launcher's Settings");
  // 8x fighters: an option of the Remastered video profile of MK1 and native MK2 in HI-RES ART, off by default; the Original
  // profile never has it. MK3 offers it too.
  for(int game:{1,0}){
   app.act(3);app.act(game+1);app.openGame();app.key('5');verify(app.category==4,"HI-RES ART by key 5");
   const auto art=app.actions();
   verify(std::find(art.begin(),art.end(),fightersControl)!=art.end(),"8x fighters are offered for MK1 and native MK2");
   verify(!app.draft.video(true).fighters8x,"8x fighters are off by default");
   app.act(fightersControl);verify(app.draft.video(true).fighters8x&&app.backend.config.video(true).fighters8x,"the switch turns them on and saves");
   // PREPARE opens the page of what will be fetched; without its lines (here no setup.py) only CANCEL is offered.
   verify(std::find(art.begin(),art.end(),artControl)!=art.end(),"PREPARE is in HI-RES ART");
   app.act(artControl);verify(app.artAsked&&app.actions()==std::vector<int>{artCancelControl},"no CONFIRM before the lines are shown");
   app.act(artConfirmControl);verify(app.artAsked,"a CONFIRM not offered does nothing");
   app.key(VK_ESCAPE);verify(!app.artAsked&&app.settings,"Esc cancels the page and stays in the game's settings");
   app.act(212);
  }
  verify(minutesLeft(10,0,600000)==0&&minutesLeft(0,5,600000)==0,"no pace seen, or nothing left: no time is said");
  verify(minutesLeft(120,60,60000)==3,"the time left follows the pace seen (2 min, rounded up)");
  app.openGame();app.draft.video(false).fighters8x=true;app.backend.config=app.draft;
  verify(app.backend.save()&&app.backend.load()&&app.backend.config.video(true).fighters8x&&!app.backend.config.video(false).fighters8x,
         "8x fighters are saved in the Remastered profile and refused in the Original one");
  verify(app.backend.fightersNote().find(L"PREPARE "+artTitle())!=std::wstring::npos,"without the network files the note points to PREPARE");
  fs::create_directories(root/L"fighters_8x");for(const auto* name:{L"RealESRGAN_x4plus.pth",L"realesr-general-x4v3.pth"})std::ofstream(root/L"fighters_8x"/name)<<"fixture";
  verify(app.backend.fightersNote().find(L"PREPARE")==std::wstring::npos,"with both network files the note stops asking for them");
  app.act(212);
  // The poses two games left pending are drawn one folder after the other (the tool is a stand-in that empties the folder
  // and, for MK2, ends as a full folder does); closing meanwhile asks first, and a full folder is said in that game's note.
  {fs::create_directories(root/L"tools/remaster");std::ofstream(root/L"tools/__init__.py");std::ofstream(root/L"tools/remaster/__init__.py");
   std::ofstream(root/L"tools/remaster/sprites.py")<<"import sys,pathlib,time\nfolder=pathlib.Path(sys.argv[1]);time.sleep(.3)\nfor p in (folder/'pending').iterdir():p.unlink()\nsys.exit(2 if folder.name=='mk2' else 0)\n";
   for(const auto* game:{L"mk1",L"mk2"}){fs::create_directories(root/L"fighters_8x"/game/L"pending");std::ofstream(root/L"fighters_8x"/game/L"pending/a.layer")<<"x";}
   using P=Backend::FightersProgress;verify(app.backend.fightersProgress().state==P::idle,"no queue ran: the Play page shows nothing");
   verify(app.backend.fightersProgress().shown==-1,"no game counted its frames: no share of them");
   // b has its picture; c has neither picture nor context (it can have none); z is a block no frame showed yet.
   std::ofstream(root/L"fighters_8x/mk1/seen.txt")<<"a 30\nb 10\nc 60\n";std::ofstream(root/L"fighters_8x/mk1/b.png")<<"x";std::ofstream(root/L"fighters_8x/mk1/pending/z.piece")<<"x";
   verify(app.backend.fightersProgress().shown==25,"a pending pose's frames are not 8x yet, a drawn one's are, and a key that can have no picture is in neither");
   {std::ofstream(root/L"fighters_8x/mk1/pending/r.layer")<<"x";std::ofstream(root/L"fighters_8x/mk1/seen.txt",std::ios::app)<<"r "<<rareFrames-1<<"\n";
    verify(app.backend.fightersProgress().left==2,"a pose seen in a frame or two is not in the queue: the tool leaves it pending");}
   app.backend.holdFighters(true);app.backend.drawFighters();
   {const auto p=app.backend.fightersProgress();verify(!app.backend.drawingFighters()&&p.state==P::held&&p.left==2,"PAUSE holds the queue: nothing is drawn and the panel stays to offer RESUME");}
   verify(Backend(root).fightersProgress().state==P::held,"the pause outlives the launcher");
   app.act(10);app.fighters=app.backend.fightersProgress();verify(app.actions().at(5)==fightersHoldControl,"the Play page reaches RESUME from the keyboard (Tab)");
   app.act(fightersHoldControl);verify(!app.backend.fightersHeld()&&!fs::exists(root/L"fighters_8x/paused"),"RESUME on the Play page ends the pause");
   if(!app.backend.drawingFighters())std::cout<<"SKIP: no Python on PATH for the 8x fighter queue\n";
   else{
    verify(app.backend.fightersNote().find(L"2 left")!=std::wstring::npos,"the note counts the poses left in every game");
    {const auto p=app.backend.fightersProgress();verify(p.state==P::drawing&&p.game==0&&p.total==2&&p.done==0&&p.left==2,"the Play page shows the first game's run of the whole queue");}
    app.close();verify(app.finishing==1,"closing while poses are drawn asks first");
    app.key(VK_RETURN);verify(app.finishing==2,"Enter chooses to finish them");app.finishing=0;
    for(int wait=0;wait<400&&app.backend.drawingFighters();++wait){Sleep(50);app.backend.poll();}
    verify(!app.backend.drawingFighters()&&fs::is_empty(root/L"fighters_8x/mk1/pending")&&fs::is_empty(root/L"fighters_8x/mk2/pending"),"both folders were drawn, one run after the other");
    verify(app.backend.fightersNote().empty(),"MK1's note has nothing to say");
    {const auto p=app.backend.fightersProgress();verify(p.state==P::ready&&p.done==2&&p.total==2&&p.full&&p.shown==100,"the Play page says the poses are ready and a folder is full");}
    app.backend.selectGame(1,false);verify(app.backend.fightersNote().find(L"10 GB")!=std::wstring::npos,"MK2's note says the disk is at its reserve");app.backend.selectGame(0,false);
    {for(const auto* game:{L"mk1",L"mk3"}){fs::create_directories(root/L"fighters_8x"/game/L"pending");std::ofstream(root/L"fighters_8x"/game/L"pending/a.layer")<<"x";}
     Backend other(root);other.selectGame(2,false);other.drawFighters();
     verify(other.drawingFighters()&&other.fightersProgress().game==2,"the queue starts with the selected game's folder, not always MK1's");}
    for(const auto* game:{L"mk1",L"mk3"})fs::remove_all(root/L"fighters_8x"/game/L"pending");
   }}
  std::cout<<"PASS: cabinet selection and rollback; game page sections, lists, segments and bars saved at once; 404 ScaleFX bar INI round trips across both games and profiles; launcher CONTROLS; 8x fighters option\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

#ifndef _WIN32
int main(int argc,char** argv){return posixwin::wideMain(argc,argv,wmain);}
#endif
