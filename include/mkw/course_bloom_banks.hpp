#pragma once
#include <mkw/course_bloom.hpp>
namespace mkw {
struct CourseBloomBank {unsigned bank;CourseBloom settings;};
inline constexpr CourseBloomBank CourseBloomBanks[]={
{1,{"Race/Course/rd_dx_62_2.szs",0.559326172f,0xe22d5dffu,0x6be0b0ffu,11,{1.84765625f,2.6015625f},{0.297851562f,0.24609375f},{0.358642578f,0.331298828f},2}},
{1,{"Race/Course/rd_dx_74_3.szs",0.559326172f,0xffffffffu,0xece2b5ffu,11,{1.84765625f,2.6015625f},{0.297851562f,0.24609375f},{0.358642578f,0.331298828f},2}},
{1,{"Race/Course/rd_dx_108_1.szs",0.559326172f,0xffffffffu,0xece2b5ffu,11,{1.84765625f,2.6015625f},{0.297851562f,0.24609375f},{0.358642578f,0.331298828f},2}},
{1,{"Race/Course/rd_dx_112_0.szs",0.559326172f,0xe22d5dffu,0x6be0b0ffu,11,{1.84765625f,2.6015625f},{0.297851562f,0.24609375f},{0.358642578f,0.331298828f},2}},
{1,{"Race/Course/rd_dx_126_1.szs",0.559326172f,0xffffffffu,0xece2b5ffu,11,{1.84765625f,2.6015625f},{0.297851562f,0.24609375f},{0.358642578f,0.331298828f},2}},
{1,{"Race/Course/rd_dx_129_1.szs",0.559326172f,0xffffffffu,0xece2b5ffu,11,{1.84765625f,2.6015625f},{0.297851562f,0.24609375f},{0.358642578f,0.331298828f},2}},
{1,{"Race/Course/rd_dx_146_0.szs",0.559326172f,0xffffffffu,0xece2b5ffu,11,{1.84765625f,2.6015625f},{0.297851562f,0.24609375f},{0.358642578f,0.331298828f},2}},
{1,{"Race/Course/rd_dx_177_0.szs",0.559326172f,0xffffffffu,0xece2b5ffu,11,{1.84765625f,2.6015625f},{0.297851562f,0.24609375f},{0.358642578f,0.331298828f},2}},
{1,{"Race/Course/rd_dx_90_1.szs",0.0546875f,0xffffffffu,0x94a1dffu,11,{2.69921875f,2.43164062f},{0.352539062f,0.294921875f},{0.662597656f,0.547119141f},2}},
{1,{"Race/Course/rd_dx_112_1.szs",0.559326172f,0xe22d5dffu,0x6be0b0ffu,11,{1.84765625f,2.6015625f},{0.297851562f,0.24609375f},{0.358642578f,0.331298828f},2}},
};
inline bool courseHasBloomBanks(const char* archive){for(const auto& v:CourseBloomBanks)if(!std::strcmp(v.settings.archive,archive))return true;return false;}
inline const CourseBloom* courseBloomBank(const char* archive,unsigned bank){
 if(!bank)return courseBloom(archive);
 for(const auto& v:CourseBloomBanks)if(v.bank==bank&&!std::strcmp(v.settings.archive,archive))return &v.settings;return nullptr;
}
}
