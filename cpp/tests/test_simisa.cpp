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
 auto legacy=parse_simisa(R"SIMISA(Tr_Activity ( Tr_Activity_Header ( RouteID ( Zilupe ) Name ( Freight ) Briefing ( "Briefing text" ) PathID ( FreightPath ) StartTime ( 15 0 0 ) Duration ( 3 15 ) Season ( 3 ) Weather ( 1 ) ) Tr_Activity_File ( Events ( EventCategoryTime ( ID ( 1 ) Activation_Level ( 1 ) Time ( 30 ) Outcomes ( DisplayMessage ( "Start" ) ) ) EventCategoryLocation ( ID ( 2 ) Activation_Level ( 1 ) Location ( -1 2 3 4 5 ) Radius ( 10 ) TriggerOnStop ( 1 ) Outcomes ( DisplayMessage ( "Arrived" ) ActivitySuccess ( ) ) ) EventCategoryAction ( EventTypeAllStops ( ) ID ( 0 ) ) ) Player_Service_Definition ( Freight ) Traffic_Definition ( Traffic ) ActivityObjects ( TrainCfg ( ) ) ) ))SIMISA");
 auto converted=convert_legacy_activity(legacy);
 assert(converted.nodes.size()==3);
 assert(converted.nodes[0].name=="Tr_Activity_Header");
 assert(converted.nodes[1].name=="GlobalEvents" && converted.nodes[1].children.size()==1);
 assert(converted.nodes[2].name=="Services");
 auto converted_text=serialize_simisa(converted.nodes);
 auto reparsed=parse_simisa(converted_text);
 assert(find_all(reparsed,"ReachLocation").size()==1);
 auto reach=find_all(reparsed,"ReachLocation");
 assert(reach[0]->first("Location")->values.size()==5);
 assert(reach[0]->first("Location")->values[4]=="5");
 assert(reach[0]->first("Radius")->scalar()=="10");
 assert(reach[0]->first("SpeedNotAbove")->scalar()=="0.1");
 assert(find_all(reparsed,"ActivateOnTime").size()==1);
 auto absolute_time=find_all(reparsed,"ActivateOnTime");
 assert(absolute_time[0]->first("Time")->scalar()=="00:00:30");
 assert(find_all(reparsed,"ActivateByTimer").empty());
 assert(find_all(reparsed,"ShowMessage").size()==3);
 assert(find_all(reparsed,"SuccessfullyCompleteActivity").size()==1);
 assert(!converted.warnings.empty());
 auto legacy_train=find_all(converted.nodes,"Train");
 assert(legacy_train.size()==1);
 auto legacy_player_start=find_all(converted.nodes,"PlayerStartsInTrain");
 assert(legacy_player_start.size()==1);
 assert(legacy_player_start[0]->values==std::vector<std::string>({"1","1","0","2"}));
 for(const char* field : {"StartupSpeed","FinishSpeed","TrainEfficiency","TrainAcceleration","TrainMaxSpeed"})
     assert(legacy_train[0]->first(field)!=nullptr);

 // Resolve the player's .srv links and merge ActivityObjects wagons into its .con.
 auto asset_root=std::filesystem::temp_directory_path()/"msts_rts_asset_test";
 auto asset_out=asset_root/"out";
 std::filesystem::remove_all(asset_root);
 std::filesystem::create_directories(asset_root/"ROUTES"/"TestRoute"/"SERVICES");
 std::filesystem::create_directories(asset_root/"ROUTES"/"TestRoute"/"PATHS");
 std::filesystem::create_directories(asset_root/"ROUTES"/"TestRoute"/"TRAFFIC");
 std::filesystem::create_directories(asset_root/"TRAINS"/"CONSISTS");
 Node srv; srv.name="Service_Definition";
 Node cfg; cfg.name="Train_Config"; cfg.values={"PlayerTrain"}; srv.children.push_back(cfg);
 Node pid; pid.name="PathID"; pid.values={"MainPath"}; srv.children.push_back(pid);
 write_simisa_file(asset_root/"ROUTES"/"TestRoute"/"SERVICES"/"TestRoute.srv",{srv},"SIMISA@@@@@@@@@@JINX0v0t______");
 Node train; train.name="Train"; Node train_cfg; train_cfg.name="TrainCfg"; train_cfg.values={"PlayerTrain"};
 Node next_uid; next_uid.name="NextWagonUID"; next_uid.values={"2"}; train_cfg.children.push_back(next_uid);
 Node engine; engine.name="Engine"; Node engine_uid; engine_uid.name="UiD"; engine_uid.values={"0"}; engine.children.push_back(engine_uid);
 Node engine_data; engine_data.name="EngineData"; engine_data.values={"LocoA","Loco"}; engine.children.push_back(engine_data);
 train_cfg.children.push_back(engine); train.children.push_back(train_cfg);
 write_simisa_file(asset_root/"TRAINS"/"CONSISTS"/"PlayerTrain.con",{train},"SIMISA@@@@@@@@@@JINX0D0t______");
 Node path; path.name="TrackPath"; Node path_name; path_name.name="TrPathName"; path_name.values={"MainPath"}; path.children.push_back(path_name);
 write_simisa_file(asset_root/"ROUTES"/"TestRoute"/"PATHS"/"MainPath.pat",{path},"SIMISA@@@@@@@@@@JINX0P0t______");
 Node traffic_srv; traffic_srv.name="Service_Definition";
 Node traffic_cfg; traffic_cfg.name="Train_Config"; traffic_cfg.values={"TrafficTrain"}; traffic_srv.children.push_back(traffic_cfg);
 Node traffic_pid; traffic_pid.name="PathID"; traffic_pid.values={"TrafficPath"}; traffic_srv.children.push_back(traffic_pid);
 write_simisa_file(asset_root/"ROUTES"/"TestRoute"/"SERVICES"/"Traffic1.srv",{traffic_srv},"SIMISA@@@@@@@@@@JINX0v0t______");
 Node traffic_con; traffic_con.name="Train"; Node traffic_train_cfg; traffic_train_cfg.name="TrainCfg"; traffic_train_cfg.values={"TrafficTrain"};
 Node traffic_next; traffic_next.name="NextWagonUID"; traffic_next.values={"1"}; traffic_train_cfg.children.push_back(traffic_next);
 Node traffic_engine; traffic_engine.name="Engine"; Node traffic_engine_uid; traffic_engine_uid.name="UiD"; traffic_engine_uid.values={"0"}; traffic_engine.children.push_back(traffic_engine_uid);
 traffic_train_cfg.children.push_back(traffic_engine); traffic_con.children.push_back(traffic_train_cfg);
 write_simisa_file(asset_root/"TRAINS"/"CONSISTS"/"TrafficTrain.con",{traffic_con},"SIMISA@@@@@@@@@@JINX0D0t______");
 Node traffic_path_node; traffic_path_node.name="TrackPath";
 write_simisa_file(asset_root/"ROUTES"/"TestRoute"/"PATHS"/"TrafficPath.pat",{traffic_path_node},"SIMISA@@@@@@@@@@JINX0P0t______");
 Node trf; trf.name="Traffic_Definition"; trf.values={"TestTraffic"};
 Node trf_service; trf_service.name="Service_Definition"; trf_service.values={"Traffic1","3600"}; trf.children.push_back(trf_service);
 write_simisa_file(asset_root/"ROUTES"/"TestRoute"/"TRAFFIC"/"TestTraffic.trf",{trf},"SIMISA@@@@@@@@@@JINX0f0t______");
 auto asset_activity=parse_simisa(R"SIMISA(Tr_Activity ( Tr_Activity_Header ( RouteID ( TestRoute ) Name ( TestRoute ) PathID ( OldPath ) StartTime ( 15 0 0 ) Duration ( 3 0 ) ) Tr_Activity_File ( Events ( ) Player_Service_Definition ( TestRoute ) Traffic_Definition ( TestTraffic ) ActivityObjects ( WagonsList ( Train_Config ( Wagon ( WagonData ( HopperA Hopper ) UiD ( 2 ) ) ) ) ) ) ))SIMISA");
 auto asset_result=convert_legacy_activity(asset_activity,asset_root/"ROUTES"/"TestRoute",asset_out);
 assert(!asset_result.nodes.empty());
 auto asset_consists=find_all(asset_result.nodes,"Consist");
 assert(asset_consists.size()==1 && asset_consists[0]->values[0]=="PlayerTrain");
 auto asset_paths=find_all(asset_result.nodes,"Path");
 assert(asset_paths.size()==1 && asset_paths[0]->values[0]=="MainPath");
 auto merged=parse_file(asset_out/"PlayerTrain.con");
 assert(find_all(merged,"Engine").size()==1 && find_all(merged,"Wagon").size()==1);
 auto next=find_all(merged,"NextWagonUID");
 assert(next.size()==1 && next[0]->scalar()=="3");
 assert(std::filesystem::exists(asset_out/"MainPath.pat"));
 assert(std::filesystem::exists(asset_out/"TrafficTrain.con"));
 assert(std::filesystem::exists(asset_out/"TrafficPath.pat"));
 auto asset_services=find_all(asset_result.nodes,"Service");
 assert(asset_services.size()==2);
 auto traffic_types=find_all(asset_result.nodes,"Type");
 assert(traffic_types.size()==2 && traffic_types[1]->scalar()=="TRAFFIC");

 // Modern MSTS ACT: take PLAYER/TRAFFIC services directly from the ACT's
 // Services section rather than guessing a separate <activity>.srv filename.
 auto modern_out=asset_root/"modern_out";
 auto modern_activity=parse_simisa(R"SIMISA(Tr_Activity (
   Tr_Activity_Header ( RouteID ( TestRoute ) Name ( ModernActivity )
     ActivityStartsIn ( "StartStation" ) ActivityEndsIn ( "EndStation" )
     ActivityStarts ( 15 0 0 ) Duration ( 3 15 ) Season ( 3 ) Weather ( 1 )
     PlayerStartsInTrain ( 3 0 1 3 ) PlayerStartsInTile ( -4788 14820 )
     PlayerStartPosition ( -500.0 24.275 158.0 ) )
   Tr_Activity_File (
     Events ( )
     Services ( 0
       Service ( ID ( 1 ) Name ( ModernActivity ) Type ( PLAYER )
         Path ( "..\\1\\MainPath" 0 ) ServiceStartup ( ServiceStarts ( SINGLE ) )
         ServiceTrains ( 1 Train ( ID ( 1 ) Consist ( "..\\1\\PlayerTrain" 0 ) TrainServiceType ( FREIGHT ) TrainStartTime ( 15 0 0 ) ) )
       )
     )
     ActivityObjects ( WagonsList ( Train_Config ( Wagon ( WagonData ( HopperA Hopper ) UiD ( 2 ) ) ) ) )
   )
 ))SIMISA");
 auto modern_result=convert_legacy_activity(modern_activity,asset_root/"ROUTES"/"TestRoute",modern_out);
 auto modern_services=find_all(modern_result.nodes,"Service");
 assert(modern_services.size()==1);
 auto modern_types=find_all(modern_result.nodes,"Type");
 assert(modern_types.size()==1 && modern_types[0]->scalar()=="PLAYER");
 auto modern_consists=find_all(modern_result.nodes,"Consist");
 assert(modern_consists.size()==1 && modern_consists[0]->values[0]=="PlayerTrain");
 auto modern_paths=find_all(modern_result.nodes,"Path");
 assert(modern_paths.size()==1 && modern_paths[0]->values[0]=="MainPath");
 auto modern_con=parse_file(modern_out/"PlayerTrain.con");
 assert(find_all(modern_con,"Engine").size()==1 && find_all(modern_con,"Wagon").size()==1);
 auto modern_header=find_all(modern_result.nodes,"Tr_Activity_Header");
 assert(modern_header.size()==1 && modern_header[0]->first("ActivityStarts")->scalar()=="15:00:00");
 assert(modern_header[0]->first("Duration")->scalar()=="3:15");
 assert(modern_header[0]->first("ActivityStartsIn")->scalar()=="StartStation");
 assert(modern_header[0]->first("ActivityEndsIn")->scalar()=="EndStation");
 assert(modern_header[0]->first("PlayerStartsInTrain")->values.size()==4);
 assert(modern_header[0]->first("PlayerStartsInTrain")->values[0]=="3");
 assert(modern_header[0]->first("PlayerStartsInTile")->values.size()==2);
 assert(modern_header[0]->first("PlayerStartPosition")->values.size()==3);
 auto normalized_path=find_all(modern_result.nodes,"Path");
 auto normalized_consist=find_all(modern_result.nodes,"Consist");
 assert(normalized_path.size()==1 && normalized_path[0]->values[0]=="MainPath" && normalized_path[0]->values[1]=="1");
 assert(normalized_consist.size()==1 && normalized_consist[0]->values[0]=="PlayerTrain" && normalized_consist[0]->values[1]=="1");
 assert(std::filesystem::exists(modern_out/"MainPath.pat"));

 // A PLAYER service with missing .con/.pat dependencies must not be reported
 // as resolved merely because its Type is PLAYER.
 auto broken_activity=modern_activity;
 auto rename_missing_refs=[&](auto&& self, Node& node)->void {
     if(node.name=="Path" && !node.values.empty()) node.values[0]="MissingPath";
     if(node.name=="Consist" && !node.values.empty()) node.values[0]="MissingConsist";
     for(auto& nested : node.children) self(self,nested);
 };
 for(auto& node : broken_activity) rename_missing_refs(rename_missing_refs,node);
 auto broken_result=convert_legacy_activity(broken_activity,asset_root/"ROUTES"/"TestRoute",asset_root/"broken_out");
 bool dependency_warning=false;
 for(const auto& warning : broken_result.warnings)
     if(warning.find("залежності не повні")!=std::string::npos) dependency_warning=true;
 assert(dependency_warning);

 std::filesystem::remove_all(asset_root);

 std::cout<<"All C++ parser, analyzer and converter tests passed\n";
}
