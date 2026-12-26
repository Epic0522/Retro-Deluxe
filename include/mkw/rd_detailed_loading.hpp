#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>

#include <mkw/course_loading.hpp>

namespace mkw::detailed_loading {
using Byte = std::uint8_t;
struct Bitmap {
    unsigned w=0,h=0;
    const Byte* rgba=nullptr;
};
struct Card {
    Bitmap wordmark,cup;
    const Byte* stripe=nullptr;
    unsigned mapW=0,mapH=0,mapPixels=0,pathSamples=0,firstRest=0;
    bool centeredPath=false;
    bool arcReveal=false;
    const Byte* map=nullptr;
    const Byte* path=nullptr;
    const Byte* startLine=nullptr;
};

inline unsigned word(const Byte* data){return unsigned(data[0])|(unsigned(data[1])<<8);}
inline uint32_t dword(const Byte* data){return word(data)|(uint32_t(word(data+2))<<16);}
constexpr unsigned StripeRows=456;
constexpr unsigned MapRevealTicks=102;
constexpr unsigned CupHighlightTurnMs=2400;
constexpr unsigned MapRevealLeadInMs=300;
inline unsigned mapRevealClock(unsigned elapsed){
    const unsigned travel=elapsed>MapRevealLeadInMs?elapsed-MapRevealLeadInMs:0;
    return unsigned(uint64_t(travel)*MapRevealTicks/CupHighlightTurnMs);
}

struct Subtitle {
    std::span<const Byte> index,frames;
    unsigned forward=0,count=0;
};
inline bool takeBitmap(std::span<const Byte>& in,Bitmap& bitmap){
    if(in.size()<4)return false;
    const unsigned w=word(in.data()),h=word(in.data()+2);
    in=in.subspan(4);
    if(!w||!h||w>2048||h>160||in.size()<4*w*h)return false;
    bitmap={w,h,in.data()};
    in=in.subspan(4*w*h);
    return true;
}
inline Bitmap subtitleFrame(const Subtitle& clip,unsigned frame,int& x,int& y){
    if(frame>=clip.count)return {};
    const auto* row=clip.index.data()+8*frame;
    const unsigned start=dword(row),size=dword(row+4);
    if(start>clip.frames.size()||size>clip.frames.size()-start||size<8)return {};
    auto bytes=clip.frames.subspan(start,size);
    x=word(bytes.data());y=word(bytes.data()+2);bytes=bytes.subspan(4);
    Bitmap result;
    if(!takeBitmap(bytes,result)||!bytes.empty()||x+result.w>440||y+result.h>114)return {};
    return result;
}
inline bool readSubtitle(std::span<const Byte> bytes,unsigned platform,Subtitle& clip){
    if(bytes.size()<8||std::memcmp(bytes.data(),"RDS2",4))return false;
    const unsigned forward=word(bytes.data()+4),count=word(bytes.data()+6);
    const unsigned expectedForward=platform<course_loading::PlatformCount?course_loading::Animations[platform].count:1;
    const unsigned expectedCount=expectedForward+(platform<course_loading::PlatformCount?course_loading::Animations[platform].returnCount:0);
    const unsigned indexBytes=8*count;
    if(forward!=expectedForward||count!=expectedCount||bytes.size()<8+indexBytes)return false;
    clip={bytes.subspan(8,indexBytes),bytes.subspan(8+indexBytes),forward,count};
    for(unsigned frame=0;frame<count;++frame){
        int x,y;
        if(!subtitleFrame(clip,frame,x,y).rgba)return false;
    }
    return true;
}
inline bool readArt(std::span<const Byte> in,Card& card){
    if(in.size()<4||std::memcmp(in.data(),"RDL4",4))return false;
    in=in.subspan(4);
    if(!takeBitmap(in,card.wordmark)||in.size()!=StripeRows)return false;
    card.stripe=in.data();
    return true;
}
inline bool readCourse(std::span<const Byte> in,Card& card){
    if(in.size()<4)return false;
    card.arcReveal=!std::memcmp(in.data(),"RDC4",4);
    card.centeredPath=!std::memcmp(in.data(),"RDC3",4);
    if(!card.arcReveal&&!card.centeredPath&&std::memcmp(in.data(),"RDC2",4))return false;
    in=in.subspan(4);
    if(!takeBitmap(in,card.cup)||in.size()<14)return false;
    card.mapW=in[0];card.mapH=in[1];card.mapPixels=word(in.data()+2);card.pathSamples=word(in.data()+4);
    const unsigned sampleBytes=card.arcReveal?7:card.centeredPath?3:4;
    if(!card.mapW||!card.mapH||card.mapW>147||card.mapH>146||
       !card.mapPixels||card.pathSamples>(card.arcReveal?8192u:320u)||
       in.size()!=14+5*card.mapPixels+sampleBytes*card.pathSamples)return false;
    card.startLine=in.data()+6;
    card.path=in.data()+14;
    const auto pointsFit=[&](const Byte* points,unsigned length){
        for(unsigned i=0;i<length;++i)
            if(word(points+4*i)>16*card.mapW||word(points+4*i+2)>16*card.mapH)return false;
        return true;
    };
    if(!pointsFit(card.startLine,2))return false;
    if(card.arcReveal){
        if(card.pathSamples==1)return false;
        unsigned last=0;
        for(unsigned i=0;i<card.pathSamples;++i){
            const auto* point=card.path+sampleBytes*i;
            const unsigned arc=word(point+4);
            if(word(point)>=16*card.mapW||word(point+2)>=16*card.mapH||point[6]>1||
               (i?arc<=last:arc!=0))return false;
            last=arc;
        }
    }else if(card.centeredPath){
        if(card.pathSamples&&card.pathSamples!=MapRevealTicks+1)return false;
        for(unsigned i=0;i<card.pathSamples;++i){
            const auto* point=card.path+sampleBytes*i;
            if(point[0]>=card.mapW||point[1]>=card.mapH||point[2]>44)return false;
        }
    }else if(!pointsFit(card.path,card.pathSamples))return false;
    card.map=card.path+sampleBytes*card.pathSamples;
    card.firstRest=card.mapPixels;
    unsigned last=0;
    for(unsigned i=0;i<card.mapPixels;++i){
        const auto* pixel=card.map+i*5;
        const unsigned arc=word(pixel+3);
        if(pixel[0]>=card.mapW||pixel[1]>=card.mapH||arc<last||(!card.arcReveal&&arc==65535))return false;
        if(arc==65535&&last<65535)card.firstRest=i;
        last=arc;
    }
    return true;
}

struct Surface {
    Byte* bgr;
    unsigned width;
    unsigned scale=1;
    Byte* at(int x,int y)const{return bgr+3*(x*240+239-y);}
    void blend(int x,int y,unsigned r,unsigned g,unsigned b,unsigned a)const{
        if(x<0||y<0||unsigned(x*scale)>=width||y>=240)return;
        for(unsigned sub=0;sub<scale;++sub){
            auto* pixel=at(x*scale+sub,y);
            const unsigned rgb[]={b,g,r};
            for(unsigned ch=0;ch<3;++ch)pixel[ch]=(rgb[ch]*a+pixel[ch]*(255-a)+127)/255;
        }
    }
    void image(const Bitmap& im,int left,int top,unsigned opacity=255)const{
        for(unsigned y=0;y<im.h;++y)for(unsigned x=0;x<im.w;++x){
            const auto* p=im.rgba+4*(y*im.w+x);
            if(p[3])blend(left+x,top+y,p[0],p[1],p[2],(unsigned(p[3])*opacity+127)/255);
        }
    }
};

inline void stripedBackground(Surface surface,const Card& card,unsigned tick){
    // Vertically scroll the original pause stripe at 4 LCD pixels/s.
    std::array<Byte,3*240> column{};
    const unsigned offset=tick*4;
    for(unsigned y=0;y<240;++y){
        constexpr unsigned step=60*240;
        const unsigned source=((y*60+offset)*StripeRows)%(step*StripeRows);
        const unsigned row=source/step;
        const unsigned shade=(card.stripe[row]*(step-source%step)+card.stripe[(row+1)%StripeRows]*(source%step))/step;
        auto* dest=column.data()+3*(239-y);
        constexpr unsigned base=13;
        dest[0]=base+shade*3/4+3;dest[1]=base+shade*3/4+1;dest[2]=base+shade*3/4;
    }
    for(unsigned x=0;x<surface.width;++x)
        std::memcpy(surface.bgr+3*x*240,column.data(),column.size());
}
// Resolve the supersampled artwork at the fixed screen origin. Frame bounds
// merely omit transparent storage. They never determine scale or placement.
inline void image2x(Surface surface,const Bitmap& sprite,int left,int top,int offsetX=0,int offsetY=0){
    const int dx=2/int(surface.scale);
    const int firstX=offsetX/dx,lastX=(offsetX+int(sprite.w)+dx-1)/dx;
    const int firstY=offsetY/2,lastY=(offsetY+int(sprite.h)+1)/2;
    for(int y=firstY;y<lastY;++y)for(int x=firstX;x<lastX;++x){
        unsigned alpha=0,c[3]{};
        for(int sy=0;sy<2;++sy)for(int sx=0;sx<dx;++sx){
            const int ix=x*dx+sx-offsetX,iy=y*2+sy-offsetY;
            if(ix<0||iy<0||ix>=int(sprite.w)||iy>=int(sprite.h))continue;
            const auto* p=sprite.rgba+4*(iy*sprite.w+ix);
            alpha+=p[3];
            for(unsigned k=0;k<3;++k)c[k]+=unsigned(p[k])*p[3];
        }
        if(!alpha)continue;
        const unsigned a=(alpha+dx)/(2*dx);
        auto* pixel=surface.at(left*surface.scale+x,top+y);
        for(unsigned k=0;k<3;++k)
            pixel[k]=Byte(((c[2-k]+alpha/2)/alpha*a+pixel[k]*(255-a)+127)/255);
    }
}
inline constexpr int TopCenterY=120,LogoCenterX=122,MapCenterX=313;
inline void paintSubtitle(Surface surface,const Card& card,const Subtitle& clip,unsigned platform,unsigned ms,
                          int centerX,int offsetY){
    image2x(surface,card.wordmark,centerX-int(card.wordmark.w)/4,47+offsetY);
    const auto pose=course_loading::poseAt(ms,platform);
    int x,y;
    const auto sprite=subtitleFrame(clip,(pose.returning?clip.forward:0)+pose.frame,x,y);
    if(sprite.rgba)image2x(surface,sprite,centerX-112,43+offsetY,x,y);
}
inline void paintStartLine(Surface surface,float ax,float ay,float bx,float by){
    const float dx=bx-ax,dy=by-ay,length=std::hypot(dx,dy);
    if(length<.25f)return;
    constexpr int cell=2,height=2*cell;
    const int columns=2*std::clamp(int(std::lround(length/(2*cell))),2,4);
    const int width=columns*cell;
    const float ux=dx/length,uy=dy/length;
    const float cx=(ax+bx)*.5f,cy=(ay+by)*.5f;
    const int radius=int(std::ceil(std::hypot(width*.5f+1,height*.5f+1)));
    for(int y=int(cy)-radius;y<=int(cy)+radius;++y)for(int x=int(cx)-radius;x<=int(cx)+radius;++x){
        const float s=(x+.5f-cx)*ux+(y+.5f-cy)*uy+width*.5f;
        const float t=-(x+.5f-cx)*uy+(y+.5f-cy)*ux+height*.5f;
        if(s< -1||s>=width+1||t< -1||t>=height+1)continue;
        const bool cellWhite=s>=0&&s<width&&t>=0&&t<height&&((int(s)/cell+int(t)/cell)&1);
        const unsigned shade=cellWhite?255:0;
        surface.blend(x,y,shade,shade,shade,255);
    }
}
inline void paintCenteredDot(Surface surface,const Card& card,int left,int top,unsigned clock,bool mirror){
    const bool closed=!std::memcmp(card.path,card.path+3*(card.pathSamples-1),3);
    const unsigned phase=closed?clock%MapRevealTicks:std::min(clock,MapRevealTicks);
    const auto* point=card.path+3*phase;
    if(!point[2])return;
    const int x=left+(mirror?card.mapW-1-point[0]:point[0]),y=top+point[1];
    const float radius=point[2]/16.f;
    const int extent=int(radius+.5f);
    for(int dy=-extent;dy<=extent;++dy)for(int dx=-extent;dx<=extent;++dx){
        const float distance=std::sqrt(float(dx*dx+dy*dy));
        const auto alpha=unsigned(255*std::clamp(radius+.5f-distance,0.f,1.f));
        if(!alpha)continue;
        const bool glint=dy<0||(!dx&&!dy);
        surface.blend(x+dx,y+dy,255,glint?211:171,glint?65:24,alpha);
    }
}
// Timing from RetroRewind3D 1.0's course reveal. Distances are logical LCD
// pixels so wide mode and the size of each course do not change the pace.
inline constexpr float MapDrawSeconds=1.7f,MapLapSpeed=52.f;
inline float arcRevealDistance(float t,float length){
    if(t>=MapDrawSeconds)return length+MapLapSpeed*(t-MapDrawSeconds);
    const float u=t/MapDrawSeconds;
    return MapLapSpeed*t+(length-MapLapSpeed*MapDrawSeconds)*u*u*(3.f-2.f*u);
}
inline float mapFade(float time,float duration){
    const float u=std::clamp(time/duration,0.f,1.f);
    return u*u*(3.f-2.f*u);
}
inline void paintArcDot(Surface surface,const Card& card,int left,int top,float distance,bool mirror){
    const auto* end=card.path+7*(card.pathSamples-1);
    const float length=word(end+4)/16.f;
    const bool closed=!std::memcmp(card.path,end,4);
    if(!closed&&distance>length)return;
    const float at=(closed?std::fmod(distance,length):distance)*16.f;
    unsigned lo=0,hi=card.pathSamples-1;
    while(hi-lo>1){
        const unsigned mid=(lo+hi)/2;
        if(word(card.path+7*mid+4)<=at)lo=mid;else hi=mid;
    }
    const auto* a=card.path+7*lo;
    const auto* b=card.path+7*hi;
    const float progress=(at-word(a+4))/(word(b+4)-word(a+4));
    const auto interpolate=[&](unsigned offset){
        return (float(word(a+offset))+(float(word(b+offset))-float(word(a+offset)))*progress)/16.f;
    };
    const float px=interpolate(0),x=left+(mirror?card.mapW-px:px),y=top+interpolate(2);
    constexpr float rimRadius=4.1f;
    for(int dy=int(std::floor(y-rimRadius));dy<int(std::ceil(y+rimRadius));++dy)
        for(int dx=int(std::floor(x-rimRadius));dx<int(std::ceil(x+rimRadius));++dx){
            const float d=std::hypot(dx+.5f-x,dy+.5f-y);
            const float rim=std::clamp(4.1f-d,0.f,1.f)*.85f;
            const float gold=std::clamp(3.f-d,0.f,1.f);
            if(rim>0)surface.blend(dx,dy,20,14,0,unsigned(255*rim+.5f));
            if(gold>0)surface.blend(dx,dy,255,206,32,unsigned(255*gold+.5f));
        }
}
inline void paintArcMap(Surface surface,const Card& card,unsigned elapsed,bool mirror,
                        int left,int top){
    if(elapsed<MapRevealLeadInMs)return;
    const float t=(elapsed-MapRevealLeadInMs)*.001f;
    const bool hasPen=card.pathSamples>=2;
    const float length=hasPen?word(card.path+7*(card.pathSamples-1)+4)/16.f:0;
    const float distance=hasPen?arcRevealDistance(t,length):0;
    const float rest=hasPen?mapFade(t-MapDrawSeconds,.5f):mapFade(t,1.f);
    const unsigned phase=unsigned(std::max(0.f,distance)*16.f);
    const auto paintPixel=[&](const Byte* pixel,unsigned a){
        if(a)surface.blend(left+(mirror?card.mapW-1-pixel[0]:pixel[0]),
                           top+pixel[1],225,234,245,a);
    };
    for(unsigned i=0;i<card.firstRest;++i){
        const auto* pixel=card.map+5*i;
        const unsigned arc=word(pixel+3);
        if(arc>phase)break;
        paintPixel(pixel,(pixel[2]*std::min(32u,phase-arc)+16)/32);
    }
    if(rest>0){
        for(unsigned i=card.firstRest;i<card.mapPixels;++i){
            const auto* pixel=card.map+5*i;
            paintPixel(pixel,unsigned(pixel[2]*rest+.5f));
        }
    }
    const auto* flag=card.startLine;
    const auto posX=[&](unsigned q){return left+(mirror?card.mapW-q/16.f:q/16.f);};
    paintStartLine(surface,posX(word(flag)),top+word(flag+2)/16.f,
                   posX(word(flag+4)),top+word(flag+6)/16.f);
    if(hasPen)paintArcDot(surface,card,left,top,distance,mirror);
}
inline void paintMap(Surface surface,const Card& card,unsigned elapsed,bool mirror){
    const int left=MapCenterX-int(card.mapW)/2,top=TopCenterY-int(card.mapH)/2;
    if(card.arcReveal){paintArcMap(surface,card,elapsed,mirror,left,top);return;}
    constexpr unsigned RevealTicks=MapRevealTicks;
    const unsigned clock=mapRevealClock(elapsed);
    const unsigned progress=std::min(clock,RevealTicks)*65534/RevealTicks;
    const auto posX=[&](unsigned quantized){return left+(mirror?card.mapW-quantized/16.f:quantized/16.f);};
    const auto posY=[&](unsigned quantized){return top+quantized/16.f;};
    for(unsigned i=0;i<card.mapPixels;++i){
        const auto* px=card.map+i*5;
        if(word(px+3)>progress)break;
        const int x=left+(mirror?card.mapW-1-px[0]:px[0]),y=top+px[1];
        surface.blend(x,y,225,234,245,px[2]);
    }
    auto* flag=card.startLine;
    paintStartLine(surface,posX(word(flag)),posY(word(flag+2)),posX(word(flag+4)),posY(word(flag+6)));
    if(card.pathSamples<2)return;
    if(card.centeredPath){paintCenteredDot(surface,card,left,top,clock,mirror);return;}
    // The pen follows the KMP route directly. It stays visible through
    // sparse geometry and while the completed minimap is on screen.
    const bool closed=!std::memcmp(card.path,card.path+4*(card.pathSamples-1),4);
    const unsigned phase=closed?clock%RevealTicks:std::min(clock,RevealTicks);
    const unsigned stride=phase*(card.pathSamples-1);
    const unsigned index=stride/RevealTicks,next=std::min(index+1,card.pathSamples-1);
    const unsigned sub=stride%RevealTicks;
    const auto lerp=[&](unsigned channel){
        return (word(card.path+4*index+channel)*(RevealTicks-sub)+word(card.path+4*next+channel)*sub+RevealTicks/2)/RevealTicks;
    };
    const int x=int(std::lround(posX(lerp(0)))),y=int(std::lround(posY(lerp(2))));
    for(int dy=-4;dy<=4;++dy)for(int dx=-4;dx<=4;++dx){
        const int d=dx*dx+dy*dy;
        if(d<=16)surface.blend(x+dx,y+dy,33,51,73,d<=11?220:122);
        if(d<=7)surface.blend(x+dx,y+dy,255,255,255,d<=4?255:205);
    }
}
}
