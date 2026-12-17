#include "msts_rts/simisa.hpp"
#include "msts_rts/analyze.hpp"
#include <cassert>
#include <iostream>
using namespace msts_rts;
int main(){
 auto n=parse_simisa("SIMISA header\nRoot ( Name ( \"Test\" ) Child ( 1 2 ) Child ( 3 ) )");
 assert(n.size()==1&&n[0].name=="Root");assert(n[0].first("Name")->scalar()=="Test");assert(n[0].all("Child").size()==2);
 auto nested=parse_simisa("A ( B ( C ( value ) ) )");assert(find_all(nested,"C").size()==1);
 auto s=parse_simisa("Tr_Activity_Header ( RouteID ( Stepanovka ) Name ( \"Перевозчик\" ) ) GlobalEvents ( EventCategoryTime ( DisplayMessage ( \"Старт\" ) Time ( 3600 ) ) ) EnvironmentConditions ( Weather ( 0 ) ) Services ( Service ( ServiceEvents ( EventCategoryLocation ( ReachLocation ( 10 ) ) ) ) )");
 auto report=analyze_activity_json(s,"sample.act");assert(report.find("\"format\": \"RTS/SIMISA\"")!=std::string::npos);assert(report.find("\"RouteID\": \"Stepanovka\"")!=std::string::npos);assert(report.find("\"Name\": \"Перевозчик\"")!=std::string::npos);assert(report.find("\"EventCategoryTime\": 1")!=std::string::npos);assert(report.find("\"EventCategoryLocation\": 1")!=std::string::npos);assert(report.find("\"DisplayMessage\"")!=std::string::npos);
 std::cout<<"All C++ parser and scenario analyzer tests passed\n";
}