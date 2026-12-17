#include "msts_rts/simisa.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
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
 return std::string(b.begin()+static_cast<std::ptrdiff_t>(start),b.end());
}
std::vector<Node>parse_simisa(const std::string&text){auto t=tokenize(text);Parser p{t};std::vector<Node>r;while(p.p<t.size()){if(t[p.p]==")"||t[p.p]=="+")throw ParseError("Unexpected token at "+std::to_string(p.p));if(p.p+1<t.size()&&t[p.p+1]=="(")r.push_back(p.node());else{Node n;n.name="_RAW";n.values.push_back(t[p.p++]);r.push_back(std::move(n));}}return r;}
std::vector<Node>parse_file(const std::filesystem::path&path){std::ifstream f(path,std::ios::binary);if(!f)throw std::runtime_error("Cannot open file: "+path.string());std::vector<unsigned char>b((std::istreambuf_iterator<char>(f)),{});return parse_simisa(decode_text(b));}
std::vector<const Node*>find_all(const std::vector<Node>&nodes,const std::string&name){std::vector<const Node*>r;for(auto&n:nodes)collect(n,name,r);return r;}
std::string json_escape(const std::string&s){std::ostringstream o;o<<'"';for(unsigned char c:s){switch(c){case '"':o<<"\\\"";break;case '\\':o<<"\\\\";break;case '\n':o<<"\\n";break;case '\r':o<<"\\r";break;case '\t':o<<"\\t";break;default:if(c<32){const char*h="0123456789abcdef";o<<"\\u00"<<h[c>>4]<<h[c&15];}else o<<char(c);}}o<<'"';return o.str();}
std::string node_to_json(const Node&n,int d){std::ostringstream o;o<<pad(d)<<"{\n"<<pad(d+2)<<"\"name\": "<<json_escape(n.name)<<",\n"<<pad(d+2)<<"\"values\": [";for(size_t i=0;i<n.values.size();++i){if(i)o<<", ";o<<json_escape(n.values[i]);}o<<"],\n"<<pad(d+2)<<"\"children\": [";for(size_t i=0;i<n.children.size();++i)o<<(i?",\n":"\n")<<node_to_json(n.children[i],d+4);if(!n.children.empty())o<<'\n'<<pad(d+2);o<<"]\n"<<pad(d)<<"}";return o.str();}
}
