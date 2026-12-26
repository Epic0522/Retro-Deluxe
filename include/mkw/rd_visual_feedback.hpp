#pragma once
#include <cstdint>
#include <cstring>
namespace mkw::visualFeedback {
inline constexpr uint32_t NoProjectedGlow=0x80000000u;
inline bool removeProjectedGlow(const char* content){
 static constexpr const char* keys[]={"rd_bt_11_0","rd_bt_17_0","rd_bt_1_0","rd_bt_2_0","rd_bt_32_0","rd_bt_35_0","rd_bt_36_0","rd_bt_38_0","rd_bt_39_0","rd_bt_4_0","rd_bt_7_0","rd_dx_0_2","rd_dx_100_1","rd_dx_101_1","rd_dx_105_0","rd_dx_106_1","rd_dx_109_0","rd_dx_113_1","rd_dx_115_1","rd_dx_116_0","rd_dx_116_1","rd_dx_117_1","rd_dx_118_0","rd_dx_123_1","rd_dx_125_1","rd_dx_127_1","rd_dx_129_1","rd_dx_131_1","rd_dx_139_0","rd_dx_142_0","rd_dx_142_2","rd_dx_142_3","rd_dx_142_4","rd_dx_144_1","rd_dx_146_0","rd_dx_149_0","rd_dx_150_0","rd_dx_151_0","rd_dx_161_0","rd_dx_161_1","rd_dx_161_2","rd_dx_161_3","rd_dx_161_4","rd_dx_161_5","rd_dx_162_0","rd_dx_162_1","rd_dx_162_2","rd_dx_162_3","rd_dx_164_1","rd_dx_164_2","rd_dx_164_3","rd_dx_165_1","rd_dx_165_2","rd_dx_165_3","rd_dx_166_0","rd_dx_166_1","rd_dx_166_2","rd_dx_167_1","rd_dx_167_2","rd_dx_167_3","rd_dx_168_1","rd_dx_168_2","rd_dx_168_3","rd_dx_169_1","rd_dx_169_2","rd_dx_169_3","rd_dx_171_0","rd_dx_171_1","rd_dx_171_2","rd_dx_171_3","rd_dx_171_4","rd_dx_172_0","rd_dx_173_0","rd_dx_176_1","rd_dx_176_2","rd_dx_176_3","rd_dx_177_0","rd_dx_17_0","rd_dx_18_1","rd_dx_18_2","rd_dx_192_0","rd_dx_19_3","rd_dx_203_0","rd_dx_22_1","rd_dx_22_2","rd_dx_24_0","rd_dx_25_2","rd_dx_26_1","rd_dx_29_1","rd_dx_2_2","rd_dx_30_1","rd_dx_32_1","rd_dx_33_2","rd_dx_34_2","rd_dx_35_2","rd_dx_36_2","rd_dx_38_2","rd_dx_38_3","rd_dx_41_2","rd_dx_41_3","rd_dx_47_2","rd_dx_48_2","rd_dx_48_3","rd_dx_4_0","rd_dx_50_2","rd_dx_50_3","rd_dx_52_2","rd_dx_64_2","rd_dx_66_0","rd_dx_73_1","rd_dx_73_2","rd_dx_76_1","rd_dx_77_1","rd_dx_79_1","rd_dx_7_0","rd_dx_7_2","rd_dx_80_0","rd_dx_82_1","rd_dx_82_2","rd_dx_85_1","rd_dx_91_1","rd_dx_92_1","rd_dx_93_1","rd_dx_96_1","rd_dx_97_1","rd_dx_98_1"};
 for(const char* key:keys)if(!std::strcmp(key,content))return true;return false;
}
inline bool omitWaterDecoration(const char* content,const char* resource,const char* name){
 if(std::strcmp(resource,"sun")||std::strcmp(name,"sun"))return false;
 return !std::strcmp(content,"rd_dx_112_0")||!std::strcmp(content,"rd_dx_113_1")||!std::strcmp(content,"rd_dx_112_1");
}
}
