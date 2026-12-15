// MK3 operator adjustments (launcher ARCADE page) against the user's own ROM and generated factory seed:
//   mk3_operator_tests <project root> <scratch dir>
// Checks the Wolf Unit bank facts (44 adjustments, checksum at word 8B0h), the 61 pricing presets and FFB06DD0's copy
// order, the ranking reset, and the 49152-byte compare-and-swap under the game's .cmos.lock. No ROM byte or text is stored here.
#include "mk2_profile.hpp"
#include "mk3_program.hpp"
#include "mk5_operator_settings.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#ifndef _WIN32
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif
namespace fs=std::filesystem;
namespace {
void need(bool value,const char* why){if(!value)throw std::runtime_error(why);}
std::vector<uint8_t> readFile(const fs::path& path){std::ifstream f(path,std::ios::binary);need(bool(f),"read fixture");return {std::istreambuf_iterator<char>(f),{}};}
}
int main(int argc,char** argv){
 try{
  need(argc==3,"usage: mk3_operator_tests <root> <scratch>");
  const fs::path root=argv[1],scratch=argv[2];
  const auto program=mk3::LoadProgram(root/"roms/mk3");
  const auto seed=readFile(root/"generated/mk3"/program.sha256/"factory-default-cmos.bin");
  using mkoperator::Game;
  need(mkoperator::SettingsChecksumValid(seed),"the factory seed's adjustment checksum is valid by the Wolf Unit rule");
  need(mkoperator::ReadParameter(seed,14)==3&&mkoperator::ReadParameter(seed,1)==1&&mkoperator::ReadParameter(seed,18)==0&&mkoperator::ReadParameter(seed,21)==1,
       "factory: MEDIUM, preset 1, no free play, standard pricing");
  need(mkoperator::CoinagePresets(Game::Mk3)==61,"61 presets");
  for(unsigned n=1;n<=61;++n)need(!mkoperator::CoinageLabel(Game::Mk3,program.bytes,n).empty(),"every preset has a name");
  // Preset 1 rewritten from its own entry keeps the factory bank, but for adjustment 1Eh: the factory restore leaves it 0
  // and the entry's word 16 (FFB06DD0's last PUT_ADJ) sets it, as choosing USA 1 in the game's own menu does.
  {auto image=seed;mkoperator::ApplyCoinage(image,program.bytes,Game::Mk3,1,false);
   for(unsigned n=0;n<44;++n)need(n==0x1e||mkoperator::ReadParameter(image,n)==mkoperator::ReadParameter(seed,n),"preset 1 over the factory bank");
   need(mkoperator::ReadParameter(image,0x1e)==mkoperator::ProgramField(program.bytes,mkoperator::CoinageOffset(Game::Mk3,1)+32,2)&&mkoperator::SettingsChecksumValid(image),"adjustment 1Eh from word 16");}
  // USA 4 (entry 4): adjustment 0xA = 1, 2 = 1, 6 = 2 (tools/mk3/test_operator.py, from FFB06DD0's order).
  auto image=seed;mkoperator::ApplyCoinage(image,program.bytes,Game::Mk3,4,true);
  mkoperator::WriteParameter(image,14,5);mkoperator::UpdateSettingsChecksum(image);
  need(mkoperator::ReadParameter(image,1)==4&&mkoperator::ReadParameter(image,0xa)==1&&mkoperator::ReadParameter(image,2)==1&&mkoperator::ReadParameter(image,6)==2,"USA 4 copied in FFB06DD0's order");
  need(mkoperator::ReadParameter(image,18)==1&&mkoperator::ReadParameter(image,14)==5&&mkoperator::SettingsChecksumValid(image),"free play, VERY HARD, checksum");
  for(size_t n=0;n<image.size();++n)if(image[n]!=seed[n])need(n%2==0&&n>=0x1000&&n<0x1164,"only low bytes of the bank and its checksum change");
  // Ranking reset (FFAB6D70): from a dirty ranking (low and high bytes of words C00h..C88h), the low bytes come back to the
  // ranking the game itself wrote into the factory seed; the high bytes and the rest of the image stay as they were.
  {auto dirty=seed;for(size_t n=0x1800;n<0x1912;++n)dirty[n]=uint8_t(n*37+11);
   auto reset=dirty;mkoperator::ResetHighScores(reset,program.bytes,Game::Mk3);
   for(size_t n=0;n<reset.size();++n)need(reset[n]==(n%2==0&&n>=0x1800&&n<=0x1910?seed[n]:dirty[n]),"ranking reset writes the factory ranking and nothing else");
   auto again=reset;mkoperator::ResetHighScores(again,program.bytes,Game::Mk3);need(again==reset,"ranking reset idempotent");}
  // The 49152-byte image swaps under .cmos.lock and keeps its size; a 16384-byte writer lock refuses it.
  const auto profile=scratch/"mk3-operator";fs::remove_all(profile);fs::create_directories(profile);
  {std::ofstream f(profile/"cmos.bin",std::ios::binary);f.write(reinterpret_cast<const char*>(seed.data()),std::streamsize(seed.size()));need(bool(f),"write fixture");}
  const auto loaded=mk2::LoadCmosFile(profile/"cmos.bin",0xc000);need(loaded.image==seed,"48 KB profile loads");
  bool wrongSize=false;try{mk2::LoadCmosFile(profile/"cmos.bin");}catch(const std::exception&){wrongSize=true;}
  need(wrongSize,"the T-Unit size refuses the Wolf Unit image");
  mk2::CompareAndSwapCmosFile(profile/"cmos.bin",image,loaded.sha256,mk2::CmosLock::Mk3Profile);
#ifdef _WIN32
  need(readFile(profile/"cmos.bin")==image&&!fs::exists(profile/".cmos.lock"),"swapped under the lock, lock released");
  {std::ofstream held(profile/".cmos.lock");}
#else
  // Linux/macOS: the lock is an flock on a .cmos.lock that stays (mk2_profile.cpp, mk3_host.cpp).
  const int held=open((profile/".cmos.lock").c_str(),O_RDWR);
  need(readFile(profile/"cmos.bin")==image&&held>=0&&flock(held,LOCK_EX|LOCK_NB)==0,"swapped under the lock, lock released");
#endif
  bool locked=false;try{mk2::CompareAndSwapCmosFile(profile/"cmos.bin",seed,mk2::LoadCmosFile(profile/"cmos.bin",0xc000).sha256,mk2::CmosLock::Mk3Profile);}catch(const std::exception&){locked=true;}
#ifndef _WIN32
  close(held);
#endif
  need(locked&&readFile(profile/"cmos.bin")==image,"a running game's lock blocks the edit");
  fs::remove_all(profile);
  std::cout<<"mk3 operator: ok\n";return 0;
 }catch(const std::exception& e){std::cerr<<"mk3 operator: "<<e.what()<<'\n';return 1;}
}
