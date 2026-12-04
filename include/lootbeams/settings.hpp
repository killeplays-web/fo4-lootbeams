#pragma once
#include <fstream>
#include <sstream>
#include <string>
#include <map>
#include <algorithm>
#include <cctype>
namespace lootbeams::settings {
using Values=std::map<std::string,std::string>;
inline std::string trim(std::string s){
 auto p=s.find_first_not_of(" \t\r");if(p==std::string::npos)return {};
 return s.substr(p,s.find_last_not_of(" \t\r")-p+1);
}
inline std::string lower(std::string s){for(auto& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return s;}
inline Values read(){
 Values out;
 // MCM defaults, legacy standalone overrides, then actual player MCM overrides.
 for(auto path:{"Data/MCM/Config/LootBeams/settings.ini","Data/F4SE/Plugins/LootBeams.ini","Data/MCM/Settings/LootBeams.ini"}){
  std::ifstream in(path);std::string section="main";
  for(std::string line;std::getline(in,line);){
   if(line.starts_with("\xEF\xBB\xBF"))line.erase(0,3);
   auto c=line.find_first_of(";#");if(c!=std::string::npos)line.resize(c);
   line=trim(line);if(line.empty())continue;
   if(line.front()=='['&&line.back()==']'){section=lower(trim(line.substr(1,line.size()-2)));continue;}
   auto eq=line.find('=');if(eq==std::string::npos)continue;
   out[section+":"+lower(trim(line.substr(0,eq)))]=trim(line.substr(eq+1));
  }
 }
 return out;
}
inline int number(const Values& v,const std::string& key,int fallback,int lo,int hi){
 auto it=v.find(lower(key));if(it==v.end())return fallback;
 try{size_t n=0;auto x=std::stoi(it->second,&n);if(n==it->second.size())return std::clamp(x,lo,hi);}catch(...){}
 return fallback;
}
}
