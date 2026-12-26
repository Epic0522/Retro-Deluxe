#pragma once

#include <mkw/loading_screen.hpp>
#include <mkw/loading_preview_pixels.hpp>
#include <mkw/rd_detailed_loading.hpp>
#include <mkw/gamecube_names.hpp>

namespace mkw::detailed_loading {
struct ReviewArt {
    static constexpr unsigned BorderFrames=40;
    struct Strip {int x,y;unsigned w,h;};
    static constexpr Strip Strips[]={{0,0,296,8},{0,28,296,8},{0,8,18,20},{278,8,18,20}};
    Bitmap header,footer,button[2],overlay[2],edge[2][BorderFrames][4],ring[2];
};
struct Cup {
    Bitmap emblem,outline;
    Bitmap member[4][2];
};
inline bool readReviewArt(std::span<const Byte> in,ReviewArt& art){
    if(in.size()<4||std::memcmp(in.data(),"RDLU",4))return false;
    in=in.subspan(4);
    for(auto* band:{&art.header,&art.footer})
        if(!takeBitmap(in,*band)||band->w!=320||band->h!=54)return false;
    for(auto& button:art.button)
        if(!takeBitmap(in,button)||button.w!=CourseChoiceWidth||button.h!=CourseChoiceHeight)return false;
    for(auto& layer:art.overlay)
        if(!takeBitmap(in,layer)||layer.w!=CourseChoiceWidth||layer.h!=CourseChoiceHeight)return false;
    for(auto& state:art.edge)for(auto& frame:state)for(unsigned i=0;i<std::size(frame);++i){
        const auto& rect=ReviewArt::Strips[i];
        if(!takeBitmap(in,frame[i])||frame[i].w!=rect.w||frame[i].h!=rect.h)return false;
    }
    for(auto& ring:art.ring)if(!takeBitmap(in,ring))return false;
    return in.empty();
}
inline bool readCup(std::span<const Byte> in,Cup& cup){
    if(in.size()<4)return false;
    const bool badgeOutline=!std::memcmp(in.data(),"RRU4",4);
    if(!badgeOutline&&std::memcmp(in.data(),"RRU3",4))return false;
    in=in.subspan(4);
    if(!takeBitmap(in,cup.emblem))return false;
    cup.outline={};
    if(badgeOutline&&(!takeBitmap(in,cup.outline)||cup.outline.w!=64||cup.outline.h!=64||
                     cup.emblem.w>cup.outline.w||cup.emblem.h>cup.outline.h))return false;
    for(auto& member:cup.member)for(auto& state:member)
        if(!takeBitmap(in,state)||state.w!=CourseChoiceWidth||state.h!=CourseChoiceHeight)return false;
    return in.empty();
}
inline unsigned prefixVariant(const DetailedRaceInfo& info,std::span<const char* const> names){
    bool cube=false,systems=false,arcade=false;
    for(const char* name:names){
        const auto standard=platformDisplayName(name,1,false,false);
        if(info.gameCubePrefix!=1&&!cube)cube=platformDisplayName(name,info.gameCubePrefix,false,false)!=standard;
        if(info.switchPrefixNS&&!systems)systems=platformDisplayName(name,1,true,false)!=standard;
        if(info.arcadePrefixARC&&!arcade)arcade=platformDisplayName(name,1,false,true)!=standard;
    }
    return (cube?info.gameCubePrefix:1)+(systems?3:0)+(arcade?6:0);
}
inline bool readPrefix(std::span<const Byte> in,Bitmap& title,Cup& cup){
    if(in.size()<4||std::memcmp(in.data(),"RRP1",4))return false;
    in=in.subspan(4);
    Bitmap name;
    auto labels=cup;
    if(!takeBitmap(in,name)||name.h>15||name.w>239)return false;
    for(auto& member:labels.member)for(auto& state:member)
        if(!takeBitmap(in,state)||state.w!=CourseChoiceWidth||state.h!=CourseChoiceHeight)return false;
    if(!in.empty())return false;
    title=name;
    cup=labels;
    return true;
}
inline constexpr unsigned MenuTitleHeight=20;
inline bool readLabels(std::span<const Byte> in,const DetailedRaceInfo& info,Bitmap (&labels)[2]){
    if(in.size()<4||std::memcmp(in.data(),"RDLH",4))return false;
    in=in.subspan(4);
    while(!in.empty()){
        const unsigned n=in[0];
        in=in.subspan(1);
        if(!n||n>in.size())return false;
        const auto key=in.first(n);
        in=in.subspan(n);
        Bitmap label;
        if(!takeBitmap(in,label)||label.h!=MenuTitleHeight||label.w>296)return false;
        const char* names[]={info.mode,info.engine};
        for(unsigned i=0;i<2;++i)
            if(n==std::strlen(names[i])&&!std::memcmp(key.data(),names[i],n))labels[i]=label;
    }
    return labels[0].rgba&&(!info.engine[0]||labels[1].rgba);
}
inline void fittedText(Surface surface,const Bitmap& art,int x,int cy,unsigned maxWidth){
    const unsigned width=std::min(art.w,maxWidth);
    const unsigned height=std::max(1u,art.h*width/art.w);
    const int y=cy-int(height)/2;
    for(unsigned outY=0;outY<height;++outY)for(unsigned outX=0;outX<width;++outX){
        const auto* p=art.rgba+4*((outY*art.h/height)*art.w+outX*art.w/width);
        if(p[3])surface.blend(x+outX,y+outY,p[0],p[1],p[2],p[3]);
    }
}
inline void paintCupRing(Surface surface,const Bitmap& ring,int left,int top,unsigned elapsed){
    const float angle=(elapsed%CupHighlightTurnMs)*(6.283185307f/CupHighlightTurnMs);
    const float c=std::cos(angle),s=std::sin(angle);
    const float cx=(ring.w-1)*.5f,cy=(ring.h-1)*.5f;
    for(unsigned y=0;y<ring.h;++y)for(unsigned x=0;x<ring.w;++x){
        const float u=c*(x-cx)+s*(y-cy)+cx,v=-s*(x-cx)+c*(y-cy)+cy;
        const int sx=int(std::floor(u)),sy=int(std::floor(v));
        if(sx<0||sx+1>=int(ring.w)||sy<0||sy+1>=int(ring.h))continue;
        const float fx=u-sx,fy=v-sy;
        const float weights[]={(1-fx)*(1-fy),fx*(1-fy),(1-fx)*fy,fx*fy};
        float alpha=0,channels[3]{};
        for(unsigned tap=0;tap<4;++tap){
            const auto* p=ring.rgba+4*((sy+tap/2)*ring.w+sx+tap%2);
            const float a=p[3]*weights[tap];
            alpha+=a;
            for(unsigned k=0;k<3;++k)channels[k]+=p[k]*a;
        }
        if(alpha>=.5f)surface.blend(left+x,top+y,unsigned(channels[0]/alpha+.5f),
            unsigned(channels[1]/alpha+.5f),unsigned(channels[2]/alpha+.5f),unsigned(alpha+.5f));
    }
}

inline void paintShieldOutline(Surface surface,const Bitmap& outline,const Bitmap& roundRing,
                               int left,int top,unsigned elapsed){
    // Project the round ring's rotating highlight onto the stationary shield.
    const float angle=(elapsed%CupHighlightTurnMs)*(6.283185307f/CupHighlightTurnMs);
    const float c=std::cos(angle),s=std::sin(angle);
    const float cx=(roundRing.w-1)*.5f,cy=(roundRing.h-1)*.5f;
    const float radius=std::min(roundRing.w,roundRing.h)*(26.5f/64.f);
    const float center=(outline.w-1)*.5f;
    for(int y=0;y<int(outline.h);++y)for(int x=0;x<int(outline.w);++x){
        const auto* p=outline.rgba+4*(y*outline.w+x);
        if(!p[3])continue;
        const float dx=x-center,dy=y-center,scale=radius/std::sqrt(dx*dx+dy*dy);
        const unsigned u=unsigned(cx+(c*dx+s*dy)*scale+.5f);
        const unsigned v=unsigned(cy+(-s*dx+c*dy)*scale+.5f);
        const unsigned brightness=roundRing.rgba[4*(v*roundRing.w+u)];
        const auto shade=[brightness](unsigned channel){return std::min(255u,channel*brightness/227);};
        surface.blend(left+x,top+y,shade(p[0]),shade(p[1]),shade(p[2]),p[3]);
    }
}

inline void paintReviewTop(Surface surface,const Card& card,const Subtitle& clip,const ReviewArt& art,
                           const Cup& cup,const DetailedRaceInfo& info,unsigned platform,unsigned elapsed){
    const unsigned tick=elapsed*60/1000;
    stripedBackground(surface,card,tick);
    const int centerX=info.arena?200:LogoCenterX;
    paintSubtitle(surface,card,clip,platform,elapsed,centerX,info.arena?-24:0);
    const auto& ring=cup.outline.rgba?cup.outline:art.ring[info.arena];
    const int badgeX=centerX-int(ring.w)/2;
    const int badgeY=info.arena?69:107;
    if(cup.outline.rgba)paintShieldOutline(surface,ring,art.ring[false],badgeX,badgeY,elapsed);
    else paintCupRing(surface,ring,badgeX,badgeY,elapsed);
    surface.image(cup.emblem,badgeX+(int(ring.w)-int(cup.emblem.w))/2,badgeY+(int(ring.h)-int(cup.emblem.h))/2);
    const unsigned nameWidth=std::min(208u,card.cup.w);
    fittedText(surface,card.cup,centerX-int(nameWidth)/2,info.arena?211:185,nameWidth);
    if(!info.arena)paintMap(surface,card,elapsed,info.mirror);
}
inline void paintPreview(Surface surface,const loading_preview::Pose& film,int rowY,unsigned row,bool selected){
    using namespace loading_preview;
    constexpr int movieLeft=160-int(Width),movieTop=5;
    const unsigned xInset=selected?0:7,yInset=selected?0:1;
    for(unsigned x=xInset;x<Width*2-xInset;++x)for(unsigned y=yInset;y<RowHeight*2-yInset;++y){
        const unsigned at=2*((row*RowPitch+y/2)*Width+x/2);
        const unsigned first=word(film.first+at);
        const unsigned second=word(film.second+at);
        auto* out=surface.at(movieLeft+x,rowY+movieTop+y);
        const auto resolve=[&](unsigned shift,unsigned mask){
            const unsigned a=(first>>shift)&mask,b=(second>>shift)&mask;
            const unsigned mixed=(a*(256-film.weight)+b*film.weight)*255;
            return Byte((mixed+128*mask)/(256*mask));
        };
        out[0]=resolve(0,31);out[1]=resolve(5,63);out[2]=resolve(11,31);
    }
}
inline void paintReviewChoices(Surface surface,const Card& card,const ReviewArt& art,const Cup& cup,
                               const DetailedRaceInfo& info,unsigned elapsed,const Byte* film){
    const unsigned tick=elapsed*60/1000;
    stripedBackground(surface,card,tick);
    const unsigned loop=(tick%199)%ReviewArt::BorderFrames;
    const auto movie=loading_preview::poseAt(film,elapsed);
    for(unsigned i=0;i<4;++i){
        const int x=CourseChoiceX,y=int(courseChoicePlacement(4,i).y);
        const bool selected=i==info.slot;
        surface.image(art.button[selected],x,y);
        for(unsigned side=0;side<std::size(ReviewArt::Strips);++side){
            const auto& rect=ReviewArt::Strips[side];
            surface.image(art.edge[selected][loop][side],x+rect.x,y+rect.y);
        }
        surface.image(art.overlay[selected],x,y);
        if(movie.first)paintPreview(surface,movie,y,i,selected);
        surface.image(cup.member[i][selected],x,y);
    }
}
inline constexpr unsigned ChromeScanouts=10;

inline void paintReviewChrome(Surface surface,const ReviewArt& art,const Bitmap (&labels)[2],unsigned hidden){
    // Menu chrome moves its full LCD extent plus one pixel clear of the screen.
    const int slide=(55*hidden+127)/255;
    surface.image(art.header,0,-slide);
    surface.image(art.footer,0,186+slide);
    // The native MenuObiTitleText box starts at (12,6) on the lower LCD.
    // Reuse its offset from the white band's leading edge on the footer.
    surface.image(labels[0],12,6-slide);
    surface.image(labels[1],12,203+6+slide);
}
}
