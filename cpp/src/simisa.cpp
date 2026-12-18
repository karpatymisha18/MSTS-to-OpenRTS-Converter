#include "msts_rts/simisa.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <sstream>
namespace msts_rts {
namespace {
std::string lower(std::string s){std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return char(std::tolower(c));});return s;}
std::vector<std::string> tokenize(const std::string& input){
 std::string text=input;auto p=text.find("SIMISA");
 if(p!=std::string::npos&&(p==0||text.rfind('\n',p)!=std::string::npos)){auto e=text.find('\n',p);text.erase(p,e==std::string::npos?std::string::npos:e-p+1);}
 std::vector<std::string> out;
 for(size_t i=0;i<text.size();){unsigned char c=static_cast<unsigned char>(text[i]);if(std::isspace(c)){++i;continue;}
  if(c=='('||c==')'||c=='+'){out.emplace_back(1,char(c));++i;continue;}
  if(c=='"'){++i;std::string v;while(i<text.size()){char q=text[i++];if(q=='"')break;if(q=='\\'&&i<text.size()){char n=text[i++];if(n=='n')v+='\n';else if(n=='t')v+='\t';else v+=n;}else v+=q;}out.push_back(std::move(v));continue;}
  size_t b=i;while(i<text.size()&&!std::isspace(static_cast<unsigned char>(text[i]))&&text[i]!='('&&text[i]!=')'&&text[i]!='+')++i;out.push_back(text.substr(b,i-b));
 }return out;
}
struct Parser{const std::vector<std::string>&t;size_t p=0;Node node(){if(p>=t.size())throw ParseError("Unexpected end of file");Node n;n.name=t[p++];if(p>=t.size()||t[p++]!="(")throw ParseError("Expected '(' after node: "+n.name);while(p<t.size()&&t[p]!=")"){if(p+1<t.size()&&t[p+1]=="(")n.children.push_back(node());else n.values.push_back(t[p++]);}if(p>=t.size())throw ParseError("Unclosed block: "+n.name);++p;return n;}};
void collect(const Node&n,const std::string&name,std::vector<const Node*>&out){if(lower(n.name)==lower(name))out.push_back(&n);for(const auto&c:n.children)collect(c,name,out);}
std::string pad(int n){return std::string(size_t(n),' ');}
}
std::string Node::scalar(const std::string&fallback)const{if(values.empty())return fallback;bool plus=std::find(values.begin(),values.end(),"+")!=values.end();std::string o;for(auto&v:values){if(v=="+")continue;if(!o.empty()&&!plus)o+=' ';o+=v;}return o;}
const Node*Node::first(const std::string&n)const{for(auto&c:children)if(lower(c.name)==lower(n))return &c;return nullptr;}
std::vector<const Node*>Node::all(const std::string&n)const{std::vector<const Node*>r;for(auto&c:children)if(lower(c.name)==lower(n))r.push_back(&c);return r;}
std::string decode_text(const std::vector<unsigned char>&b){
 if(b.size()>=2&&(b[0]==0xff&&b[1]==0xfe||b[0]==0xfe&&b[1]==0xff)){bool be=b[0]==0xfe;std::string o;for(size_t i=2;i+1<b.size();i+=2){unsigned cp=be?(unsigned(b[i])<<8)|b[i+1]:b[i]|(unsigned(b[i+1])<<8);if(cp<128)o+=char(cp);else if(cp<2048){o+=char(0xc0|(cp>>6));o+=char(0x80|(cp&63));}else{o+=char(0xe0|(cp>>12));o+=char(0x80|((cp>>6)&63));o+=char(0x80|(cp&63));}}return o;}
 size_t start=b.size()>=3&&b[0]==0xef&&b[1]==0xbb&&b[2]==0xbf?3:0;size_t zeros=0;for(size_t i=1;i<std::min<size_t>(b.size(),128);i+=2)if(b[i]==0)++zeros;
 if(zeros>8){std::string o;for(size_t i=0;i+1<b.size();i+=2){unsigned cp=b[i]|(unsigned(b[i+1])<<8);if(cp<128)o+=char(cp);else if(cp<2048){o+=char(0xc0|(cp>>6));o+=char(0x80|(cp&63));}else{o+=char(0xe0|(cp>>12));o+=char(0x80|((cp>>6)&63));o+=char(0x80|(cp&63));}}return o;}
 std::string raw(b.begin()+static_cast<std::ptrdiff_t>(start),b.end());
 auto valid_utf8=[](const std::string& s){
  for(size_t i=0;i<s.size();){
   unsigned char c=static_cast<unsigned char>(s[i]); if(c<0x80){++i;continue;}
   size_t n=0; unsigned cp=0;
   if(c>=0xC2&&c<=0xDF){n=1;cp=c&0x1F;} else if(c>=0xE0&&c<=0xEF){n=2;cp=c&0x0F;} else if(c>=0xF0&&c<=0xF4){n=3;cp=c&7;} else return false;
   if(i+n>=s.size())return false;
   for(size_t j=1;j<=n;++j){unsigned char d=static_cast<unsigned char>(s[i+j]);if((d&0xC0)!=0x80)return false;cp=(cp<<6)|(d&0x3F);}
   if((n==2&&cp<0x800)||(n==3&&cp<0x10000)||cp>0x10FFFF||(cp>=0xD800&&cp<=0xDFFF))return false;
   i+=n+1;
  } return true;
 };
 if(valid_utf8(raw))return raw;
 // Fallback for legacy Russian/Baltic MSTS text saved as Windows-1251.
 static constexpr unsigned short cp[128]={
  0x0402,0x0403,0x201A,0x0453,0x201E,0x2026,0x2020,0x2021,0x20AC,0x2030,0x0409,0x2039,0x040A,0x040C,0x040B,0x040F,
  0x0452,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0xFFFD,0x2122,0x0459,0x203A,0x045A,0x045C,0x045B,0x045F,
  0x00A0,0x040E,0x045E,0x0408,0x00A4,0x0490,0x00A6,0x00A7,0x0401,0x00A9,0x0404,0x00AB,0x00AC,0x00AD,0x00AE,0x0407,
  0x00B0,0x00B1,0x0406,0x0456,0x0491,0x00B5,0x00B6,0x00B7,0x0451,0x2116,0x0454,0x00BB,0x0458,0x0405,0x0455,0x0457,
  0x0410,0x0411,0x0412,0x0413,0x0414,0x0415,0x0416,0x0417,0x0418,0x0419,0x041A,0x041B,0x041C,0x041D,0x041E,0x041F,
  0x0420,0x0421,0x0422,0x0423,0x0424,0x0425,0x0426,0x0427,0x0428,0x0429,0x042A,0x042B,0x042C,0x042D,0x042E,0x042F,
  0x0430,0x0431,0x0432,0x0433,0x0434,0x0435,0x0436,0x0437,0x0438,0x0439,0x043A,0x043B,0x043C,0x043D,0x043E,0x043F,
  0x0440,0x0441,0x0442,0x0443,0x0444,0x0445,0x0446,0x0447,0x0448,0x0449,0x044A,0x044B,0x044C,0x044D,0x044E,0x044F
 };
 std::string out;
 for(unsigned char c:raw){unsigned v=c<128?c:cp[c-128];if(v<128)out.push_back(char(v));else if(v<2048){out.push_back(char(0xC0|(v>>6)));out.push_back(char(0x80|(v&63)));}else{out.push_back(char(0xE0|(v>>12)));out.push_back(char(0x80|((v>>6)&63)));out.push_back(char(0x80|(v&63)));}}
 return out;
}
std::vector<Node>parse_simisa(const std::string&text){auto t=tokenize(text);Parser p{t};std::vector<Node>r;while(p.p<t.size()){if(t[p.p]==")"||t[p.p]=="+")throw ParseError("Unexpected token at "+std::to_string(p.p));if(p.p+1<t.size()&&t[p.p+1]=="(")r.push_back(p.node());else{Node n;n.name="_RAW";n.values.push_back(t[p.p++]);r.push_back(std::move(n));}}return r;}
std::vector<Node>parse_file(const std::filesystem::path&path){std::ifstream f(path,std::ios::binary);if(!f)throw std::runtime_error("Cannot open file: "+path.string());std::vector<unsigned char>b((std::istreambuf_iterator<char>(f)),{});return parse_simisa(decode_text(b));}
std::vector<const Node*>find_all(const std::vector<Node>&nodes,const std::string&name){std::vector<const Node*>r;for(auto&n:nodes)collect(n,name,r);return r;}


namespace {
std::string simisa_value(const std::string& value) {
 if (value.empty()) return "\"\"";
 bool quote = false;
 for (unsigned char c : value) {
  if (std::isspace(c) || c == '(' || c == ')' || c == '"' || c == '\\') { quote = true; break; }
 }
 if (!quote) return value;
 std::string out = "\"";
 for (char c : value) {
  switch (c) {
   case '\\': out += "\\\\"; break;
   case '"': out += "\\\""; break;
   case '\n': out += "\\n"; break;
   case '\t': out += "\\t"; break;
   default: out += c; break;
  }
 }
 out += '"';
 return out;
}
void write_node(std::ostringstream& out, const Node& node, int depth) {
 const std::string indent(static_cast<size_t>(depth), ' ');
 out << indent << node.name << " (";
 for (const auto& value : node.values) out << ' ' << (value == "+" ? "+" : simisa_value(value));
 if (!node.children.empty()) {
  out << '\n';
  for (const auto& child : node.children) write_node(out, child, depth + 2);
  out << indent;
 } else if (!node.values.empty()) out << ' ';
 out << ")\n";
}
}
std::string serialize_simisa(const std::vector<Node>& nodes, const std::string& header) {
 std::ostringstream out;
 if (!header.empty()) out << header << '\n';
 for (const auto& node : nodes) write_node(out, node, 0);
 return out.str();
}
void write_simisa_file(const std::filesystem::path& path, const std::vector<Node>& nodes, const std::string& header) {
 std::ofstream out(path, std::ios::binary);
 if (!out) throw std::runtime_error("Cannot write file: " + path.string());
 const std::string text = serialize_simisa(nodes, header);
 // The supplied working RTS activity is UTF-16 LE with a BOM. Emit the same
 // encoding so Cyrillic text and the SIMISA header match the reference format.
 const unsigned char bom[2] = {0xff, 0xfe};
 out.write(reinterpret_cast<const char*>(bom), 2);
 auto put16 = [&](unsigned value) {
  const char bytes[2] = {static_cast<char>(value & 0xff), static_cast<char>((value >> 8) & 0xff)};
  out.write(bytes, 2);
 };
 for (size_t i = 0; i < text.size();) {
  const unsigned char lead = static_cast<unsigned char>(text[i]);
  unsigned cp = 0; size_t count = 0;
  if (lead < 0x80) { cp = lead; count = 1; }
  else if ((lead & 0xe0) == 0xc0 && i + 1 < text.size()) {
   cp = ((lead & 0x1f) << 6) | (static_cast<unsigned char>(text[i + 1]) & 0x3f); count = 2;
  } else if ((lead & 0xf0) == 0xe0 && i + 2 < text.size()) {
   cp = ((lead & 0x0f) << 12) | ((static_cast<unsigned char>(text[i + 1]) & 0x3f) << 6) |
        (static_cast<unsigned char>(text[i + 2]) & 0x3f); count = 3;
  } else if ((lead & 0xf8) == 0xf0 && i + 3 < text.size()) {
   cp = ((lead & 0x07) << 18) | ((static_cast<unsigned char>(text[i + 1]) & 0x3f) << 12) |
        ((static_cast<unsigned char>(text[i + 2]) & 0x3f) << 6) |
        (static_cast<unsigned char>(text[i + 3]) & 0x3f); count = 4;
  } else { throw std::runtime_error("Invalid UTF-8 while writing SIMISA file"); }
  i += count;
  if (cp == '\\n') { put16('\\r'); put16('\\n'); }
  else if (cp <= 0xffff) put16(cp);
  else { cp -= 0x10000; put16(0xd800 + (cp >> 10)); put16(0xdc00 + (cp & 0x3ff)); }
 }
 if (!out) throw std::runtime_error("Failed while writing file: " + path.string());
}

std::string json_escape(const std::string&s){std::ostringstream o;o<<'"';for(unsigned char c:s){switch(c){case '"':o<<"\\\"";break;case '\\':o<<"\\\\";break;case '\n':o<<"\\n";break;case '\r':o<<"\\r";break;case '\t':o<<"\\t";break;default:if(c<32){const char*h="0123456789abcdef";o<<"\\u00"<<h[c>>4]<<h[c&15];}else o<<char(c);}}o<<'"';return o.str();}
std::string node_to_json(const Node&n,int d){std::ostringstream o;o<<pad(d)<<"{\n"<<pad(d+2)<<"\"name\": "<<json_escape(n.name)<<",\n"<<pad(d+2)<<"\"values\": [";for(size_t i=0;i<n.values.size();++i){if(i)o<<", ";o<<json_escape(n.values[i]);}o<<"],\n"<<pad(d+2)<<"\"children\": [";for(size_t i=0;i<n.children.size();++i)o<<(i?",\n":"\n")<<node_to_json(n.children[i],d+4);if(!n.children.empty())o<<'\n'<<pad(d+2);o<<"]\n"<<pad(d)<<"}";return o.str();}
}
