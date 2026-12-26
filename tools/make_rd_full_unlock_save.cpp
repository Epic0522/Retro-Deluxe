// Create one fresh RD license, retaining only the supplied profile's identity.
#include <mkw/license_save.hpp>
#include <cassert>
#include <cstdio>
#include <filesystem>
using namespace mkw;
int main(int argc,char** argv){
    assert(argc==3);
    const auto source=std::filesystem::absolute(argv[1]);
    const auto output=std::filesystem::absolute(argv[2]);
    assert(source!=output&&!std::filesystem::exists(output));
    std::array<LicenseSave,4> previous;
    assert(loadLicenseSaves(source.c_str(),previous)==LicenseLoad::Loaded);
    assert(previous[0].occupied);
    LicenseSave fresh;
    fresh.occupied=true;
    fresh.name=previous[0].name;
    fresh.miiId=previous[0].miiId;
    fresh.nativeMii=previous[0].nativeMii;
    for(unsigned engine=0;engine<4;++engine)
        for(unsigned cup=0;cup<RaceCupCount;++cup)fresh.cupResult(engine,cup,1,0);
    // Completion bits used by the retail character, vehicle and cup tables.
    for(unsigned bit=0;bit<=52;++bit)
        if(bit!=32&&bit!=33)fresh.unlockFlags[bit/32]|=std::uint32_t(1)<<(bit%32);
    std::filesystem::create_directories(output);
    assert(writeLicenseSave(output.c_str(),0,fresh));
    std::array<LicenseSave,4> loaded;
    assert(loadLicenseSaves(output.c_str(),loaded)==LicenseLoad::Loaded);
    const auto& saved=loaded[0];
    assert(saved.occupied&&saved.name==fresh.name&&saved.nativeMii==fresh.nativeMii);
    for(unsigned slot=1;slot<4;++slot)assert(!loaded[slot].occupied);
    for(auto cup:saved.cups)assert(cup==0x101);
    for(auto time:saved.times)assert(time==0);
    assert(saved.records==fresh.records);
    for(unsigned driver=0;driver<26;++driver)assert(licenseCharacterUnlocked(saved.unlockFlags,driver));
    for(unsigned vehicle=0;vehicle<36;++vehicle)assert(licenseVehicleUnlocked(saved.unlockFlags,vehicle));
    for(unsigned engine=0;engine<4;++engine)
        for(unsigned cup=0;cup<8;++cup)assert(licenseCupUnlocked(saved.unlockFlags,cup,engine));
    assert(saved.availableUnlocks().empty());
    std::puts("PASS fresh RD license,51x4 gold/three-star cups,26 characters,36 vehicles,all cups,zero PB/history,three empty slots,identity retained,production write/reload");
}
