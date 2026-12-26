#pragma once
#include <string>

namespace mkw {
inline const char* gameCubePrefix(unsigned option){
 constexpr const char* names[]={"NGC","GCN","GC"};
 return names[option<3?option:1];
}
inline std::string gameCubeDisplayName(const char* name,unsigned option){
 std::string result=name;
 if(option==1)return result;
 for(std::size_t at=0;(at=result.find("GCN",at))!=std::string::npos;){
  const bool start=at==0||result[at-1]==' '||result[at-1]=='(';
  const bool end=at+3==result.size()||result[at+3]==' '||result[at+3]==')';
  if(start&&end){result.replace(at,3,gameCubePrefix(option));at+=std::char_traits<char>::length(gameCubePrefix(option));}
  else at+=3;
 }
 return result;
}
inline const char* arcadePrefix(bool arcade){return arcade?"ARC":"GP";}
inline std::string platformDisplayName(const char* name,unsigned gameCube,bool switchNS,bool arcade=false){
 auto result=gameCubeDisplayName(name,gameCube);
 const auto replace=[&](const char* from,const char* to){
  const auto n=std::char_traits<char>::length(from);
  for(std::size_t at=0;(at=result.find(from,at))!=std::string::npos;){
   const auto end=at+n;
   if((at==0||result[at-1]==' '||result[at-1]=='(')&&
      (end==result.size()||result[end]==' '||result[end]==')')){
    result.replace(at,n,to);at+=std::char_traits<char>::length(to);
   }else at=end;
  }
 };
 replace("Tour","TOUR");
 if(switchNS){replace("SW","NS");replace("SW2","NS2");}
 if(arcade){replace("GP","ARC");replace("GP2","ARC");replace("GPDX","ARC");}
 return result;
}
}
