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
  if(!app.settings||!app.editingGame||app.draft.video().sync!=2)throw std::runtime_error("MK2 settings defaults");
  // MK2 without the native package: no presenter options, two filters, and sync without VRR.
  App::Row row;
  for(int id:{255,256,200,int(videoScale),int(videoCas),int(videoSmaa),int(videoBilateral)})
   if(!app.rowOf(id,row)||row.enabled)throw std::runtime_error("MK2 without the native package offers no presenter options");
  if(!app.rowOf(201,row)||row.options.size()!=2)throw std::runtime_error("MK2 without the native package offers two filters");
  app.act(App::part(videoProfile,1));if(app.videoRemastered)throw std::runtime_error("PROFILE disabled without the native package");
  app.key('2');
  if(!app.rowOf(250,row)||row.options.size()!=2||row.value!=1)throw std::runtime_error("MK2 sync offers V-SYNC and IMMEDIATE");
  app.act(App::part(250,0));if(app.draft.video().sync!=0)throw std::runtime_error("V-SYNC chosen");
  const auto ini=app.backend.root()/L"build/native/mk2-arcade-v1/profile/launcher.ini";
  if(!fs::exists(ini)||app.backend.config.video().sync!=0)throw std::runtime_error("a change is saved without SAVE");
  app.act(App::part(250,1));if(app.draft.video().sync!=2)throw std::runtime_error("IMMEDIATE chosen");
  app.key('1');app.act(201);app.draft.video().scanlines=3;
  if(app.backend.config.video().filter!=1)throw std::runtime_error("filter saved");
  app.act(211);app.act(272);app.key('2');app.act(211);app.act(272);
  if(app.draft.video().sync!=2||app.draft.video().scanlines!=0||app.draft.video().filter!=0||app.draft.video().highRefresh||app.draft.remastered||app.draft.video().scalefx||app.draft.video().scalefxAmount!=100)
   throw std::runtime_error("MK2 restore shows unsupported VRR or non-default capabilities");
  if(app.backend.config.video().filter!=0||app.backend.config.video().sync!=2)throw std::runtime_error("restore saved");
  if(!app.backend.selectGame(0)||app.backend.config.video().sync!=1)throw std::runtime_error("MK1 isolated defaults");
  if(!app.backend.selectGame(1)||app.backend.config.video().sync!=2)throw std::runtime_error("MK2 isolated settings reload");
  app.closeSettings();app.selected=2;app.openDetails();app.openGame();
  if(app.settings)throw std::runtime_error("an unavailable cabinet has no game page");
  app.openSettings();
  if(!enabled()||app.category!=launcherTab||app.editingGame)throw std::runtime_error("unavailable selection keeps collection Settings only");
  std::cout<<"PASS: MK2 game page without the native package, changes saved at once, confirmed restore and MK1/MK2 profile isolation\n";return 0;
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
