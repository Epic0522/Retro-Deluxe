#include <mkw/movie_h264.hpp>
#include <cassert>
#include <cstdio>
#include <set>
#include <vector>
int main(int argc,char** argv){
 using namespace mkw;assert(argc==3);FILE* f=std::fopen(argv[1],"rb");FILE* out=std::fopen(argv[2],"wb");assert(f&&out);movieh264::Header h;assert(movieh264::readHeader(f,h));std::vector<unsigned char> data;std::set<unsigned> keys;unsigned nals=0;
 for(unsigned i=0;i<h.video.count;++i){movieh264::Frame frame;assert(movieh264::readFrame(f,h,i,frame,data));if(frame.key==i)keys.insert(i);assert(keys.count(frame.key));assert(movieh264::forEachNal(data,[&](const unsigned char* p,unsigned n,unsigned type){if(type==7)assert(n>4&&p[1]==66);const unsigned char prefix[]={0,0,1};assert(std::fwrite(prefix,1,3,out)==3&&std::fwrite(p,1,n,out)==n);++nals;return true;}));}
 for(unsigned i:{h.video.count-1,0u,h.video.count/2}){movieh264::Frame frame;assert(movieh264::readFrame(f,h,i,frame,data));}
 movieh264::Frame bad;assert(!movieh264::readFrame(f,h,h.video.count,bad,data));std::fclose(out);std::fclose(f);
 for(unsigned width:{16,128,512,1024}){
  const unsigned height=128;std::vector<std::uint16_t> linear(width*height),tiled(width*height);
  for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x)linear[y*width+x]=(x*13)^(y*53)^((x>>8)*153);
  movieh264::tileRgb565(linear.data(),tiled.data(),width,height);
  for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){unsigned morton=0;for(unsigned b=0;b<3;++b)morton|=((x>>b)&1)<<(2*b)|((y>>b)&1)<<(2*b+1);assert(tiled[((y/8)*(width/8)+x/8)*64+morton]==linear[y*width+x]);}
 }
 std::printf("PASS production GMV3 parser %u complete frames/%u NALs/%zu indexed IDR keys, random seeks and invalid index; native RGB565 tiling independently verified; MVD hardware pending\n",h.video.count,nals,keys.size());
}
