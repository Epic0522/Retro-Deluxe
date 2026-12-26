#pragma once

namespace mkw {
// Charge is presentation and race policy only. Nothing here drives a hop,
// changes steering, or writes an automatic kart's physical drift state.
struct CpuPacedDrift {
    static constexpr unsigned StraightGrace=8,BlueTicks=24,OrangeTicks=108,PurpleTicks=216;
    unsigned tier(unsigned maximum)const{
        return !direction?0u:charge>=PurpleTicks&&maximum>=4?4u:
            charge>=OrangeTicks&&maximum>=3?3u:charge>=BlueTicks?2u:1u;
    }
    int direction=0;
    unsigned charge=0,straight=0;
    bool attempted=false;

    template<class Chance>
    unsigned step(int turn,bool starts,bool grounded,bool end,unsigned maximum,unsigned driftChance,
            unsigned turboChance,Chance chance){
        if(end||(turn&&direction&&direction!=turn)){
            const unsigned boost=release(grounded,maximum,turboChance,chance);
            *this={};
            return boost;
        }
        if(!turn){
            if(++straight<StraightGrace)return 0;
            const unsigned boost=release(grounded,maximum,turboChance,chance);
            *this={};
            return boost;
        }
        straight=0;
        if(!attempted&&starts&&grounded){
            attempted=true;
            direction=chance(driftChance)?turn:0;
        }
        if(direction&&grounded&&charge<PurpleTicks)++charge;
        return 0;
    }
private:
    template<class Chance>
    unsigned release(bool grounded,unsigned maximum,unsigned probability,Chance chance)const{
        const unsigned charged=tier(maximum);
        return grounded&&charged>=2&&chance(probability)?charged:0u;
    }
};
}
