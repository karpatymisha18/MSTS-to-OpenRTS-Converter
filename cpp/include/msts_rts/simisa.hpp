#pragma once
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>
namespace msts_rts {
struct Node { std::string name; std::vector<Node> children; std::vector<std::string> values; std::string scalar(const std::string& fallback = {}) const; const Node* first(const std::string& child_name) const; std::vector<const Node*> all(const std::string& child_name) const; };
class ParseError : public std::runtime_error { public: using std::runtime_error::runtime_error; };
std::string decode_text(const std::vector<unsigned char>& bytes);
std::vector<Node> parse_simisa(const std::string& text);
std::vector<Node> parse_file(const std::filesystem::path& path);
std::vector<const Node*> find_all(const std::vector<Node>& nodes, const std::string& name);
std::string serialize_simisa(const std::vector<Node>& nodes, const std::string& header = "SIMISA@@@@@@@@@@JINX0a1t______");
void write_simisa_file(const std::filesystem::path& path, const std::vector<Node>& nodes, const std::string& header = "SIMISA@@@@@@@@@@JINX0a1t______");
std::string json_escape(const std::string& value);
std::string node_to_json(const Node& node, int indent = 0);
}
