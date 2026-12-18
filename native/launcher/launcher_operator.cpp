#include "mk5_path.hpp"
#include "launcher_backend.hpp"
#include "mk2_profile.hpp"
#include "mk2_program.hpp"
#include "mk3_program.hpp"
#include "mk5_operator_settings.hpp"
#include "mk5_program.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs=std::filesystem;
namespace {
mkoperator::Game operatorGame(int index){return index==0?mkoperator::Game::Mk1:index==1?mkoperator::Game::Mk2:mkoperator::Game::Mk3;}
mk2::CmosLock writerLock(int index){return index==0?mk2::CmosLock::Mk1Session:index==1?mk2::CmosLock::Mk2Profile:mk2::CmosLock::Mk3Profile;}
bool same(const mklauncher::GameAdjustments& a,const mklauncher::GameAdjustments& b){return a.difficulty==b.difficulty&&a.coinage==b.coinage&&a.freePlay==b.freePlay&&a.customCoinage==b.customCoinage;}
std::vector<uint8_t> lane(const fs::path& path){
 for(auto p=mk5path::Absolute(path);!p.empty();){const auto attr=GetFileAttributesW(p.c_str());if(attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_REPARSE_POINT))throw std::runtime_error("linked operator ROM path");const auto parent=p.parent_path();if(parent==p)break;p=parent;}
 if(fs::file_size(path)!=0x80000)throw std::runtime_error("operator ROM size differs");
 std::ifstream file(path,std::ios::binary);std::vector<uint8_t> data(0x80000);
 if(!file.read(reinterpret_cast<char*>(data.data()),data.size())||file.peek()!=EOF)throw std::runtime_error("operator ROM read failed");
 return data;
}
}
namespace mklauncher {
bool Backend::adjustmentsAvailable()const{return adjustmentsAvailable_;}
bool Backend::rankingAvailable()const{return adjustmentsAvailable_;}
int Backend::coinagePresets()const{return int(coinageLabels_.size());}
bool Backend::dipSwitchesAvailable()const{return adjustmentsAvailable_||gameIndex_==2;}
bool Backend::refreshAdjustments(bool read){
 adjustmentsAvailable_=false;adjustmentsFromSeed_=false;adjustments={};adjustmentsImage_.clear();adjustmentsProgram_.clear();coinageLabels_.clear();adjustmentsSha_.clear();
 if(!read)return false;
 try{
  adjustmentsPath_=operatorPath(false);if(adjustmentsPath_.empty())return false;
  // Never started (issue #37): the game would boot from its factory seed, so the adjustments start from it too.
  const bool fromSeed=!fs::exists(adjustmentsPath_);const auto source=fromSeed?operatorSeed():adjustmentsPath_;
  if(source.empty()||!fs::exists(source))return false;
  const auto game=operatorGame(gameIndex_);
  auto profile=mk2::LoadCmosFile(source,game==mkoperator::Game::Mk3?0xc000:16384);
  if(!mkoperator::SettingsChecksumValid(profile.image))throw std::runtime_error("operator settings checksum differs");
  GameAdjustments current;current.difficulty=int(mkoperator::ReadParameter(profile.image,14));current.coinage=int(mkoperator::ReadParameter(profile.image,1));
  const auto freeplay=mkoperator::ReadParameter(profile.image,18);current.freePlay=freeplay!=0;current.customCoinage=mkoperator::ReadParameter(profile.image,21)==0;
  if(current.difficulty<1||current.difficulty>5||current.coinage<1||unsigned(current.coinage)>mkoperator::CoinagePresets(game)||freeplay>1)throw std::runtime_error("native operator value outside ROM menu range");
  const auto roms=operatorRoms();
  auto program=gameIndex_==0?LoadMk5Program(roms).bytes:gameIndex_==1?mk2::VerifyProgramLanes(lane(roms/L"uj12.l31"),lane(roms/L"ug12.l31")).bytes:mk3::LoadProgram(roms).bytes;
  // Credits to start / to continue: adjustments 11 and 12, entry words 7 and 8 (MK1, MK2) or 8 and 9 (MK3).
  const size_t credits=game==mkoperator::Game::Mk3?16:14;
  for(unsigned n=1;n<=mkoperator::CoinagePresets(game);++n){
   const auto text=mkoperator::CoinageLabel(game,program,n);std::wstring label(text.begin(),text.end());
   const auto at=mkoperator::CoinageOffset(game,n);label+=L" / "+std::to_wstring(mkoperator::ProgramField(program,at+credits,2))+L" / "+std::to_wstring(mkoperator::ProgramField(program,at+credits+2,2));
   coinageLabels_.push_back(std::move(label));
  }
  adjustments=current;adjustmentsImage_=std::move(profile.image);adjustmentsSha_=std::move(profile.sha256);adjustmentsProgram_=std::move(program);adjustmentsFromSeed_=fromSeed;adjustmentsAvailable_=true;return true;
 }catch(const std::exception& error){
  std::clog<<"operator profile unavailable: "<<error.what()<<'\n';
  status_=L"Game adjustments unavailable: check the profile's CMOS and ROM files.";return false;
 }catch(...){status_=L"Game adjustments unavailable: check the profile's CMOS and ROM files.";return false;}
}
std::wstring Backend::coinageLabel(const GameAdjustments& value)const{
 if(value.freePlay)return L"FREE PLAY";
 if(value.customCoinage)return L"CUSTOM / CMOS";
 if(value.coinage>=1&&size_t(value.coinage)<=coinageLabels_.size())return coinageLabels_[size_t(value.coinage-1)];
 return L"PRESET "+std::to_wstring(value.coinage);
}
// The profile the first start would create from the seed, before the first edit replaces it (compare-and-swap from the seed).
void Backend::createOperatorProfile(){
 if(!adjustmentsFromSeed_)return;
 if(gameIndex_==1)mk2::PrepareCmosProfile(adjustmentsPath_.parent_path(),operatorSeed());
 else if(!fs::exists(adjustmentsPath_))mk2::CreateCmosFile(adjustmentsPath_,adjustmentsImage_,writerLock(gameIndex_));
 adjustmentsFromSeed_=false;
}
bool Backend::saveAll(const Config& requested,const GameAdjustments& wanted){
 if(running()){status_=L"Close the game before saving adjustments.";return false;}
 if(wanted.difficulty<1||wanted.difficulty>5||wanted.coinage<1||unsigned(wanted.coinage)>mkoperator::CoinagePresets(operatorGame(gameIndex_))){status_=L"Adjustments outside the arcade's values.";return false;}
 const auto before=config;const bool changed=!same(wanted,adjustments);auto image=adjustmentsImage_;
 try{
  if(operatorPath()!=adjustmentsPath_)throw std::runtime_error("selected operator profile changed; reopen Settings");
  if(changed&&!adjustmentsAvailable_)throw std::runtime_error("operator profile unavailable");
  const bool repricing=wanted.coinage!=adjustments.coinage||(!wanted.customCoinage&&adjustments.customCoinage);
  if(changed){
   if(repricing)mkoperator::ApplyCoinage(image,adjustmentsProgram_,operatorGame(gameIndex_),unsigned(wanted.coinage),wanted.freePlay);
   else mkoperator::WriteParameter(image,18,wanted.freePlay?1:0);
   mkoperator::WriteParameter(image,14,uint32_t(wanted.difficulty));mkoperator::UpdateSettingsChecksum(image);
  }
  auto commit=[&]{
   config=requested;
   if(repricing||wanted.freePlay!=adjustments.freePlay)config.cmosCoinage=true;
   if(!save())throw std::runtime_error("preferences atomic save failed");
   if(gameIndex_==2)mk3Engine_=config.mk3Engine;   // the edition saved in Settings is the one the card shows and PLAY starts
  };
  if(adjustmentsAvailable_&&changed)createOperatorProfile();
  if(adjustmentsAvailable_&&!adjustmentsFromSeed_){   // still from the seed: nothing in the CMOS changed, no profile to swap
   const auto sha=mk2::CompareAndSwapCmosFile(adjustmentsPath_,image,adjustmentsSha_,writerLock(gameIndex_),commit);
   adjustments=wanted;adjustmentsImage_=std::move(image);adjustmentsSha_=sha;
  }else commit();
  status_=L"Preferences and adjustments saved for this game.";return true;
 }catch(const std::exception& error){
  std::clog<<"operator save failed: "<<error.what()<<'\n';
  config=before;status_=L"Could not save; check access and whether the profile changed, then reopen the adjustments.";return false;
 }
}

bool Backend::resetHighScores(){
 if(running()||!rankingAvailable()){status_=L"Ranking unavailable: close the game and open the adjustments.";return false;}
 try{
  if(operatorPath()!=adjustmentsPath_)throw std::runtime_error("selected ranking profile changed; reopen Settings");
  createOperatorProfile();auto image=adjustmentsImage_;mkoperator::ResetHighScores(image,adjustmentsProgram_,operatorGame(gameIndex_));
  adjustmentsSha_=mk2::CompareAndSwapCmosFile(adjustmentsPath_,image,adjustmentsSha_,writerLock(gameIndex_));
  adjustmentsImage_=std::move(image);status_=L"Ranking reset by the arcade's own routine.";return true;
 }catch(...){status_=L"Could not reset the ranking; the profile was not replaced.";return false;}
}
}
