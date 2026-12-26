#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>
#include "../../vendor/lz4/lz4.h"

namespace mkw::moviecodec {
// GMV2 stores the original GPU ETC1 bytes, independently compressed in eight
// tile-row blocks. The per-frame block directory permits exact random seeks
// and references repeated blocks without any previous-frame decode state.
inline unsigned u16(const unsigned char* p){return p[0]|unsigned(p[1])<<8;}
inline std::uint32_t u32(const unsigned char* p){return p[0]|std::uint32_t(p[1])<<8|std::uint32_t(p[2])<<16|std::uint32_t(p[3])<<24;}
inline constexpr auto CrcTable=[]{
 std::array<std::uint32_t,256> t{};
 for(unsigned i=0;i<256;++i){auto c=std::uint32_t(i);for(unsigned b=0;b<8;++b)c=(c>>1)^(0xedb88320u&-(c&1));t[i]=c;}return t;
}();
inline std::uint32_t crc32(const unsigned char* p,std::size_t n){std::uint32_t c=~0u;for(std::size_t i=0;i<n;++i)c=(c>>8)^CrcTable[(c^p[i])&255];return ~c;}
struct Header {
 unsigned width=0,height=0,count=0,numerator=0,denominator=0,frameBytes=0,offset=0,blocks=0;
 std::uint32_t fileBytes=0,dataOffset=0;bool compressed=false;
 unsigned rowBytes()const{return width*4;}
};
inline bool seek(std::FILE* f,std::uint64_t offset){return offset<=std::uint64_t(std::numeric_limits<long>::max())&&!std::fseek(f,long(offset),SEEK_SET);}
inline bool readHeader(std::FILE* f,Header& h){
 unsigned char b[64];h={};if(!seek(f,0)||std::fread(b,1,64,f)!=64)return false;
 const bool legacy=!std::memcmp(b,"GMV1",4)&&u32(b+4)==1;
 const bool packed=!std::memcmp(b,"GMV2",4)&&u32(b+4)==2;
 if(!legacy&&!packed)return false;
 Header v;v.width=u16(b+8);v.height=u16(b+10);v.count=u32(b+12);v.numerator=u32(b+16);v.denominator=u32(b+20);v.frameBytes=u32(b+24);v.offset=u32(b+28);v.compressed=packed;
 const auto dimension=[](unsigned x){return x>=8&&x<=1024&&(x&(x-1))==0;};
 if(!dimension(v.width)||!dimension(v.height)||!v.count||v.count>50000||!v.numerator||!v.denominator||v.denominator>1000000||std::uint64_t(v.numerator)>std::uint64_t(v.denominator)*120||v.frameBytes!=v.width*v.height/2||v.offset!=64)return false;
 if(std::fseek(f,0,SEEK_END))return false;const auto length=std::ftell(f);if(length<64||std::uint64_t(length)>0xffffffffu)return false;v.fileBytes=std::uint32_t(length);
 if(legacy){if(std::uint64_t(v.offset)+std::uint64_t(v.frameBytes)*v.count!=v.fileBytes)return false;}
 else{
  if(u32(b+32)!=8||u32(b+36)!=12||u32(b+40)!=v.fileBytes||u32(b+44)||u32(b+48)||u32(b+52)||u32(b+56)||u32(b+60)!=crc32(b,60))return false;
  v.blocks=(v.height/8+7)/8;
  const std::uint64_t data=64+std::uint64_t(v.count)*v.blocks*12;
  if(data>=v.fileBytes)return false;v.dataOffset=unsigned(data);
 }
 h=v;return true;
}
// destination holds a complete GPU frame. Only intersecting blocks are read;
// block margins may be written too, but upload publishes only requested rows.
inline bool readRows(std::FILE* f,const Header& h,unsigned frame,unsigned first,unsigned end,unsigned char* destination,std::size_t capacity,std::vector<unsigned char>& scratch){
 if(!f||!destination||capacity<h.frameBytes||frame>=h.count||first>=end||end>h.height/8)return false;
 const unsigned rowBytes=h.rowBytes();
 if(!h.compressed){const unsigned bytes=(end-first)*rowBytes;return seek(f,std::uint64_t(h.offset)+std::uint64_t(frame)*h.frameBytes+first*rowBytes)&&std::fread(destination+first*rowBytes,1,bytes,f)==bytes;}
 std::array<unsigned char,16*12> entries{};
 if(h.blocks>16||!h.blocks||!seek(f,64+std::uint64_t(frame)*h.blocks*12)||std::fread(entries.data(),12,h.blocks,f)!=h.blocks)return false;
 for(unsigned block=first/8;block<=(end-1)/8;++block){
  const auto* e=entries.data()+block*12;const unsigned offset=u32(e),coded=u32(e+4),size=coded&0x7fffffffu;
  const bool raw=coded&0x80000000u;const unsigned rows=std::min(8u,h.height/8-block*8),bytes=rows*rowBytes;
  if(offset<h.dataOffset||!size||size>bytes||(raw?size!=bytes:size>=bytes)||std::uint64_t(offset)+size>h.fileBytes||!seek(f,offset))return false;
  auto* out=destination+block*8*rowBytes;
  if(raw){if(std::fread(out,1,bytes,f)!=bytes)return false;}
  else{
   scratch.resize(size);if(std::fread(scratch.data(),1,size,f)!=size||LZ4_decompress_safe(reinterpret_cast<const char*>(scratch.data()),reinterpret_cast<char*>(out),int(size),int(bytes))!=int(bytes))return false;
  }
  if(crc32(out,bytes)!=u32(e+8))return false;
 }
 return true;
}
}
