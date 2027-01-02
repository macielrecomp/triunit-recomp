#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef _WIN32
#include <windows.h>
#else
#include "launcher_posix.hpp"
#endif
#include "mk5_controls.hpp"
#include <array>
#include <cwctype>
#include <deque>
#include <filesystem>
#include <future>
#include <string>
#include <utility>
#include <vector>
namespace mklauncher {
// One game of the local setup queue (tools/setup/setup.py run by the user's Python, see Backend::queueSetup).
struct SetupGame {
 std::filesystem::path folder;                 // ROM folder chosen for this game (build/native/launcher-profile/setup.cfg)
 bool queued=false,active=false,verified=false; // verified: the last --verify-only report or a finished setup was ok
 std::string mode,step,state,message,program;  // last progress file; state: queued, running, done, failed, cancelled
 std::string code,hint,detail;                 // failed: setup.py SetupError code, plain hint, one technical line
 int unitsDone=0,unitsTotal=0;double elapsed=0,estimate=0; // estimate: seconds of the last finished setup here (0 = none)
 std::vector<std::pair<std::string,std::string>> files; // last --verify-only report: file name, status
 std::vector<std::string> checks;              // digests the manifest pins (size, crc32, sha1, sha256)
 std::vector<std::string> lines;               // Hi-Res Art (Backend::art): what it will fetch, from where and its size
};
// The name the user reads for the 8x pictures (plan 2026-12-04 "Nome"; tools/remaster/provide.py NAME, the same). The folder
// fighters_8x/, the fighters8x key and MK1_FIGHTERS_8X keep their names.
inline constexpr wchar_t artName[]=L"Hi-Res Art";
inline std::wstring artTitle(){std::wstring s=artName;for(auto& c:s)c=wchar_t(towupper(c));return s;}   // HI-RES ART
// A fighter layer the game counted in fewer frames is not drawn yet (tools/remaster/sprites.py's RARE, the same).
inline constexpr unsigned rareFrames=3;
// Minutes left at the pace seen: done poses in ms; 0 (say nothing) before the first one.
constexpr size_t minutesLeft(size_t left,size_t done,unsigned long long ms){return done&&left?size_t(left*ms/done/60000+1):0;}
struct SetupRequirements {
 bool checked=false,ok=false,windows64=false,pythonSupported=false;std::string python,compiler,validated;
 bool usablePython()const{return checked&&windows64&&pythonSupported&&!python.empty();}
};
struct VideoConfig {
 // color: 0 ORIGINAL, 1 ARCADE (the default since 08/12/2026), 2 WARM; arcade: the INI marker of that change (always 1).
 int scanlines=0,filter=0,sync=1,color=1,brightness=100,scalefxAmount=100,scaleMode=0,cas=0,bilateral=0,arcade=1;
 // HDR: 1 when Windows has HDR on; paper white and peak in nits (0 = from Windows); highlights only in [Video.Remastered].
 int hdr=1,hdrPaper=0,hdrPeak=0,hdrHighlights=0;
 int darkStages=4095;   // [Video.Remastered]: the painted stages (MK1_DARK_STAGES, mk5look::Arena - 1; MK2_DARK_STAGES, mk2art::Stage - 1; MK3_DARK_STAGES, Subway first), one bit an arena; 0: none (MK1: the arcade's stages)
 bool paintedStages=true; // Arcade scenery suppresses the mask at launch without clearing individual choices.
 bool scalefx=false,bezel=true,highRefresh=false,smaa=false,fullscreen=true;
 bool widescreen=false; // [Video.Remastered] only: the arena beyond the arcade's 4:3 (MK1_/MK2_/MK3_WIDESCREEN), no TV frame
 bool fill=false;       // with widescreen: the 16:9 frame stretched over a screen of another shape (MK1_FILL)
 bool fighters8x=false; // [Video.Remastered] of MK1, native MK2 and MK3: fighters drawn from 8x pictures (MK1_FIGHTERS_8X=fighters_8x/<game>)
};
struct Config {
 int fps=60,uiVolume=0,gameVolume=100,audioLatency=1;
 int mk3Engine=1; // [MK3] Engine: saved MK3 card choice (see Backend::mk3Engine); absent, 0 or invalid -> 1, native Original
 bool blood=true,violence=true,cmosCoinage=false,remastered=false,reducedMotion=false,vsync=true,fullscreen=true,videoEffects=false;
 bool saveOnExit=false; // save state automatically when quitting with ESC
 std::array<VideoConfig,2> videos{}; // [Video.Original] / [Video.Remastered]; for MK3 the profile of each edition (mk3Engine 1 / 2)
 VideoConfig& video(bool remastered){return videos[remastered];}
 const VideoConfig& video(bool remastered)const{return videos[remastered];}
 VideoConfig& video(){return video(remastered);}
 const VideoConfig& video()const{return video(remastered);}
};
// MK3 command line (Backend::launch): the native package's files, the edition, the CMOS profile and the cabinet's DSW
// (--dsw-word, INPUT_PORTS(mk3) default FD7Dh; Blood 4000h and Violence 8000h from Config, the operator's DIP switches),
// passed only when a switch differs from the default.
constexpr unsigned mk3DefaultDsw=0xfd7d;
constexpr unsigned mk3DswWord(const Config& c){return (mk3DefaultDsw&~0xc000u)|(c.blood?0x4000u:0)|(c.violence?0x8000u:0);}
std::vector<std::wstring> mk3Arguments(const std::filesystem::path& executable,const std::filesystem::path& roms,const std::filesystem::path& seed,
                                       const std::filesystem::path& graphics,const std::filesystem::path& profile,bool remastered,const Config& c);
struct GameAdjustments {int difficulty=3,coinage=1;bool freePlay=false,customCoinage=false;};
struct LauncherPreferences {
 int fps=60,musicVolume=100;
 bool vsync=true,reducedMotion=false,fullscreen=true,musicMuted=false;
 bool stretch=false; // fullscreen only: the layout stretched over a screen wider than 16:9 (saved as Fullscreen=2)
};
class Backend {
public:
 explicit Backend(const std::filesystem::path& root);
 ~Backend();
 Backend(const Backend&)=delete;
 Backend& operator=(const Backend&)=delete;
 Config config;
 // adjustments=false skips the operator adjustments (they read and verify the program ROM): the startup and a card
 // selection need only the preferences; Settings loads them again.
 bool load(bool adjustments=true);bool save();void reset();
 // Another game's launcher.ini as load() reads it, to draw its cabinet's quick toggles; config and status stay as they were.
 Config peekProfile(int game);
 LauncherPreferences loadLauncherPreferences(const Config& legacy)const;
 bool saveLauncherPreferences(const LauncherPreferences&)const;
 // Player controls of every game (build/native/launcher-profile/controls.cfg); absent or invalid: the original layout.
 mk5controls::Config loadControls()const;bool saveControls(const mk5controls::Config&)const;bool saveSaveOnExitAll(bool)const;
 GameAdjustments adjustments;
 bool refreshAdjustments(bool read=true);bool adjustmentsAvailable()const;
 bool rankingAvailable()const;int coinagePresets()const; // presets of the loaded ROM table (58, MK3 61); 0 without adjustments
 // Blood and Violence: the cabinet's DIP switches, offered with the CMOS adjustments and always for MK3, whose launch passes
 // them as its DSW (mk3Arguments).
 bool dipSwitchesAvailable()const;
 std::wstring coinageLabel(const GameAdjustments&)const;
 bool saveAll(const Config&,const GameAdjustments&);bool resetHighScores();
 bool selectGame(int index,bool adjustments=true);
 bool available(int index) const;
 // MK3 edition of the native package (D1, 14/11/2026: no temporary core): 1 native Original, 2 native Remastered (video layers
 // 1 and 2; arcade audio in both, D7). chooseMk3Engine saves the choice as [MK3] Engine and load() restores it; available(2) is
 // the native package. A refused launch (manifest, executable or ROM check) reports the error and leaves MK3 unavailable;
 // nothing else is started. The launch passes the edition's video profile, GameVolume and AudioLatency as native MK2 does.
 int mk3Engine() const{return mk3Engine_;}
 bool setMk3Engine(int engine); // effective engine of this session only
 bool chooseMk3Engine(int engine);
 bool remasteredAvailable() const;
 // Local setup (tools/setup/setup.py): a game is offered only after its record in generated/<game>/<sha>/ exists.
 bool setupFinished(int index) const;
 bool startSetup(const std::filesystem::path& roms); // one folder for every game: sets the three folders, queues three setups
 bool setupRunning();                                // also advances the queue
 // Setup queue: one setup.py at a time in a kill-on-close Job Object (Cancel or closing the launcher ends its whole tree).
 // The --requirements run tries PATH, registered interpreters and the optional portable Python.
 const SetupGame& setupGame(int index)const{return setupGames_.at(size_t(index));}
 const SetupRequirements& setupRequirements()const{return requirements_;}
 bool setRomFolder(int index,const std::filesystem::path& folder);
 bool setPrepareComplete(bool ready)const;
 // The user confirms owning the original board/ROM files before any verify or build (saved in setup.cfg).
 bool romsAcknowledged()const{return acknowledged_;}
 bool acknowledgeRoms(bool value);
 bool queueSetup(int index,bool verifyOnly);
 void checkRequirements();
 bool updatesEnabled()const{return updatesEnabled_;}
 enum class Updates {Off,Ask,Notify,Auto};
 Updates updateMode()const{return updateMode_;}
 bool setUpdateMode(Updates mode);
 std::filesystem::path verifiedRestartPath()const;
 bool updating()const{return activeSetup_.game==releaseJob;}
 bool installingRelease()const{return updating()&&activeSetup_.verify;}
 bool restartRequired()const{return restartRequired_;}
 const std::string& releaseVersion()const{return releaseVersion_;}
 void updateRelease(bool install);
 bool installingTools()const{return activeSetup_.game==portableJob;}
#ifdef _WIN32
 bool installTools();
#endif
 void cancelSetup();
 std::filesystem::path setupLog(int index)const;    // logs/setup-<game>.log
 // A failed setup in words for the player, never the raw error (that stays in the log and in the report).
 std::wstring failureText(int index)const;
 std::wstring failureHint(int index)const;
 std::wstring setupReport(int index)const;         // Copy report: versions, step, code, detail, log tail; %USERPROFILE% hidden
 std::filesystem::path setupOutput(int index)const; // generated/<game>/<sha>/ of the finished record, empty without one
 // Hi-Res Art's files (UTILITIES): tools/setup/setup.py --fighters-8x in this queue, as setupGame(artJob). describeArt runs it
 // without consent: it reports what it would fetch (art().lines, the lines a terminal prints before its YES) and stops with
 // nothing fetched (state "declined"); prepareArt, after the launcher's CONFIRM, runs it with --accept-download. The run
 // needs a Python provide.py accepts (else state "failed", code "python_version", and failureText says what to install).
 static constexpr int artJob=4;   // after the games (launcher_legal.hpp gameCount)
 const SetupGame& art()const{return setupGames_[artJob];}bool describeArt();bool prepareArt();bool artReady()const;
 bool launchNativeExperiment(const std::filesystem::path& manifest,const std::filesystem::path& settings={});
 // 8x fighters (MK1, native MK2 and MK3, Remastered, VideoConfig::fighters8x): the game leaves each pose it has no 8x picture
 // of in fighters_8x/<game>/pending; while no game runs (drawFighters: when the launcher opens and when a game closes)
 // tools/remaster/sprites.py draws them in the background, one game's folder after another, with fighters_8x/python
 // (tools/setup/setup.py --fighters-8x) or else the user's Python on PATH, and the two network files in fighters_8x/ (never
 // shipped). Starting a game or closing the launcher ends that run; what is left stays pending. fightersNote: the run's
 // progress, or why new poses cannot be drawn; empty with nothing to say.
 // queue: of every game's poses (the question at closing), else of the selected game's.
 std::wstring fightersNote(bool queue=false)const;bool drawingFighters()const{return fightersProcess_!=nullptr;}void drawFighters();
 // PAUSE on the HI-RES ART page (hold true) ends the run and starts none until RESUME (false), across launcher sessions: the
 // choice is the file fighters_8x/paused. The poses left stay pending; the game keeps showing them at 4x meanwhile.
 void holdFighters(bool hold);bool fightersHeld()const{return fightersHeld_;}
 // Each game's poses with a picture (older: only the one from before the refined look), and to draw, as last counted. locked: the cabinet's HI-RES waits, and PLAY starts without the
 // 8x pictures, until the network files are there and the game's first queue has ended (the file fighters_8x/complete-<game>);
 // new poses after that do not lock it again. With nothing drawn and nothing to draw it is free: playing is what leaves poses.
 // countFighters: again, in the background, or now (wait).
 struct FighterShelf{size_t left=0,drawn=0,older=0;bool files=false,locked=true;};
 void countFighters(bool wait);const FighterShelf& fighterShelf(int game)const{return shelves_.at(size_t(game));}
 // The queue for the HI-RES ART page: drawing (game: the folder being drawn), paused by a running game, held by PAUSE, ready
 // (nothing left; full: the disk is at the tool's reserve (sprites.py's RESERVE, 10 GB free); said for readyMs after the queue ends, then idle) or
 // failed; done of total since the queue started, minutes left at this run's pace (0 before its first pose). Idle while no queue ran since the launcher opened and nothing is held.
 struct FightersProgress{enum State{idle,drawing,paused,ready,failed,held}state=idle;int game=0;size_t done=0,total=0,left=0,minutes=0;bool full=false;
  static constexpr ULONGLONG readyMs=15000;};
 FightersProgress fightersProgress(int only=-1)const;   // only: left and minutes of that game alone
 bool launch(unsigned frames=0);void poll(bool resumeFighters=true);bool running() const;
 void requestStop();
 const std::wstring& status() const;const std::filesystem::path& root() const;DWORD exitCode() const;
 HWND gameWindow() const;
private:
 bool launchNative(const std::filesystem::path& manifest,const std::filesystem::path& settings,bool diagnostics);
 bool launchMk3();
 int mk3Engine_=1;bool mk3Native_=false;
 std::filesystem::path root_;
 std::filesystem::path gameExecutable_;
 std::wstring status_;
 HANDLE process_=nullptr,setupProcess_=nullptr,setupJob_=nullptr,fightersProcess_=nullptr,fightersJob_=nullptr;
 std::filesystem::path fighters_;bool fightersFailed_=false; // this session's 8x fighter folder (empty: off); the last run of the tool failed
 // The tool's run: its game, the poses it started with and when. fightersEnd_, per game until a game closes: 1 the folder's
 // run ended, 2 it ended at the tool's limit (tools/remaster/sprites.py LIMIT, exit code 2).
 // fightersTotal_: every game's pending poses when the queue (re)started, at launch or after a game closed.
 // fightersReady_: when the queue last ended with nothing left (0: not since it started).
 // fightersDrawn_/fightersSpent_: poses done and milliseconds of the queue's runs that ended (the pace of minutes left).
 int fightersGame_=0;size_t fightersPoses_=0,fightersTotal_=0,fightersDrawn_=0;ULONGLONG fightersStarted_=0,fightersReady_=0,fightersSpent_=0;std::array<int,3> fightersEnd_{};bool fightersHeld_=false;
 std::array<FighterShelf,3> shelves_;std::future<std::array<FighterShelf,3>> counting_;
 void stopFighters();
 static constexpr int portableJob=-2,releaseJob=-3;
 bool updatesEnabled_=false,restartRequired_=false;
 Updates updateMode_=Updates::Off;
 std::string releaseVersion_,updatedHash_;
 struct SetupJob {int game;bool verify;}; // game -1: --requirements; artJob: Hi-Res Art (verify: describe only)
 std::deque<SetupJob> setupQueue_;SetupJob activeSetup_{-1,false};
 std::array<SetupGame,artJob+1> setupGames_{};SetupRequirements requirements_;   // [artJob]: Hi-Res Art's files
 std::wstring interpreter_,candidateInterpreter_;SetupRequirements candidate_;size_t interpreterTry_=0;bool setupCancelled_=false,acknowledged_=false;ULONGLONG nextSetupRead_=0;
 void pollSetup();void startSetupJob(SetupJob);void finishSetup(DWORD code);void readSetupProgress(int game);
 void loadSetupFolders();bool saveSetupFolders()const;void refreshSetupEstimate(int game);
 DWORD processId_=0,exitCode_=0,gamePid_=0;
 ULONGLONG nextDiscovery_=0;
 bool stopping_=false,nativeExperiment_=false,nativeLiveExperiment_=false,nativePlayable_=false;
 std::filesystem::path mk2Log_;   // the MK2 session log (product/logs): copied into logs/mk2-native/ when the game ends with an error
 int gameIndex_=0;
 bool adjustmentsAvailable_=false,adjustmentsFromSeed_=false;   // FromSeed: no profile yet, read from the first start's seed
 std::filesystem::path adjustmentsPath_;
 std::vector<uint8_t> adjustmentsImage_,adjustmentsProgram_;
 std::vector<std::wstring> coinageLabels_;
 std::string adjustmentsSha_;
 HWND gameWindow_=nullptr;
 bool readSettings(const std::filesystem::path&,const std::string& section,int capabilities,bool mk3Legacy=false);
 bool readProfile(int game);
 std::filesystem::path operatorPath(bool verifyPayload=true)const;
 std::filesystem::path operatorRoms()const;
 std::filesystem::path operatorSeed()const;void createOperatorProfile();
 void inspectGame();
};
}
