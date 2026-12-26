"""Compile the real renderer's mode validation predicates against host fixtures."""
import subprocess,tempfile,sys
from pathlib import Path
src=Path('src/renderer.cpp').read_text();begin=src.index('        if(s.menuReflection>36');end=src.index('        for(float x:s.reflectionUv)',begin);predicate=src[begin:end]
begin=src.index('    for(size_t i=0;i<submeshes.size();++i)if(submeshes[i].menuReflection==36');end=src.index('    file.reset();',begin);post=src[begin:end]
fixtures=''
if len(sys.argv)>1:
 sys.path.insert(0,str(Path('tools').resolve()))
 from race_map_bake import Part
 for file in Path(sys.argv[1]).glob('cooked/*/models/*.gmdl'):
  part=Part(file)
  for sub,ref in zip(part.submeshes,part.reflections):
   if ref[0]!=36:continue
   fixtures+=f'z=x;z.lighting={sub[11]}u;z.reflectionConstant={ref[1]}u;z.reflectionAdd={ref[2]}u;z.flags={sub[3]}u;z.texture={sub[2]};z.secondary={sub[4]};assert(valid(z,5,{len(part.textures)}));\n'
 if not fixtures:raise ValueError('no mode36 fixtures')
source='''#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <iterator>
#include <vector>
#include <cassert>
#include <mkw/rd_gcn_road.hpp>
namespace gcnRainbow=mkw::gcnRainbow;
namespace retail { constexpr uint32_t Menu=1u<<21,PrimaryEnvironment=1u<<22,FixedEnvironment=1u<<29,ChannelMask=3u<<2,ChannelShift=2; }
struct Submesh{uint32_t first=0,count=0,menuReflection=36,lighting=1,reflectionConstant=1,reflectionAdd=0,flags=0;int texture=0,secondary=1;float uvVelocity[4]={};};
struct Program{uint32_t count=1;};struct Track{uint32_t frames=0,loop=0;};
bool valid(Submesh s,unsigned version=5,unsigned count=3){unsigned h[6]={0,version,0,0,0,count};
'''+predicate+'''return true;}
bool validTail(std::vector<Submesh> submeshes,std::vector<Program> tevPrograms,std::vector<Track> uvTracks,const char* path="models/test.gmdl",unsigned vertexCount=12380,unsigned indexCount=36117){
'''+post+'''return true;}
int main(){Submesh x;assert(valid(x));auto z=x;z.reflectionAdd=1;assert(valid(z));assert(!valid(x,4));
z=x;z.texture=-1;assert(!valid(z));z=x;z.secondary=-1;assert(!valid(z));z=x;z.reflectionConstant=0;assert(!valid(z));z=x;z.reflectionConstant=4;assert(!valid(z));z=x;z.reflectionConstant=1|(3<<16);assert(!valid(z));z=x;z.reflectionConstant=1|(3<<18);assert(!valid(z));z=x;z.reflectionConstant=1|(1<<20);assert(!valid(z));z=x;z.reflectionAdd=2;assert(!valid(z));z=x;z.flags=1<<25;assert(!valid(z));z=x;z.lighting=retail::PrimaryEnvironment;assert(!valid(z));z=x;z.lighting=retail::FixedEnvironment;assert(!valid(z));z=x;z.lighting=2<<retail::ChannelShift;assert(!valid(z));
assert(validTail({x},{Program{}},{}));assert(!validTail({x},{},{}));assert(!validTail({x},{Program{0}},{}));assert(!validTail({x},{Program{}},{Track{1}}));z=x;z.uvVelocity[2]=.1f;assert(!validTail({z},{Program{}},{}));
std::vector<Submesh> road(18);for(auto& s:road)s.menuReflection=0;road[10]=x;road[10].first=11919;road[10].count=9660;road[10].texture=12;road[10].secondary=13;road[10].reflectionConstant=327695;
std::vector<Program> progs(18);std::vector<Track> tracks(18);tracks[10]={2000,1};
assert(validTail(road,progs,tracks,"models/rd_dx_71_2_000.gmdl"));assert(!validTail(road,progs,tracks));assert(!validTail(road,progs,tracks,"models/rd_dx_71_2_000.gmdl",12379));tracks[10].frames=1999;assert(!validTail(road,progs,tracks,"models/rd_dx_71_2_000.gmdl"));tracks[10]={2000,0};assert(!validTail(road,progs,tracks,"models/rd_dx_71_2_000.gmdl"));tracks[10]={2000,1};road[10].uvVelocity[0]=.1f;assert(!validTail(road,progs,tracks,"models/rd_dx_71_2_000.gmdl"));
'''+fixtures+'''}
'''
with tempfile.TemporaryDirectory(prefix='rd-third-loader-') as d:
 p=Path(d);(p/'test.cpp').write_text(source);subprocess.run(['clang++','-std=c++20','-fsanitize=address,undefined','-Iinclude',str(p/'test.cpp'),'-o',str(p/'test')],check=True);subprocess.run([str(p/'test')],check=True)
print('PASS pinned GCN animated road and wrong identity/frame/geometry/scroll negatives; production loader predicate: UV selectors, texture indices, wrap, lighting/environment and legacy-version negatives')
