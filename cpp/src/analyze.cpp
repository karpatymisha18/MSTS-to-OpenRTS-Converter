#include "msts_rts/analyze.hpp"
#include <array>
#include <sstream>
namespace msts_rts {
namespace {
std::string field(const Node& n,const std::string& k){const auto* p=n.first(k);return p?p->scalar():"";}
size_t count(const std::vector<Node>& n,const std::string& k){return find_all(n,k).size();}
}
std::string analyze_activity_json(const std::vector<Node>& nodes,const std::string& filename){
 const Node* h=nullptr;for(const auto* key:{"Tr_Activity_Header","Activity_Header"}){auto v=find_all(nodes,key);if(!v.empty()){h=v.front();break;}}
 constexpr std::array metadata{"RouteID","Name","Description","Briefing","CompleteActivity","Type","Mode","StartTime","ActivityStarts","Season","Weather","PathID","StartingSpeed","Duration","Difficulty"};
 constexpr std::array sections{"Tr_Activity_Header","GlobalEvents","EnvironmentConditions","StaticObjects","ActivityMenus","Services","ServiceEvents","EventCategoryTime","EventCategoryLocation","EventCategoryAction"};
 constexpr std::array counts{"GlobalEvents","EnvironmentConditions","StaticObjects","ActivityMenus","Services","ServiceEvents","EventCategoryTime","EventCategoryLocation","EventCategoryAction","DisplayMessage","ShowMessage","ShowHint","SpawnTrain","RemoveTrain","ReachLocation","CoupleCars","Tr_Activity_Header"};
 std::ostringstream o;o<<"{\n  \"source_file\": "<<json_escape(filename)<<",\n  \"format\": \"RTS/SIMISA\",\n  \"metadata\": {";bool comma=false;
 if(h)for(const auto* k:metadata){auto v=field(*h,k);if(v.empty())continue;o<<(comma?",":"")<<"\n    "<<json_escape(k)<<": "<<json_escape(v);comma=true;}
 o<<(comma?"\n  ":"")<<"},\n  \"sections\": [";
 for(size_t i=0;i<sections.size();++i){auto found=find_all(nodes,sections[i]);if(i)o<<",";o<<"\n    {\"name\": "<<json_escape(sections[i])<<", \"count\": "<<found.size();if(!found.empty()){o<<", \"direct_children\": [";for(size_t j=0;j<found.front()->children.size();++j){if(j)o<<", ";o<<json_escape(found.front()->children[j].name);}o<<"]";}o<<"}";}
 o<<"\n  ],\n  \"counts\": {\n";for(size_t i=0;i<counts.size();++i)o<<"    "<<json_escape(counts[i])<<": "<<count(nodes,counts[i])<<(i+1==counts.size()?"\n":",\n");
 o<<"  },\n  \"event_categories\": [";bool first=true;for(const auto* k:{"EventCategoryTime","EventCategoryLocation","EventCategoryAction"})for(const auto* e:find_all(nodes,k)){if(!first)o<<",";first=false;o<<"\n    {\"category\": "<<json_escape(k)<<", \"values\": [";for(size_t i=0;i<e->values.size();++i){if(i)o<<", ";o<<json_escape(e->values[i]);}o<<"], \"children\": [";for(size_t i=0;i<e->children.size();++i){if(i)o<<", ";o<<"{\"name\": "<<json_escape(e->children[i].name)<<", \"value\": "<<json_escape(e->children[i].scalar())<<"}";}o<<"]}";}
 if(!first)o<<"\n  ";o<<"],\n  \"root_nodes\": [";for(size_t i=0;i<nodes.size();++i){if(i)o<<", ";o<<json_escape(nodes[i].name);}o<<"]\n}\n";return o.str();
}
}