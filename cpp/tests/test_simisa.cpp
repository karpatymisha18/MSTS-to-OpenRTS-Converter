#include "msts_rts/simisa.hpp"
#include "msts_rts/analyze.hpp"
#include "msts_rts/convert.hpp"
#include <cassert>
#include <iostream>
using namespace msts_rts;
int main(){
 const std::vector<unsigned char> cp1251={0xD2,0xE5,0xF1,0xF2}; assert(decode_text(cp1251)=="Тест");
 const std::string utf8_text="Перевозчик"; assert(decode_text(std::vector<unsigned char>(utf8_text.begin(),utf8_text.end()))==utf8_text);
 auto n=parse_simisa("SIMISA header\nRoot ( Name ( \"Test\" ) Child ( 1 2 ) Child ( 3 ) )");
 assert(n.size()==1&&n[0].name=="Root");assert(n[0].first("Name")->scalar()=="Test");assert(n[0].all("Child").size()==2);
 auto nested=parse_simisa("A ( B ( C ( value ) ) )");assert(find_all(nested,"C").size()==1);
 // Both common text SIMISA headers are accepted.
 auto old_header=parse_simisa("SIMISA@@@@@@@@@@JINX0a0t______\nRoot ( Value ( 1 ) )");
 auto new_header=parse_simisa("SIMISA@@@@@@@@@@JINX0a1t______\nRoot ( Value ( 1 ) )");
 assert(old_header.size()==1 && new_header.size()==1);
 // Nested scenario blocks and action values survive a serialize/parse round-trip.
 Node root; root.name="Tr_Activity_Header";
 Node name; name.name="Name"; name.values={"Поезд вне расписания"}; root.children.push_back(name);
 Node services; services.name="Services";
 Node service; service.name="Service"; service.values={"Pvr_player"};
 Node events; events.name="ServiceEvents";
 Node spawn; spawn.name="SpawnTrain"; spawn.values={"train 01","start"};
 events.children.push_back(spawn); service.children.push_back(events); services.children.push_back(service);
 root.children.push_back(services);
 auto roundtrip=parse_simisa(serialize_simisa(std::vector<Node>{root}));
 assert(roundtrip.size()==1 && roundtrip[0].first("Name")->scalar()=="Поезд вне расписания");
 auto temp_simisa=std::filesystem::temp_directory_path()/"msts_rts_utf16_test.act";
 write_simisa_file(temp_simisa,std::vector<Node>{root});
 auto file_roundtrip=parse_file(temp_simisa);
 assert(file_roundtrip.size()==1 && file_roundtrip[0].first("Name")->scalar()=="Поезд вне расписания");
 std::filesystem::remove(temp_simisa);
 auto spawn_nodes=find_all(roundtrip,"SpawnTrain");
 assert(spawn_nodes.size()==1 && spawn_nodes[0]->values.size()==2 && spawn_nodes[0]->values[0]=="train 01");

 auto s=parse_simisa("Tr_Activity_Header ( RouteID ( Stepanovka ) Name ( \"Перевозчик\" ) ) GlobalEvents ( EventCategoryTime ( DisplayMessage ( \"Старт\" ) Time ( 3600 ) ) ) EnvironmentConditions ( Weather ( 0 ) ) Services ( Service ( ServiceEvents ( EventCategoryLocation ( ReachLocation ( 10 ) ) ) ) )");
 auto report=analyze_activity_json(s,"sample.act");assert(report.find("\"format\": \"RTS/SIMISA\"")!=std::string::npos);assert(report.find("\"RouteID\": \"Stepanovka\"")!=std::string::npos);assert(report.find("\"Name\": \"Перевозчик\"")!=std::string::npos);assert(report.find("\"EventCategoryTime\": 1")!=std::string::npos);assert(report.find("\"EventCategoryLocation\": 1")!=std::string::npos);assert(report.find("\"DisplayMessage\"")!=std::string::npos);
 auto legacy=parse_simisa(R"SIMISA(Tr_Activity ( Tr_Activity_Header ( RouteID ( Zilupe ) Name ( Freight ) Briefing ( "Briefing text" ) PathID ( FreightPath ) StartTime ( 15 0 0 ) Duration ( 3 15 ) Season ( 3 ) Weather ( 1 ) ) Tr_Activity_File ( Events ( EventCategoryTime ( ID ( 1 ) Activation_Level ( 1 ) Time ( 30 ) Outcomes ( DisplayMessage ( "Start" ) ) ) EventCategoryLocation ( ID ( 2 ) Activation_Level ( 1 ) Location ( -1 2 3 4 10 ) TriggerOnStop ( 1 ) Outcomes ( DisplayMessage ( "Arrived" ) ActivitySuccess ( ) ) ) EventCategoryAction ( EventTypeAllStops ( ) ID ( 0 ) ) ) Player_Service_Definition ( Freight ) Traffic_Definition ( Traffic ) ActivityObjects ( TrainCfg ( ) ) ) ))SIMISA");
 auto converted=convert_legacy_activity(legacy);
 assert(converted.nodes.size()==3);
 assert(converted.nodes[0].name=="Tr_Activity_Header");
 assert(converted.nodes[1].name=="GlobalEvents" && converted.nodes[1].children.size()==1);
 assert(converted.nodes[2].name=="Services");
 auto converted_text=serialize_simisa(converted.nodes);
 auto reparsed=parse_simisa(converted_text);
 assert(find_all(reparsed,"ReachLocation").size()==1);
 assert(find_all(reparsed,"ActivateByTimer").size()==1);
 assert(find_all(reparsed,"ShowMessage").size()==3);
 assert(find_all(reparsed,"SuccessfullyCompleteActivity").size()==1);
 assert(!converted.warnings.empty());
 std::cout<<"All C++ parser, analyzer and converter tests passed\n";
}
