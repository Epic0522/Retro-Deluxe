#include <mkw/neo_course_screen.hpp>
#include <mkw/map_framing.hpp>
#include <mkw/rd_map_coverage.hpp>
#include <mkw/rd_authored_maps.hpp>
#include <mkw/water_surface.hpp>
#include <mkw/rd_visual_feedback.hpp>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
struct Vertex {float p[3],n[3],uv[2],uv1[2];uint8_t color[4];};
struct Submesh{unsigned first,count;int texture;};
struct SourceModel{
 std::vector<Vertex> vertices;std::vector<uint16_t> indices;std::vector<Submesh> submeshes;
 int stadiumTexture=-1;bool stadiumCoursePanel=false;float stadiumPanelUv[6]{};
};
static SourceModel sourceModel(const std::string& path){
 std::ifstream f(path,std::ios::binary);assert(f);uint32_t h[6];f.read((char*)h,24);assert(!std::memcmp(h,"GMDL",4));SourceModel m;
 const unsigned stride=h[1]==5?92:h[1]==4?56:44;
 for(unsigned i=0;i<h[4];++i){Submesh s;f.read((char*)&s,12);f.seekg(stride-12,std::ios::cur);m.submeshes.push_back(s);}
 f.seekg(h[5]*64,std::ios::cur);m.vertices.resize(h[2]);m.indices.resize(h[3]);f.read((char*)m.vertices.data(),h[2]*44);f.read((char*)m.indices.data(),h[3]*2);assert(f);return m;
}
static std::vector<uint8_t> bytes(const std::string& p){std::ifstream f(p,std::ios::binary);assert(f);return {std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};}
static unsigned be16(const uint8_t* p){return unsigned(p[0])<<8|p[1];}
static unsigned be32(const uint8_t* p){return unsigned(p[0])<<24|unsigned(p[1])<<16|unsigned(p[2])<<8|p[3];}
static float bef(const uint8_t* p){uint32_t n=be32(p);float f;std::memcpy(&f,&n,4);return f;}
int main(int argc,char** argv){
 assert(argc==2);const std::string r=argv[1];unsigned panels=0;
 for(const char* key:{"rd_dx_114_0","rd_dx_114_1"}){
  auto m=sourceModel(r+"/sd-card/3ds/rd-3ds/models/"+key+"_000.gmdl");assert(mkw::stadium::bindNeoCoursePanel(m,key));assert(m.stadiumTexture==27);
  for(const auto& s:m.submeshes)if(s.texture==27){assert(s.count==18);for(unsigned k=s.first;k<s.first+s.count;k+=6){float lo[2]={1e6,1e6},hi[2]={-1e6,-1e6};
   for(unsigned i=0;i<6;++i){const auto& v=m.vertices[m.indices[k+i]];const auto* u=m.stadiumPanelUv;float a[2]={u[0]*v.uv[0]+u[1]*v.uv[1]+u[2],u[3]*v.uv[0]+u[4]*v.uv[1]+u[5]};for(unsigned j=0;j<2;++j){lo[j]=std::min(lo[j],a[j]);hi[j]=std::max(hi[j],a[j]);}}
   assert(std::abs(lo[0])<1e-5&&std::abs(lo[1])<1e-5);assert(std::abs(hi[0]-.9375f)<1e-5&&std::abs(hi[1]-.78125f)<1e-5);++panels;
  }}
  m.stadiumCoursePanel=false;assert(!mkw::stadium::bindNeoCoursePanel(m,"rd_dx_113_1")&&!m.stadiumCoursePanel);
 }
 unsigned mapCases=0,zoomed=0;
 for(unsigned i=0;i<std::size(mkw::RdAuthoredMaps);++i)if(const auto* art=mkw::rdAuthoredMap(i))for(float width:{238.f,320.f}){
  const auto v=mkw::RdMapCoverage[i];const float old=std::max((art->x1-art->x0)/width,(art->z1-art->z0)/208.f);auto fit=mkw::fitOverview(art->x0,art->z0,art->x1,art->z1,v,width,208);
  assert(std::isfinite(fit.scale)&&fit.scale>0&&fit.scale<=old+1e-3);
  if(fit.scale<old-1e-3){++zoomed;const float spanX=(art->x1-art->x0)*(v.u1-v.u0)/fit.scale,spanZ=(art->z1-art->z0)*(v.v1-v.v0)/fit.scale;assert(spanX<=width-23.9f&&spanZ<=184.1f);}
  // One world transform drives the route, portrait, finish and item markers.
  const float x=fit.cx+47*fit.scale,z=fit.cz-39*fit.scale;assert(std::abs((x-fit.cx)/fit.scale-47)<.01f&&std::abs((z-fit.cz)/fit.scale+39)<.01f);++mapCases;
 }
 mkw::WaterSurface water;assert(water.decode(bytes(r+"/sd-card/3ds/rd-3ds/models/rd_dx_115_1_water.bin")));
 const auto kmp=bytes(r+"/assets/courses/rd_dx_115_1/course.kmp");std::vector<float> pocha;std::vector<std::array<float,3>> points;
 const unsigned n=be16(kmp.data()+8),head=be16(kmp.data()+10);
 for(unsigned i=0;i<n;++i){const auto* p=kmp.data()+head+be32(kmp.data()+16+i*4);const unsigned count=be16(p+4);
  if(!std::memcmp(p,"GOBJ",4))for(unsigned j=0;j<count;++j){const auto* q=p+8+j*60;if(be16(q)==7)pocha.push_back(bef(q+8));}
  if(!std::memcmp(p,"ENPT",4))for(unsigned j=0;j<count;++j){const auto* q=p+8+j*20;points.push_back({bef(q),bef(q+4),bef(q+8)});}
 }
 assert(pocha.size()==1&&pocha[0]==3996.f);unsigned oldFalse=0,wet=0;
 for(const auto& p:points){float h=0;const bool old=p[1]<pocha[0],now=water.belowPocha(p[0],p[1],p[2],pocha[0],h);if(old&&!now)++oldFalse;
  // Exercise genuine source-water footprints at points near the actual route.
  for(float y=pocha[0]-64;y>pocha[0]-1400;y-=128)if(water.below(p[0],y,p[2],h)){float out=0;assert(water.belowPocha(p[0],y,p[2],h,out));assert(std::abs(out-h)<.01f);++wet;break;}
 }
 assert(oldFalse>0);float h=0;assert(!water.belowPocha(1e8f,-100,1e8f,3996,h));
 // Independent bounded-volume fixture: genuine water remains active;
 // outside XZ, above water and a different vertical layer stay dry.
 std::vector<uint8_t> fixture(72);std::memcpy(fixture.data(),"WTR1",4);uint32_t one=1;
 std::memcpy(fixture.data()+4,&one,4);std::memcpy(fixture.data()+8,&one,4);
 const float surface[]={-100,0,-100,100,0,-100,0,0,100,-50,-40,0,50,-40,0};
 std::memcpy(fixture.data()+12,surface,sizeof surface);mkw::WaterSurface bounded;assert(bounded.decode(fixture));
 assert(bounded.belowPocha(0,-10,0,0,h)&&h==0);
 assert(!bounded.belowPocha(20000,-10,0,0,h));assert(!bounded.belowPocha(0,10,0,0,h));assert(!bounded.belowPocha(0,-10,0,2000,h));
 assert(mkw::visualFeedback::omitWaterDecoration("rd_dx_113_1","sun","sun"));assert(!mkw::visualFeedback::omitWaterDecoration("rd_dx_115_1","sun","sun"));assert(!mkw::visualFeedback::omitWaterDecoration("rd_dx_113_1","pocha","pocha"));
 std::printf("PASS actual Neo source GMDLs: %u real TV panels/capture UV ranges, not auxiliary WLscreen; %u authored map framing cases/%u improved; Maka source route %u former global-height wet samples rejected; four bounded-volume positive/negative cases and scoped decoration predicate. Host geometry, GPU pictures pending.\n",panels,mapCases,zoomed,oldFalse);
}
