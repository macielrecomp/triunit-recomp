#include "../launcher/launcher_main.cpp"
#include <iostream>
int wmain(int argc,wchar_t** argv){
 try{
  if(argc!=2)throw std::runtime_error("isolated root required");
  App app(fs::absolute(argv[1]));
  app.hitTargets();
  auto enabled=[&](){app.hitTargets();return std::find_if(app.controls.begin(),app.controls.end(),[](const Control& c){return c.id==11;})->enabled;};
  if(!enabled())throw std::runtime_error("launcher Settings must be enabled without explicit selection");
  app.key('S');if(!app.settings||app.category!=launcherTab||app.editingGame)throw std::runtime_error("shortcut opens collection Settings only");
  app.act(212);
  app.selected=1;app.mk2Available=true;
  if(app.gameSelected())throw std::runtime_error("hover is not explicit selection");
  app.openDetails();app.details=false;
  if(!enabled())throw std::runtime_error("available selected machine must enable settings");
  app.openGame();
  if(!app.settings||!app.editingGame||app.draft.video().sync!=1)throw std::runtime_error("MK2 settings defaults");
  // MK2 is the native package: every presenter option, four filters and VRR, as MK1 and MK3.
  App::Row row;
  for(int id:{255,200,int(videoScale),int(videoCas),int(videoSmaa),int(videoBilateral)})
   if(!app.rowOf(id,row)||!row.enabled)throw std::runtime_error("MK2 offers the presenter options");
  if(!app.rowOf(201,row)||row.options.size()!=4)throw std::runtime_error("MK2 offers four filters");
  app.key('2');
  if(!app.rowOf(250,row)||row.options.size()!=3||row.value!=1)throw std::runtime_error("MK2 sync offers V-SYNC, VRR and IMMEDIATE");
  app.act(App::part(250,0));if(app.draft.video().sync!=0)throw std::runtime_error("V-SYNC chosen");
  const auto ini=app.backend.root()/L"build/native/mk2-native-v1/profile/launcher.ini";
  if(!fs::exists(ini)||app.backend.config.video().sync!=0)throw std::runtime_error("a change is saved without SAVE");
  app.act(App::part(250,2));if(app.draft.video().sync!=2)throw std::runtime_error("IMMEDIATE chosen");
  app.key('1');app.act(201);app.draft.video().scanlines=3;
  if(app.backend.config.video().filter!=1)throw std::runtime_error("filter saved");
  app.act(211);app.act(272);app.key('2');app.act(211);app.act(272);
  const VideoConfig d{};
  if(app.draft.video().sync!=d.sync||app.draft.video().scanlines!=d.scanlines||app.draft.video().filter!=d.filter||app.draft.video().highRefresh||app.draft.video().scalefx||app.draft.video().scalefxAmount!=d.scalefxAmount)
   throw std::runtime_error("MK2 restore shows the defaults");
  if(app.backend.config.video().filter!=d.filter||app.backend.config.video().sync!=d.sync)throw std::runtime_error("restore saved");
  if(!app.backend.selectGame(0)||fs::exists(app.backend.root()/L"build/native/manual-temporary-8-20261025/profile/launcher.ini"))throw std::runtime_error("MK1 profile untouched");
  if(!app.backend.selectGame(1)||app.backend.config.video().sync!=d.sync)throw std::runtime_error("MK2 settings reload");
  app.closeSettings();app.selected=2;app.openDetails();app.openGame();
  if(app.settings)throw std::runtime_error("an unavailable cabinet has no game page");
  app.openSettings();
  if(!enabled()||app.category!=launcherTab||app.editingGame)throw std::runtime_error("unavailable selection keeps collection Settings only");
  std::cout<<"PASS: MK2 game page with the native presenter options, changes saved at once, confirmed restore and MK1/MK2 profile isolation\n";return 0;
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
