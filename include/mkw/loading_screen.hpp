#pragma once
#include <cstdint>
namespace mkw {
class Renderer;
// Only instantiate around blocking main-thread work, outside a GPU frame.
// The spinner owns no filesystem or Citro3D state on its timer thread.
void initializeLoadingScreen(Renderer&);
void shutdownLoadingScreen();
// Race loading temporarily owns the lower LCD while its render target is rebuilt.
bool courseLoadingOwnsBottom();
bool courseLoadingHasWheelHandoff();
enum class LoadingWheel {Normal, CourseHandoff};
// Report the opacity of each submitted exit frame. Return once black is visible.
inline constexpr unsigned CourseIntroDelayMs=500;
bool finishCourseLoadingBeforeIntro(void (*onFadeFrame)(std::uint8_t)=nullptr);
// GPU wait screens pass their own start time; normal scene frames never call this.
void drawLoadingWheel(Renderer&,std::uint64_t waitStarted);
struct DetailedRaceInfo {
 const char* content=nullptr;
 const char* preview=nullptr;
 unsigned cup=0,slot=0;
 unsigned gameCubePrefix=1;
 bool switchPrefixNS=false,arcadePrefixARC=false;
 bool mirror=false,arena=false;
 char mode[24]{},engine[12]{};
};
class LoadingScope {
public:
 explicit LoadingScope(LoadingWheel mode=LoadingWheel::Normal);
 explicit LoadingScope(unsigned coursePlatform,const DetailedRaceInfo* info=nullptr);
 ~LoadingScope();
 LoadingScope(const LoadingScope&)=delete;LoadingScope& operator=(const LoadingScope&)=delete;
private:
 LoadingScope(unsigned platform,LoadingWheel mode,const DetailedRaceInfo* info);
 bool owner_=false;
};
}
