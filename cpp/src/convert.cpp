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
void find_mutable_all(Node& n, const std::string& name, std::vector<Node*>& out) {
    if (n.name == name) out.push_back(&n);
    for (auto& c : n.children) find_mutable_all(c, name, out);
}
std::string scenario_asset_id(std::string reference) {
    std::replace(reference.begin(), reference.end(), '\\', '/');
    return std::filesystem::path(reference).filename().stem().string();
}
void set_scenario_reference(Node& reference, const std::string& id) {
    if (reference.values.empty()) reference.values.push_back(id);
    else reference.values[0] = id;
    // Location index 1 means the file is stored in the scenario directory.
    if (reference.values.size() < 2) reference.values.push_back("1");
    else reference.values[1] = "1";
}
std::optional<std::filesystem::path> find_asset_file(
    const std::filesystem::path& root, const std::string& filename) {
    if (root.empty() || filename.empty()) return std::nullopt;
    std::string normalized_filename = filename;
    std::replace(normalized_filename.begin(), normalized_filename.end(), '\\', '/');
    const auto wanted = std::filesystem::path(normalized_filename).filename();
    const std::string extension = wanted.extension().string();
    std::filesystem::path preferred;
    if (extension == ".pat" || extension == ".PAT")
        preferred = root / "PATHS" / wanted;
    else if (extension == ".srv" || extension == ".SRV")
        preferred = root / "SERVICES" / wanted;
    else if (extension == ".trf" || extension == ".TRF")
        preferred = root / "TRAFFIC" / wanted;
    else if (extension == ".con" || extension == ".CON")
        preferred = root.parent_path().parent_path() / "TRAINS" / "CONSISTS" / wanted;
    if (!preferred.empty() && std::filesystem::is_regular_file(preferred))
        return preferred;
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
std::string duration_hm(const Node* n, const std::string& fallback) {
    if (!n || n->values.empty()) return fallback;
    if (n->values.size() == 1 && n->values.front().find(':') != std::string::npos)
        return n->values.front();
    try {
        const int hours = std::stoi(n->values[0]);
        const int minutes = n->values.size() > 1 ? std::stoi(n->values[1]) : 0;
        if (hours < 0 || minutes < 0 || minutes > 59) return fallback;
        return std::to_string(hours) + ":" + std::to_string(minutes);
    } catch (...) { return fallback; }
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

    // Preserve the RTS 0.44 fields that control player placement and activity context.
    const std::set<std::string> supported_header_fields = {
        "RouteID", "Name", "Description", "Briefing", "CompleteActivity",
        "Type", "Mode", "ActivityStartsIn", "ActivityEndsIn", "Duration",
        "Difficulty", "Season", "Weather", "Animals", "Workers", "FuelWater",
        "FuelCoal", "FuelDiesel", "ActivityStarts", "PlayerStartsInTrain",
        "PlayerStartsInTile", "PlayerStartPosition"
    };
    std::vector<Node> header_fields;
    for (const auto& field : header->children) {
        if (!supported_header_fields.count(field.name)) continue;
        Node copy = field;
        if (field.name == "Duration")
            copy.values = {duration_hm(&field, "3:15")};
        else if (field.name == "ActivityStarts")
            copy.values = {time_hms(&field, "15:00:00")};
        header_fields.push_back(std::move(copy));
    }
    if (!child(header, "Duration")) header_fields.push_back(make_node("Duration", {"3:15"}));
    if (!child(header, "Season")) header_fields.push_back(make_node("Season", {"1"}));
    if (!child(header, "Weather")) header_fields.push_back(make_node("Weather", {"0"}));
    if (!child(header, "ActivityStarts"))
        header_fields.push_back(make_node("ActivityStarts", {time_hms(child(header, "StartTime"), "15:00:00")}));
    result.nodes.push_back(make_node("Tr_Activity_Header", {}, std::move(header_fields)));

    // Legacy time and location triggers belong to the player's service event chain.
    // The RTS reference uses ActivateByTimer inside ServiceEvents, not as a GlobalEvents action.
    std::vector<Node> player_events;
    int generated_id = 1;
    for (const Node* e : events->all("EventCategoryTime")) {
        const std::string id = value(child(e, "ID"), std::to_string(generated_id));
        const std::string seconds = value(child(e, "Time"), "0");
        // MSTS EventCategoryTime is an absolute scenario-clock trigger.
        // RTS 0.44 distinguishes it from ActivateByTimer (elapsed time since
        // activation), so convert seconds since midnight to h:m:s.
        Node action = make_node("ActivateOnTime", {}, {
            make_node("Time", {seconds_hms(seconds)})
        });
        player_events.push_back(service_event(id, action, message_outcome(*e), child(e, "Activation_Level")));
        ++generated_id;
    }
    for (const Node* e : events->all("EventCategoryLocation")) {
        const Node* loc = child(e, "Location");
        const Node* radius_node = child(e, "Radius");
        if (!loc || loc->values.size() < 5 || !radius_node || radius_node->values.empty()) {
            result.warnings.push_back("Подієве місце ID " + value(child(e, "ID"), "?") +
                ": потрібні п'ять координат TileX TileZ X Y Z та окремий Radius; подію пропущено.");
            continue;
        }
        // RTS 0.44 Location is five coordinates. Radius is a sibling field,
        // never the fifth coordinate.
        std::vector<std::string> coords(loc->values.begin(), loc->values.begin() + 5);
        std::vector<Node> reach_children{
            make_node("Location", std::move(coords)),
            make_node("Radius", {radius_node->scalar()})
        };
        if (const Node* reach = child(e, "ReachWith"))
            reach_children.push_back(*reach);
        if (const Node* max_speed = child(e, "SpeedNotAbove"))
            reach_children.push_back(*max_speed);
        if (const Node* min_speed = child(e, "SpeedNotBelow"))
            reach_children.push_back(*min_speed);
        if (const Node* stop = child(e, "TriggerOnStop")) {
            const std::string stop_value = stop->scalar();
            if (stop_value == "1" || stop_value == "true" || stop_value == "TRUE")
                reach_children.push_back(make_node("SpeedNotAbove", {"0.1"}));
        }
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
    const auto target_dir = output_dir.empty() ? std::filesystem::current_path() : output_dir;
    std::filesystem::create_directories(target_dir);
    const Node* source_services = child(file, "Services");
    if (!source_services) source_services = child(legacy, "Services");
    std::size_t merged_wagons = 0;
    std::size_t traffic_converted = 0;
    bool player_service_resolved = false;
    std::string path_id = value(child(header, "PathID"), "");
    std::string consist_id = scenario_name;

    if (source_services) {
        // Modern MSTS activities already contain the complete service graph.
        // Preserve it instead of rebuilding PLAYER from a guessed <activity>.srv.
        Node services = *source_services;
        std::vector<Node*> mutable_services;
        for (auto& item : services.children)
            if (item.name == "Service") mutable_services.push_back(&item);
        std::size_t service_count = 0;
        for (auto* service : mutable_services) {
            ++service_count;
            const std::string service_type = value(child(service, "Type"), "");
            const bool is_player = service_type == "PLAYER" || service_type == "Player" || service_type == "player";
            std::vector<Node*> consist_refs;
            find_mutable_all(*service, "Consist", consist_refs);
            bool player_consist_ok = !consist_refs.empty();
            bool player_path_ok = false;
            for (Node* ref : consist_refs) {
                if (ref->values.empty()) continue;
                const std::string original_ref = ref->values.front();
                const std::string id = scenario_asset_id(original_ref);
                if (is_player) consist_id = id;
                const auto con_file = find_asset_file(route_root, original_ref + ".con");
                if (!con_file) {
                    result.warnings.push_back("Для служби " + value(child(service, "Name"), "?") +
                        " не знайдено склад " + original_ref + ".con.");
                    if (is_player) player_consist_ok = false;
                    continue;
                }
                auto con_nodes = parse_file(*con_file);
                if (is_player) {
                    const Node* objects = child(file, "ActivityObjects");
                    const std::size_t added = merge_activity_wagons(con_nodes, objects);
                    merged_wagons += added;
                    if (added)
                        result.warnings.push_back("До PLAYER-складу " + id + ".con додано " +
                            std::to_string(added) + " вагонів з ActivityObjects.");
                    player_consist_ok = true;
                }
                write_simisa_file(target_dir / (id + ".con"), con_nodes, "SIMISA@@@@@@@@@@JINX0D0t______");
                set_scenario_reference(*ref, id);
            }
            std::vector<Node*> path_refs;
            find_mutable_all(*service, "Path", path_refs);
            player_path_ok = !path_refs.empty();
            for (Node* ref : path_refs) {
                if (ref->values.empty()) continue;
                const std::string original_ref = ref->values.front();
                const std::string id = scenario_asset_id(original_ref);
                if (is_player) path_id = id;
                const auto pat_file = find_asset_file(route_root, original_ref + ".pat");
                if (!pat_file) {
                    result.warnings.push_back("Для служби " + value(child(service, "Name"), "?") +
                        " не знайдено маршрут " + original_ref + ".pat.");
                    if (is_player) player_path_ok = false;
                    continue;
                }
                write_simisa_file(target_dir / (id + ".pat"), parse_file(*pat_file),
                                  "SIMISA@@@@@@@@@@JINX0P0t______");
                set_scenario_reference(*ref, id);
            }
            if (is_player && !child(&result.nodes.front(), "PlayerStartsInTrain")) {
                const std::string service_id = value(child(service, "ID"), "1");
                const Node* trains_node = child(service, "ServiceTrains");
                const Node* first_train = child(trains_node, "Train");
                const std::string train_id = value(child(first_train, "ID"), "1");
                // Area 2 places the player in the cab or passenger saloon;
                // wagon index 0 is the first vehicle from the head of consist.
                result.nodes.front().children.push_back(make_node(
                    "PlayerStartsInTrain", {service_id, train_id, "0", "2"}));
            }
            if (is_player) {
                player_service_resolved = player_service_resolved || (player_consist_ok && player_path_ok);
                if (!player_consist_ok || !player_path_ok)
                    result.warnings.push_back("PLAYER service знайдено, але залежності не повні: склад=" +
                        std::string(player_consist_ok ? "OK" : "відсутній") + ", маршрут=" +
                        std::string(player_path_ok ? "OK" : "відсутній") + ".");
            }

            if (is_player) {
                Node* service_events = find_mutable(*service, "ServiceEvents");
                if (!service_events && !player_events.empty()) {
                    service->children.push_back(make_node("ServiceEvents",
                        {std::to_string(player_events.size())}, std::move(player_events)));
                } else if (service_events) {
                    for (auto& event : player_events) service_events->children.push_back(std::move(event));
                    service_events->values = {std::to_string(service_events->children.size())};
                }
            }
            if (service_type == "TRAFFIC" || service_type == "Traffic" || service_type == "traffic")
                ++traffic_converted;
        }
        services.values = {std::to_string(service_count)};
        result.nodes.push_back(std::move(services));
        if (!player_service_resolved)
            result.warnings.push_back("У секції Services немає служби Type ( PLAYER ); склад гравця не визначений.");
        else
            result.warnings.push_back("Служби PLAYER/TRAFFIC збережено безпосередньо з ACT: " +
                std::to_string(service_count) + " служб.");
    } else {
        // Compatibility path for older activities that store only a player
        // service definition and a separate traffic definition.
        std::string legacy_path_id = value(child(header, "PathID"), "");
        std::string legacy_consist_id = scenario_name;
        if (!route_root.empty()) {
            const auto service_file = find_asset_file(route_root, scenario_name + ".srv");
            if (!service_file) {
                result.warnings.push_back("Не знайдено " + scenario_name + ".srv; старий формат PLAYER service не має перевіреної прив'язки.");
            } else {
                const auto service_nodes = parse_file(*service_file);
                const auto definitions = find_all(service_nodes, "Service_Definition");
                if (!definitions.empty()) {
                    const Node* definition = definitions.front();
                    const std::string source_consist = value(child(definition, "Train_Config"), "");
                    const std::string source_path = value(child(definition, "PathID"), "");
                    legacy_consist_id = scenario_asset_id(source_consist);
                    legacy_path_id = scenario_asset_id(source_path);
                    bool legacy_consist_ok = false;
                    bool legacy_path_ok = false;
                    const auto con_file = find_asset_file(route_root, source_consist + ".con");
                    if (con_file) {
                        auto con_nodes = parse_file(*con_file);
                        merged_wagons = merge_activity_wagons(con_nodes, child(file, "ActivityObjects"));
                        write_simisa_file(target_dir / (legacy_consist_id + ".con"), con_nodes,
                                          "SIMISA@@@@@@@@@@JINX0D0t______");
                        legacy_consist_ok = true;
                    } else result.warnings.push_back("Не знайдено склад " + legacy_consist_id + ".con.");
                    const auto pat_file = find_asset_file(route_root, source_path + ".pat");
                    if (pat_file) {
                        write_simisa_file(target_dir / (legacy_path_id + ".pat"), parse_file(*pat_file),
                                          "SIMISA@@@@@@@@@@JINX0P0t______");
                        legacy_path_ok = true;
                    } else result.warnings.push_back("Не знайдено маршрут " + legacy_path_id + ".pat.");
                    player_service_resolved = legacy_consist_ok && legacy_path_ok;
                }
            }
        }
        std::vector<Node> train_fields{
            make_node("ID", {"1"}),
            make_node("Consist", {legacy_consist_id, "1"}),
            make_node("TrainStartTime", {time_hms(child(header, "ActivityStarts") ?
                child(header, "ActivityStarts") : child(header, "StartTime"), "15:00:00")}),
            make_node("StartupSpeed", {"0.0"}),
            make_node("FinishSpeed", {"0.0"}),
            make_node("TrainEfficiency", {"1.0"}),
            make_node("TrainAcceleration", {"0.15", "0.4"}),
            make_node("TrainMaxSpeed", {"30.0"}),
            make_node("TrainServiceType", {"FREIGHT"})
        };
        Node train = make_node("Train", {}, std::move(train_fields));
        Node trains = make_node("ServiceTrains", {"1"}, {std::move(train)});
        if (child(file, "Player_Service_Definition") &&
            !child(&result.nodes.front(), "PlayerStartsInTrain")) {
            result.nodes.front().children.push_back(make_node(
                "PlayerStartsInTrain", {"1", "1", "0", "2"}));
        }
        Node startup = make_node("ServiceStartup", {}, {make_node("ServiceStarts", {"SINGLE"})});
        std::vector<Node> service_fields{
            make_node("ID", {"1"}), make_node("Name", {scenario_name}),
            make_node("Type", {"PLAYER"}), make_node("Path", {legacy_path_id, "1"}),
            std::move(startup), std::move(trains),
            make_node("ServiceEvents", {std::to_string(player_events.size())}, std::move(player_events))
        };
        std::vector<Node> all_services;
        all_services.push_back(make_node("Service", {}, std::move(service_fields)));
        const Node* traffic = child(file, "Traffic_Definition");
        if (traffic && !route_root.empty()) {
            std::string traffic_name = traffic->scalar();
            if (traffic_name.empty()) traffic_name = scenario_name + "_traf";
            const auto traffic_file = find_asset_file(route_root, traffic_name + ".trf");
            if (traffic_file) {
                const auto traffic_nodes = parse_file(*traffic_file);
                const auto definitions = find_all(traffic_nodes, "Service_Definition");
                for (const Node* traffic_service : definitions) {
                    if (traffic_service->values.size() < 2) continue;
                    const std::string service_name = traffic_service->values[0];
                    const auto srv_file = find_asset_file(route_root, service_name + ".srv");
                    if (!srv_file) continue;
                    const auto srv_nodes = parse_file(*srv_file);
                    const auto srv_defs = find_all(srv_nodes, "Service_Definition");
                    if (srv_defs.empty()) continue;
                    const std::string con_id = value(child(srv_defs.front(), "Train_Config"), "");
                    const std::string pat_id = value(child(srv_defs.front(), "PathID"), "");
                    const auto con_file = find_asset_file(route_root, con_id + ".con");
                    const auto pat_file = find_asset_file(route_root, pat_id + ".pat");
                    if (con_id.empty() || pat_id.empty() || !con_file || !pat_file) continue;
                    write_simisa_file(target_dir / (con_id + ".con"), parse_file(*con_file),
                                      "SIMISA@@@@@@@@@@JINX0D0t______");
                    write_simisa_file(target_dir / (pat_id + ".pat"), parse_file(*pat_file),
                                      "SIMISA@@@@@@@@@@JINX0P0t______");
                    Node traffic_train = make_node("Train", {}, {
                        make_node("ID", {"1"}), make_node("Consist", {con_id, "1"}),
                        make_node("TrainStartTime", {seconds_hms(traffic_service->values[1])})
                    });
                    Node traffic_trains = make_node("ServiceTrains", {"1"}, {std::move(traffic_train)});
                    Node traffic_startup = make_node("ServiceStartup", {}, {make_node("ServiceStarts", {"SINGLE"})});
                    all_services.push_back(make_node("Service", {}, {
                        make_node("ID", {std::to_string(all_services.size() + 1)}),
                        make_node("Name", {service_name}), make_node("Type", {"TRAFFIC"}),
                        make_node("Path", {pat_id, "1"}), std::move(traffic_startup), std::move(traffic_trains)
                    }));
                    ++traffic_converted;
                }
            }
        }
        result.nodes.push_back(make_node("Services", {std::to_string(all_services.size())}, std::move(all_services)));
        path_id = legacy_path_id;
        consist_id = legacy_consist_id;
    }
    if (const Node* objects = child(file, "ActivityObjects")) {
        const auto wagons = find_all(objects->children, "Wagon");
        if (merged_wagons == 0 && !wagons.empty())
            result.warnings.push_back("ActivityObjects містить " + std::to_string(wagons.size()) +
                " вагонів, але не вдалося додати їх до PLAYER-складу.");
    }
    if (!route_root.empty() && !player_service_resolved)
        result.warnings.push_back("PLAYER service не має перевіреної прив'язки до складу/маршруту.");
    if (path_id.empty()) result.warnings.push_back("У джерелі відсутній PathID/Path; маршрутна прив'язка RTS не може бути сформована.");
    for (const Node* e : events->all("EventCategoryAction")) {
        const std::string type = e->children.empty() ? "невідомий тип" : e->children.front().name;
        result.warnings.push_back("Дія " + value(child(e, "ID"), "?") + " (" + type +
            ") не має безпечного прямого відображення в RTS і залишена у звіті.");
    }
    if (path_id.empty()) result.warnings.push_back("У джерелі відсутній PathID/Path; маршрутна прив'язка RTS не може бути сформована.");
    result.warnings.push_back("Після експорту перевірте звіт залежностей і запуск сценарію в OpenRTS.");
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
