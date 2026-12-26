#include <mkw/race_items.hpp>
#include <mkw/rd_platform_runtime.hpp>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>

using namespace mkw;

constexpr unsigned bit(ItemKind item){return 1u<<unsigned(item);}
constexpr unsigned Triple=bit(ItemKind::TripleMushroom), Lightning=bit(ItemKind::Lightning),
                   Bullet=bit(ItemKind::Bullet);

struct Fixture {
    explicit Fixture(const char* path){
        std::ifstream original(path,std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(original),{});
        assert(!bytes.empty());
        for(unsigned i=0;i<cars.size();++i)cars[i].position={2000.f*float(i),300,0};
    }
    void step(){
        game->beforeStep(cars.data(),nullptr,cars.size(),true);
        game->afterStep(cars.data(),cars.size());
    }
    void reset(unsigned mask,unsigned player,unsigned rank,unsigned ticks=1,uint32_t seed=1,unsigned mode=ItemSwitchMode){
        assert(game->loadOdds(bytes.data(),bytes.size(),mode,false,false,mask));
        game->reset({},cars.size(),seed);
        for(unsigned i=0;i<cars.size();++i)cars[i].progress=float(cars.size()-i);
        std::swap(cars[player].progress,cars[rank-1].progress);
        while(ticks--)step();
        assert(game->rank(player)==rank);
    }
    unsigned roll(unsigned player,unsigned options){
        if(!game->startRoulette(player)){
            assert(!options);
            return 0;
        }
        const auto choice=game->rouletteChoice(player);
        const unsigned prize=bit(choice);
        assert(options&prize);
        unsigned frames=0;
        while(game->hud(player).roulette){
            assert(++frames<300&&options&bit(game->hud(player).rouletteIcon));
            step();
        }
        assert(game->hud(player).item==choice);
        return prize;
    }
    std::vector<char> bytes;
    std::unique_ptr<RaceItems> game=std::make_unique<RaceItems>();
    std::array<ItemRacer,RaceItems::MaxRacers> cars{};
};

static void normalTrace(Fixture& fixture){
    uint64_t trace=0xcbf29ce484222325ull;
    for(unsigned mode:{0u,1u,2u,FeverItemMode})
        for(unsigned player:{0u,1u})for(unsigned rank=1;rank<=12;++rank){
            fixture.reset(0,player,rank,1800,711u*rank+player,mode);
            fixture.game->startRoulette(player);
            for(unsigned tick=0;tick<260;++tick){
                fixture.step();
                const auto& h=fixture.game->hud(player);
                trace^=unsigned(h.item)|(unsigned(h.rouletteIcon)<<8)|(unsigned(h.roulette)<<16);
                trace*=1099511628211ull;
            }
        }
    std::printf("%016llx\n",static_cast<unsigned long long>(trace));
}

int main(int argc,char** argv){
    assert(argc==2||argc==3);
    Fixture fixture(argv[1]);
    ActivePlatformFeatures=1u<<unsigned(PlatformFeature::Feather);
    if(argc==3){normalTrace(fixture);return 0;}
    unsigned singles=0,mixes=0;
    for(unsigned kind=0;kind<SwitchItemCount;++kind)
        for(unsigned player:{0u,1u})for(unsigned rank=1;rank<=12;++rank){
            fixture.reset(1u<<kind,player,rank);
            assert(fixture.roll(player,1u<<kind)==(1u<<kind));
            ++singles;
        }
    ItemOdds original;
    assert(original.load(fixture.bytes.data(),fixture.bytes.size(),2,3));
    for(unsigned mask:{Triple|Lightning, Triple|Lightning|Bullet, Lightning|Bullet}){
        for(unsigned player:{0u,1u})for(unsigned rank=1;rank<=12;++rank)
            for(unsigned ticks:{1u,1800u}){
                fixture.reset(mask,player,rank,ticks);
                const auto& stock=original.weights(player!=0,rank);
                unsigned allowed=mask&Triple;
                if(stock[unsigned(ItemKind::Lightning)]&&ticks==1800)allowed|=mask&Lightning;
                if(stock[unsigned(ItemKind::Bullet)])allowed|=mask&Bullet;
                fixture.roll(player,allowed);
                ++mixes;
            }
    }
    for(unsigned player:{0u,1u}){
        unsigned drawn=0;
        uint32_t seed=7;
        for(unsigned sample=0;sample<64;++sample){
            seed=1664525u*seed+1013904223u;
            fixture.reset(Triple|Lightning|Bullet,player,12,1800,seed);
            drawn|=fixture.roll(player,Triple|Lightning|Bullet);
        }
        assert(drawn==(Triple|Lightning|Bullet));
    }

    // Once the only legal items are exhausted, a first-place racer still
    // cannot gain access to Lightning/Bullet through a fallback.
    fixture.reset(Triple|Lightning|Bullet,0,1,1800);
    for(unsigned i=1;i<=4;++i)assert(fixture.game->give(i,ItemKind::TripleMushroom));
    assert(!fixture.game->startRoulette(0));
    fixture.reset(Triple|Lightning|Bullet,0,1,1800);
    assert(fixture.game->startRoulette(0));
    const auto lockedPrize=fixture.game->rouletteChoice(0);
    std::swap(fixture.cars[0].progress,fixture.cars[11].progress);
    while(fixture.game->hud(0).roulette){
        assert(fixture.game->hud(0).rouletteIcon==ItemKind::TripleMushroom);
        fixture.step();
    }
    assert(fixture.game->rank(0)==12&&lockedPrize==fixture.game->hud(0).item);

    const auto tripleRed=bit(ItemKind::TripleRedShell);
    fixture.reset(tripleRed|Lightning,1,3);
    assert(fixture.roll(1,tripleRed)==tripleRed);
    fixture.reset(0,0,1);
    assert(!fixture.game->startRoulette(0));
    ActivePlatformFeatures=0;
    fixture.reset(bit(ItemKind::Feather),0,1);
    assert(!fixture.game->startRoulette(0));
    std::printf("PASS %u single-item rank/role draws, %u mixed ranked rows, rear distribution for both roles, capacity, latched icons and rank change, disabled Feather and all-off\n",singles,mixes);
}
