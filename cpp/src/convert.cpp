#include "msts_rts/convert.hpp"
#include <algorithm>
#include <iomanip>
#include <fstream>
#include <sstream>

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

ScenarioConversion convert_legacy_activity(const std::vector<Node>& source) {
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
    const std::string path_id = value(child(header, "PathID"), "");
    const std::string consist_id = scenario_name;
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
    result.nodes.push_back(make_node("Services", {"1"}, {make_node("Service", {}, std::move(service_fields))}));

    const auto* player = child(file, "Player_Service_Definition");
    const auto* traffic = child(file, "Traffic_Definition");
    if (player) result.warnings.push_back("Player_Service_Definition знайдено, але вихідний TrainCfg не є готовим RTS Consist-файлом; потрібна генерація .con та перевірка локомотива.");
    if (traffic) {
        const auto definitions = traffic->all("Service_Definition");
        result.warnings.push_back("Знайдено " + std::to_string(definitions.size()) +
            " Traffic Service_Definition. Для їх конвертації потрібні відповідні .srv, .pat і .con дані; автоматично не створювалися.");
    }
    for (const Node* e : events->all("EventCategoryAction")) {
        const std::string type = e->children.empty() ? "невідомий тип" : e->children.front().name;
        result.warnings.push_back("Дія " + value(child(e, "ID"), "?") + " (" + type +
            ") не має безпечного прямого відображення в RTS і залишена у звіті.");
    }
    if (const Node* objects = child(file, "ActivityObjects")) {
        const auto wagons = find_all(objects->children, "Wagon");
        result.warnings.push_back("ActivityObjects містить " + std::to_string(wagons.size()) +
            " вагонів. Їхні WagonData збережені у вихідному ACT, але ще не перетворені на RTS Consist.");
    }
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
