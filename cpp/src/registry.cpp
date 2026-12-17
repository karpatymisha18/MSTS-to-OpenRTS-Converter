#include "msts_rts/registry.hpp"
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <array>
#endif
namespace msts_rts {
std::optional<std::filesystem::path>find_msts_route_folder(){
#ifdef _WIN32
const wchar_t*keys[]={L"SOFTWARE\\Microsoft\\Microsoft Games\\Train Simulator\\1.0",L"SOFTWARE\\WOW6432Node\\Microsoft\\Microsoft Games\\Train Simulator\\1.0"};for(auto key:keys){HKEY h{};if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,key,0,KEY_READ,&h)!=ERROR_SUCCESS)continue;std::array<wchar_t,32768>b{};DWORD size=DWORD(b.size()*sizeof(wchar_t)),type=0;LONG rc=RegQueryValueExW(h,L"Path",nullptr,&type,reinterpret_cast<BYTE*>(b.data()),&size);RegCloseKey(h);if(rc==ERROR_SUCCESS&&(type==REG_SZ||type==REG_EXPAND_SZ)){auto routes=std::filesystem::path(b.data())/L"ROUTES";if(std::filesystem::exists(routes))return routes;}}
#endif
return std::nullopt;}
}
