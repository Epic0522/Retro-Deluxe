#include <mkw/race_grid.hpp>
#include <mkw/coin_battle_runtime.hpp>
#include <game/field/ObjectDrivableDirector.hh>
#include <game/field/obj/ObjectClockHand.hh>
#include <game/system/RaceManager.hh>
#include <game/system/RaceConfig.hh>
#include <egg/core/ExpHeap.hh>
#include <egg/core/SceneManager.hh>
#include <host/SceneCreatorDynamic.hh>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace mkw {
unsigned CoinBattleRuntime::targetCount()const{return 0;}
bool CoinBattleRuntime::targetPosition(unsigned,Vec3&)const{return false;}
void CoinBattleRuntime::failedRegistration(unsigned)const{}
}
using namespace Kinoko;
static mkw::RaceGrid grid;
static void configure(System::RaceConfig* config,void*) {
    auto& scenario=config->raceScenario();
    scenario.course=static_cast<Course>(4);
    scenario.courseArchive="Race/Course/rd_dx_81_0.szs";
    scenario.engineClass=2;
    scenario.gameMode=System::RaceConfig::Scenario::GameMode::Versus;
    grid.configure(*config,0,1);
}
int main() {
    auto* memory=std::malloc(MEMORY_SPACE_SIZE);
    auto* heap=EGG::ExpHeap::create(memory,MEMORY_SPACE_SIZE,DEFAULT_OPT);
    heap->becomeCurrentHeap();
    EGG::SceneManager::SetRootHeap(heap);
    System::RaceConfig::RegisterInitCallback(configure,nullptr);
    Host::SceneCreatorDynamic creator;
    EGG::SceneManager scenes(&creator);
    scenes.changeScene(0);
    assert(grid.reset());
    std::vector<Field::ObjectClockHand*> hands;
    for(auto* object:Field::ObjectDrivableDirector::Instance()->objects())
        if(object->mapObj()->setting(7)==0x4348)
            hands.push_back(static_cast<Field::ObjectClockHand*>(object));
    assert(hands.size()==3);
    unsigned checks=0;
    for(unsigned frame=0;frame<2700;++frame) {
        grid.beforeStep();scenes.calc();grid.afterStep();
        const auto tick=System::RaceManager::Instance()->timer();
        if(!tick||tick%100)continue;
        for(auto* hand:hands) {
            hand->calc();hand->calcModel();
            const auto scale=hand->scale();
            auto position=hand->transform().ps_multVector({0,7.8343f*scale.y,350.f*scale.z});
            position.y+=20;
            Field::CollisionInfo info;info.reset();Field::KCLTypeMask mask=0;
            const bool hit=hand->checkSphereFullPush(40,position,EGG::Vector3f::inf,
                    KCL_TYPE_FLOOR,&info,&mask,0);
            if(!hit||info.floorObject!=hand) {
                std::fprintf(stderr,"clock contact failed tick=%u index=%u floor=%f mask=%x\n",
                        tick,hand->mapObj()->setting(0),info.floorDist,mask);
                return 1;
            }
            const auto radial=position-hand->pos();
            const float delta=-F_TAU/float(hand->mapObj()->setting(0));
            const EGG::Vector3f expected{radial.x-std::cos(delta)*radial.x+std::sin(delta)*radial.z,
                0,radial.z-std::sin(delta)*radial.x-std::cos(delta)*radial.z};
            assert((info.roadVelocity-expected).length()<.01f);
            assert(info.roadVelocity.length()>1);
            ++checks;
        }
    }
    assert(checks>=60);
    std::printf("PASS three clock hands, %u moving floor contacts and exact per-tick carrying velocity\n",checks);
}
