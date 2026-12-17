#include "msts_rts/simisa.hpp"
#include "msts_rts/analyze.hpp"
#include <cassert>
#include <iostream>
using namespace msts_rts;
int main(){
 const std::vector<unsigned char> cp1251={0xD2,0xE5,0xF1,0xF2}; assert(decode_text(cp1251)=="Тест");
 const std::string utf8_text="Перевозчик"; assert(decode_text(std::vector<unsigned char>(utf8_text.begin(),utf8_text.end()))==utf8_text);
 auto n=parse_simisa("SIMISA header\nRoot ( Name ( \"Test\" ) Child ( 1 2 ) Child ( 3 ) )");
 assert(n.size()==1&&n[0].name=="Root");assert(n[0].first("Name")->scalar()=="Test");assert(n[0].all("Child").size()==2);
 auto nested=parse_simisa("A ( B ( C ( value ) ) )");assert(find_all(nested,"C").size()==1);
 // Both commonly encountered text SIMISA headers must be ignored, not parsed as nodes.
 auto old_header=parse_simisa("SIMISA@@@@@@@@@@JINX0a0t______\\nRoot ( Value ( 1 ) )");
 auto new_header=parse_simisa("SIMISA@@@@@@@@@@JINX0a1t______\\nRoot ( Value ( 1 ) )");
 assert(old_header.size()==1 && new_header.size()==1);
 // Serializer round-trip: nested blocks, repeated children, spaces, Cyrillic and escaped quotes.
 Node round; round.name="Tr_Activity_Header";
 Node title; title.name="Name"; title.values={"Поезд вне расписания"}; round.children.push_back(title);
 Node service; service.name="Services"; Node item; item.name="Service"; item.values={"Pvr_player"};
 Node events; events.name="ServiceEvents"; Node event; event.name="SpawnTrain"; event.values={"train 01","start"}; events.children.push_back(event);
 item.children.push_back(events); service.children.push_back(item); round.children.push_back(service);
 std::vector<Node> model{round};
 auto encoded=serialize_simisa(model);
 auto decoded=parse_simisa(encoded);
 assert(decoded.size()==1 && decoded[0].first("Name")->scalar()=="Поезд вне расписания");
 auto spawn=find_all(decoded,"SpawnTrain"); assert(spawn.size()==1 && spawn[0]->values.size()==2 && spawn[0]->values[0]=="train 01");
 auto s=parse_simisa("Tr_Activity_Header ( RouteID ( Stepanovka ) Name ( \"Перевозчик\" ) ) GlobalEvents ( EventCategoryTime ( DisplayMessage ( \"Старт\" ) Time ( 3600 ) ) ) EnvironmentConditions ( Weather ( 0 ) ) Services ( Service ( ServiceEvents ( EventCategoryLocation ( ReachLocation ( 10 ) ) ) ) )");
 auto report=analyze_activity_json(s,"sample.act");assert(report.find("\"format\": \"RTS/SIMISA\"")!=std::string::npos);assert(report.find("\"RouteID\": \"Stepanovka\"")!=std::string::npos);assert(report.find("\"Name\": \"Перевозчик\"")!=std::string::npos);assert(report.find("\"EventCategoryTime\": 1")!=std::string::npos);assert(report.find("\"EventCategoryLocation\": 1")!=std::string::npos);assert(report.find("\"DisplayMessage\"")!=std::string::npos);
 std::cout<<"All C++ parser and scenario analyzer tests passed\n";
}