#pragma once
#include <mkw/movie_codec.hpp>
namespace mkw::movieh264 {
struct Header {moviecodec::Header video;unsigned keyInterval=0,maxAccessUnit=0;};
struct Frame {unsigned offset=0,size=0,key=0,crc=0;};
inline bool readHeader(FILE* file,Header& h){
 using namespace moviecodec;unsigned char b[64];h={};if(!seek(file,0)||std::fread(b,1,64,file)!=64||std::memcmp(b,"GMV3",4)||u32(b+4)!=3||u32(b+60)!=crc32(b,60))return false;
 auto& v=h.video;v.width=u16(b+8);v.height=u16(b+10);v.count=u32(b+12);v.numerator=u32(b+16);v.denominator=u32(b+20);v.frameBytes=u32(b+24);v.offset=u32(b+28);
 const auto dimension=[](unsigned x){return x>=16&&x<=1024&&(x&(x-1))==0;};
 if(!dimension(v.width)||!dimension(v.height)||!v.count||v.count>50000||!v.numerator||!v.denominator||v.denominator>1000000||std::uint64_t(v.numerator)>std::uint64_t(v.denominator)*120||v.frameBytes!=v.width*v.height*2||v.offset!=64||u32(b+32)!=1||u32(b+36)!=16||u32(b+52)!=66||u32(b+56)!=1)return false;
 h.maxAccessUnit=u32(b+44);h.keyInterval=u32(b+48);if(!h.maxAccessUnit||h.maxAccessUnit>(2u<<20)||!h.keyInterval||h.keyInterval>120)return false;
 if(std::fseek(file,0,SEEK_END))return false;const auto length=std::ftell(file);if(length<64||std::uint64_t(length)>0x7fffffffu||u32(b+40)!=unsigned(length))return false;v.fileBytes=unsigned(length);v.dataOffset=64+v.count*16;return v.dataOffset<v.fileBytes;
}
template<class F> inline bool forEachNal(const std::vector<unsigned char>& bytes,F process){
 std::size_t at=0;unsigned count=0;
 while(at<bytes.size()){
  if(bytes.size()-at<4)return false;const unsigned size=moviecodec::u32(bytes.data()+at);at+=4;
  if(!size||size>bytes.size()-at||(bytes[at]&0x80))return false;
  const unsigned type=bytes[at]&31;if(type!=1&&type!=5&&type!=7&&type!=8)return false;
  if(!process(bytes.data()+at,size,type))return false;at+=size;++count;
 }
 return count!=0;
}
inline bool readFrame(FILE* file,const Header& h,unsigned frame,Frame& record,std::vector<unsigned char>& bytes){
 using namespace moviecodec;if(frame>=h.video.count||!seek(file,64+std::uint64_t(frame)*16))return false;unsigned char entry[16];if(std::fread(entry,1,16,file)!=16)return false;
 record={u32(entry),u32(entry+4),u32(entry+8),u32(entry+12)};
 if(record.key>frame||frame-record.key>=h.keyInterval||!record.size||record.size>h.maxAccessUnit||record.offset<h.video.dataOffset||std::uint64_t(record.offset)+record.size>h.video.fileBytes||!seek(file,record.offset))return false;
 bytes.resize(record.size);if(std::fread(bytes.data(),1,bytes.size(),file)!=bytes.size()||crc32(bytes.data(),bytes.size())!=record.crc)return false;
 unsigned vcl=0,sps=0,pps=0,idr=0;
 return forEachNal(bytes,[&](const unsigned char*,unsigned,unsigned type){if(type==1||type==5)++vcl;idr+=type==5;sps+=type==7;pps+=type==8;return true;})&&vcl==1&&(record.key==frame?(idr==1&&sps&&pps):idr==0);
}
// RGB565 stays RGB565: no pixel encoding on ARM11, only native texture tiling.
inline void tileRgb565(const std::uint16_t* linear,std::uint16_t* tiled,unsigned width,unsigned height,unsigned first=0,unsigned end=~0u){
 constexpr unsigned yOffset[]={0,2,8,10,32,34,40,42};
 for(unsigned ty=std::min(first,height/8);ty<std::min(end,height/8);++ty)for(unsigned tx=0;tx<width/8;++tx){
  auto* destination=tiled+((ty*(width/8)+tx)*64);
  for(unsigned y=0;y<8;++y){
   const auto* source=linear+(ty*8+y)*width+tx*8;auto* d=destination+yOffset[y];
   std::memcpy(d,source,4);std::memcpy(d+4,source+2,4);
   std::memcpy(d+16,source+4,4);std::memcpy(d+20,source+6,4);
  }
 }
}
}
