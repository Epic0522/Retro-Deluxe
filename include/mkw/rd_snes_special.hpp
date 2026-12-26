#pragma once
#include <cstdint>

namespace mkw {
// Inclusive spans inside the original 64px TPL outlines. Preserve the
// artwork by position, since the flower leaves and star share green
// palette entries with the background. Split rows keep the gaps clear.
inline bool snesEmblemPixel(unsigned cup,int x,int y){
    struct Span {int top,bottom,left,right;};
    constexpr Span mushrooms[]={{16,17,26,37},{18,19,22,42},{20,21,20,44},{22,25,18,46},
        {26,37,16,48},{38,40,18,46},{41,44,20,44},{45,46,22,42},{47,48,24,40}};
    constexpr Span flowers[]={{16,17,24,40},{18,19,20,44},{20,21,18,46},{22,27,16,48},
        {28,29,18,46},{30,31,20,44},{32,33,22,42},{34,35,18,21},{34,35,28,35},
        {34,35,43,46},{36,37,16,25},{36,37,28,35},{36,37,38,48},{38,42,16,48},
        {43,44,18,46},{45,46,20,44},{47,48,24,40}};
    constexpr Span bananas[]={{16,17,32,34},{18,19,30,36},{20,24,28,38},{25,31,25,41},
        {32,33,21,43},{34,35,16,47},{36,38,14,50},{39,40,16,47},{41,42,18,45},
        {43,45,21,34},{46,47,23,31},{48,49,25,29}};
    constexpr Span stars[]={{15,16,30,33},{17,20,28,35},{21,22,26,37},{23,25,17,47},
        {26,27,19,45},{28,29,21,43},{30,33,23,41},{34,37,21,43},{38,39,19,45},
        {40,41,19,29},{40,41,34,45},{42,43,17,25},{42,43,38,47},{44,45,17,22},{44,45,42,47}};
    auto inside=[&](const auto& spans){
        for(auto r:spans)if(y>=r.top&&y<=r.bottom&&x>=r.left&&x<=r.right)return true;
        return false;
    };
    switch(cup){
    case 0:return inside(mushrooms);
    case 1:return inside(flowers);
    case 2:return inside(bananas);
    case 3:return inside(stars);
    default:return false;
    }
}

// Apply one shared four-band green field inside the original silver rim.
// One logical pixel spans two texels in the 64x64 RGBA8 PICA texture.
inline void drawSnesCup(std::uint32_t* pixels,unsigned cup){
    if(cup>4)return;
    constexpr const char* glyph[]={
        ".#####.","##...##","##.....","###....",".#####.",
        "....###",".....##","##...##",".#####."
    };
    auto bit=[&](int x,int y){return x>=0&&x<7&&y>=0&&y<9&&glyph[y][x]=='#';};
    for(int y=11;y<=51;++y)for(int x=11;x<=52;++x){
        const int dx=2*x-63,dy=2*y-62;
        if(dx*dx+dy*dy>41*41||snesEmblemPixel(cup,x,y))continue;
        const int u=x/2-16,v=(y+1)/2-16;
        const int d=(u<0?-u:u)+(v<0?-v:v);
        std::uint32_t color=v<-5?0xe6f894ffu:v<1?0xc6ec65ffu:v<6?0xa2d443ffu:0x79b53affu;
        if(cup==4){
            if(d<=9)color=0x24132affu;
            if(d<=8)color=u+v<0?0xff8853ffu:0x9b173dffu;
            if(d<=7)color=v<0?0xf73a42ffu:0xd6193bffu;
            const int a=u+3,b=v+4;
            if(bit(a,b))color=b==0?0xffffc0ffu:b>=7?0xffb52effu:0xffed58ffu;
            else if(bit(a,b-1)||bit(a-1,b))color=0x5c1624ffu;
        }
        const unsigned local=(x&1)|((y&1)<<1)|((x&2)<<1)|((y&2)<<2)|((x&4)<<2)|((y&4)<<3);
        pixels[((y/8)*8+x/8)*64+local]=color;
    }
}
}
