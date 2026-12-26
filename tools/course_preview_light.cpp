// Host bridge to the production generated-light maps and five-tick transition.
#include <mkw/course_lighting.hpp>
#include <mkw/light_texture_blend.hpp>
#include <algorithm>
#include <cstdio>
#include <cstring>
int main(int argc,char** argv){
    if(argc!=2)return 2;
    const auto* course=mkw::courseLighting(argv[1]);if(!course)return 3;
    uint8_t from[2][4096]{},to[2][4096]{},output[2][4096]{};
    int keys[2][12]{};unsigned sampled=0;bool valid=false;
    uint32_t tick;float view[3][3];
    while(std::fread(&tick,sizeof tick,1,stdin)==1){
        if(std::fread(view,sizeof view,1,stdin)!=1)return 4;
        const unsigned elapsed=tick-sampled;
        if(!valid||elapsed>=5){
            mkw::Vec3 directions[16];
            for(unsigned i=0;i<16;++i)directions[i]=mkw::retailLightViewDirection(course->lights[i],view);
            for(unsigned which=0;which<2;++which){
                std::memcpy(from[which],to[which],4096);
                int key[12];mkw::retailLightTextureKey(*course,which,directions,key);
                if(!valid||std::memcmp(key,keys[which],sizeof key))mkw::retailLightTexture(*course,which,directions,to[which]);
                if(!valid||elapsed>10)std::memcpy(from[which],to[which],4096);
                std::memcpy(keys[which],key,sizeof key);
            }
            sampled=tick;
        }
        const unsigned weight=std::min(5u,tick-sampled);
        for(unsigned which=0;which<2;++which)for(unsigned byte=0;byte<4096;++byte)
            output[which][byte]=mkw::lightTextureBlendByte(from[which][byte],to[which][byte],weight);
        if(std::fwrite(output,sizeof output,1,stdout)!=1||std::fflush(stdout))return 5;
        valid=true;
    }
    return 0;
}
