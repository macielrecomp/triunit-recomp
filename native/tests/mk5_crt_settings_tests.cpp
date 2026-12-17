// mk5crt::Settings::load (mk5_crt.hpp): the presets, the MK1_CRT_* overrides read as unsigned decimals in their
// validated ranges, whatever the process's decimal separator (macOS reads them with strtod_l in the C locale).
#include "mk5_crt.hpp"
#include <clocale>
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>

namespace {
void verify(bool value,const char* why){if(!value)throw std::runtime_error(why);}
mk5crt::Settings load(const std::map<std::string,std::string>& values){
 mk5crt::Settings s;
 s.load([&](const char* name){const auto f=values.find(name);return f==values.end()?std::string():f->second;});
 return s;
}
bool refused(const std::map<std::string,std::string>& values){try{load(values);}catch(const std::runtime_error&){return true;}return false;}
}

int main(){
 try{
  verify(load({}).mode==0&&!load({}).enabled(),"no preset: off");
  verify(load({{"MK1_CRT_PRESET","bvm-4k"}}).mode==2&&load({{"MK1_CRT_PRESET","bvm-4k"}}).mask_scale==2,"bvm-4k: RGB-black, mask scale 2");
  verify(load({{"MK1_CRT_PRESET","phosphor"}}).phosphor(),"phosphor");
  verify(refused({{"MK1_CRT_PRESET","vga"}}),"an unknown preset is refused");
  for(const char* locale:{"C","pt_BR.UTF-8","de_DE.UTF-8"}){
   if(!std::setlocale(LC_ALL,locale))continue;   // a system without that locale tests the others
   const auto s=load({{"MK1_CRT_PRESET","bvm-1080"},{"MK1_CRT_HALATION","0.05"},{"MK1_CRT_GAIN","1.3"},{"MK1_CRT_MASK_SCALE","3"}});
   verify(std::fabs(s.halation-.05f)<1e-7f&&std::fabs(s.gain-1.3f)<1e-7f,"decimals read with a dot whatever the locale");
   verify(s.mask_scale==3&&s.mask_pitch==6,"an integer mask scale");
   verify(refused({{"MK1_CRT_PRESET","bvm-1080"},{"MK1_CRT_HALATION","0,05"}}),"a comma is not a decimal here");
   verify(refused({{"MK1_CRT_PRESET","bvm-1080"},{"MK1_CRT_HALATION","0.5"}}),"outside the validated range");
   verify(refused({{"MK1_CRT_PRESET","bvm-1080"},{"MK1_CRT_GAIN","1.2.3"}}),"two dots");
   verify(refused({{"MK1_CRT_PRESET","bvm-1080"},{"MK1_CRT_GAIN","-1.3"}}),"a sign");
   verify(refused({{"MK1_CRT_PRESET","bvm-1080"},{"MK1_CRT_GAIN","."}}),"a dot alone");
   verify(refused({{"MK1_CRT_PRESET","bvm-4k"},{"MK1_CRT_MASK_SCALE","3"}}),"RGB-black needs a mask scale of 2 or 4");
  }
  std::setlocale(LC_ALL,"C");
  verify(load({{"MK1_CRT_PRESET","phosphor"},{"MK1_CRT_GAIN","1.3"}}).gain==1,"phosphor keeps its fixed coefficients");
 }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
 std::cout<<"PASS: CRT settings (presets, decimal overrides in any locale, validated ranges)\n";
 return 0;
}
