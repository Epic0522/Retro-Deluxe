#pragma once
#include <3ds.h>
#include <citro3d.h>
#include <mkw/visibility.hpp>
#include <memory>
#include <array>
#include <string>
namespace mkw {
struct Vertex { Vec3 position,normal; float uv[2],uv1[2]; uint8_t color[4]; };
static_assert(sizeof(Vertex)==44,"GMDL vertex stride");
static_assert(offsetof(Vertex,normal)==12 && offsetof(Vertex,uv)==24 &&
              offsetof(Vertex,uv1)==32 && offsetof(Vertex,color)==40,"PICA attributes consume the entire vertex record");
struct Submesh { uint32_t first,count; int32_t texture; uint32_t flags; int32_t secondary; uint32_t constant; float uvVelocity[4]; uint32_t animationFrames;
    // GMDL v4 only (zero in v3): retail course lighting word, material
    // ambient register and the constant the light-texture albedo stage adds
    // (GX C1), both 0xRRGGBBAA (include/mkw/retail_lighting.hpp).
    uint32_t lighting=0,ambient=0,add=0;
    // GMDL v5: original menu vehicle TEV and EnvCamera SRT. Mode 1 masks
    // the reflection with the albedo alpha; mode 2 uses a GX konst colour;
    // mode 3 adds C1 to the albedo without a reflection texture. World items
    // also use mode 4 (banana's raster lerp) and 6 (shell's raster-alpha mask).
    // Mode 7 keeps a course object's two colour-ramp endpoints and raster light.
    // Mode 8 is the three-map marble statue: reflectionConstant packs the
    // third texture index+1 (low 16 bits), wrap S/T (bits 16/18, two each).
    // Mode 9 is a two-map world statue with the source final-stage scale.
    uint32_t menuReflection=0,reflectionConstant=0,reflectionAdd=0;
    float reflectionUv[6]{}; };
static_assert(offsetof(Submesh,menuReflection)==56&&sizeof(Submesh)==92,"GMDL v5 submesh stride");
struct CourseLighting;
struct RetailFog;
struct MaterialSampler {float lodBias=0;uint8_t minFilter=0,magFilter=0,valid=0,reserved=0;};
static_assert(sizeof(MaterialSampler)==8);
struct SubmeshOverride {
    enum : uint32_t { Constant=1, Tint=2, Alpha=4, Add=8, Uv=16, Texture=32, TevColor=64 };
    static constexpr unsigned TevStageShift=8,TevStageMask=7u<<TevStageShift;
    float uv[12]; float tint[4]; int32_t texture[2]; uint32_t constant,add,flags;
};

class Texture {};
class Model {
public:
 std::string path;
 unsigned billboardMode=1;
 Vertex* vertices=nullptr;uint16_t* indices=nullptr;
 uint32_t vertexCount=0,indexCount=0;
 std::vector<Submesh> submeshes;
 std::vector<std::shared_ptr<Texture>> textures;
 std::vector<SubmeshVisibility> visibility;
 Vec3 minimum{},maximum{};
 ~Model(){std::free(vertices);std::free(indices);}
};
struct RigidPart {uint32_t first,count,matrix;Bounds bounds;};
struct ViewFrustum {
 C3D_Mtx view{},projection{};
 ClipFrustum model(const C3D_Mtx&)const{return {};}
 bool visible(const Model&,const C3D_Mtx&)const{return true;}
 C3D_Mtx cameraFacing(Vec3 position,float scale)const;
};
class Renderer {public:static constexpr unsigned MaxSkinBones=1024;struct ShadowVolume {const Model* model;C3D_Mtx transform;};};
}
