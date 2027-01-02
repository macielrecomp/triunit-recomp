#define NOMINMAX
#include <windows.h>
#include "mk5_window.hpp"
#include "mk5_controls.hpp"
#include "mk5_audio_link.hpp"
#include "mk5_stage_bicubic.hpp"
#include "mk5_fighter_bicubic.hpp"
#include "mk5_fighter_8x.hpp"
#include "mk5_crt.hpp"
#include "mk5_wide.hpp"
#include "mk5_hdr.hpp"
#include "mk5_bezel.hpp"
#include "mk5_profile_presentation.hpp"
#include <wincodec.h>
#include <wrl/client.h>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
// The guard that writes the CMOS: an MK2 session with the scenery at 8x validates three frames, and a blended edge is one
// code off with no mismatch. It is saved; a mismatch, no validated frame, no frame shown or a failed Present is not.
static void profile_guard(){
 const auto saved=[](int frames,int mismatches,int shown,int present){
  const std::string report="{\"renderer\":\"D3D12-DXGI-flip\",\"displayed_frames\":"+std::to_string(shown)+",\"last_present_hresult\":"+std::to_string(present)+
   ",\"gpu_validation_tolerance\":0,\"gpu_validation_frames\":"+std::to_string(frames)+",\"gpu_validation_mismatches\":"+std::to_string(mismatches)+
   ",\"gpu_validation_max_error\":1,\"bicubic_fighter_validation_frames\":0}";
  try{ValidateProfilePresentation(report,false,true);return true;}catch(const std::runtime_error&){return false;}
 };
 if(!saved(3,0,729,0))throw std::runtime_error("Profile guard refused a validated 8x session");
 if(saved(3,1,729,0)||saved(0,0,729,0)||saved(3,0,0,0)||saved(3,0,729,-1))throw std::runtime_error("Profile guard saved a failed session");
}
// A BGRA picture as a PNG file, written with WIC.
static void write_png(const std::filesystem::path& path,unsigned w,unsigned h,std::vector<uint32_t> art){
 using Microsoft::WRL::ComPtr;
 const auto ok=[](HRESULT hr,const char* what){if(FAILED(hr))throw std::runtime_error(what);};
 ok(CoInitializeEx(nullptr,COINIT_MULTITHREADED),"COM");
 ComPtr<IWICImagingFactory> wic;ok(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)),"WIC");
 ComPtr<IWICStream> stream;ok(wic->CreateStream(&stream),"WIC stream");ok(stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE),"PNG file");
 ComPtr<IWICBitmapEncoder> encoder;ok(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder),"PNG encoder");ok(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache),"PNG init");
 ComPtr<IWICBitmapFrameEncode> frame;ok(encoder->CreateNewFrame(&frame,nullptr),"PNG frame");ok(frame->Initialize(nullptr),"PNG frame init");
 ok(frame->SetSize(w,h),"PNG size");WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;ok(frame->SetPixelFormat(&format),"PNG format");
 ok(frame->WritePixels(h,w*4,UINT(art.size()*4),reinterpret_cast<BYTE*>(art.data())),"PNG pixels");ok(frame->Commit(),"PNG commit");ok(encoder->Commit(),"PNG written");
}
int main(int argc,char** argv){try{
 const std::string group=argc==2?argv[1]:"";
 if(group!="effects"&&group!="crt"&&group!="stage"&&group!="fighter"&&group!="hdr"&&group!="frame"&&group!="training"&&group!="wide")
  throw std::runtime_error("Choose the effects, crt, stage, fighter, hdr, frame, training or wide test group");
 mk5audio::detail::hooks.output_clock=true;
 SetEnvironmentVariableA("MK1_GRAPHICS_VALIDATE","1");SetEnvironmentVariableA("MK1_FULLSCREEN","0");SetEnvironmentVariableA("MK1_BEZEL","1");
 SetEnvironmentVariableA("MK1_FILTER","nearest");SetEnvironmentVariableA("MK1_COLOR","warm");SetEnvironmentVariableA("MK1_BRIGHTNESS","110");
 std::vector<uint32_t> image(400*254);for(unsigned y=0;y<254;++y)for(unsigned x=0;x<400;++x)
  image[y*400+x]=(((x/13+(y+x/5)/11)&1)?0x00c04080:0x00205090)+(x%7)*0x00020101;
 const auto original=image;
 if(group=="frame"){
  // Before any Present the window shows the loading picture (docs/assets/brand, above this executable), not a game frame.
  {
   Mk5Window window;
   struct Mine{HWND hwnd=nullptr;} mine;   // the other groups' windows, of the same class, are open at the same time
   EnumWindows([](HWND at,LPARAM to)->BOOL{DWORD process=0;wchar_t name[64]{};GetWindowThreadProcessId(at,&process);GetClassNameW(at,name,64);
    if(process!=GetCurrentProcessId()||std::wstring(name)!=L"Mk5TemporalScanout")return TRUE;
    reinterpret_cast<Mine*>(to)->hwnd=at;return FALSE;},LPARAM(&mine));
   const auto shown=mine.hwnd;RECT client{};
   if(!shown||!IsWindowVisible(shown)||!GetClientRect(shown,&client))throw std::runtime_error("the loading window is not visible");
   const int w=client.right,h=client.bottom;BITMAPINFO info{};info.bmiHeader.biSize=sizeof(info.bmiHeader);
   info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
   void* bits=nullptr;const HDC dc=CreateCompatibleDC(nullptr);const HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
   if(!bitmap)throw std::runtime_error("loading picture bitmap");
   const auto before=SelectObject(dc,bitmap);const bool printed=PrintWindow(shown,dc,PW_CLIENTONLY);GdiFlush();
   const std::vector<uint32_t> seen(static_cast<uint32_t*>(bits),static_cast<uint32_t*>(bits)+size_t(w)*h);
   SelectObject(dc,before);DeleteObject(bitmap);DeleteDC(dc);
   size_t red=0,outside=0;   // the logo's red, and any light outside the picture's middle 42% (the bar is inside it too)
   for(int y=0;y<h;++y)for(int x=0;x<w;++x){const uint32_t v=seen[size_t(y)*w+x]&0xffffff;
    red+=(v>>16)>180&&(v>>8&255)<110&&(v&255)<110;outside+=v&&(x<w*28/100||x>w*72/100);}
   const auto report=window.presentation_json();
   if(!printed||red<size_t(w)*h/200||outside||report.find("\"submitted_frames\":0,\"displayed_frames\":0,")==std::string::npos)
    throw std::runtime_error("loading picture differs: "+std::to_string(printed)+" "+std::to_string(red)+" red, "+std::to_string(outside)+" outside in "+std::to_string(w)+"x"+std::to_string(h));
   std::cout<<"PASS loading picture before the first frame ("<<red<<" red pixels in "<<w<<"x"<<h<<", no game frame counted)\n";
  }
  // The built-in frame: a centred 4:3 glass inside the output, opaque elsewhere, its halves mirrored, on every shape.
  for(auto [w,h]:{std::pair{1920,1080},{2560,1440},{3840,2160},{1920,1200},{1280,1024},{3440,1440},{800,600}}){
   const auto tv=mk5bezel::tv_layout(w,h);const int gw=tv.right-tv.left,gh=tv.bottom-tv.top;
   if(tv.left<0||tv.top<0||tv.right>w||tv.bottom>h||std::abs(gw*3-gh*4)>2||std::abs(tv.left+tv.right-w)>1||std::abs(tv.top+tv.bottom-h)>1||
      mk5bezel::tv_pixel(tv,w/2,h/2)!=0||mk5bezel::tv_pixel(tv,tv.left,tv.top)>>24!=255)
    throw std::runtime_error("built-in frame glass misplaced at "+std::to_string(w)+"x"+std::to_string(h));
   for(int y=0;y<h;y+=7)for(int x=0;x<w/2;x+=5){
    const uint32_t a=mk5bezel::tv_pixel(tv,x,y),b=mk5bezel::tv_pixel(tv,(tv.left+tv.right-1)-x,y);
    const auto same=[&](int s){return std::abs(int(a>>s&255)-int(b>>s&255))<=1;};
    if((a>>24!=0&&a>>24!=255)||(a>>24)!=(b>>24)||(tv.left+tv.right==w&&!(same(0)&&same(8)&&same(16))))throw std::runtime_error("built-in frame not binary or not mirrored");
   }
  }
  std::cout<<"PASS built-in frame: 4:3 glass centred, binary alpha, mirrored halves on seven screen shapes\n";
  // The user's own frame: a PNG, opaque gray with a transparent 4:3 screen, written here with WIC.
  const auto path=std::filesystem::temp_directory_path()/("mk5-frame-"+std::to_string(GetCurrentProcessId())+".png");
  {
   std::vector<uint32_t> art(160*90);
   for(unsigned y=0;y<90;++y)for(unsigned x=0;x<160;++x)art[y*160+x]=x>=40&&x<120&&y>=15&&y<75?0:0xff808080u-((x+y)%9)*0x10101;
   write_png(path,160,90,art);
  }
  SetEnvironmentVariableW(L"MK1_BEZEL_IMAGE",path.c_str());
  std::string report;
  {
   Mk5Window window;window.Present(image,400,254);const auto deadline=GetTickCount64()+5000;
   do{window.Pump();report=window.presentation_json();Sleep(5);}while(report.find("\"gpu_validation_frames\":1")==std::string::npos&&GetTickCount64()<deadline);
  }
  std::filesystem::remove(path);
  const auto number=[&](const char* key){const auto at=report.find(key);return at==std::string::npos?-1ll:std::stoll(report.substr(at+std::string(key).size()));};
  const auto w=number("\"viewport_width\":"),h=number("\"viewport_height\":");
  if(number("\"gpu_validation_frames\":")!=1||number("\"gpu_validation_mismatches\":")!=0||number("\"gpu_validation_bezel_pixels\":")<=0||w<390||w*3!=h*4||
     report.find("\"dpi_aware\":true")==std::string::npos||number("\"surface_width\":")<w||number("\"dpi\":")<96)  // no filter needs it here
   throw std::runtime_error("custom frame presentation differs: "+report);
  std::cout<<"PASS DX12 user frame PNG: transparent screen holds the 4:3 game ("<<w<<"x"<<h<<")\n";
  return 0;
 }
 if(group=="hdr"){
  // CPU reference: ST 2084 anchors, SDR white at paper white, full highlights put SDR white at the peak.
  const auto close=[](float a,float b){return std::fabs(a-b)<2e-4f;};
  {   // the peak of "auto": Windows' stand-in is believed on a TV, not on a PC monitor that states none
   const auto edid=[](std::vector<uint8_t> hdr){std::vector<uint8_t> e(256);e[128]=2;e[130]=uint8_t(4+3+hdr.size());e[132]=0x42;e[133]=0x5f;e[134]=0x10;std::copy(hdr.begin(),hdr.end(),e.begin()+135);return e;};
   const auto peak=[](float windows,const std::vector<uint8_t>& e){return mk5hdr::auto_peak(windows,240,mk5hdr::display(e.data(),e.size()));};
   const auto monitor=edid({0xe3,6,5,1}),tv=edid({0xe3,6,13,1}),stated=edid({0xe6,6,5,1,0x8a,0x60,0x12});
   if(peak(1499,monitor)!=240||peak(240,monitor)!=240||peak(603,monitor)!=603||peak(1499,tv)!=1499||peak(1499,stated)!=1499||peak(1499,{})!=1499||peak(1499,edid({}))!=1499||
      peak(1499,std::vector<uint8_t>(monitor.begin(),monitor.begin()+140))!=1499)throw std::runtime_error("HDR10 auto peak differs");
  }
  if(!close(mk5hdr::pq(100),.508078f)||!close(mk5hdr::pq(1000),.751827f)||!close(mk5hdr::pq(10000),1)||mk5hdr::pq(0)>1e-6f)
   throw std::runtime_error("PQ curve differs from SMPTE ST 2084");
  const auto gray=[](float nits){const uint32_t c=uint32_t(std::lround(mk5hdr::pq(nits)*1023));return 3u<<30|c<<20|c<<10|c;};
  if(mk5hdr::encode(0xffffff,{203,1000,0})!=gray(203)||mk5hdr::encode(0xffffff,{203,1000,1})!=gray(1000)||mk5hdr::encode(0,{203,1000,1})!=3u<<30)
   throw std::runtime_error("HDR10 paper white or peak mapping differs");
  SetEnvironmentVariableA("MK1_HDR","force");SetEnvironmentVariableA("MK1_HDR_PAPER_WHITE","203");
  SetEnvironmentVariableA("MK1_HDR_PEAK","1000");SetEnvironmentVariableA("MK1_HDR_HIGHLIGHTS","60");
  std::string report;
  {
   Mk5Window window;window.Present(image,400,254);
   const auto deadline=GetTickCount64()+10000;
   do{window.Pump();report=window.presentation_json();Sleep(5);}
   while(report.find("\"hdr_validation_frames\":1")==std::string::npos&&GetTickCount64()<deadline);
  }
  for(const auto* field:{"\"hdr\":\"hdr10\"","\"hdr_validation_frames\":1","\"hdr_validation_mismatches\":0",
                         "\"gpu_validation_mismatches\":0","\"hdr_paper_nits\":203","\"hdr_peak_nits\":1000","\"hdr_highlights\":0.6"})
   if(report.find(field)==std::string::npos)throw std::runtime_error("HDR10 presentation differs: "+report);
  std::cout<<"PASS DX12 HDR10 encode matches the CPU reference\n";
  // ARCADE (08/12/2026): white stays at paper white even when paper = peak (a 240-nit monitor), black at 0; in SDR the
  // 32 grays stay distinct and in order; the HDR pass of the game picture equals its CPU reference.
  if(mk5hdr::encode(0xffffff,{203,1000,0,2.4f},true)!=gray(203)||mk5hdr::encode(0xffffff,{240,240,0,2.4f},true)!=gray(240)||
     mk5hdr::encode(0,{203,1000,0,2.4f},true)!=3u<<30)throw std::runtime_error("ARCADE HDR10 paper white differs");
  const auto level=[](unsigned i){const float c=float((i<<3)|(i>>2))/255;return std::lround(mk5color::apply({c,c,c},1,1)[0]*255);};
  for(unsigned i=1;i<32;++i)if(level(i)<=level(i-1))throw std::runtime_error("ARCADE merges or reorders the grays");
  SetEnvironmentVariableA("MK1_COLOR","arcade");SetEnvironmentVariableA("MK1_HDR_HIGHLIGHTS","0");
  {
   Mk5Window arcade;arcade.Present(image,400,254);
   const auto until=GetTickCount64()+10000;
   do{arcade.Pump();report=arcade.presentation_json();Sleep(5);}
   while((report.find("\"hdr_validation_frames\":1")==std::string::npos||report.find("\"gpu_validation_frames\":1")==std::string::npos)&&GetTickCount64()<until);
  }
  for(const auto* field:{"\"hdr\":\"hdr10\"","\"hdr_validation_frames\":1","\"hdr_validation_mismatches\":0","\"gpu_validation_mismatches\":0","\"color_mode\":1"})
   if(report.find(field)==std::string::npos)throw std::runtime_error("ARCADE HDR10 presentation differs: "+report);
  std::cout<<"PASS DX12 ARCADE: HDR10 and SDR curve match the CPU reference, 32 grays distinct\n";
  // Emissives (fase 4b): an emissive pen's bright red rises toward the peak by its largest channel, a dark one and paper
  // white off the mask do not move; the HDR pass with a mask over half the picture equals its CPU reference.
  const mk5hdr::Settings c1{203,750,0,2.4f};
  if(mk5hdr::nits(0xff2010,c1,true,true)[0]<2*mk5hdr::nits(0xff2010,c1,true)[0]||mk5hdr::encode(0x101010,c1,true,true)!=mk5hdr::encode(0x101010,c1,true)||
     mk5hdr::encode(0xffffff,c1,true,false)!=gray(203)||mk5hdr::encode(0xff2010,c1,false,true)!=mk5hdr::encode(0xff2010,c1,false))
   throw std::runtime_error("ARCADE emissive gain differs");
  {
   std::vector<uint8_t> mask(image.size());for(size_t i=0;i<mask.size();++i)mask[i]=uint8_t(((i%400)/7+(i/400)/5)&1);
   Mk5Window lit;lit.Present(image,400,254,{},{},{},{},mask);
   const auto until=GetTickCount64()+10000;
   do{lit.Pump();report=lit.presentation_json();Sleep(5);}
   while((report.find("\"hdr_validation_frames\":1")==std::string::npos||report.find("\"gpu_validation_frames\":1")==std::string::npos)&&GetTickCount64()<until);
  }
  for(const auto* field:{"\"hdr_validation_frames\":1","\"hdr_validation_mismatches\":0","\"gpu_validation_mismatches\":0"})
   if(report.find(field)==std::string::npos)throw std::runtime_error("ARCADE emissive HDR10 presentation differs: "+report);
  std::cout<<"PASS DX12 ARCADE emissives: the masked pixels match the CPU reference\n";
  // The same through a curved CRT (the mask follows the main pass's curvature), full screen.
  SetEnvironmentVariableA("MK1_CRT_PRESET","bvm-1080");SetEnvironmentVariableA("MK1_CRT_CURVATURE","0.08");SetEnvironmentVariableA("MK1_FULLSCREEN","1");
  {
   std::vector<uint8_t> mask(image.size());for(size_t i=0;i<mask.size();++i)mask[i]=uint8_t(((i%400)/7+(i/400)/5)&1);
   Mk5Window curved;curved.Present(image,400,254,{},{},{},{},mask);
   const auto until=GetTickCount64()+10000;
   do{curved.Pump();report=curved.presentation_json();Sleep(5);}
   while(report.find("\"hdr_validation_frames\":1")==std::string::npos&&GetTickCount64()<until);
  }
  SetEnvironmentVariableA("MK1_CRT_PRESET",nullptr);SetEnvironmentVariableA("MK1_CRT_CURVATURE",nullptr);SetEnvironmentVariableA("MK1_FULLSCREEN","0");
  for(const auto* field:{"\"hdr_validation_frames\":1","\"hdr_validation_mismatches\":0","\"CURVATURE\":0.08","\"fullscreen_start\":true"})
   if(report.find(field)==std::string::npos)throw std::runtime_error("ARCADE emissive HDR10 through the curved CRT differs: "+report);
  std::cout<<"PASS DX12 ARCADE emissives through a curved CRT, full screen\n";
  return 0;
 }
 if(group=="wide"){
  // A widescreen frame: 534 columns at 16:9 (mk5_wide.hpp), no TV frame even with MK1_BEZEL=1, filling the window's 16:9
  // area despite integer scaling (MK1_SCALE_MODE 5), the stage and a fighter layer past the 400th column composed and
  // read back equal to the CPU reference.
  using namespace mk5presentation;
  SetEnvironmentVariableA("MK1_COLOR","original");SetEnvironmentVariableA("MK1_BRIGHTNESS","100");
  SetEnvironmentVariableA("MK1_CRT_PRESET","off");SetEnvironmentVariableA("MK1_SCALEFX","0");SetEnvironmentVariableA("MK1_CAS","0");
  SetEnvironmentVariableA("MK1_BILATERAL","0");SetEnvironmentVariableA("MK1_SMAA","0");SetEnvironmentVariableA("MK1_SCALE_MODE","5");
  std::vector<uint32_t> wide(534*254);
  for(unsigned y=0;y<254;++y)for(unsigned x=0;x<534;++x)wide[y*534+x]=(((x/13+(y+x/5)/11)&1)?0x00c04080:0x00205090)+(x%7)*0x00020101;
  FighterFrame frame;frame.serial=1;frame.underlay=wide;frame.backdrop=wide;
  frame.covered.resize(wide.size());frame.opaque_order.resize(wide.size());
  for(unsigned y=60;y<200;++y)for(unsigned x=8;x<526;++x)frame.backdrop[y*534+x]|=mk5stage::scenery;
  frame.layers.push_back({490,170,3,2,true,{0xff130b02,0xff104fbb,0,0,0xfffefefe,0xff9ea104},2});
  for(unsigned y=0;y<2;++y)for(unsigned x=0;x<3;++x){
   const auto index=(170+y)*534+490+x;const auto pen=frame.layers.front().pixels[y*3+x];
   if(pen){frame.covered[index]=1;wide[index]=pen&0xffffff;}
  }
  // MK1_FILL stretches the frame over the whole window (1066 columns here) instead of its 16:9 area (903).
  for(const char* width:{"\"viewport_width\":903","\"viewport_width\":1066"}){
   SetEnvironmentVariableA("MK1_FILL",std::string(width).back()=='6'?"1":"0");
   // The frame's draw record (mk5_draw_record.hpp): its pixels per last writer are counted in the log.
   mk5draw::Frame draws;draws.serial=1;draws.count={1,2,3,4,5,10};
   Mk5Window window(false,mk5wide::kAcross,mk5wide::kDown);window.Present(wide,534,254,{},frame,{},draws);
   const std::array<const char*,11> fields{"\"bicubic_fighter_validation_frames\":1","\"bicubic_stage_frames\":1","\"gpu_validation_frames\":1",
                          "\"gpu_validation_mismatches\":0","\"bezel\":false",width,"\"viewport_height\":508",
                          "\"physical_aspect\":\"wide\"","\"draw_record_frames\":1",
                          "\"draw_record_pixels\":{\"unknown\":1,\"clear\":2,\"cpu\":3,\"generated\":4,\"hidden\":5,\"draw\":10}","\"draw_record_share\":0.5"};
   const auto complete=[&](const std::string& report){
    return std::all_of(fields.begin(),fields.end(),[&](const char* field){return report.find(field)!=std::string::npos;});};
   const auto deadline=GetTickCount64()+5000;std::string report;
   do{window.Pump();report=window.presentation_json();Sleep(5);}while(!complete(report)&&GetTickCount64()<deadline);
   if(!complete(report))throw std::runtime_error("Widescreen presentation differs: "+report);
  }
  // The scenery at 8x (MK1_SCENERY_8X, mk5_pieces_8x.hpp): a recorded block whose context the game hands is left for the
  // tool; once its picture exists it is drawn at 8x where the block is the pixels' last writer, read back equal to the
  // CPU reference, and counted in the log.
  {
   SetEnvironmentVariableA("MK1_FILL","0");
   const auto folder=std::filesystem::temp_directory_path()/("mk5-scenery-8x-"+std::to_string(GetCurrentProcessId()));
   struct Remove{std::filesystem::path path;~Remove(){std::error_code ignored;std::filesystem::remove_all(path,ignored);}} remove{folder};
   SetEnvironmentVariableW(L"MK1_FIGHTERS_8X",folder.c_str());SetEnvironmentVariableA("MK1_SCENERY_8X","1");
   constexpr uint64_t kKey=0x0123456789abcdefull;constexpr unsigned kSide=16,kBorder=mk5draw::kBorder,kLarge=(kSide+2*fighter_margin)*large_scale;
   mk5draw::Frame draws;draws.serial=1;draws.row.resize(254);for(unsigned y=0;y<254;++y)draws.row[y]=uint16_t(y);
   draws.writer.assign(wide.size(),mk5draw::kClear);draws.pen.assign(wide.size(),0);draws.exact[3]=0xff812340u;draws.count={0,wide.size()-kSide*kSide,0,0,0,kSide*kSide};
   mk5draw::Draw block;block.art.width=block.art.height=kSide;block.x=100;block.y=80;block.layer=true;block.piece=kKey;block.pal=0x300;block.art.palette=0xff812340u;
   block.cls=mk5draw::Class::scenery;block.order=1;draws.draws.push_back(block);
   for(unsigned y=80;y<80+kSide;++y)for(unsigned x=100;x<100+kSide;++x)draws.writer[y*534+x]=mk5draw::kFirst;
   mk5draw::Context context;context.key=kKey;context.width=context.height=uint16_t(kSide+2*kBorder);context.list=0;context.argb.assign(size_t(context.width)*context.height,0x80406080u);
   const auto pending=folder/L"pending"/L"0123456789abcdef.piece";
   const auto shown=[&](const char* field,bool offer){
    Mk5Window window(false,mk5wide::kAcross,mk5wide::kDown);std::string report;
    const auto deadline=GetTickCount64()+8000;
    do{
     auto frame_draws=draws;if(offer)frame_draws.contexts={context};
     window.Present(wide,534,254,{},frame,{},frame_draws);
     const auto until=GetTickCount64()+100;
     do{window.Pump();report=window.presentation_json();Sleep(5);}while(GetTickCount64()<until);
    }while(report.find(field)==std::string::npos&&GetTickCount64()<deadline);
    return report;
   };
   {const auto report=shown("\"gpu_validation_frames\":1",true);
    if(!std::filesystem::exists(pending)||report.find("\"scenery_8x_frames\":0")==std::string::npos)
     throw std::runtime_error("A block without an 8x picture was not left for the tool and shown at 4x: "+report);}
   std::vector<uint32_t> art(size_t(kLarge)*kLarge);
   for(unsigned y=0;y<kLarge;++y)for(unsigned x=0;x<kLarge;++x){
    const bool inside=x>=16&&x<kLarge-16&&y>=16&&y<kLarge-16;const uint32_t alpha=inside?255:(x*7+y*3)&255;
    art[size_t(y)*kLarge+x]=alpha<<24|((30+x)*alpha/255)<<16|((220-y)*alpha/255)<<8|(((x^y)&127)*alpha/255);
   }
   write_png(folder/L"0123456789abcdef.png",kLarge,kLarge,art);
   const auto report=shown("\"scenery_8x_validation_frames\":1",false);
   if(report.find("\"scenery_8x_validation_frames\":1")==std::string::npos||report.find("\"gpu_validation_mismatches\":0")==std::string::npos||
      report.find("\"scenery_8x_frames\":0")!=std::string::npos||report.find("\"scenery_8x_pixels\":0")!=std::string::npos)
    throw std::runtime_error("A block's 8x picture was not shown or differs from the reference: "+report);
   // F6: the block's slot holds its ROM palette faded: the picture is drawn times the slot's shade, read back equal.
   draws.exact[3]=0;draws.faded[3]=0xff812340u;draws.shade[3]=150;draws.fade[3]=150;
   const auto faded=shown("\"fade_8x_validation_frames\":1",false);
   if(faded.find("\"fade_8x_validation_frames\":1")==std::string::npos||faded.find("\"gpu_validation_mismatches\":0")==std::string::npos||
      faded.find("\"scenery_8x_pixels\":0")!=std::string::npos)
    throw std::runtime_error("A faded block's 8x picture was not shown or differs from the reference: "+faded);
   SetEnvironmentVariableW(L"MK1_FIGHTERS_8X",nullptr);SetEnvironmentVariableA("MK1_SCENERY_8X",nullptr);
  }
  std::cout<<"PASS widescreen 534-column frame at 16:9 and stretched over the window, the scenery at 8x\n";return 0;
 }
 if(group=="fighter"){
  profile_guard();
  using namespace mk5presentation;
  const auto fetch=[](int,int,unsigned){return 0.f;};
  const mk5crt::Settings phosphor{};
  std::vector<std::array<float,3>> beam;
  const auto sample_phase=[](float,float coarse,float fine,std::array<float,3>& rgb){
   if(coarse!=.25f || fine!=.1875f)
    throw std::runtime_error("CRT discarded the fighter's vertical subpixel");
   rgb={.2f,.2f,.2f};
   return true;
  };
  mk5crt::phosphor_reference_row(phosphor,0,1,16,8,4,2,fetch,beam,nullptr,sample_phase);
  SetEnvironmentVariableA("MK1_BEZEL","0");
  SetEnvironmentVariableA("MK1_COLOR","original");SetEnvironmentVariableA("MK1_BRIGHTNESS","100");
  SetEnvironmentVariableA("MK1_CRT_PRESET","off");SetEnvironmentVariableA("MK1_SCALEFX","0");
  SetEnvironmentVariableA("MK1_CAS","0");SetEnvironmentVariableA("MK1_BILATERAL","0");
  SetEnvironmentVariableA("MK1_SMAA","0");
  SetEnvironmentVariableA("MK1_SCALE_MODE","4");
  FighterFrame frame;
  frame.serial=1;frame.underlay=image;
  frame.covered.resize(image.size());frame.opaque_order.resize(image.size());
  frame.layers.push_back({185,170,3,2,true,{0xff130b02,0xff104fbb,0,0,0xfffefefe,0xff9ea104},2});
  for(unsigned y=0;y<2;++y)for(unsigned x=0;x<3;++x){
   const auto index=(170+y)*400+185+x;
   const auto pen=frame.layers.front().pixels[y*3+x];
   if(pen){frame.covered[index]=1;image[index]=pen&0xffffff;}
  }
  const auto wait_for=[](Mk5Window& window,const char* metric){
   const auto deadline=GetTickCount64()+5000;
   std::string report;
   do{
    window.Pump();report=window.presentation_json();
    if(report.find(metric)!=std::string::npos &&
       report.find("\"gpu_validation_mismatches\":0")!=std::string::npos)return report;
    Sleep(5);
   }while(GetTickCount64()<deadline);
   throw std::runtime_error("Fighter DX12 validation incomplete: "+report);
  };
  const auto sized=[]{   // this process's window, its client area 1600x1016
   HWND hwnd=nullptr;
   EnumWindows([](HWND h,LPARAM output)->BOOL{
    DWORD pid=0;GetWindowThreadProcessId(h,&pid);wchar_t cls[64]{};GetClassNameW(h,cls,64);
    if(pid!=GetCurrentProcessId()||std::wstring(cls)!=L"Mk5TemporalScanout")return TRUE;
    *reinterpret_cast<HWND*>(output)=h;return FALSE;
   },reinterpret_cast<LPARAM>(&hwnd));
   RECT client{},outer{};
   if(!hwnd||!GetClientRect(hwnd,&client)||!GetWindowRect(hwnd,&outer)||
      !SetWindowPos(hwnd,nullptr,0,0,1600+(outer.right-outer.left)-client.right,
                    1016+(outer.bottom-outer.top)-client.bottom,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE))
    throw std::runtime_error("Fighter 4x contract window resize failed");
   return hwnd;
  };
  {
   Mk5Window window;
   const HWND hwnd=sized();
   window.Present(image,400,254,{},frame);
   const auto report=wait_for(window,"\"bicubic_fighter_frames\":1");
   for(const auto* field:{"\"bicubic_stage_frames\":0","\"bicubic_stage_validation_frames\":0",
                         "\"bicubic_fighter_validation_frames\":1","\"gpu_validation_frames\":1",
                         "\"gpu_validation_tolerance\":0",
                         "\"viewport_width\":1600","\"viewport_height\":1016"})
    if(report.find(field)==std::string::npos)throw std::runtime_error("Fighter DX12 4x readback differs: "+report);
   window.Present(image,400,254);
   wait_for(window,"\"gpu_validation_frames\":2");
   auto stage=frame.underlay;
   stage[0]|=mk5stage::scenery;
   window.Present(image,400,254,stage);
   const auto stage_report=wait_for(window,"\"bicubic_stage_validation_frames\":1");
   if(stage_report.find("\"gpu_validation_frames\":3")==std::string::npos)
    throw std::runtime_error("Fighter validation replaced the scenery control: "+stage_report);
   if(!ShowWindowAsync(hwnd,SW_MINIMIZE))throw std::runtime_error("Fighter window minimize failed");
   const auto minimized_deadline=GetTickCount64()+5000;
   while(!IsIconic(hwnd) && GetTickCount64()<minimized_deadline){window.Pump();Sleep(5);}
   if(!IsIconic(hwnd))throw std::runtime_error("Fighter window did not minimize");
   window.Present(original,400,254);
   frame.serial=2;
   window.Present(image,400,254,{},frame);
   if(!ShowWindowAsync(hwnd,SW_RESTORE))throw std::runtime_error("Fighter window restore failed");
   const auto restored=wait_for(window,"\"bicubic_fighter_frames\":2");
   if(restored.find("\"submitted_frames\":5")==std::string::npos ||
      restored.find("\"coalesced_host_frames\":1")==std::string::npos ||
      restored.find("\"viewport_width\":1600")==std::string::npos || IsIconic(hwnd))
    throw std::runtime_error("Fighter window lost the latest frame or geometry after restoring: "+restored);
  }
  SetEnvironmentVariableA("MK1_FULLSCREEN","1");SetEnvironmentVariableA("MK1_SCALE_MODE","5");
  SetEnvironmentVariableA("MK1_CRT_PRESET","phosphor");
  SetEnvironmentVariableA("MK1_SCALEFX","37");SetEnvironmentVariableA("MK1_CAS","28");
  SetEnvironmentVariableA("MK1_BILATERAL","35");SetEnvironmentVariableA("MK1_SMAA","1");
  frame.backdrop=frame.underlay;
  for(unsigned y=80;y<190;++y)for(unsigned x=80;x<250;++x)frame.backdrop[y*400+x]|=mk5stage::scenery;
  {
   Mk5Window window;
   window.Present(image,400,254,{},frame);
   const auto report=wait_for(window,"\"bicubic_fighter_frames\":1");
   if(report.find("\"bicubic_stage_frames\":1")==std::string::npos ||
      report.find("\"fullscreen_start\":true")==std::string::npos ||
      report.find("\"physical_aspect\":\"4:3\"")==std::string::npos)
    throw std::runtime_error("Fighter and stage were not composed together: "+report);
  }
  // The fighter's 8x version (MK1_FIGHTERS_8X). Without one the frame is the 4x one and the layer is left for the tool.
  // With one, the window shows that version over the 4x picture, behind the scenery the game drew in front, in a plain
  // window (every pixel exact, one code where the version's edge is blended), under a beam preset, under Phosphor and under
  // the effects of the window above.
  const auto folder=std::filesystem::temp_directory_path()/("mk5-fighters-8x-"+std::to_string(GetCurrentProcessId()));
  struct Remove{std::filesystem::path path;~Remove(){std::error_code ignored;std::filesystem::remove_all(path,ignored);}} remove{folder};
  SetEnvironmentVariableW(L"MK1_FIGHTERS_8X",folder.c_str());
  for(auto& pixel:frame.layers.front().pixels)pixel|=0xff000000u;   // no empty pixel: StandIn makes none, so only a file's version is drawn at 8x
  wchar_t key[17];swprintf(key,17,L"%016llx",static_cast<unsigned long long>(LayerKey(frame.layers.front())));
  const auto pending=folder/L"pending"/(std::wstring(key)+L".layer");
  const auto shown_large=[&](bool plain,bool version){
   Mk5Window window;
   if(plain)sized();
   const auto deadline=GetTickCount64()+8000;std::string report;
   const auto done=[&]{return version?report.find("\"large_fighter_validation_frames\":1")!=std::string::npos:
                              report.find("\"bicubic_fighter_validation_frames\":1")!=std::string::npos&&std::filesystem::exists(pending);};
   do{   // the version is read, and the layer left, on a thread of the window's own: the frame is offered until it shows
    window.Present(image,400,254,{},frame);
    const auto until=GetTickCount64()+100;
    do{window.Pump();report=window.presentation_json();Sleep(5);}while(GetTickCount64()<until);
   }while(!done()&&GetTickCount64()<deadline);
   return report;
  };
  SetEnvironmentVariableA("MK1_FULLSCREEN","0");SetEnvironmentVariableA("MK1_SCALE_MODE","4");
  SetEnvironmentVariableA("MK1_CRT_PRESET","off");SetEnvironmentVariableA("MK1_SCALEFX","0");
  SetEnvironmentVariableA("MK1_CAS","0");SetEnvironmentVariableA("MK1_BILATERAL","0");SetEnvironmentVariableA("MK1_SMAA","0");
  frame.backdrop.clear();
  {
   const auto report=shown_large(true,false);
   std::ifstream file(pending,std::ios::binary);
   std::vector<uint32_t> words(3+frame.layers.front().pixels.size()+1);
   file.read(reinterpret_cast<char*>(words.data()),std::streamsize(words.size()*4));
   if(file.gcount()!=std::streamsize((words.size()-1)*4)||words[0]!=0x3158384c||words[1]!=3||words[2]!=2||
      !std::equal(frame.layers.front().pixels.begin(),frame.layers.front().pixels.end(),words.begin()+3)||
      report.find("\"large_fighter_frames\":0")==std::string::npos||report.find("\"bicubic_fighter_validation_frames\":1")==std::string::npos||
      report.find("\"gpu_validation_mismatches\":0")==std::string::npos)
    throw std::runtime_error("A fighter without an 8x version was not shown at 4x and left for the tool: "+report);
   std::ifstream counts(folder/L"seen.txt");std::string name;uint64_t frames=0;   // written when the window closed
   if(!(counts>>name>>frames)||name!=std::string(key,key+16)||!frames)
    throw std::runtime_error("The window did not count the frames the layer was drawn in (seen.txt)");
  }
  std::vector<uint32_t> art(56*48);   // (3+4)x(2+4) original pixels at 8x: opaque over the layer's own pixels, a ramp around
  for(unsigned y=0;y<48;++y)for(unsigned x=0;x<56;++x){
   const bool inside=x>=16&&x<40&&y>=16&&y<32;
   const uint32_t alpha=inside?255:(x*9+y*5)&255,rgb[3]={40+x*3,200-y*2,90+((x^y)&63)};
   art[y*56+x]=alpha<<24|(rgb[0]*alpha/255)<<16|(rgb[1]*alpha/255)<<8|(rgb[2]*alpha/255);
  }
  write_png(folder/(std::wstring(key)+L".png"),56,48,art);
  frame.opaque_order[171*400+186]=2;   // scenery in front of the fighter (its order) at one original pixel
  struct Look{const char* name;const char* preset;bool effects;};   // phosphor alone reads the 4x picture through an sRGB view
  for(const Look& each:{Look{"a plain window","off",false},Look{"a beam preset","bvm-4k",false},Look{"the phosphor preset","phosphor",false},
                        Look{"the effects","phosphor",true}}){
   const char* const look=each.name;const bool plain=each.preset[0]=='o',effects=each.effects;
   SetEnvironmentVariableA("MK1_CRT_PRESET",each.preset);
   if(effects){
    SetEnvironmentVariableA("MK1_FULLSCREEN","1");SetEnvironmentVariableA("MK1_SCALE_MODE","5");
    SetEnvironmentVariableA("MK1_SCALEFX","37");SetEnvironmentVariableA("MK1_CAS","28");
    SetEnvironmentVariableA("MK1_BILATERAL","35");SetEnvironmentVariableA("MK1_SMAA","1");
    frame.backdrop=frame.underlay;
    for(unsigned y=80;y<190;++y)for(unsigned x=80;x<250;++x)frame.backdrop[y*400+x]|=mk5stage::scenery;
   }
   const auto report=shown_large(!effects,true);
   if(report.find("\"large_fighter_validation_frames\":1")==std::string::npos||report.find("\"gpu_validation_mismatches\":0")==std::string::npos||
      report.find("\"large_fighter_frames\":0")!=std::string::npos||(plain&&report.find("\"gpu_validation_tolerance\":0")==std::string::npos))
    throw std::runtime_error(std::string("The fighter's 8x version was not shown with ")+look+": "+report);
  }
  // A game's own folder: the fighter turned the other way has the refined picture. It is drawn, and nothing is asked for.
  {
   const auto own=folder/L"mk1";std::filesystem::create_directories(own);SetEnvironmentVariableW(L"MK1_FIGHTERS_8X",own.c_str());
   const auto& pose=frame.layers.front();wchar_t other[17];swprintf(other,17,L"%016llx",static_cast<unsigned long long>(TurnedKey(pose.width,pose.height,pose.pixels)));
   if(std::wstring(other)==key)throw std::runtime_error("the test's fighter is its own mirror");
   write_png(own/(std::wstring(other)+L"-2.png"),56,48,art);
   const auto report=shown_large(false,true);
   if(report.find("\"large_fighter_validation_frames\":1")==std::string::npos||report.find("\"gpu_validation_mismatches\":0")==std::string::npos||std::filesystem::exists(own/L"pending"))
    throw std::runtime_error("The refined picture of the turned fighter was not used: "+report);
  }
  SetEnvironmentVariableW(L"MK1_FIGHTERS_8X",nullptr);
  std::cout<<"PASS DX12 fighter at native 4x, layer removal, effects with scenery and the 8x version\n";
  return 0;
 }
 if(group=="stage"){
  SetEnvironmentVariableA("MK1_BEZEL","0");
  SetEnvironmentVariableA("MK1_COLOR","original");SetEnvironmentVariableA("MK1_BRIGHTNESS","100");
  SetEnvironmentVariableA("MK1_CRT_PRESET","off");SetEnvironmentVariableA("MK1_SCALEFX","37");
  std::vector<uint32_t> backdrop=image;
  for(size_t i=0;i<image.size();++i){
   if(i%61<15)image[i]=0xf035a5;
   else backdrop[i]|=mk5stage::scenery;
  }
  const auto wait_for=[&](Mk5Window& window,const char* metric){
   const auto deadline=GetTickCount64()+5000;
   while(GetTickCount64()<deadline){
    window.Pump();
    const auto report=window.presentation_json();
    if(report.find(metric)!=std::string::npos){
     if(report.find("\"gpu_validation_mismatches\":0")==std::string::npos)
      throw std::runtime_error("stage readback mismatch: "+report);
     return;
    }
    Sleep(5);
   }
   throw std::runtime_error("stage presentation timed out: "+window.presentation_json());
  };
  {
   Mk5Window window;
   window.Present(image,400,254,backdrop);
   wait_for(window,"\"bicubic_stage_frames\":1");
   window.Present(image,400,254);
   wait_for(window,"\"gpu_validation_frames\":2");
   window.Present(image,400,254,backdrop);
   wait_for(window,"\"bicubic_stage_frames\":2");
  }
  SetEnvironmentVariableA("MK1_CRT_PRESET","phosphor");SetEnvironmentVariableA("MK1_SCALEFX","50");
  SetEnvironmentVariableA("MK1_BEZEL","1");
  Mk5Window window;
  window.Present(image,400,254,backdrop);
  wait_for(window,"\"bicubic_stage_frames\":1");
  std::cout<<"PASS DX12 bicubic stage, foreground and ScaleFX transition\n";
  return 0;
 }
 const auto verify=[&](const char* preset,const char* amount,bool bezel,bool wide=false,
                       const char* filter="nearest",const char* scale="0",const char* cas="0",
                       const char* bilateral="0",const char* smaa="0",
                       const std::vector<uint32_t>* raster=nullptr){
  SetEnvironmentVariableA("MK1_BEZEL",bezel?"1":"0");
  SetEnvironmentVariableA("MK1_FILTER",filter);SetEnvironmentVariableA("MK1_SCALE_MODE",scale);
  SetEnvironmentVariableA("MK1_CAS",cas);SetEnvironmentVariableA("MK1_BILATERAL",bilateral);
  SetEnvironmentVariableA("MK1_SMAA",smaa);
  SetEnvironmentVariableA("MK1_CRT_PRESET",preset);SetEnvironmentVariableA("MK1_SCALEFX",amount);
  Mk5Window window;
  if(wide){
   HWND hwnd=nullptr;
   EnumWindows([](HWND h,LPARAM result)->BOOL{
    DWORD pid=0;GetWindowThreadProcessId(h,&pid);wchar_t name[64]{};GetClassNameW(h,name,64);
    if(pid!=GetCurrentProcessId()||std::wstring(name)!=L"Mk5TemporalScanout")return TRUE;
    *reinterpret_cast<HWND*>(result)=h;return FALSE;
   },reinterpret_cast<LPARAM>(&hwnd));
   RECT client{},outer{};
   if(!hwnd||!GetClientRect(hwnd,&client)||!GetWindowRect(hwnd,&outer)||
      !SetWindowPos(hwnd,nullptr,0,0,1280+(outer.right-outer.left)-client.right,
                    720+(outer.bottom-outer.top)-client.bottom,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE))
    throw std::runtime_error("16:9 contract window resize failed");
   if(!GetClientRect(hwnd,&client)||client.right!=1280||client.bottom!=720)
    throw std::runtime_error("16:9 contract client dimensions differ");
  }
  window.Present(raster?*raster:image,400,254);const auto until=GetTickCount64()+5000;std::string report;
  while(GetTickCount64()<until){window.Pump();report=window.presentation_json();if(report.find("\"gpu_validation_frames\":1")!=std::string::npos)break;Sleep(5);}
  if(report.find("\"gpu_validation_frames\":1")==std::string::npos||report.find("\"gpu_validation_mismatches\":0")==std::string::npos)throw std::runtime_error("ScaleFX window validation incomplete: "+report);
  const std::string bezel_pixels="\"gpu_validation_bezel_pixels\":";
  const auto bezel_at=report.find(bezel_pixels);
  if(bezel_at==std::string::npos||(std::stoull(report.substr(bezel_at+bezel_pixels.size()))>0)!=bezel)throw std::runtime_error("Neon bezel pixels were not verified");
  if(report.find(std::string("\"scalefx_amount\":")+amount)==std::string::npos)throw std::runtime_error("ScaleFX amount did not reach presenter");
  if(wide&&bezel&&std::string(scale)=="0"&&report.find("\"crt_integer_vertical\":false")==std::string::npos)throw std::runtime_error("CRT must fit the 16:9 bezel aperture");
  if(report.find(std::string("\"filter\":\"")+filter+"\"")==std::string::npos)throw std::runtime_error("Sampling filter did not reach presenter: "+report);
  if(report.find(std::string("\"cas_amount\":")+cas+",\"bilateral_amount\":"+bilateral+",\"smaa\":"+(std::string(smaa)=="1"?"true":"false"))==std::string::npos)
   throw std::runtime_error("Video effects did not reach presenter: "+report);
  if(image!=original)throw std::runtime_error("guest raster modified");
  std::cout<<"PASS DX12 "<<preset<<" ScaleFX "<<amount<<" "<<filter<<" scale "<<scale<<" CAS "<<cas<<" bilateral "<<bilateral<<" SMAA "<<smaa<<" bezel "<<(bezel?"on":"off")<<std::endl;
  return report;
 };
 if(group=="training"){
  // Training mode (F8): the overlay (input history and boxes) blended over the game area, checked against the CPU
  // reference of the overlay pass, with and without the TV frame.
  mk5controls::Config controls;controls.training=1;SetEnvironmentVariableA("MK1_CONTROLS",mk5controls::format(controls).c_str());
  mk5training::held[0]=1u<<mk5controls::Right|1u<<mk5controls::HighPunch;mk5training::held[1]=1u<<mk5controls::Down;
  for(const bool bezel:{false,true}){
   SetEnvironmentVariableA("MK1_BEZEL",bezel?"1":"0");SetEnvironmentVariableA("MK1_CRT_PRESET","off");SetEnvironmentVariableA("MK1_SCALEFX","0");
   Mk5Window window;window.Present(image,400,254,{},{},{{100,60,80,120,mk5training::Body},{170,90,40,20,mk5training::Strike}});
   std::string report;const auto until=GetTickCount64()+5000;
   while(GetTickCount64()<until){window.Pump();report=window.presentation_json();if(report.find("\"gpu_validation_frames\":1")!=std::string::npos)break;Sleep(5);}
   if(report.find("\"gpu_validation_frames\":1")==std::string::npos||report.find("\"gpu_validation_mismatches\":0")==std::string::npos)
    throw std::runtime_error("Training overlay validation failed: "+report);
  }
  std::cout<<"PASS training overlay window\n";return 0;
 }
 if(group=="effects"){
  const auto verify_scale=[&](const char* mode,unsigned width,unsigned height){
   const auto report=verify("off","0",false,true,"nearest",mode);
   const auto expected="\"viewport_width\":"+std::to_string(width)+",\"viewport_height\":"+std::to_string(height);
   if(report.find(expected)==std::string::npos)throw std::runtime_error("Scaling mode produced unexpected geometry: "+report);
   return report;
  };
  const auto hash=[](const std::string& report){
   const std::string key="\"gpu_validation_image_hash\":";
   const auto pos=report.find(key);
   if(pos==std::string::npos)throw std::runtime_error("Readback hash missing");
   return std::stoull(report.substr(pos+key.size()));
  };
  // Reproduce the dark transitions that amplify prefilter quantization in Phosphor.
  std::vector<uint32_t> rounding_raster(400*254);
  for(unsigned y=0;y<254;++y)for(unsigned x=0;x<400;++x){
   auto& pixel=rounding_raster[y*400+x];
   if(y<35)pixel=((x/4+y/4)&1)?0x00303030:0x00b8b8b8;
   else if(x<100)pixel=((x+2*y)%29<14?0x006e5067:0x005e4863)+(x%11)*0x00010101;
   else if(x<250)pixel=image[y*400+x];
   else pixel=((x+y/3)%31<5)?0x00f0e0d0:0x00182620;
  }
  SetEnvironmentVariableA("MK1_COLOR","original");SetEnvironmentVariableA("MK1_BRIGHTNESS","100");
  verify("phosphor","0",false,true,"nearest","0","50","50","1",&rounding_raster);
  SetEnvironmentVariableA("MK1_BRIGHTNESS","90");
  const auto color_report=verify("off","0",false,true,"nearest","0","0","0","0",&rounding_raster);
  if(color_report.find("\"gpu_validation_tolerance\":1,")==std::string::npos)
   throw std::runtime_error("Readback metrics must report the rounded error ceiling for color conversion");
  SetEnvironmentVariableA("MK1_COLOR","warm");SetEnvironmentVariableA("MK1_BRIGHTNESS","110");
  const auto nearest=hash(verify_scale("0",960,720));
  const auto linear=hash(verify("off","0",false,true,"linear"));
  const auto sharp=hash(verify("off","0",false,true,"sharp-bilinear"));
  const auto cubic=hash(verify("off","0",false,true,"bicubic"));
  if(nearest==linear||nearest==sharp||nearest==cubic||sharp==linear||sharp==cubic||linear==cubic)
   throw std::runtime_error("Sampling modes did not produce distinct raster pixels");
  verify_scale("1",800,508);verify_scale("2",800,508);
  verify_scale("3",800,508);verify_scale("4",800,508);verify_scale("5",677,508);
  if(hash(verify("off","0",false,true,"nearest","0","100"))==nearest)throw std::runtime_error("CAS did not change the raster");
  if(hash(verify("off","0",false,true,"nearest","0","0","100"))==nearest)throw std::runtime_error("Bilateral did not change the raster");
  if(hash(verify("off","0",false,true,"nearest","0","0","0","1"))==nearest)throw std::runtime_error("SMAA did not change the raster");
  verify("bvm-1080","37",true,true,"bicubic","5","47","38","1");
  verify("phosphor","37",true,true,"sharp-bilinear","1","40","35","1");
  return 0;
 }
 for(const char* preset:{"off","bvm-1080","bvm-4k","bvm-soft","energy","pvm"})for(const char* amount:{"0","37","100"})verify(preset,amount,true);
 verify("off","0",false);
 verify("off","0",true,true);
 verify("off","37",true,true);
 verify("bvm-1080","0",true,true);
 verify("bvm-1080","37",true,true);
 verify("phosphor","0",false,true);
 const auto reject=[&](const char* key,const char* invalid,const char* restored){
  SetEnvironmentVariableA(key,invalid);bool rejected=false;
  try{Mk5Window window;}catch(const std::runtime_error&){rejected=true;}
  SetEnvironmentVariableA(key,restored);
  if(!rejected)throw std::runtime_error(std::string("invalid setting accepted: ")+key);
 };
 for(const char* invalid:{"101","-1","NaN","37.5",""})reject("MK1_SCALEFX",invalid,"0");
 reject("MK1_CAS","101","0");reject("MK1_BILATERAL","-1","0");
 reject("MK1_SCALE_MODE","6","0");reject("MK1_SMAA","2","0");reject("MK1_FILTER","cubic","nearest");
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
