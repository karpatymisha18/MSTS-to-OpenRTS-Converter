#pragma once
#include "msts_rts/simisa.hpp"
#include <filesystem>
#include <string>
namespace msts_rts { std::string inspect_rtsdb_json(const std::vector<Node>& nodes,const std::string& filename); void write_route_svg(const std::vector<Node>& nodes,const std::filesystem::path& output); }
