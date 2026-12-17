#include "msts_rts/simisa.hpp"
#include <cassert>
#include <iostream>
using namespace msts_rts;
int main(){auto n=parse_simisa("SIMISA header\nRoot ( Name ( \"Test\" ) Child ( 1 2 ) Child ( 3 ) )");assert(n.size()==1);assert(n[0].name=="Root");assert(n[0].first("Name")->scalar()=="Test");assert(n[0].all("Child").size()==2);auto nested=parse_simisa("A ( B ( C ( value ) ) )");assert(find_all(nested,"C").size()==1);std::cout<<"All C++ parser tests passed\n";}
