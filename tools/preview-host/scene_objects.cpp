#include "scene_objects.hpp"
#include <mkw/asset_pack.hpp>
#include <mkw/retail_lighting.hpp>
#include <mkw/item_box.hpp>
#include <mkw/course_mii_billboards.hpp>
#include <mkw/joint_billboard.hpp>
#include <mkw/escalator_landing.hpp>
#include <game/field/obj/ObjectEscalator.hh>
#include <game/field/ObjectDirector.hh>
#include <game/field/ObjectDrivableDirector.hh>
#include <game/system/CourseMap.hh>
#include <algorithm>
#include <cassert>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
namespace mkw::pack {long size(const char*){return -1;}bool readInto(const char*,void*,size_t){return false;}}
namespace {
FILE* capture=nullptr;
struct Draw {mkw::ObjModel* asset;C3D_Mtx matrix;mkw::Anim animation;std::vector<float> palette;std::vector<float> geometry;};
std::vector<Draw> draws;
mkw::ObjectAssets* assets=nullptr;
std::vector<mkw::Visual> visuals;
std::vector<std::pair<std::string,std::string>> modelNames;
std::map<const mkw::ObjModel*,unsigned> modelIds;
unsigned courseId=0;
std::vector<std::unique_ptr<mkw::Model>> terrain;
mkw::RaceItems* courseItems=nullptr;
std::unique_ptr<mkw::Model> loadModel(const char* path){
 std::ifstream input(path,std::ios::binary);assert(input);uint32_t header[6];input.read(reinterpret_cast<char*>(header),24);
 assert(std::memcmp(header,"GMDL",4)==0);auto model=std::make_unique<mkw::Model>();model->path=path;
 model->vertexCount=header[2];model->indexCount=header[3];model->submeshes.resize(header[4]);model->textures.resize(header[5]);
 const unsigned record=header[1]==5?92:header[1]==4?56:44;
 for(auto& sub:model->submeshes)input.read(reinterpret_cast<char*>(&sub),record);
 input.seekg(header[5]*64,std::ios::cur);
 model->vertices=static_cast<mkw::Vertex*>(std::malloc(header[2]*44));model->indices=static_cast<uint16_t*>(std::malloc(header[3]*2));
 input.read(reinterpret_cast<char*>(model->vertices),header[2]*44);input.read(reinterpret_cast<char*>(model->indices),header[3]*2);
 assert(input);if(model->vertexCount)model->minimum=model->maximum=model->vertices[0].position;
 for(unsigned i=0;i<model->vertexCount;++i){mkw::Bounds b{model->minimum,model->maximum};b.include(model->vertices[i].position);model->minimum=b.minimum;model->maximum=b.maximum;}
 input.seekg(-12,std::ios::end);char tag[4];uint32_t count,mode;input.read(tag,4);input.read(reinterpret_cast<char*>(&count),4);input.read(reinterpret_cast<char*>(&mode),4);
 if(!std::memcmp(tag,"BBM1",4)&&count==1)model->billboardMode=mode;
 return model;
}
void addModel(mkw::IntroMeshClearance& mesh,const mkw::Model& model,const C3D_Mtx& matrix){
 auto position=[&](unsigned i){const auto p=model.vertices[model.indices[i]].position;return mkw::Vec3{matrix.r[0].x*p.x+matrix.r[0].y*p.y+matrix.r[0].z*p.z+matrix.r[0].w,matrix.r[1].x*p.x+matrix.r[1].y*p.y+matrix.r[1].z*p.z+matrix.r[1].w,matrix.r[2].x*p.x+matrix.r[2].y*p.y+matrix.r[2].z*p.z+matrix.r[2].w};};
 for(const auto& sub:model.submeshes){
  if((sub.flags&2)||(sub.lighting&(1u<<31)))continue;
  for(unsigned i=sub.first;i+2<sub.first+sub.count;i+=3)mesh.add(position(i),position(i+1),position(i+2));
 }
}
}
namespace mkw {
C3D_Mtx objectMatrix(const Kinoko::EGG::Matrix34f& source,const Kinoko::EGG::Vector3f& scale){C3D_Mtx m;Mtx_Identity(&m);const float factors[]={scale.x,scale.y,scale.z,1};for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)m.r[r].c[3-c]=source[r,c]*factors[c];return m;}
C3D_Mtx placementMatrix(const Kinoko::System::MapdataGeoObj& geo){Kinoko::EGG::Matrix34f matrix;matrix.makeRT(geo.rot()*0.01745329238474369f,geo.pos());return objectMatrix(matrix,geo.scale());}
C3D_Mtx basisMatrix(Vec3 x,Vec3 y,Vec3 z,Vec3 p,Vec3 scale){C3D_Mtx m;Mtx_Identity(&m);const Vec3 axes[]={x*scale.x,y*scale.y,z*scale.z};for(unsigned c=0;c<3;++c){m.r[0].c[3-c]=axes[c].x;m.r[1].c[3-c]=axes[c].y;m.r[2].c[3-c]=axes[c].z;}m.r[0].w=p.x;m.r[1].w=p.y;m.r[2].w=p.z;return m;}
C3D_Mtx ViewFrustum::cameraFacing(Vec3 position,float scale)const{C3D_Mtx m;Mtx_Identity(&m);for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)m.r[r].c[3-c]=view.r[c].c[3-r]*scale;m.r[0].w=position.x;m.r[1].w=position.y;m.r[2].w=position.z;return m;}
ObjectAssets::~ObjectAssets()=default;
ObjModel* ObjectAssets::find(const char* resource,const char* name)const{for(const auto& m:models)if(m->resource==resource&&m->name==name)return m.get();return nullptr;}
ObjModel* ObjectAssets::main(const char* resource)const{if(auto* m=find(resource,resource))return m;for(const auto& m:models)if(m->resource==resource&&!m->name.ends_with("-low")&&!m->name.ends_with("-shadow"))return m.get();return nullptr;}
ObjModel* ObjectAssets::low(const ObjModel* m)const{return m?find(m->resource.c_str(),(m->name+"-low").c_str()):nullptr;}
ObjModel* ObjectAssets::shadow(const ObjModel* m)const{return m?find(m->resource.c_str(),(m->name+"-shadow").c_str()):nullptr;}
Tracks ObjectAssets::tracks(const ObjModel* m,const char* name)const{
 Tracks t;t.model=const_cast<ObjModel*>(m);if(!m||!m->bank)return t;const auto& b=*m->bank;
 for(const char* n:{name,m->name.c_str(),m->resource.c_str()}){if(!n)continue;if(t.clip<0)t.clip=b.clip(n);if(t.pat<0)t.pat=b.pattern(n);if(t.srt<0)t.srt=b.scroll(n);if(t.clr<0)t.clr=b.color(n);}return t;
}
void ObjectDraw::submit(ObjModel* asset,const C3D_Mtx& matrix,const Anim& animation,float /*lightFloor*/){
 if(!capture||!visible||!asset)return;
 Draw d{asset,matrix,animation,{}};
 if(asset->bank){
  const unsigned size=asset->bank->matrixCount()*12;d.palette.resize(size);
  if(animation.palette)std::copy_n(animation.palette,size,d.palette.begin());else asset->bank->pose(animation.clip,animation.frame,d.palette.data());
  if(!asset->miiBillboards.empty()){
   C3D_Mtx mv;Mtx_Multiply(&mv,&view.view,&matrix);
   float rows[12];for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)rows[r*4+c]=mv.r[r].c[3-c];
   for(const auto& node:asset->miiBillboards)billboardMiiJoint(d.palette.data()+node.slot*12,rows,node.mode);
  }
 }
 draws.push_back(std::move(d));
}
void ObjectDraw::plain(const Model& model,const C3D_Mtx& matrix){for(const auto& asset:assets.models)if(asset->model.get()==&model){submit(asset.get(),matrix,{});break;}}
void ObjectDraw::shadow(ObjModel*,const C3D_Mtx&,const Anim&){}
void ObjectDraw::explosion(const C3D_Mtx&,float){}
}
namespace preview {
void loadObjects(unsigned course,const char* content,bool mapSnapshot){
 courseId=course;assets=new mkw::ObjectAssets;
 std::ifstream manifest(std::string("models/")+content+"_visuals.list");std::string line;
 while(std::getline(manifest,line)){
  std::vector<std::string> fields;std::stringstream input(line);std::string field;
  if(line.find('\t')!=std::string::npos){while(std::getline(input,field,'\t'))fields.push_back(field);}else while(input>>field)fields.push_back(field);
  assert(fields.size()==4);auto asset=std::make_unique<mkw::ObjModel>();asset->resource=fields[0];asset->name=fields[1];asset->model=loadModel(("models/"+fields[2]+".gmdl").c_str());
  asset->bounds={asset->model->minimum,asset->model->maximum};
  if(fields[3]!="-"){
   asset->bank=std::make_unique<mkw::ObjectBank>();assert(asset->bank->load(("models/"+fields[3]+".dobj").c_str()));asset->bank->markRegisterAlpha(*asset->model);
   for(const auto& source:mkw::CourseMiiBillboards){
    if(asset->resource!=source.resource||asset->name!=source.model)continue;
    const int index=asset->bank->node(source.node);if(index<0)continue;
    const auto slot=asset->bank->nodes()[index].slot;
    if(slot>=0&&unsigned(slot)<asset->bank->matrixCount())asset->miiBillboards.push_back({unsigned(slot),source.mode});
   }
  }
  modelIds[asset.get()]=unsigned(modelNames.size());modelNames.push_back({fields[2],fields[3]});assets->models.push_back(std::move(asset));
 }
 // Coconut Mall's escalators are rendered by CourseObjects, outside its
 // ordinary presenters. Register their existing model for map snapshots.
 if(mapSnapshot&&course==5){
  auto asset=std::make_unique<mkw::ObjModel>();asset->resource="map-escalator";asset->name="map-escalator";
  const char* model=std::getenv("MKW_MAP_ESCALATOR_MODEL");assert(model&&*model);
  asset->model=loadModel(model);
  modelIds[asset.get()]=unsigned(modelNames.size());modelNames.push_back({"coconut_escalator_000","-"});assets->models.push_back(std::move(asset));
 }
 const auto* map=Kinoko::System::CourseMap::Instance();const auto* director=Kinoko::Field::ObjectDirector::Instance();
 std::map<const Kinoko::System::MapdataGeoObj*,std::vector<const Kinoko::Field::ObjectBase*>> owner;
 for(const auto* o:director->objects())if(o->mapObj())owner[o->mapObj()].push_back(o);
 for(const auto* o:Kinoko::Field::ObjectDrivableDirector::Instance()->objects())if(o->mapObj())owner[o->mapObj()].push_back(o);
 for(unsigned i=0;i<map->getGeoObjCount();++i){
  const auto* geo=map->getGeoObj(i);if(!(geo->presenceFlag()&1))continue;
  const auto* flow=director->flowTable().set(director->flowTable().slot(static_cast<Kinoko::Field::ObjectId>(geo->id())));if(!flow)continue;
  mkw::Visual v;v.geo=geo;v.index=i;v.parts=owner[geo];if(!v.parts.empty())v.object=v.parts.back();
  std::memcpy(v.name,flow->name,32);v.name[31]=0;std::memcpy(v.resources,flow->resources,64);v.resources[63]=0;
  std::stringstream resources(v.resources);std::string resource;
  while(std::getline(resources,resource,';')){if(assets->main(resource.c_str())){std::strncpy(v.resource,resource.c_str(),63);break;}}
  v.placement=mkw::placementMatrix(*geo);
  if(mkw::classifyObject(v,*assets,int(course)))visuals.push_back(std::move(v));
 }
 std::ifstream models(std::string("models/")+content+".list");std::string name;
 while(std::getline(models,name))if(!name.empty())terrain.push_back(loadModel(("models/"+name+".gmdl").c_str()));
 courseItems=new mkw::RaceItems;courseItems->resetFromCourse(0,0x52525056);
}
void writeModels(FILE* output){
 const uint32_t count=modelNames.size();std::fwrite(&count,4,1,output);
 for(const auto& [model,bank]:modelNames){char names[128]{};assert(model.size()<64&&bank.size()<64);std::strcpy(names,model.c_str());std::strcpy(names+64,bank.c_str());std::fwrite(names,1,128,output);}
}
void frameObjects(unsigned tick,mkw::Vec3 eye,mkw::Vec3 target,FILE* output,bool mapSnapshot){
 capture=output;draws.clear();mkw::ViewFrustum view;Mtx_Identity(&view.view);Mtx_Identity(&view.projection);
 courseItems->beforeStepNative(nullptr,0,false);
 // The map's up direction is -Z. World +Y is almost parallel to the
 // overhead eye, triggering normalized()'s fallback and a singular view
 // basis. Camera-facing fire planes then acquire enormous inverse scales.
 const mkw::Vec3 referenceUp=mapSnapshot?mkw::Vec3{0,0,-1}:mkw::Vec3{0,1,0};
 const auto back=mkw::normalized(eye-target),right=mkw::normalized(mkw::cross(referenceUp,back)),up=mkw::cross(back,right);
 const mkw::Vec3 axes[]={right,up,back};for(unsigned r=0;r<3;++r){view.view.r[r].x=axes[r].x;view.view.r[r].y=axes[r].y;view.view.r[r].z=axes[r].z;view.view.r[r].w=-mkw::dot(axes[r],eye);}
 std::vector<float> palette;std::vector<mkw::Renderer::ShadowVolume> shadows;mkw::ObjectDrawList list;
 mkw::ObjectDraw context{view,*assets,tick,eye,int(courseId),palette,shadows,list,false,true,0};
 for(auto& visual:visuals)if(!mapSnapshot||!mkw::skyObject(visual)){
  // A global overhead camera would force distant objects onto their low LOD.
  // Keep the overhead view basis, but choose the local presenter distance.
  if(mapSnapshot){const auto p=visual.geo->pos();context.camera={p.x,p.y,p.z};}
  mkw::drawObject(context,visual);
 }
 if(mapSnapshot&&courseId==5){
  auto* asset=assets->main("map-escalator");
  for(const auto* object:Kinoko::Field::ObjectDrivableDirector::Instance()->objects()){
   if(object->id()!=Kinoko::Field::ObjectId::Escalator)continue;
   const float phase=static_cast<const Kinoko::Field::ObjectEscalator*>(object)->stepFactor();
   Draw d{asset,mkw::objectMatrix(object->transform(),object->scale()),{}, {}, {}};
   for(unsigned i=0;i<asset->model->vertexCount;++i){
    const auto& v=asset->model->vertices[i];const auto p=mkw::escalatorLanding(v.position.y,v.position.z,phase);
    for(float f:{v.position.x,p.y,p.z,v.normal.x,v.normal.y,v.normal.z})d.geometry.push_back(f);
   }
   draws.push_back(std::move(d));
  }
 }
 if(output&&!mapSnapshot)for(const auto& box:courseItems->boxes()){
  if(!box.active)continue;auto* asset=assets->main("itembox");if(!asset)continue;
  const auto pose=mkw::itemBoxPose(box);
  Kinoko::EGG::Matrix34f matrix;matrix.makeRT({pose.angle,0,pose.angle},{pose.position.x,pose.position.y,pose.position.z});
  context.submit(asset,mkw::objectMatrix(matrix,{pose.scale.x,pose.scale.y,pose.scale.z}),mkw::animAt(assets->tracks(asset),float(tick)));
 }
 if(!output)return;const uint32_t count=draws.size();std::fwrite(&count,4,1,output);
 for(const auto& d:draws){
  const uint32_t id=modelIds.at(d.asset),bones=d.palette.size()/12,shapes=d.asset->model->submeshes.size();
  const uint32_t vertices=!d.geometry.empty()?d.asset->model->vertexCount:d.asset->bank&&d.asset->bank->morphing()?d.asset->model->vertexCount:0;
  std::fwrite(&id,4,1,output);std::fwrite(&bones,4,1,output);std::fwrite(&shapes,4,1,output);std::fwrite(&vertices,4,1,output);
  float matrix[12];for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)matrix[r*4+c]=d.matrix.r[r].c[3-c];std::fwrite(matrix,4,12,output);
  if(bones)std::fwrite(d.palette.data(),4,d.palette.size(),output);
  std::vector<mkw::SubmeshOverride> overrides(shapes);const auto& a=d.animation;
  for(auto& o:overrides){o.uv[0]=o.uv[4]=o.uv[6]=o.uv[10]=1;o.texture[0]=o.texture[1]=-1;std::fill_n(o.tint,4,1);}
  if(d.asset->bank)d.asset->bank->material(a.pat,a.patFrame,a.srt,a.srtFrame,a.clr,a.clrFrame,overrides.data(),shapes);
  for(auto& o:overrides){
   if(a.opacity!=1){o.tint[3]*=a.opacity;o.flags|=mkw::SubmeshOverride::Tint;}
   if(a.mirrorU){for(unsigned base:{0u,6u}){o.uv[base]*=-1;o.uv[base+3]*=-1;}o.flags|=mkw::SubmeshOverride::Uv;}
  }
  std::fwrite(overrides.data(),sizeof(mkw::SubmeshOverride),shapes,output);
  if(!d.geometry.empty())std::fwrite(d.geometry.data(),4,d.geometry.size(),output);
  else if(vertices){
   mkw::Model posed;posed.vertexCount=vertices;posed.vertices=static_cast<mkw::Vertex*>(std::malloc(vertices*sizeof(mkw::Vertex)));
   std::memcpy(posed.vertices,d.asset->model->vertices,vertices*sizeof(mkw::Vertex));
   d.asset->bank->skin(d.palette.data(),posed,true,a.clip,a.frame);
   for(unsigned i=0;i<vertices;++i){std::fwrite(&posed.vertices[i].position,4,3,output);std::fwrite(&posed.vertices[i].normal,4,3,output);}
  }
 }
}
void addScenery(mkw::IntroMeshClearance& mesh){
 C3D_Mtx identity;Mtx_Identity(&identity);for(const auto& model:terrain)addModel(mesh,*model,identity);
 for(const auto& v:visuals)if(v.main.model&&!mkw::skyObject(v))addModel(mesh,*v.main.model->model,v.placement);
 mesh.build();
}
}
