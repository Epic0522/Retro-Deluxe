#pragma once
#include <mkw/math.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace mkw {
// Race progress identifies the branch. Distances come from the kart's path,
// not the number of checkpoints or the straight chord across a hairpin.
class ShadowRoutes {
public:
    struct Point { Vec3 pos{}; float progress=0; uint32_t checkpoint=0; };
private:
    struct Zone {Point start,peak; float lead=0;};
    static constexpr unsigned Limit=16;
    struct Course {char key[40]{};uint32_t count=0;Zone zone[Limit]{};};
    struct Header {uint32_t magic,count,hash;};
    static_assert(sizeof(Course)==44+44*Limit);
    static constexpr uint32_t Magic=0x31524453; // SDR1
    struct Step {Point point;float distance;};
    std::array<Step,128> path_{};
    Course live_{},next_{};
    unsigned cursor_=0,length_=0,lap_=0,cleanFrames_=0,heavyFrames_=0;
    float distance_=0,matchedAt_=0;
    int matched_=-1;
    uint32_t fired_=0;
    bool enabled_=false,dirty_=false,finished_=false;
    std::string file_;
    static uint32_t checksum(const std::vector<Course>& all){
        uint32_t h=2166136261u;
        for(const auto& c:all){
            auto* p=reinterpret_cast<const unsigned char*>(&c);
            for(size_t i=0;i<sizeof c;++i)h=(h^p[i])*16777619u;
        }
        return h;
    }
    static bool valid(Point p){
        return std::isfinite(p.pos.x)&&std::isfinite(p.pos.y)&&std::isfinite(p.pos.z)&&
               p.progress>=0&&p.progress<1&&p.checkpoint<65535;
    }
    static bool read(const std::string& name,std::vector<Course>& all){
        auto* f=std::fopen(name.c_str(),"rb");if(!f)return false;
        Header h{};
        bool ok=std::fread(&h,sizeof h,1,f)==1&&h.magic==Magic&&h.count<=512;
        if(ok){
            all.resize(h.count);
            ok=std::fread(all.data(),sizeof(Course),h.count,f)==h.count&&
               std::fgetc(f)==EOF&&checksum(all)==h.hash;
        }
        std::fclose(f);
        if(ok)for(const auto& c:all){
            if(!c.key[0]||c.key[39]||c.count>Limit)return false;
            for(unsigned i=0;i<c.count;++i){
                const auto& z=c.zone[i];
                if(!valid(z.start)||!valid(z.peak)||!(z.lead>=0&&z.lead<=8000))return false;
            }
        }
        return ok;
    }
    void load(std::vector<Course>& all)const{
        if(!read(file_,all)&&!read(file_+".bak",all))all.clear();
    }
    Step behind(float units)const{
        Step s{};
        for(unsigned i=1;i<=length_;++i){
            s=path_[(cursor_+path_.size()-i)%path_.size()];
            if(distance_-s.distance>=units)break;
        }
        return s;
    }
    static float delta(float a,float b){const float d=a-b;return d-std::round(d);}
    static bool near(Point a,Point b){
        const Vec3 v=a.pos-b.pos;
        return a.checkpoint==b.checkpoint&&std::fabs(delta(a.progress,b.progress))<.03f&&
               dot(v,v)<3500.f*3500.f&&std::fabs(v.y)<1600.f;
    }
public:
    bool enabled()const{return enabled_&&!finished_;}
    unsigned size()const{return live_.count;}
    float lead(unsigned i)const{return live_.zone[i].lead;}
    void begin(const char* root,const char* key,bool enabled){
        *this=ShadowRoutes{};
        if(!enabled||!key||!*key||std::strlen(key)>=sizeof live_.key)return;
        enabled_=true;file_=std::string(root)+"/shadow-routes.dat";
        std::strcpy(live_.key,key);
        std::vector<Course> all;load(all);
        for(const auto& c:all)if(!std::strcmp(c.key,key)){live_=c;break;}
        next_=live_;
    }
    void interrupt(){
        length_=cursor_=cleanFrames_=heavyFrames_=0;distance_=0;matched_=-1;
    }
    // A crossing commits only to RAM. Backtracking over the line cannot
    // make the same lap train a zone more than once.
    bool step(Point p,unsigned lap,bool clean,bool courseBusy,bool slow){
        if(!enabled()||!valid(p)||!lap){interrupt();return false;}
        if(lap>lap_){live_=next_;lap_=lap;fired_=0;matched_=-1;}
        if(lap<lap_){interrupt();return false;}
        Point prev=p;
        if(length_){
            prev=behind(0).point;
            float dist=length(p.pos-prev.pos),dp=delta(p.progress,prev.progress);
            if(dist>2200||dp<-.003f||dp>.06f){interrupt();prev=p;}
            else distance_+=dist;
        }
        path_[cursor_]={p,distance_};cursor_=(cursor_+1)%path_.size();
        length_=std::min<unsigned>(path_.size(),length_+1);
        cleanFrames_=clean?std::min(cleanFrames_+1,32u):0;
        heavyFrames_=clean&&courseBusy?std::min(heavyFrames_+1,32u):0;
        bool trigger=false;
        for(unsigned i=0;i<live_.count;++i){
            const auto& z=live_.zone[i];
            if(fired_&(1u<<i))continue;
            const auto crossed=[&](Point mark){
                return near(p,mark)&&delta(p.progress,mark.progress)>=0&&
                    (delta(prev.progress,mark.progress)<=0||prev.checkpoint!=p.checkpoint||length_==1);
            };
            if(!crossed(z.start)&&!crossed(z.peak))continue;
            fired_|=1u<<i;matched_=int(i);matchedAt_=distance_;trigger=true;
        }
        if(matched_>=0){
            const auto& z=live_.zone[matched_];
            const float travelled=distance_-matchedAt_;
            if(travelled>z.lead+2500.f)matched_=-1;
            else if(heavyFrames_>=3&&cleanFrames_>=6&&slow&&z.lead<6800&&
                    next_.zone[matched_].lead==z.lead&&near(p,z.peak)){
                auto earlier=behind(travelled+900.f);
                float extra=matchedAt_-earlier.distance;
                if(extra>=450&&z.lead+extra<=8000){
                    auto& out=next_.zone[matched_];
                    out.start=earlier.point;out.lead+=extra;dirty_=true;
                }
            }
        }
        return trigger;
    }
    // Called only on a *live* dynamic -> static performance decision.
    void record(){
        if(!enabled()||matched_>=0||cleanFrames_<6||heavyFrames_<3||length_<2||next_.count==Limit)return;
        const Point peak=behind(0).point;
        for(unsigned i=0;i<next_.count;++i)if(near(peak,next_.zone[i].peak))return;
        auto start=behind(3600.f);
        if(distance_-start.distance<300)return;
        next_.zone[next_.count++]={start.point,peak,distance_-start.distance};dirty_=true;
    }
    bool finish(){
        if(!enabled())return true;
        finished_=true;
        if(!dirty_)return true;
        std::vector<Course> all;
        const bool good=read(file_,all);
        if(!good&&!read(file_+".bak",all))all.clear();
        auto it=std::find_if(all.begin(),all.end(),[&](auto& c){return !std::strcmp(c.key,next_.key);});
        if(it!=all.end())*it=next_;
        else if(all.size()<512)all.push_back(next_);else return false;
        const auto tmp=file_+".tmp",bak=file_+".bak";
        Header h{Magic,uint32_t(all.size()),checksum(all)};
        auto* f=std::fopen(tmp.c_str(),"wb");if(!f)return false;
        bool ok=std::fwrite(&h,sizeof h,1,f)==1&&std::fwrite(all.data(),sizeof(Course),all.size(),f)==all.size();
        if(std::fclose(f)||!ok){std::remove(tmp.c_str());return false;}
        if(good){
            std::remove(bak.c_str());
            if(std::rename(file_.c_str(),bak.c_str()))return false;
        }else std::remove(file_.c_str());
        if(!std::rename(tmp.c_str(),file_.c_str()))return true;
        if(good)std::rename(bak.c_str(),file_.c_str());
        return false;
    }
};
}
