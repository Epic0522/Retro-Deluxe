#include <mkw/object_bank.hpp>
#include <mkw/asset_pack.hpp>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
namespace mkw::pack {
long size(const char*){return -1;}
bool readInto(const char*,void*,std::size_t){return false;}
}
int main(int argc,char** argv){
    assert(argc==3||argc==4);
    const bool legacy=argc==4&&!std::strcmp(argv[3],"legacy");
    if(argc==4&&!std::strcmp(argv[3],"reject")){mkw::ObjectBank invalid;assert(!invalid.load(argv[1]));return 0;}
    std::FILE* file=std::fopen(argv[2],"rb");assert(file);
    uint32_t stage,count;assert(std::fread(&stage,4,1,file)==1&&std::fread(&count,4,1,file)==1);
    std::vector<uint32_t> expected(count);assert(std::fread(expected.data(),4,count,file)==count);std::fclose(file);
    mkw::ObjectBank bank;assert(bank.load(argv[1]));
    const int clip=bank.color("pukupuku");assert(clip>=0&&bank.colorFrames(clip)==count);
    std::vector<mkw::SubmeshOverride> a(bank.shapeCount()),b(bank.shapeCount());
    for(float frame:{0.f,1.f,7.9f,14.f,29.f,59.f,60.f,61.f,119.f}){
        assert(bank.material(-1,0,-1,0,clip,frame,a.data(),a.size()));
        const auto& value=a[0];
        if(legacy){assert(value.flags&mkw::SubmeshOverride::Constant);assert(!(value.flags&mkw::SubmeshOverride::TevColor));}
        else{
            assert(value.flags&mkw::SubmeshOverride::TevColor);
            assert(!(value.flags&mkw::SubmeshOverride::Constant));
            assert(((value.flags&mkw::SubmeshOverride::TevStageMask)>>mkw::SubmeshOverride::TevStageShift)==stage);
        }
        assert(value.constant==expected[unsigned(std::floor(frame))%count]);
    }
    assert(bank.material(-1,1000,-1,300,clip,7,a.data(),a.size()));
    assert(bank.material(-1,0,-1,0,clip,12,b.data(),b.size()));
    assert(a[0].constant==expected[7]&&b[0].constant==expected[12]);
    assert(a[0].constant!=b[0].constant);
    assert(bank.material(-1,0,-1,0,clip,7,a.data(),a.size()));
    assert(a[0].constant==expected[7]);
    std::puts("PASS production ObjectBank per-instance CLR clock, looping and isolation");
}
