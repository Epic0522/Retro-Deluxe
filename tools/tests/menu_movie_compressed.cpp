#include <mkw/movie_codec.hpp>
#include "../../vendor/lz4/lz4.c"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <vector>
int main(int argc,char** argv){
 assert(argc==3);FILE* original=std::fopen(argv[1],"rb");FILE* converted=std::fopen(argv[2],"rb");assert(original&&converted);
 using namespace mkw::moviecodec;Header a,b;assert(readHeader(original,a)&&readHeader(converted,b));
 assert(!a.compressed&&a.width==b.width&&a.height==b.height&&a.count==b.count&&a.numerator==b.numerator&&a.denominator==b.denominator&&a.frameBytes==b.frameBytes);
 std::vector<unsigned char> x(a.frameBytes),y(a.frameBytes),scratch;const auto start=std::chrono::steady_clock::now();
 for(unsigned i=0;i<a.count;++i){
  assert(readRows(original,a,i,0,a.height/8,x.data(),x.size(),scratch));assert(readRows(converted,b,i,0,b.height/8,y.data(),y.size(),scratch));assert(x==y);
 }
 unsigned ranges=0;
 for(unsigned frame:{a.count-1,0u,a.count/2,0u})for(unsigned first=0;first<a.height/8;first+=7){
  const unsigned end=std::min(a.height/8,first+11);std::fill(x.begin(),x.end(),0x5a);std::fill(y.begin(),y.end(),0xa5);
  assert(readRows(original,a,frame,first,end,x.data(),x.size(),scratch));assert(readRows(converted,b,frame,first,end,y.data(),y.size(),scratch));
  assert(!std::memcmp(x.data()+first*a.rowBytes(),y.data()+first*a.rowBytes(),(end-first)*a.rowBytes()));++ranges;
 }
 assert(!readRows(converted,b,b.count,0,1,y.data(),y.size(),scratch));assert(!readRows(converted,b,0,0,0,y.data(),y.size(),scratch));assert(!readRows(converted,b,0,0,b.height/8,y.data(),y.size()-1,scratch));
 std::fclose(original);std::fclose(converted);const double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
 std::printf("PASS %u complete GPU ETC1 frames byte-identical; %u random-seek/unaligned partial tile-row ranges; unchanged dimensions/timing; host %.3fs; target CPU/SD playback pending\n",a.count,ranges,seconds);
}
