#pragma once
#include "msts_rts/simisa.hpp"
#include <string>
#include <vector>

namespace msts_rts {
struct ScenarioConversion {
    std::vector<Node> nodes;
    std::vector<std::string> warnings;
};
ScenarioConversion convert_legacy_activity(const std::vector<Node>& source,\n    const std::filesystem::path& route_root = {},\n    const std::filesystem::path& output_dir = {});
void write_conversion_report(const std::filesystem::path& path,
                             const ScenarioConversion& result);
}
