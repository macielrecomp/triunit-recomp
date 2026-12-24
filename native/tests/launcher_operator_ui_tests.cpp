#define TRIUNIT_LAUNCHER_TESTS   // launcher_main.cpp leaves main to this file off Windows
#include "../launcher/launcher_main.cpp"
#include "mk5_operator_settings.hpp"
#include <iostream>
void need(bool value,const char* why){if(!value)throw std::runtime_error(why);}
std::vector<uint8_t> readImage(const fs::path& path){std::ifstream file(path,std::ios::binary);need(bool(file),"fixture read");return {std::istreambuf_iterator<char>(file),{}};}
void writeImage(const fs::path& path,const std::vector<uint8_t>& image){std::ofstream file(path,std::ios::binary);file.write(reinterpret_cast<const char*>(image.data()),std::streamsize(image.size()));need(bool(file),"fixture write");}
void realPricing(const fs::path& source,const fs::path& base){
 const auto program=LoadMk5Program(source/L"roms/mk1");const auto seedPath=source/L"generated/mk1"/fs::path(program.sha256)/L"factory-default-control-input.bin";const auto seed=readImage(seedPath);
 for(const auto* mode:{L"coinage",L"freeplay",L"cycle",L"confirm"}){
  const auto root=base/mode,roms=root/L"roms/mk1";fs::create_directories(roms);
  fs::create_hard_link(program.even_source,roms/L"verified-even.bin");fs::create_hard_link(program.odd_source,roms/L"verified-odd.bin");
  auto image=seed;for(size_t n=1;n<image.size();n+=2)image[n]=uint8_t(n*97+(n>>3));
  const bool cycle=std::wstring(mode)==L"cycle";mkoperator::ApplyMk1Coinage(image,program.bytes,cycle?1:3,!cycle);
  mkoperator::WriteParameter(image,14,4);mkoperator::UpdateSettingsChecksum(image);
  if(std::wstring(mode)==L"confirm")for(size_t n=0x1800;n<=0x1910;n+=2)image[n]^=0x5a;   // a ranking that is not the factory one
  const auto profile=root/L"build/native/manual-temporary-8-20261025/profile";fs::create_directories(profile);
  const auto player=root/L"build/native/manual-temporary-8-20261025/product/profiles/player";fs::create_directories(player);
  const auto cmos=player/L"cmos.bin";writeImage(cmos,image);{std::ofstream ini(profile/L"launcher.ini");ini<<"[MK1]\nCmosCoinage=0\n";need(bool(ini),"fixture physical DIP preference");}
  App app(root);app.mk1Available=true;app.selectMachine(0);app.openGame();app.key('4');
  need(app.settings&&app.backend.adjustmentsAvailable()&&!app.draft.cmosCoinage,"real profile opens with physical DIP coinage source");
  const auto shown=app.effectiveAdjustments();
  need(shown.coinage==1&&!shown.freePlay&&!shown.customCoinage&&shown.difficulty==4,"MK1 physical DIP displays effective USA1/freeoff while preserving native difficulty");
  need(app.draftAdjustments.coinage==(cycle?1:3)&&app.draftAdjustments.freePlay==!cycle,"display derivation cannot mutate raw CMOS draft");
  if(std::wstring(mode)==L"confirm"){
   app.act(271);need(app.pending==271,"real ranking requests explicit confirmation");
   const auto actions=app.actions();const auto confirm=std::find(actions.begin(),actions.end(),272);need(confirm!=actions.end(),"confirmation is keyboard reachable");
   app.focus=int(confirm-actions.begin());app.key(VK_LEFT);app.key(VK_RIGHT);
   need(app.pending==271&&readImage(cmos)==image,"arrows on Confirm cannot reset or silently accept destructive action");
   app.key(VK_RETURN);need(!app.pending&&readImage(cmos)!=image,"Enter explicitly confirms real native ranking reset");
   const auto after=readImage(cmos);for(size_t n=0;n<after.size();++n)if(n%2||n<0x1800||n>0x1910)need(after[n]==image[n],"confirmed ranking reset preserves adjustments and opaque high bytes");
   else need(after[n]==seed[n],"confirmed ranking reset writes the factory ranking");
  }else{
   auto expected=image;
   if(std::wstring(mode)==L"coinage"){
    app.act(261);need(app.draftAdjustments.coinage==2&&!app.draftAdjustments.freePlay&&!app.draftAdjustments.customCoinage&&app.draft.cmosCoinage,"coinage editing starts from displayed USA1 and explicitly switches source to CMOS");
    mkoperator::ApplyMk1Coinage(expected,program.bytes,2,false);
   }else if(std::wstring(mode)==L"freeplay"){
    app.act(262);need(app.draftAdjustments.coinage==1&&app.draftAdjustments.freePlay&&app.draft.cmosCoinage,"Free Play click turns displayed off into on at displayed USA1");
    mkoperator::ApplyMk1Coinage(expected,program.bytes,1,true);
   }else{
    for(unsigned n=0;n<58;++n)app.act(261);
    need(app.draftAdjustments.coinage==1&&!app.draftAdjustments.freePlay&&app.draft.cmosCoinage,"full58-price cycle preserves explicit CMOS source choice even when values return to initial state");
   }
   need(app.backend.config.cmosCoinage&&readImage(cmos)==expected,"each change saves effective pricing/source with exact CMOS byte preservation");
   Backend reloaded(root);need(reloaded.load()&&reloaded.config.cmosCoinage&&reloaded.adjustments.coinage==app.draftAdjustments.coinage&&reloaded.adjustments.freePlay==app.draftAdjustments.freePlay,"saved effective pricing survives a new backend");
  }
 }
 need(readImage(seedPath)==seed&&LoadMk5Program(source/L"roms/mk1").sha256==program.sha256,"ROM-backed UI contract preserves source program/seed");
 std::cout<<"PASS real MK1 effective DIP pricing display, first coinage/FreePlay edit, complete cycle/source persistence and explicit ranking confirmation\n";
}
// A row's bar, set by the pointer: pressed, moved to x, let go (the save happens when it is let go).
Rect bar(App& app,int id){App::Row row;need(app.rowOf(id,row)&&row.kind==App::rowSlider,"a bar row");return app.valueBox(row);}
void drag(App& app,int id,float x,bool letGo=true){app.pressed=id;app.mx=x;app.dragSlider();if(letGo){app.release(id);app.pressed=-1;}}
void menuAudio(App& app){
 app.closeSettings();app.openSettings();app.hitTargets();
 for(int id:{menuVolume,menuMute}){
  const auto control=std::find_if(app.controls.begin(),app.controls.end(),[&](const Control& value){return value.id==id;});
  need(control!=app.controls.end()&&control->enabled,"GENERAL must expose menu volume and mute");
 }
 need(app.menuMusicLevel()==100,"menu preserves default mix on legacy profiles");
 const Rect box=bar(app,menuVolume);
 need(app.hit(box.x+1,box.y+1)==menuVolume,"the bar is a hit target");
 drag(app,menuVolume,box.x-10,false);need(app.menuMusicLevel()==0,"menu drag lower bound");
 drag(app,menuVolume,box.x+box.w+10,false);need(app.menuMusicLevel()==100,"menu drag upper bound");
 drag(app,menuVolume,box.x+box.w*.37f,false);
 need(app.menuMusicLevel()==37&&app.launcher.musicVolume==100,"menu volume previews every percentage and saves only when let go");
 app.release(menuVolume);app.pressed=-1;need(app.backend.loadLauncherPreferences(Config{}).musicVolume==37,"let go: saved");
 const auto actions=app.actions();
 app.focus=int(std::find(actions.begin(),actions.end(),menuVolume)-actions.begin());
 app.padActions(XINPUT_GAMEPAD_DPAD_LEFT);need(app.menuMusicLevel()==32&&app.launcher.musicVolume==32,"menu volume works through gamepad and saves");
 app.key(VK_DOWN);app.key(VK_RETURN);
 need(app.menuMusicLevel()==0&&app.draftLauncher.musicVolume==32&&app.launcher.musicMuted,"mute silences, keeps the volume and saves");
 app.act(212);
 need(app.menuMusicLevel()==0&&app.backend.config.gameVolume==32,"the launcher's music leaves the game's volume alone");

 App reopened(app.backend.root());reopened.mk2Available=true;reopened.selectMachine(1);reopened.openSettings();
 need(reopened.menuMusicLevel()==0&&reopened.draftLauncher.musicVolume==32&&reopened.backend.config.gameVolume==100,
      "saved mute and level survive restart and game selection");
 reopened.act(menuMute);need(reopened.menuMusicLevel()==32,"unmute restores the selected level");
 reopened.padActions(XINPUT_GAMEPAD_B);need(!reopened.settings&&reopened.menuMusicLevel()==32,"B closes; the unmute is already saved");
 const auto preferences=reopened.backend.loadLauncherPreferences(Config{});
 need(preferences.musicVolume==32&&!preferences.musicMuted,"unmute from MK2 saved to the collection profile");
}
void launcherFromHome(const fs::path& root){
 App app(root);app.act(11);
 need(app.settings&&app.category==launcherTab&&app.chosen==-1&&!app.editingGame,
      "Home Settings opens GENERAL with no game selected");
 app.hitTargets();
 for(int id:{220,221,222,223,224}){
  const auto tab=std::find_if(app.controls.begin(),app.controls.end(),[&](const Control& value){return value.id==id;});
  need(tab==app.controls.end(),"no game section in the launcher's Settings (D4)");
 }
 app.act(220);app.key('4');need(app.category==launcherTab,"mouse and keyboard cannot reach a game section");
 app.padActions(XINPUT_GAMEPAD_RIGHT_SHOULDER);need(app.category==controlsTab,"RB walks the launcher's sections");
 app.padActions(XINPUT_GAMEPAD_RIGHT_SHOULDER);need(app.category==supportTab,"then SUPPORT");
 app.padActions(XINPUT_GAMEPAD_RIGHT_SHOULDER);need(app.category==launcherTab,"and back to GENERAL");
 for(int id:std::array<int,4>{202,203,204,menuMute})app.act(id);
 app.act(App::part(206,0));drag(app,menuVolume,bar(app,menuVolume).x+bar(app,menuVolume).w*.42f);
 app.act(212);
 App reopened(root);reopened.key('S');
 need(reopened.settings&&reopened.category==launcherTab&&reopened.launcher.fps==120&&!reopened.launcher.vsync&&
      reopened.launcher.reducedMotion&&!reopened.launcher.fullscreen&&reopened.launcher.musicMuted&&reopened.launcher.musicVolume==42,
      "all collection preferences saved without SAVE survive restart without a game");
 reopened.act(211);need(reopened.pending==211,"RESTORE DEFAULTS asks first");
 reopened.act(273);need(reopened.menuMusicLevel()==0&&reopened.launcher.fps==120,"CANCEL keeps the launcher settings");
 reopened.act(211);reopened.act(272);
 need(reopened.menuMusicLevel()==100&&reopened.launcher.fps==60&&reopened.backend.loadLauncherPreferences(Config{}).fps==60,"CONFIRM restores and saves the launcher defaults");
 reopened.closeSettings();reopened.padActions(XINPUT_GAMEPAD_Y);need(reopened.settings&&reopened.category==launcherTab,"gamepad opens Home Settings");
 need(!fs::exists(root/L"build/native/manual-temporary-8-20261025/profile/launcher.ini")&&
      !fs::exists(root/L"build/native/mk2-native-v1/profile/launcher.ini"),"Home save does not create a game profile");

 const auto legacy=root/L"legacy";
 const auto ini=legacy/L"build/native/manual-temporary-8-20261025/profile/launcher.ini";
 const auto audio=legacy/L"build/native/launcher-profile/menu-audio.cfg";
 fs::create_directories(ini.parent_path());fs::create_directories(audio.parent_path());
 {std::ofstream(ini)<<"[Launcher]\nFPS=240\nVSync=0\nReducedMotion=1\nFullscreen=0\n[MK1]\nGameVolume=23\n";
  std::ofstream(audio)<<"Volume=27\nMuted=1\n";}
 const auto original=readImage(ini);
 App migrated(legacy);migrated.openSettings();
 need(migrated.launcher.fps==240&&!migrated.launcher.vsync&&migrated.launcher.reducedMotion&&
      !migrated.launcher.fullscreen&&migrated.launcher.musicVolume==27&&migrated.launcher.musicMuted,
      "existing launcher preferences and menu volume are carried forward");
 migrated.act(211);migrated.act(272);need(readImage(ini)==original,"launcher save leaves the legacy game profile byte-exact");
 // LAUNCHER WINDOW: WINDOW, FULLSCREEN, STRETCHED; the stretch is saved with the fullscreen.
 {App again(root);again.act(11);need(again.draftLauncher.fullscreen&&!again.draftLauncher.stretch,"the restored defaults open in fullscreen");
  again.act(206);need(again.launcher.fullscreen&&again.launcher.stretch&&again.backend.loadLauncherPreferences(Config{}).stretch&&
       again.backend.loadLauncherPreferences(Config{}).fullscreen,"FULLSCREEN steps to STRETCHED, saved with the fullscreen");
  again.act(App::part(206,0));need(!again.launcher.fullscreen&&!again.backend.loadLauncherPreferences(Config{}).fullscreen,"a click on WINDOW saves the window");
  again.act(206);need(again.launcher.fullscreen&&!again.launcher.stretch,"WINDOW steps to FULLSCREEN");}
}
int wmain(int argc,wchar_t** argv){try{
 need(argc==2||argc==3,"isolated root and optional source project required");App app(argv[1]);
 launcherFromHome(app.backend.root()/L"home");
 app.mk1Available=true;app.selectMachine(0);app.openGame();
 need(app.settings&&app.editingGame,"GAME opens the selected game's page");app.key('4');need(app.category==3,"ARCADE section");
 app.hitTargets();for(int id:{260,261,262,263,264}){
  auto c=std::find_if(app.controls.begin(),app.controls.end(),[&](const Control& value){return value.id==id;});
  need(c!=app.controls.end()&&!c->enabled,"operator controls unavailable without real profile");
 }
 app.key('3');need(app.category==2,"AUDIO section");const Rect volume=bar(app,270);
 drag(app,270,volume.x-10,false);need(app.draft.gameVolume==0,"volume lower bound");
 drag(app,270,volume.x+volume.w+10,false);need(app.draft.gameVolume==100,"volume upper bound");
 drag(app,270,volume.x+volume.w*.37f,false);need(app.draft.gameVolume==37&&app.backend.config.gameVolume==100,"volume continuous percentage, saved only when let go");
 app.release(270);app.pressed=-1;need(app.backend.config.gameVolume==37,"let go: saved");
 auto actions=app.actions();app.focus=int(std::find(actions.begin(),actions.end(),270)-actions.begin());app.key(VK_LEFT);
 need(app.draft.gameVolume==32&&app.backend.config.gameVolume==32,"volume keyboard direction, saved at once");
 app.act(212);need(!app.settings&&app.backend.config.gameVolume==32&&app.draft.gameVolume==32,"BACK keeps the saved volume");
 app.selectMachine(1);need(app.backend.config.gameVolume==100,"MK2 independent volume");
 app.mk2Available=true;app.openGame();app.key('3');app.hitTargets();
 const auto mk2Volume=std::find_if(app.controls.begin(),app.controls.end(),[](const Control& value){return value.id==270;});
 need(mk2Volume!=app.controls.end()&&mk2Volume->enabled,"MK2 offers its software volume, as MK1 and MK3");
 const auto mk2Actions=app.actions();need(std::find(mk2Actions.begin(),mk2Actions.end(),270)!=mk2Actions.end(),"MK2 keyboard navigation reaches the volume");
 drag(app,270,volume.x+volume.w*.37f);need(app.backend.config.gameVolume==37,"MK2 volume saved when let go");
 drag(app,270,volume.x+volume.w+10);need(app.backend.config.gameVolume==100,"MK2 volume back at 100");
 app.act(212);app.selectMachine(0);need(app.backend.config.gameVolume==32,"MK1 volume reload");
 app.openGame();app.key('4');app.act(271);need(!app.pending,"missing ranking cannot request destructive action");
 menuAudio(app);
 std::cout<<"PASS Home launcher settings, menu audio preview, saved at once, restart, confirmed restore, migration and game isolation\n";
 std::cout<<"PASS game sections, disabled missing profile, volume pointer/keyboard saved at once and per-game isolation\n";
 if(argc==3)realPricing(fs::absolute(argv[2]),fs::absolute(argv[1])/L"rom-backed");
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

#ifndef _WIN32
int main(int argc,char** argv){return posixwin::wideMain(argc,argv,wmain);}
#endif
