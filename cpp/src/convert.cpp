#include "msts_rts/convert.hpp"
#include <algorithm>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <set>
#include <optional>
#include <system_error>

namespace msts_rts {
namespace {
Node make_node(const std::string& name, std::vector<std::string> values = {},
               std::vector<Node> children = {}) {
    Node n; n.name = name; n.values = std::move(values); n.children = std::move(children); return n;
}
const Node* child(const Node* n, const std::string& key) {
    return n ? n->first(key) : nullptr;
}
std::string value(const Node* n, const std::string& fallback = {}) {
    return n ? n->scalar(fallback) : fallback;
}

Node* find_mutable(Node& n, const std::string& name) {
    if (n.name == name) return &n;
    for (auto& c : n.children) if (auto* found = find_mutable(c, name)) return found;
    return nullptr;
}
std::optional<std::filesystem::path> find_asset_file(
    const std::filesystem::path& root, const std::string& filename) {
    if (root.empty() || filename.empty()) return std::nullopt;
    const auto wanted = std::filesystem::path(filename).filename();
    auto candidate = root;
    for (int level = 0; level < 3 && !candidate.empty(); ++level) {
        if (std::filesystem::exists(candidate)) {
            std::error_code ec;
            for (std::filesystem::recursive_directory_iterator it(candidate, ec), end;
                 it != end && !ec; it.increment(ec)) {
                if (it->is_regular_file(ec) && it->path().filename() == wanted)
                    return it->path();
            }
        }
        const auto parent = candidate.parent_path();
        if (parent == candidate) break;
        candidate = parent;
    }
    return std::nullopt;
}
std::size_t merge_activity_wagons(std::vector<Node>& consist, const Node* activity_objects) {
    if (!activity_objects) return 0;
    Node* cfg = nullptr;
    for (auto& root : consist) if ((cfg = find_mutable(root, "TrainCfg"))) break;
    if (!cfg) return 0;
    std::set<std::string> uids;
    std::size_t next_uid = 0;
    for (const auto& item : cfg->children) {
        if (item.name != "Engine" && item.name != "Wagon") continue;
        if (const Node* uid = item.first("UiD")) {
            const std::string id = uid->scalar();
            uids.insert(id);
            try { next_uid = std::max(next_uid, static_cast<std::size_t>(std::stoull(id) + 1)); } catch (...) {}
        }
    }
    std::size_t added = 0;
    for (const Node* wagon : find_all(activity_objects->children, "Wagon")) {
        const Node* uid = wagon->first("UiD");
        const std::string id = uid ? uid->scalar() : std::string{};
        if (!id.empty() && uids.count(id)) continue;
        cfg->children.push_back(*wagon);
        if (!id.empty()) {
            uids.insert(id);
            try { next_uid = std::max(next_uid, static_cast<std::size_t>(std::stoull(id) + 1)); } catch (...) {}
        }
        ++added;
    }
    for (auto& item : cfg->children) {
        if (item.name == "NextWagonUID") {
            item.values = {std::to_string(next_uid)};
            break;
        }
    }
    return added;
}

std::string seconds_hms(const std::string& raw, const std::string& fallback = "00:00:00") {
    try {
        long long seconds = std::stoll(raw);
        if (seconds < 0) return fallback;
        seconds %= 24 * 60 * 60;
        std::ostringstream out;
        out << std::setfill('0') << std::setw(2) << seconds / 3600 << ':'
            << std::setw(2) << (seconds / 60) % 60 << ':'
            << std::setw(2) << seconds % 60;
        return out.str();
    } catch (...) { return fallback; }
}
std::string time_hms(const Node* n, const std::string& fallback) {
    if (!n || n->values.empty()) return fallback;
    std::vector<int> parts;
    for (const auto& s : n->values) {
        if (s == "+") continue;
        try { parts.push_back(std::stoi(s)); } catch (...) { return fallback; }
    }
    if (parts.empty()) return fallback;
    int h = parts[0], m = parts.size() > 1 ? parts[1] : 0, sec = parts.size() > 2 ? parts[2] : 0;
    std::ostringstream out; out << std::setfill('0') << std::setw(2) << h << ':'
        << std::setw(2) << m << ':' << std::setw(2) << sec;
    return out.str();
}
Node message_outcome(const Node& source_event) {
    const Node* outcomes = child(&source_event, "Outcomes");
    std::vector<Node> converted;
    if (const Node* msg = child(outcomes, "DisplayMessage")) {
        converted.push_back(make_node("ShowMessage", {}, {
            make_node("Text", {msg->scalar()}),
            make_node("Title", {value(child(&source_event, "Name"), "Повідомлення")}),
            make_node("Buttons", {"MB_OK"})
        }));
    }
    // The RTS reference scenario uses SuccessfullyCompleteActivity as an Outcome.
    if (child(outcomes, "ActivitySuccess"))
        converted.push_back(make_node("SuccessfullyCompleteActivity"));
    return make_node("Outcome", {}, std::move(converted));
}
Node service_event(const std::string& id, const Node& action, const Node& outcome,
                   const Node* activation = nullptr) {
    std::vector<Node> children{
        make_node("ID", {id}),
        make_node("ActivationLevel", {value(activation, "1")}),
        make_node("Enabled", {"1"}),
        make_node("Action", {}, {action}),
        outcome
    };
    return make_node("ServiceEvent", {}, std::move(children));
}
}

ScenarioConversion convert_legacy_activity(const std::vector<Node>& source,
        const std::filesystem::path& route_root,
        const std::filesystem::path& output_dir) {
    ScenarioConversion result;
    const auto roots = find_all(source, "Tr_Activity");
    const Node* legacy = roots.empty() ? nullptr : roots.front();
    const Node* header = child(legacy, "Tr_Activity_Header");
    const Node* file = child(legacy, "Tr_Activity_File");
    const Node* events = child(file, "Events");
    if (!legacy || !header || !file || !events) {
        result.warnings.push_back("Файл не має очікуваної структури Tr_Activity / Tr_Activity_Header / Tr_Activity_File / Events.");
        return result;
    }

    std::vector<Node> header_fields;
    for (const char* key : {"RouteID", "Name", "Description"}) {
        if (const Node* n = child(header, key)) header_fields.push_back(*n);
    }
    header_fields.push_back(make_node("Duration", {time_hms(child(header, "Duration"), "03:15:00")}));
    header_fields.push_back(make_node("Season", {value(child(header, "Season"), "1")}));
    header_fields.push_back(make_node("Weather", {value(child(header, "Weather"), "0")}));
    header_fields.push_back(make_node("ActivityStarts", {time_hms(child(header, "StartTime"), "15:00:00")}));
    result.nodes.push_back(make_node("Tr_Activity_Header", {}, std::move(header_fields)));

    // Legacy time and location triggers belong to the player's service event chain.
    // The RTS reference uses ActivateByTimer inside ServiceEvents, not as a GlobalEvents action.
    std::vector<Node> player_events;
    int generated_id = 1;
    for (const Node* e : events->all("EventCategoryTime")) {
        const std::string id = value(child(e, "ID"), std::to_string(generated_id));
        const std::string seconds = value(child(e, "Time"), "0");
        Node action = make_node("ActivateByTimer", {}, {make_node("Time", {seconds})});
        player_events.push_back(service_event(id, action, message_outcome(*e), child(e, "Activation_Level")));
        ++generated_id;
    }
    for (const Node* e : events->all("EventCategoryLocation")) {
        const Node* loc = child(e, "Location");
        if (!loc || loc->values.size() < 5) {
            result.warnings.push_back("Подієве місце ID " + value(child(e, "ID"), "?") + ": координати неповні, подію пропущено.");
            continue;
        }
        std::vector<std::string> coords(loc->values.begin(), loc->values.begin() + 4);
        const std::string radius = loc->values[4];
        std::vector<Node> reach_children{make_node("Location", std::move(coords)), make_node("Radius", {radius})};
        if (const Node* stop = child(e, "TriggerOnStop")) reach_children.push_back(*stop);
        Node action = make_node("ReachLocation", {}, std::move(reach_children));
        player_events.push_back(service_event(value(child(e, "ID"), std::to_string(generated_id)),
                                              action, message_outcome(*e), child(e, "Activation_Level")));
        ++generated_id;
    }

    std::vector<Node> global_events;
    if (const Node* briefing = child(header, "Briefing"); briefing && !briefing->scalar().empty()) {
        Node start_action = make_node("ActivityStarts", {}, {make_node("FirstStartOnly", {"1"})});
        Node briefing_outcome = make_node("Outcome", {}, {make_node("ShowMessage", {}, {
            make_node("Text", {briefing->scalar()}),
            make_node("Title", {"Завдання"}),
            make_node("Buttons", {"MB_OK"})
        })});
        global_events.push_back(service_event("1", start_action, briefing_outcome));
    }
    result.nodes.push_back(make_node("GlobalEvents", {std::to_string(global_events.size())}, std::move(global_events)));

    const std::string scenario_name = value(child(header, "Name"), "ConvertedActivity");
    std::string path_id = value(child(header, "PathID"), "");
    std::string consist_id = scenario_name;
    std::size_t merged_wagons = 0;
    bool player_service_resolved = false;
    if (!route_root.empty()) {
        const auto service_file = find_asset_file(route_root, scenario_name + ".srv");
        if (!service_file) {
            result.warnings.push_back("Не знайдено " + scenario_name + ".srv у каталозі маршруту; PLAYER service залишено без перевіреної прив'язки.");
        } else {
            const auto service_nodes = parse_file(*service_file);
            const auto definitions = find_all(service_nodes, "Service_Definition");
            if (definitions.empty()) {
                result.warnings.push_back("Файл " + service_file->filename().string() + " не містить Service_Definition.");
            } else {
                const Node* definition = definitions.front();
                const std::string configured_consist = value(child(definition, "Train_Config"), "");
                const std::string configured_path = value(child(definition, "PathID"), "");
                if (!configured_consist.empty()) consist_id = configured_consist;
                if (!configured_path.empty()) path_id = configured_path;
                player_service_resolved = !configured_consist.empty() && !configured_path.empty();
                const auto target_dir = output_dir.empty() ? std::filesystem::current_path() : output_dir;

                const auto consist_file = find_asset_file(route_root, consist_id + ".con");
                if (!consist_file) {
                    result.warnings.push_back("Не знайдено склад " + consist_id + ".con у TRAINS/CONSISTS.");
                } else {
                    auto consist_nodes = parse_file(*consist_file);
                    const Node* objects = child(file, "ActivityObjects");
                    merged_wagons = merge_activity_wagons(consist_nodes, objects);
                    std::filesystem::create_directories(target_dir);
                    write_simisa_file(target_dir / (std::filesystem::path(consist_id).filename().string() + ".con"),
                                      consist_nodes, "SIMISA@@@@@@@@@@JINX0D0t______");
                    result.warnings.push_back("Склад " + consist_id + ".con зчитано; до локомотивів додано " +
                        std::to_string(merged_wagons) + " вагонів з ActivityObjects.");
                }
                const auto path_file = find_asset_file(route_root, path_id + ".pat");
                if (!path_file) {
                    result.warnings.push_back("Не знайдено маршрутний файл " + path_id + ".pat у PATHS.");
                } else {
                    const auto path_nodes = parse_file(*path_file);
                    std::filesystem::create_directories(target_dir);
                    write_simisa_file(target_dir / (std::filesystem::path(path_id).filename().string() + ".pat"),
                                      path_nodes, "SIMISA@@@@@@@@@@JINX0P0t______");
                    result.warnings.push_back("Маршрут " + path_id + ".pat зчитано та додано до вихідної папки сценарію.");
                }
            }
        }
    }
    std::vector<Node> train_fields{
        make_node("ID", {"1"}),
        make_node("Consist", {consist_id, "1"}),
        make_node("TrainServiceType", {"FREIGHT"}),
        make_node("TrainStartTime", {time_hms(child(header, "StartTime"), "15:00:00")})
    };
    Node train = make_node("Train", {}, std::move(train_fields));
    Node trains = make_node("ServiceTrains", {"1"}, {std::move(train)});
    Node startup = make_node("ServiceStartup", {}, {make_node("ServiceStarts", {"SINGLE"})});
    std::vector<Node> service_fields{
        make_node("ID", {"1"}),
        make_node("Name", {scenario_name}),
        make_node("Type", {"PLAYER"}),
        make_node("Path", {path_id, "1"}),
        std::move(startup),
        std::move(trains),
        make_node("ServiceEvents", {std::to_string(player_events.size())}, std::move(player_events))
    };
    std::vector<Node> all_services;
    all_services.push_back(make_node("Service", {}, std::move(service_fields)));
    std::size_t traffic_converted = 0;
    const auto* player = child(file, "Player_Service_Definition");
    const auto* traffic = child(file, "Traffic_Definition");
    if (player && route_root.empty())
        result.warnings.push_back("Player_Service_Definition знайдено. Передано --route, щоб під'єднати справжні .srv/.con/.pat файли маршруту.");
    if (!route_root.empty() && traffic) {
        std::string traffic_name = traffic->scalar();
        if (traffic_name.empty()) traffic_name = scenario_name + "_traf";
        const auto traffic_file = find_asset_file(route_root, traffic_name + ".trf");
        if (!traffic_file) {
            result.warnings.push_back("Не знайдено файл трафіку " + traffic_name + ".trf.");
        } else {
            const auto traffic_nodes = parse_file(*traffic_file);
            const auto definitions = find_all(traffic_nodes, "Service_Definition");
            const auto target_dir = output_dir.empty() ? std::filesystem::current_path() : output_dir;
            std::filesystem::create_directories(target_dir);
            for (const Node* traffic_service : definitions) {
                if (traffic_service->values.size() < 2) {
                    result.warnings.push_back("Трафікова служба без назви або часу пропущена.");
                    continue;
                }
                const std::string traffic_service_name = traffic_service->values[0];
                const auto srv_file = find_asset_file(route_root, traffic_service_name + ".srv");
                if (!srv_file) {
                    result.warnings.push_back("Для трафіку не знайдено " + traffic_service_name + ".srv.");
                    continue;
                }
                const auto srv_nodes = parse_file(*srv_file);
                const auto srv_defs = find_all(srv_nodes, "Service_Definition");
                if (srv_defs.empty()) {
                    result.warnings.push_back(traffic_service_name + ".srv не містить Service_Definition.");
                    continue;
                }
                const std::string traffic_consist = value(child(srv_defs.front(), "Train_Config"), "");
                const std::string traffic_path = value(child(srv_defs.front(), "PathID"), "");
                if (traffic_consist.empty() || traffic_path.empty()) {
                    result.warnings.push_back(traffic_service_name + ".srv не задає Train_Config або PathID.");
                    continue;
                }
                const auto con_file = find_asset_file(route_root, traffic_consist + ".con");
                const auto pat_file = find_asset_file(route_root, traffic_path + ".pat");
                if (!con_file || !pat_file) {
                    result.warnings.push_back(traffic_service_name + ": відсутній " +
                        (con_file ? std::string{} : traffic_consist + ".con") +
                        ((!con_file && !pat_file) ? " і " : "") +
                        (pat_file ? std::string{} : traffic_path + ".pat") + ".");
                    continue;
                }
                const auto con_out = target_dir / (std::filesystem::path(traffic_consist).filename().string() + ".con");
                const auto pat_out = target_dir / (std::filesystem::path(traffic_path).filename().string() + ".pat");
                if (!std::filesystem::exists(con_out))
                    write_simisa_file(con_out, parse_file(*con_file), "SIMISA@@@@@@@@@@JINX0D0t______");
                if (!std::filesystem::exists(pat_out))
                    write_simisa_file(pat_out, parse_file(*pat_file), "SIMISA@@@@@@@@@@JINX0P0t______");
                Node traffic_train = make_node("Train", {}, {
                    make_node("ID", {"1"}),
                    make_node("Consist", {traffic_consist, "1"}),
                    make_node("TrainStartTime", {seconds_hms(traffic_service->values[1])})
                });
                Node traffic_trains = make_node("ServiceTrains", {"1"}, {std::move(traffic_train)});
                Node traffic_startup = make_node("ServiceStartup", {}, {
                    make_node("ServiceStarts", {"SINGLE"})
                });
                std::vector<Node> traffic_fields{
                    make_node("ID", {std::to_string(all_services.size() + 1)}),
                    make_node("Name", {traffic_service_name}),
                    make_node("Type", {"TRAFFIC"}),
                    make_node("Path", {traffic_path, "1"}),
                    std::move(traffic_startup),
                    std::move(traffic_trains)
                };
                all_services.push_back(make_node("Service", {}, std::move(traffic_fields)));
                ++traffic_converted;
            }
            result.warnings.push_back("Зчитано " + traffic_file->filename().string() + ": " +
                std::to_string(definitions.size()) + " записів; успішно зв'язано " +
                std::to_string(traffic_converted) + " трафікових служб з їхніми .srv/.con/.pat.");
        }
    } else if (traffic) {
        result.warnings.push_back("Traffic_Definition знайдено. Для підключення трафіку передайте --route з каталогом маршруту.");
    }
    result.nodes.push_back(make_node("Services", {std::to_string(all_services.size())}, std::move(all_services)));
    for (const Node* e : events->all("EventCategoryAction")) {
        const std::string type = e->children.empty() ? "невідомий тип" : e->children.front().name;
        result.warnings.push_back("Дія " + value(child(e, "ID"), "?") + " (" + type +
            ") не має безпечного прямого відображення в RTS і залишена у звіті.");
    }
    if (const Node* objects = child(file, "ActivityObjects")) {
        const auto wagons = find_all(objects->children, "Wagon");
        if (route_root.empty() || merged_wagons == 0)
            result.warnings.push_back("ActivityObjects містить " + std::to_string(wagons.size()) +
                " вагонів; без пов'язаного .con вони не включені до вихідного складу.");
    }
    if (!route_root.empty() && !player_service_resolved)
        result.warnings.push_back("PLAYER service не має повної перевіреної пари Train_Config/PathID з .srv.");
    if (path_id.empty()) result.warnings.push_back("У джерелі відсутній PathID; маршрутна прив'язка RTS не може бути сформована.");
    result.warnings.push_back("Це перший структурний експорт: перед запуском у RTS необхідно створити/перевірити Consist і Path та протестувати сценарій у симуляторі.");
    return result;
}

void write_conversion_report(const std::filesystem::path& path, const ScenarioConversion& result) {
    std::ofstream out(path, std::ios::binary);
    if (!out) throw std::runtime_error("Cannot write conversion report: " + path.string());
    out << "MSTS-to-OpenRTS conversion report\n";
    out << "Generated RTS sections: " << result.nodes.size() << "\n";
    out << "Warnings: " << result.warnings.size() << "\n\n";
    for (const auto& warning : result.warnings) out << "- " << warning << "\n";
    if (!out) throw std::runtime_error("Failed writing conversion report: " + path.string());
}
}
