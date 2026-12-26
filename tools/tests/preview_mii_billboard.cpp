#include <mkw/joint_billboard.hpp>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

int main(){
    // Two independently submitted instances begin from the same animated pose.
    const float pose[24]={1,0,0,10, 0,2,0,20, 0,0,3,30,
                          0,-1,0,4, 1,0,0,5, 0,0,1,6};
    float first[24],second[24];std::copy_n(pose,24,first);std::copy_n(pose,24,second);
    const float viewA[12]={0,0,1,20, 0,1,0,0, -1,0,0,-50};
    const float viewB[12]={1,0,0,-40, 0,1,0,0, 0,0,1,-80};
    assert(mkw::billboardMiiJoint(first,viewA,5));
    assert(std::equal(second,second+24,pose));
    assert(mkw::billboardMiiJoint(second,viewB,5));
    assert(!std::equal(first,first+9,second));
    for(unsigned i:{3u,7u,11u})assert(first[i]==pose[i]&&second[i]==pose[i]);
    assert(std::equal(first+12,first+24,pose+12)&&std::equal(second+12,second+24,pose+12));
    for(unsigned i=0;i<3;++i){
        auto length=[i](const float* p){return std::sqrt(p[i]*p[i]+p[4+i]*p[4+i]+p[8+i]*p[8+i]);};
        assert(std::fabs(length(first)-length(pose))<1e-5f);
        assert(std::fabs(length(second)-length(pose))<1e-5f);
    }
    float persp[24];std::copy_n(pose,24,persp);assert(mkw::billboardMiiJoint(persp,viewA,4));
    for(unsigned i:{3u,7u,11u})assert(persp[i]==pose[i]);
    assert(std::equal(persp+12,persp+24,pose+12));
    std::puts("PASS independent instances, head-only joints, translation and scales, mode 4/5");
}
