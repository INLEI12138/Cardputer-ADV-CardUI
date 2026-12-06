// Host preview: renders CardUI screens with the firmware's own drawing code.
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cctype>
#include <string>
#include <vector>
#include <functional>
#include <algorithm>
#define PROGMEM
#define pgm_read_byte(a) (*(const uint8_t*)(a))
#include <font/glcdfont.h> // build: g++ -std=c++17 -I../../lib/Arduino_GFX/src render.cpp -o render
struct String : std::string {
  String() {}
  String(const char*s):std::string(s){}
  String(const std::string&s):std::string(s){}
  String(int v):std::string(std::to_string(v)){}
  size_t length()const{return size();}
  String substring(size_t a,size_t b=std::string::npos)const{ if(a>size())return String(); return String(substr(a,b==npos?npos:b-a)); }
  void toUpperCase(){ for(auto&c:*this)c=toupper(c); }
  bool isEmpty()const{return empty();}
  String& operator+=(char c){push_back(c);return *this;}
  String& operator+=(const String&o){append(o);return *this;}
};
inline String operator+(const String&a,const char*b){return String(std::string(a)+b);} 
inline String operator+(const String&a,const String&b){return String(std::string(a)+std::string(b));}
static int tftWidth=240, tftHeight=135;
#define CARDUI 1
#include "../../src/cardui.h"
#include "../../src/cardui_fb.h"
struct Canvas : CardFb { Canvas(){ alloc(240,135); }
  void save(const char*fn,int scale=3){ FILE*f=fopen(fn,"wb"); fprintf(f,"P6 %d %d 255\n",W*scale,H*scale); for(int y=0;y<H*scale;y++)for(int x=0;x<W*scale;x++){uint16_t c=px[(y/scale)*W+x/scale]; unsigned char rgb[3]={(unsigned char)(((c>>11)&31)*255/31),(unsigned char)(((c>>5)&63)*255/63),(unsigned char)((c&31)*255/31)}; fwrite(rgb,1,3,f);} fclose(f);} };
namespace cardui {
#include "../../src/cardui_draw.inc"
}
using namespace cardui;
int main(){
  Page sys{"LAUNCHER",{}};
  const char* n[]={"SD","OTA","WIFI","WEBUI","USB","PARTS","SETTINGS","POWER"}; uint8_t ic[]={IC_SD,IC_OTA,IC_WIFI,IC_WEB,IC_USB,IC_PARTS,IC_SET,IC_POWER};
  uint16_t cols[]={PAL[0],PAL[1],PAL[5],PAL[4],PAL[2],PAL[9],CUI_RGB(0x6b,0x72,0x80),PAL[3]};
  for(int i=0;i<8;i++) sys.items.push_back({n[i],ic[i],cols[i],nullptr,i!=4});
  pages.push_back(sys);
  Page apps{"APPS",{}}; const char* an[]={"Bruce_CN","DouDiZhu","Mahjong","FlightRadar","MCDU737","PipBoy"};
  for(auto a:an) apps.items.push_back({a,IC_GENERIC,hueOf(a),nullptr,true}); pages.push_back(apps);
  lastBat=78; lastChg=false; lastWifi=true;
  { Canvas c; curPage=0;curIdx=0; drawHome(c,0,tileRect(0,0,0),true); c.save("home1.ppm"); }
  { Canvas c; curPage=1;curIdx=3; lastChg=true; drawHome(c,1,tileRect(1,3,1),true); c.save("home2.ppm"); }
  { Canvas c; curPage=1;curIdx=0; drawHome(c,0.5f,tileRect(1,0,0.5f),true); c.save("slide.ppm"); }
  { Canvas c; drawBoot(c,0,String("DouDiZhu")); c.save("boot.ppm"); }
}
