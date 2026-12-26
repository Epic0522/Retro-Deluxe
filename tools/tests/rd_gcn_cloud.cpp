#include <mkw/water_indirect.hpp>
#include <mkw/rd_gcn_cloud.hpp>
#include <cassert>
#include <cstdio>
#include <vector>
#include <cstring>
#include <algorithm>
struct Reader{const std::vector<unsigned char>&b;size_t at=0;bool read(void*p,size_t n){if(at+n>b.size())return false;memcpy(p,b.data()+at,n);at+=n;return true;}};
int main(int argc,char**argv){assert(argc==2);FILE*f=fopen(argv[1],"rb");assert(f);fseek(f,0,SEEK_END);size_t n=ftell(f);rewind(f);std::vector<unsigned char>b(n);assert(fread(b.data(),1,n,f)==n);fclose(f);Reader r{b};uint32_t header[2];assert(r.read(header,8)&&header[0]==0x324e4957&&header[1]==1);mkw::WaterIndirectField a;assert(a.read(r)&&r.at==b.size());assert(a.nearestMagnification&&a.frames==3600&&a.width==128&&a.height==128&&a.levels==1&&a.matrix.shift==1);assert((a.matrix.coefficient==std::array<int16_t,6>{439,0,0,0,341,0}));
 unsigned checks=0;for(unsigned alpha=0;alpha<256;++alpha)for(unsigned blue=0;blue<256;++blue){const auto p=a.matrix.offset(alpha,blue,128);assert(p[0]==std::floor((439.*(int(alpha)-128))/16.));assert(p[1]==std::floor((341.*(int(blue)-128))/16.));++checks;}
 auto q=a;q.uvSamples.clear();q.uv[0]=q.uv[4]=1;q.uv[1]=q.uv[2]=q.uv[3]=q.uv[5]=0;q.velocity[0]=q.velocity[1]=0;
 for(unsigned y=0;y<128;y+=7)for(unsigned x=0;x<128;x+=7){auto at=(y*128+x)*3;assert(q.sample((x+.2f)/128,(y+.8f)/128,0,-1)==q.matrix.offset(q.abg[at],q.abg[at+1],q.abg[at+2]));}
 q.nearestMagnification=false;const auto bilinear=q.sample(.123f,.456f,0,1);a.nearestMagnification=false;(void)bilinear;
 assert(mkw::gcnRainbow::animatedCloudProjector(11,0x100));assert(!mkw::gcnRainbow::animatedCloudProjector(11,0));assert(!mkw::gcnRainbow::animatedCloudProjector(34,0x100));
 printf("PASS GCN cloud WIN2 nearest flag/backward frame mask, %u native GX coefficient cases, nearest magnification texels and scoped projector marker\n",checks);
}
