#pragma once
#include <array>
#include <cstdint>
#include <mkw/led_kart_colors.hpp>
namespace mkw::rd_glider {
// Source: Wii Standard Kart body badge crops. Driver selectors 24/25 use
// the original Mii plate of the selected Mii gender, for either outfit.
inline constexpr std::array<const char*,26> WiiEmblemPaths{{
    "textures/rd_glider_emblem_mario.t3x",
    "textures/rd_glider_emblem_luigi.t3x",
    "textures/rd_glider_emblem_peach.t3x",
    "textures/rd_glider_emblem_yoshi.t3x",
    "textures/rd_glider_emblem_baby_mario.t3x",
    "textures/rd_glider_emblem_baby_peach.t3x",
    "textures/rd_glider_emblem_toad.t3x",
    "textures/rd_glider_emblem_koopa_troopa.t3x",
    "textures/rd_glider_emblem_wario.t3x",
    "textures/rd_glider_emblem_waluigi.t3x",
    "textures/rd_glider_emblem_donkey_kong.t3x",
    "textures/rd_glider_emblem_bowser.t3x",
    "textures/rd_glider_emblem_baby_daisy.t3x",
    "textures/rd_glider_emblem_baby_luigi.t3x",
    "textures/rd_glider_emblem_birdo.t3x",
    "textures/rd_glider_emblem_daisy.t3x",
    "textures/rd_glider_emblem_diddy_kong.t3x",
    "textures/rd_glider_emblem_dry_bones.t3x",
    "textures/rd_glider_emblem_dry_bowser.t3x",
    "textures/rd_glider_emblem_funky_kong.t3x",
    "textures/rd_glider_emblem_king_boo.t3x",
    "textures/rd_glider_emblem_rosalina.t3x",
    "textures/rd_glider_emblem_toadette.t3x",
    "textures/rd_glider_emblem_bowser_jr.t3x",
    "textures/rd_glider_emblem_mii_male.t3x",
    "textures/rd_glider_emblem_mii_female.t3x",
}};
inline constexpr const char* wiiEmblemPath(unsigned driver,unsigned miiRetailCharacter=24){
    return WiiEmblemPaths[driver<24?driver:driver<26?24+(miiRetailCharacter&1):0];
}
inline constexpr std::array<uint32_t,2> wiiGliderColors(unsigned driver,uint32_t miiClothingRGBA=0){
    if(driver>=24&&driver<26&&miiClothingRGBA){
        const auto rgb=miiClothingRGBA>>8;
        return {rgb,rgb};
    }
    return led::StandardKartColors[driver<24?driver:0];
}
}
