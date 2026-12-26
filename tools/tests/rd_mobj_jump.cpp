#include <mkw/race_grid.hpp>
#include <mkw/coin_battle_runtime.hpp>
#include <game/field/ObjectDrivableDirector.hh>
#include <game/field/obj/ObjectKCL.hh>
#include <game/system/RaceConfig.hh>
#include <egg/core/ExpHeap.hh>
#include <egg/core/SceneManager.hh>
#include <host/SceneCreatorDynamic.hh>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>

namespace mkw {
unsigned CoinBattleRuntime::targetCount() const { return 0; }
bool CoinBattleRuntime::targetPosition(unsigned, Vec3&) const { return false; }
void CoinBattleRuntime::failedRegistration(unsigned) const {}
}
using namespace Kinoko;
static mkw::RaceGrid grid;
static void configure(System::RaceConfig* config, void*) {
    auto& scenario = config->raceScenario();
    scenario.course = static_cast<Course>(13);
    scenario.courseArchive = "Race/Course/rd_dx_119_1.szs";
    scenario.engineClass = 2;
    scenario.gameMode = System::RaceConfig::Scenario::GameMode::Versus;
    grid.configure(*config, 0, 1);
}

int main(int argc, char** argv) {
    assert(argc == 2);
    std::ifstream input(argv[1]);
    struct Sample { EGG::Vector3f position, normal; };
    std::vector<Sample> samples;
    Sample sample;
    while (input >> sample.position.x >> sample.position.y >> sample.position.z
            >> sample.normal.x >> sample.normal.y >> sample.normal.z)
        samples.push_back(sample);
    assert(samples.size() >= 32);
    auto* memory = std::malloc(MEMORY_SPACE_SIZE);
    auto* heap = EGG::ExpHeap::create(memory, MEMORY_SPACE_SIZE, DEFAULT_OPT);
    heap->becomeCurrentHeap();
    EGG::SceneManager::SetRootHeap(heap);
    System::RaceConfig::RegisterInitCallback(configure, nullptr);
    Host::SceneCreatorDynamic creator;
    EGG::SceneManager scenes(&creator);
    scenes.changeScene(0);
    assert(grid.reset());
    auto* director = Field::ObjectDrivableDirector::Instance();
    Field::ObjectDrivable* cylinder = nullptr;
    for (auto* object : director->objects()) {
        if (object->id() == Field::ObjectId::MObjJump) {
            assert(!cylinder);
            cylinder = object;
        }
    }
    assert(cylinder);
    assert(cylinder->loadFlags() == 0);
    EGG::Matrix34f placement;
    placement.makeRT(cylinder->mapObj()->rot() * 0.01745329238474369f,
            cylinder->mapObj()->pos());
    unsigned checks = 0;
    for (unsigned frame = 0; frame <= 400; ++frame) {
        grid.beforeStep();
        scenes.calc();
        grid.afterStep();
        if (frame % 100 == 0) {
            for (const auto& point : samples) {
                const auto local = (point.position + point.normal * 20.0f)
                        * cylinder->mapObj()->scale().y;
                const auto position = placement.ps_multVector(local);
                Field::CollisionInfo directInfo;
                directInfo.reset();
                Field::KCLTypeMask directMask = 0;
                assert(cylinder->checkSphereFull(40, position, EGG::Vector3f::inf,
                        KCL_TYPE_FLOOR, &directInfo, &directMask, 0));
                Field::CollisionInfo globalInfo;
                globalInfo.reset();
                Field::KCLTypeMask globalMask = 0;
                if (!director->checkSphereFull(40, position, EGG::Vector3f::inf,
                        KCL_TYPE_FLOOR, &globalInfo, &globalMask, 0)) {
                    const auto center = cylinder->getPosition();
                    std::fprintf(stderr, "Global miss frame=%u local=(%f,%f,%f) world=(%f,%f,%f) center=(%f,%f,%f) radius=%f\n",
                            frame, point.position.x, point.position.y, point.position.z,
                            position.x, position.y, position.z, center.x, center.y,
                            center.z, cylinder->getCollisionRadius());
                    return 1;
                }
                assert(globalInfo.floorObject == cylinder);
                assert(globalMask == directMask);
                assert(globalInfo.floorDist > 0);
                ++checks;
            }
        }
    }
    std::printf("PASS M_obj_jump registered, %u local/global floor contacts across 400 ticks\n", checks);
}
