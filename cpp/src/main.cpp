#include "msts_rts/simisa.hpp"
#include "msts_rts/analyze.hpp"
#include "msts_rts/convert.hpp"
#include "msts_rts/route.hpp"
#include "msts_rts/registry.hpp"
#include <iostream>
#include <fstream>
using namespace msts_rts;
static void usage(){std::cout<<"MSTS-to-OpenRTS Converter C++20\nCommands:\n  inspect <file> [--out file.json]\n  scenario-inspect <file.act> [--out scenario.json]\n  scenario-convert <source.act> --out converted.act [--route route-folder] [--report warnings.txt]\n  route-inspect <file.rtsdb> [--out file.json] [--svg map.svg]\n  route-folder\n  parse <file> [--out tree.json]\n";}
static std::string option(int argc,char**argv,const std::string&k){for(int i=3;i+1<argc;++i)if(argv[i]==k)return argv[i+1];return {};}
int main(int argc,char**argv){try{
 if(argc<2){usage();return 2;}
 std::string cmd=argv[1];
 if(cmd=="route-folder"){auto p=find_msts_route_folder();if(p){std::cout<<p->string()<<"\n";return 0;}std::cerr<<"MSTS ROUTES folder not found in registry.\n";return 1;}
 if(argc<3){usage();return 2;}
 std::filesystem::path file=argv[2];auto nodes=parse_file(file);std::string output;
 if(cmd=="scenario-convert"){
  auto out=option(argc,argv,"--out");
  if(out.empty())throw std::runtime_error("scenario-convert requires --out <converted.act>");
  auto route=option(argc,argv,"--route");
  auto out_path=std::filesystem::path(out);
  auto out_dir=out_path.has_parent_path()?out_path.parent_path():std::filesystem::current_path();
  auto converted=convert_legacy_activity(nodes,route.empty()?std::filesystem::path{}:std::filesystem::path(route),out_dir);
  if(converted.nodes.empty())throw std::runtime_error("Source activity format is not supported; see parser diagnostics.");
  write_simisa_file(out,converted.nodes);
  auto report=option(argc,argv,"--report");
  if(report.empty())report=out+".warnings.txt";
  write_conversion_report(report,converted);
  std::cout<<"Saved RTS activity: "<<out<<"\nSaved conversion report: "<<report<<"\nWarnings: "<<converted.warnings.size()<<"\n";
  return 0;
 }
 if(cmd=="inspect"||cmd=="scenario-inspect")output=analyze_activity_json(nodes,file.filename().string());
 else if(cmd=="route-inspect"){output=inspect_rtsdb_json(nodes,file.filename().string());auto svg=option(argc,argv,"--svg");if(!svg.empty()){write_route_svg(nodes,svg);std::cerr<<"SVG saved: "<<svg<<"\n";}}
 else if(cmd=="parse"){output="[\n";for(size_t i=0;i<nodes.size();++i)output+=(i?",\n":"")+node_to_json(nodes[i],2);output+="\n]\n";}
 else{usage();return 2;}
 auto out=option(argc,argv,"--out");if(!out.empty()){std::ofstream f(out,std::ios::binary);f<<output;if(!f)throw std::runtime_error("Cannot write output");std::cout<<"Saved: "<<out<<"\n";}else std::cout<<output;
 return 0;
 }catch(const std::exception&e){std::cerr<<"Error: "<<e.what()<<"\n";return 1;}}
