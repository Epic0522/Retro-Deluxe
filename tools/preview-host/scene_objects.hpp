#pragma once
#include <mkw/course_object_kinds.hpp>
#include <mkw/intro_mesh_clearance.hpp>
#include <cstdio>
#include <vector>
namespace preview {
void loadObjects(unsigned course,const char* content,bool mapSnapshot=false);
void frameObjects(unsigned tick,mkw::Vec3 eye,mkw::Vec3 target,FILE* output,bool mapSnapshot=false);
void writeModels(FILE* output);
void addScenery(mkw::IntroMeshClearance& mesh);
}
