#pragma once

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace mkw {
struct GraphicsSettings {
 bool lowTextures=false,bloom=true,lowOpponents=true,wide=false,fastMap=true,crt=false,rotateMap=true;
 bool detailedLoading=false;
 bool operator==(const GraphicsSettings&)const=default;
};

constexpr std::array GraphicsPresetNames{"Performance","Purist","Retro","Fidelity"};
constexpr unsigned GraphicsPresetCount=GraphicsPresetNames.size();
constexpr unsigned GraphicsCustomRows=7;
constexpr unsigned GraphicsLoadingRow=GraphicsPresetCount+1;
constexpr GraphicsSettings graphicsPreset(unsigned preset,bool rotateMap,bool detailedLoading=false){
 GraphicsSettings result;
 result.lowOpponents=false;
 result.bloom=preset==1;
 result.wide=preset==1||preset==3;
 result.crt=preset==2;
 result.rotateMap=rotateMap;
 result.detailedLoading=detailedLoading;
 return result;
}
constexpr unsigned currentGraphicsPreset(const GraphicsSettings& settings){
 for(unsigned preset=0;preset<GraphicsPresetCount;++preset)
  if(graphicsPreset(preset,settings.rotateMap,settings.detailedLoading)==settings)return preset;
 return GraphicsPresetCount;
}
constexpr void restrictOldGraphics(GraphicsSettings& settings){
 settings.lowTextures=settings.lowOpponents=true;
 settings.bloom=settings.wide=settings.fastMap=settings.crt=false;
}
constexpr void toggleGraphicsSetting(GraphicsSettings& settings,unsigned row){
 switch(row){
 case 0:settings.lowTextures=!settings.lowTextures;break;
 case 1:settings.bloom=!settings.bloom;break;
 case 2:settings.lowOpponents=!settings.lowOpponents;break;
 case 3:settings.wide=!settings.wide;break;
 case 4:settings.fastMap=!settings.fastMap;break;
 case 5:settings.crt=!settings.crt;break;
 case 6:settings.rotateMap=!settings.rotateMap;break;
 }
}

namespace graphics_file {
using Bytes=std::array<unsigned char,20>;
inline constexpr char Magic[]="RDGFX001";
constexpr std::uint32_t crc(const Bytes& bytes){
 std::uint32_t crc=~0u;
 for(unsigned i=0;i<16;++i){
  crc^=bytes[i];
  for(unsigned bit=0;bit<8;++bit)crc=(crc>>1)^(0xedb88320u&-(crc&1));
 }
 return ~crc;
}
inline bool read(const char* path,GraphicsSettings& out){
 Bytes bytes{};
 FILE* file=std::fopen(path,"rb");
 if(!file)return false;
 const bool sizeOk=std::fread(bytes.data(),1,bytes.size(),file)==bytes.size()&&std::fgetc(file)==EOF&&!std::ferror(file);
 std::fclose(file);
 if(!sizeOk||std::memcmp(bytes.data(),Magic,8))return false;
 for(unsigned i=8;i<16;++i)if(bytes[i]>1)return false;
 std::uint32_t stored=0;
 for(unsigned i=0;i<4;++i)stored|=std::uint32_t(bytes[16+i])<<(8*i);
 if(stored!=crc(bytes))return false;
 out={bool(bytes[8]),bool(bytes[9]),bool(bytes[10]),bool(bytes[11]),bool(bytes[12]),bool(bytes[13]),bool(bytes[14]),bool(bytes[15])};
 return true;
}
inline bool paths(const char* path,char (&temporary)[160],char (&backup)[160]){
 const int a=std::snprintf(temporary,sizeof temporary,"%s.tmp",path);
 const int b=std::snprintf(backup,sizeof backup,"%s.bak",path);
 return a>=0&&unsigned(a)<sizeof temporary&&b>=0&&unsigned(b)<sizeof backup;
}
}
inline bool loadGraphicsSettings(const char* path,GraphicsSettings& out){
 char temporary[160],backup[160];
 return graphics_file::paths(path,temporary,backup)&&
        (graphics_file::read(path,out)||graphics_file::read(backup,out));
}
inline bool saveGraphicsSettings(const char* path,const GraphicsSettings& settings){
 char temporary[160],backup[160];
 if(!graphics_file::paths(path,temporary,backup))return false;
 graphics_file::Bytes bytes{};
 std::memcpy(bytes.data(),graphics_file::Magic,8);
 bytes[8]=settings.lowTextures;bytes[9]=settings.bloom;bytes[10]=settings.lowOpponents;
 bytes[11]=settings.wide;bytes[12]=settings.fastMap;bytes[13]=settings.crt;bytes[14]=settings.rotateMap;
 bytes[15]=settings.detailedLoading;
 const auto crc=graphics_file::crc(bytes);
 for(unsigned i=0;i<4;++i)bytes[16+i]=std::uint8_t(crc>>(8*i));
 FILE* file=std::fopen(temporary,"wb");
 if(!file)return false;
 const bool wrote=std::fwrite(bytes.data(),1,bytes.size(),file)==bytes.size();
 const bool closed=std::fclose(file)==0;
 if(!wrote||!closed){std::remove(temporary);return false;}
 GraphicsSettings previous{};
 if(graphics_file::read(path,previous)){
  // Preserve the last readable file until the new one has been closed.
  std::remove(backup);
  if(std::rename(path,backup)){std::remove(temporary);return false;}
 }else if(FILE* old=std::fopen(path,"rb")){
  std::fclose(old);
  if(std::remove(path)){std::remove(temporary);return false;}
 }
 if(!std::rename(temporary,path))return true;
 std::remove(temporary);
 std::rename(backup,path);
 return false;
}
}
