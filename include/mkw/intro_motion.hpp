#pragma once
#include <mkw/intro_clearance.hpp>
#include <algorithm>
#include <cmath>
namespace mkw {
// Presentation curve for each authored opening shot, after native rails and
// whole-shot clearance. Shots retain their cut positions and frame counts.
class IntroMotionPath {
 std::vector<IntroPathFrame> frames_;
 unsigned changed_=0;
 static IntroPathFrame between(const IntroPathFrame&a,const IntroPathFrame&b,float t){
  if(t<=0)return a;if(t>=1)return b;
  return {lerp(a.eye,b.eye,t),lerp(a.target,b.target,t),a.fov+(b.fov-a.fov)*t,a.shot};
 }
 static bool fits(const IntroPathFrame&a,const IntroPathFrame&b){
  return length(b.eye-a.eye)<=MaxTravel;
 }
 struct Control {
  Vec3 eye,forward;
  float distance,fov;
  Control operator+(const Control& rhs)const{
   return {eye+rhs.eye,forward+rhs.forward,distance+rhs.distance,fov+rhs.fov};
  }
  Control operator-(const Control& rhs)const{
   return {eye-rhs.eye,forward-rhs.forward,distance-rhs.distance,fov-rhs.fov};
  }
  Control operator*(float scale)const{
   return {eye*scale,forward*scale,distance*scale,fov*scale};
  }
  static Control from(const IntroPathFrame& pose){
   const auto view=pose.target-pose.eye;
   return {pose.eye,normalized(view,{0,0,-1}),std::max(.01f,length(view)),pose.fov};
  }
  IntroPathFrame frame(int shot)const{
   return {eye,eye+normalized(forward,{0,0,-1})*distance,fov,shot};
  }
 };

 // Uniform cubic B-spline. Position, velocity and acceleration agree on
 // both sides of every knot, including where the native rail stops.
 template<class T> static T cubic(const T& a,const T& b,const T& c,const T& d,float t){
  const float u=1.f-t,t2=t*t;
  return b+(a-b)*(u*u*u/6.f)+(c-b)*((1.f+3.f*t+3.f*t2-3.f*t2*t)/6.f)+(d-b)*(t2*t/6.f);
 }

 // Use the normal horizon except when a near-vertical look makes its yaw
 // ill-conditioned. Transport an up vector along the aim, then fit the
 // roll relative to it. The view keeps the exact same eye, target and FOV.
 static void stabilizeHorizon(std::vector<IntroPathFrame>& shot){
  const auto front=[](const IntroPathFrame& p){return normalized(p.target-p.eye,{0,0,-1});};
  constexpr Vec3 worldUp{0,1,0};
  Vec3 previousRight=normalized(cross(front(shot.front()),worldUp),{1,0,0});
  bool unstable=false;
  for(const auto& pose:shot){
   const Vec3 horizontal=cross(front(pose),worldUp);
   const auto right=normalized(horizontal,previousRight);
   if(dot(horizontal,horizontal)<.01f||dot(previousRight,right)<.9986f){unstable=true;break;}
   previousRight=right;
  }
  if(!unstable)return;

  std::vector<Vec3> transported;
  std::vector<float> roll;
  transported.reserve(shot.size());
  roll.reserve(shot.size());
  auto last=front(shot.front());
  Vec3 up=cross(normalized(cross(last,worldUp),{1,0,0}),last);
  constexpr float TwoPi=6.283185307179586f;
  for(const auto& pose:shot){
   const auto direction=front(pose);
   // Minimal rotation from the previous look direction into this one.
   up=normalized(up-(last+direction)*(dot(up,direction)/(1.f+dot(last,direction))),up);
   const auto horizontal=cross(direction,worldUp);
   const auto horizonUp=cross(normalized(horizontal),direction);
   float desired=roll.empty()?0.f:roll.back();
   if(dot(horizontal,horizontal)>1e-8f){
    const float angle=std::atan2(dot(cross(up,horizonUp),direction),dot(up,horizonUp));
    desired+=std::remainder(angle-desired,TwoPi);
   }
   transported.push_back(up);
   roll.push_back(desired);
   last=direction;
  }
  const unsigned span=unsigned(shot.size()-1);
  if(!span)return;
  constexpr unsigned RollSpacing=72;
  const unsigned segments=(span+RollSpacing-1)/RollSpacing;
  std::vector<float> knots(segments+3);
  for(unsigned i=0;i<=segments;++i){
   const unsigned tick=i*span/segments;
   const float part=float(i*span%segments)/float(segments);
   knots[i+1]=roll[tick]+(roll[std::min(tick+1,span)]-roll[tick])*part;
  }
  knots.front()=2.f*knots[1]-knots[2];
  knots.back()=2.f*knots[segments+1]-knots[segments];
  for(unsigned i=0;i<=span;++i){
   const unsigned segment=std::min(i*segments/span,segments-1);
   const float t=float(i*segments-segment*span)/float(span);
   const float a=cubic(knots[segment],knots[segment+1],knots[segment+2],knots[segment+3],t);
   shot[i].up=transported[i]*std::cos(a)+cross(front(shot[i]),transported[i])*std::sin(a);
  }
 }

 void smoothShot(unsigned first,unsigned end,IntroClearancePath::Query query,void* context){
  const unsigned span=end-first-1;
  if(!span)return;
  constexpr unsigned knotSpacing[]={18,12,8,5,3,1};
  std::vector<Control> knots;
  std::vector<IntroPathFrame> candidate(span+1),best;
  std::vector<float> originalPenetration;
  if(query)originalPenetration.assign(span+1,-1.f);
  float bestPenalty=0;
  for(unsigned spacing:knotSpacing){
   const unsigned segments=(span+spacing-1)/spacing;
   knots.clear();
   knots.reserve(segments+3);
   knots.push_back({});
   for(unsigned i=0;i<=segments;++i){
    const unsigned tick=i*span/segments;
    const float part=float(i*span%segments)/float(segments);
    const Control from=Control::from(frames_[first+tick]);
    const Control to=Control::from(frames_[first+std::min(tick+1,span)]);
    knots.push_back(from+(to-from)*part);
   }
   // Linear continuation makes the fitted curve hit both authored ends.
   knots.front()=knots[1]+(knots[1]-knots[2]);
   knots.push_back(knots.back()+(knots.back()-knots[segments]));
   candidate.front()=frames_[first];
   candidate.back()=frames_[end-1];
   for(unsigned i=1;i<span;++i){
    const unsigned segment=i*segments/span;
    const float t=float(i*segments%span)/float(span);
    candidate[i]=cubic(knots[segment],knots[segment+1],knots[segment+2],knots[segment+3],t).frame(frames_[first].shot);
   }
   stabilizeHorizon(candidate);
   float penalty=0;
   for(unsigned i=0;query&&i<=span;++i){
    const float depth=length(IntroClearancePath::correction(candidate[i],{},query,context));
    if(depth<=.1f)continue;
    float& original=originalPenetration[i];
    if(original<0.f)
     original=length(IntroClearancePath::correction(frames_[first+i],{},query,context));
    const float excess=std::max(0.f,depth-original-.1f);
    penalty+=excess*excess;
   }
   // Tight scenery can require closer control points. Even the narrowest
   // fit is a cubic, and the choice is made once, across the whole shot.
   if(penalty==0.f){
    std::copy(candidate.begin(),candidate.end(),frames_.begin()+first);
    return;
   }
   if(best.empty()||penalty<bestPenalty){best=candidate;bestPenalty=penalty;}
  }
  std::copy(best.begin(),best.end(),frames_.begin()+first);
 }
public:
 static constexpr float MaxTravel=120.f,MaxAngle=1.f,MaxFov=.25f; // per 60 Hz tick
 void clear(){frames_.clear();changed_=0;}
 void build(const std::vector<IntroPathFrame>& input,IntroClearancePath::Query query=nullptr,void* context=nullptr){
  auto source=input;changed_=0;
  const auto valid=[](const IntroPathFrame& p){return std::isfinite(p.eye.x)&&std::isfinite(p.eye.y)&&std::isfinite(p.eye.z)&&
   std::isfinite(p.target.x)&&std::isfinite(p.target.y)&&std::isfinite(p.target.z)&&std::isfinite(p.fov)&&length(p.target-p.eye)>.01f;};
  for(unsigned i=0;i<source.size();++i)if(!valid(source[i])){
   const int shot=source[i].shot;
   if(i)source[i]=source[i-1];
   else {auto it=std::find_if(source.begin(),source.end(),valid);
    source[i]=it!=source.end()?*it:IntroPathFrame{{0,1000,0},{0,1000,1},60,shot};}
   source[i].shot=shot;++changed_;
  }
  frames_=source;
  for(unsigned first=0;first<source.size();){
   unsigned end=first+1;while(end<source.size()&&source[end].shot==source[first].shot)++end;
   double cursor=first;
   for(unsigned i=first+1;i<end;++i){
    const auto previous=frames_[i-1];
    const auto sample=[&](double at){const unsigned k=unsigned(at);
     return between(source[k],source[std::min(k+1,end-1)],float(at-k));};
    const double desired=std::min(cursor+1.0,double(end-1));
    double next=desired;
    if(!fits(previous,sample(next))){
     double low=cursor,high=desired;
     for(unsigned iteration=0;iteration<28;++iteration){const double middle=(low+high)*.5;
      if(fits(previous,sample(middle)))low=middle;else high=middle;}
     next=low;
    }
    auto pose=sample(next);cursor=next;bool limited=next<double(i)-1e-6;
    const auto from=normalized(previous.target-previous.eye),to=normalized(pose.target-pose.eye,from);
    const float radians=MaxAngle*0.0174532925199433f;
    if(dot(from,to)<std::cos(radians)){
     // The eye may pass its view point. Cap the direction independently so
     // a near-zero view vector cannot stall or instantly flip the camera.
     auto axis=cross(from,to);
     if(length(axis)<1e-5f)axis=cross(from,std::fabs(from.y)<.9f?Vec3{0,1,0}:Vec3{1,0,0});
     axis=normalized(axis);
     const auto direction=from*std::cos(radians)+cross(axis,from)*std::sin(radians);
     pose.target=pose.eye+direction*std::max(100.f,length(pose.target-pose.eye));limited=true;
    }
    if(std::fabs(pose.fov-previous.fov)>MaxFov){pose.fov=previous.fov+std::clamp(pose.fov-previous.fov,-MaxFov,MaxFov);limited=true;}
    frames_[i]=pose;if(limited)++changed_;
   }
   smoothShot(first,end,query,context);
   first=end;
  }
 }
 void build(std::vector<IntroPathFrame> source,const IntroClearancePath& clearance,IntroClearancePath::Query query=nullptr,void* context=nullptr){
  for(unsigned i=0;i<source.size();++i){source[i].eye+=clearance.offset(i);source[i].target+=clearance.targetOffset(i);}
  build(source,query,context);
 }
 const IntroPathFrame& at(unsigned frame)const{return frames_[std::min(frame,unsigned(frames_.size()-1))];}
 unsigned changed()const{return changed_;}
 bool empty()const{return frames_.empty();}
};
}
