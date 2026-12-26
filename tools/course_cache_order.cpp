// Cook the draw-only CORD permutation for a previously verified GMDL part.
#include <mkw/course_cache_order.hpp>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

using namespace mkw;

namespace {
struct Submesh {uint32_t first,count,flags,lighting,menuReflection;};

bool cook(const char* path,bool report){
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if(!file)return false;
    const auto length=file.tellg();
    if(length<24)return false;
    std::vector<uint8_t> data(static_cast<size_t>(length));
    file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(data.data()),data.size()))return false;
    const auto u32=[&](size_t at){uint32_t value;std::memcpy(&value,data.data()+at,4);return value;};
    const uint32_t version=u32(4),nv=u32(8),ni=u32(12),ns=u32(16),nt=u32(20);
    const uint32_t record=version==3?44:version==4?56:version==5?92:0;
    if(std::memcmp(data.data(),"GMDL",4)||!record||!nv||nv>65535||ni%3||ni>3000000||ns>2048||nt>512)return false;
    const size_t offset=24+size_t(ns)*record+size_t(nt)*64+size_t(nv)*44;
    if(offset+size_t(ni)*2>data.size())return false;
    if(ni<384||ni>=(1u<<19))return true;
    std::vector<uint16_t> indices(ni);
    std::memcpy(indices.data(),data.data()+offset,ni*2);
    for(auto vertex:indices)if(vertex>=nv)return false;
    std::vector<Submesh> submeshes;
    for(uint32_t i=0,end=0;i<ns;++i){
        const size_t at=24+size_t(i)*record;
        const Submesh sub{u32(at),u32(at+4),u32(at+12),version>=4?u32(at+44):0,version>=5?u32(at+56):0};
        if(!courseCache::validRanges(sub,ni,end))return false;
        end=sub.first+sub.count;
        submeshes.push_back(sub);
    }
    std::vector<uint8_t> order(ni/3);
    const auto start=std::chrono::steady_clock::now();
    const bool changed=courseCache::makeOrder(indices.data(),ni,submeshes,order.data());
    const auto micros=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
    if(!courseCache::validOrder(ni,submeshes,order.data()))return false;
    if(report){
        unsigned before=0,after=0,blocks=0;
        for(const auto& sub:submeshes)for(auto at=sub.first;at<sub.first+sub.count;at+=3*courseCache::BlockTriangles){
            if(!courseCache::eligible(sub.flags,sub.lighting,sub.menuReflection))continue;
            const unsigned n=std::min(courseCache::BlockTriangles,unsigned((sub.first+sub.count-at)/3));
            const unsigned old=courseCache::misses(indices.data()+at,nullptr,n);
            const unsigned updated=courseCache::misses(indices.data()+at,order.data()+at/3,n);
            if(updated>old)return false;
            before+=old;after+=updated;blocks+=(updated<old);
        }
        std::fprintf(stderr,"indices=%u eligible_fifo16_before=%u after=%u changed_blocks=%u host_us=%lld\n",
            ni,before,after,blocks,static_cast<long long>(micros));
    }
    if(!changed)return true;
    const courseCache::Sidecar header{courseCache::Magic,courseCache::Version,ni,
        courseCache::hash(indices.data(),ni*2),courseCache::hash(order.data(),order.size())};
    return std::fwrite(&header,1,sizeof(header),stdout)==sizeof(header)&&
           std::fwrite(order.data(),1,order.size(),stdout)==order.size()&&!std::fflush(stdout);
}
} // namespace

int main(int argc,char** argv){
    if(argc<2||argc>3||(argc==3&&std::strcmp(argv[2],"--report"))){
        std::fprintf(stderr,"usage: course_cache_order model.gmdl [--report] > model.cord\n");
        return 2;
    }
#ifdef _WIN32
    if(_setmode(_fileno(stdout),_O_BINARY)<0)return 1;
#endif
    if(cook(argv[1],argc==3))return 0;
    std::fprintf(stderr,"%s: invalid course geometry or failed CORD write\n",argv[1]);
    return 1;
}
