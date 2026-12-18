#define NOMINMAX
#if defined(_MSC_VER)
#pragma execution_character_set("utf-8")
#endif
#include <windows.h>
#include <shlobj.h>
#include <commctrl.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <algorithm>
#include <set>
#include "msts_rts/analyze.hpp"
#include "msts_rts/convert.hpp"
#include "msts_rts/simisa.hpp"
#include "msts_rts/registry.hpp"
#include <cwctype>

namespace fs = std::filesystem;
namespace {
constexpr int ID_SOURCE=1001, ID_OUTPUT=1002, ID_BROWSE_SOURCE=1003, ID_BROWSE_OUTPUT=1004,
              ID_SCAN=1005, ID_ANALYZE=1006, ID_FILES=1007, ID_STATUS=1008, ID_CONVERT=1009, ID_REGISTRY=1010;
HWND g_source{},g_output{},g_files{},g_status{},g_analyze{},g_convert{};
HFONT g_ui_font{};
std::vector<fs::path> g_found;
std::wstring widen(const std::string& s) {
    if(s.empty()) return {};
    int n=MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0);
    std::wstring out(n,L'\0'); MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),out.data(),n); return out;
}
std::string utf8(const std::wstring& s) {
    if(s.empty()) return {};
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0,nullptr,nullptr);
    std::string out(n,'\0'); WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),out.data(),n,nullptr,nullptr); return out;
}
std::wstring control_text(HWND h) { int n=GetWindowTextLengthW(h); std::wstring s(n+1,L'\0'); GetWindowTextW(h,s.data(),n+1); s.resize(n); return s; }
void status(const std::wstring& s) { SetWindowTextW(g_status,s.c_str()); }
void browse(HWND edit) {
    BROWSEINFOW bi{}; bi.hwndOwner=GetActiveWindow(); bi.lpszTitle=L"Виберіть папку"; bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE id=SHBrowseForFolderW(&bi);
    if(id) { wchar_t path[MAX_PATH]{}; if(SHGetPathFromIDListW(id,path)) SetWindowTextW(edit,path); CoTaskMemFree(id); }
}
void scan() {
    g_found.clear(); SendMessageW(g_files,LB_RESETCONTENT,0,0);
    fs::path root(control_text(g_source));
    if(!fs::is_directory(root)) { status(L"Вкажіть наявну папку маршруту MSTS."); return; }
    const std::vector<std::wstring> exts={L".act",L".srv",L".pat",L".con",L".trf"};
    std::set<fs::path> seen;
    auto scan_folder=[&](const fs::path& folder) {
        if(!fs::is_directory(folder)) return;
        std::error_code ec;
        fs::recursive_directory_iterator it(folder,fs::directory_options::skip_permission_denied,ec), finish;
        for(;it!=finish;it.increment(ec)) {
            if(ec) { ec.clear(); continue; }
            if(!it->is_regular_file(ec)) continue;
            auto ext=it->path().extension().wstring();
            std::transform(ext.begin(),ext.end(),ext.begin(),[](wchar_t ch){return (wchar_t)towlower(ch);});
            if(std::find(exts.begin(),exts.end(),ext)==exts.end()) continue;
            auto full=it->path().lexically_normal();
            if(!seen.insert(full).second) continue;
            g_found.push_back(full);
            auto rel=full.lexically_relative(root);
            std::wstring display=rel.empty()?full.wstring():rel.wstring();
            SendMessageW(g_files,LB_ADDSTRING,0,(LPARAM)display.c_str());
        }
    };
    scan_folder(root);
    // Consists are normally stored beside ROUTES, outside an individual route folder.
    const fs::path game_root = root.filename()==L"ROUTES" ? root.parent_path() :
        (root.parent_path().filename()==L"ROUTES" ? root.parent_path().parent_path() : root);
    scan_folder(game_root/L"TRAINS"/L"CONSISTS");
    wchar_t msg[220];
    const auto count_ext=[&](const wchar_t* wanted) {
        return std::count_if(g_found.begin(),g_found.end(),[&](const fs::path& p){
            auto e=p.extension().wstring();
            std::transform(e.begin(),e.end(),e.begin(),[](wchar_t ch){return (wchar_t)towlower(ch);});
            return e==wanted;
        });
    };
    swprintf_s(msg,L"Файлів: %zu | ACT: %zu | SRV: %zu | PAT: %zu | CON: %zu | TRF: %zu",
        g_found.size(),count_ext(L".act"),count_ext(L".srv"),count_ext(L".pat"),count_ext(L".con"),count_ext(L".trf"));
    status(msg);
    EnableWindow(g_analyze,TRUE); EnableWindow(g_convert,TRUE);
}
void convert_activities() {
    fs::path outRoot(control_text(g_output));
    if(outRoot.empty()) { status(L"Виберіть папку для результатів."); return; }
    std::error_code ec; fs::create_directories(outRoot,ec);
    if(ec) { status(L"Не вдалося створити папку результату."); return; }
    size_t ok=0,failed=0,warnings=0;
    for(const auto& p:g_found) {
        auto ext=p.extension().wstring(); std::transform(ext.begin(),ext.end(),ext.begin(),::towlower);
        if(ext!=L".act") continue;
        try {
            auto tree=msts_rts::parse_file(p);
            fs::path routeRoot(control_text(g_source));
            const auto headers=msts_rts::find_all(tree,"Tr_Activity_Header");
            if(!headers.empty()) {
                if(const auto* routeId=headers.front()->first("RouteID")) {
                    const fs::path routeFolder(routeId->scalar());
                    const fs::path candidate=routeRoot/routeFolder;
                    if(fs::is_directory(candidate)) routeRoot=candidate;
                }
            }
            auto converted=msts_rts::convert_legacy_activity(tree,routeRoot,outRoot);
            if(converted.nodes.empty()) throw std::runtime_error("unsupported ACT structure");
            auto dest=outRoot/(p.stem().wstring()+L".rts.act");
            msts_rts::write_simisa_file(dest,converted.nodes);
            msts_rts::write_conversion_report(fs::path(dest.wstring()+L".warnings.txt"),converted);
            warnings+=converted.warnings.size(); ++ok;
        } catch(...) { ++failed; }
    }
    wchar_t msg[220]; swprintf_s(msg,L"Експорт завершено. ACT: %zu; помилок: %zu; попереджень: %zu. Перевірте .warnings.txt та залежності маршруту.",ok,failed,warnings);
    status(msg);
}
void analyze_activities() {
    fs::path outRoot(control_text(g_output));
    if(outRoot.empty()) { status(L"Виберіть папку для результатів."); return; }
    std::error_code ec; fs::create_directories(outRoot,ec);
    if(ec) { status(L"Не вдалося створити папку результату."); return; }
    size_t ok=0,failed=0;
    for(const auto& p:g_found) {
        auto ext=p.extension().wstring(); std::transform(ext.begin(),ext.end(),ext.begin(),::towlower);
        if(ext!=L".act") continue;
        try {
            auto tree=msts_rts::parse_file(p);
            auto report=msts_rts::analyze_activity_json(tree,utf8(p.filename().wstring()));
            auto dest=outRoot/(p.stem().wstring()+L".analysis.json");
            std::ofstream f(dest,std::ios::binary|std::ios::trunc);
            f<<report; if(!f) throw std::runtime_error("write failed"); ++ok;
        } catch(...) { ++failed; }
    }
    wchar_t msg[180]; swprintf_s(msg,L"Аналіз завершено. Звітів: %zu; помилок: %zu. Це діагностика, не RTS-конвертація.",ok,failed);
    status(msg);
}
LRESULT CALLBACK wndproc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_CREATE) {
        g_ui_font=CreateFontW(-17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
        auto make=[&](const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id){
            HWND control=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,x,y,w,h,hwnd,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
            if(g_ui_font) SendMessageW(control,WM_SETFONT,(WPARAM)g_ui_font,TRUE);
            return control;
        };
        make(L"STATIC",L"Папка маршруту MSTS (ROUTES або окрема папка маршруту):",0,18,14,590,22,0);
        g_source=make(L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL,18,38,500,28,ID_SOURCE);
        make(L"BUTTON",L"Огляд...",BS_PUSHBUTTON,526,38,88,28,ID_BROWSE_SOURCE);
        make(L"BUTTON",L"Знайти в реєстрі",BS_PUSHBUTTON,622,38,118,28,ID_REGISTRY);
        make(L"STATIC",L"Папка результатів (сюди запишуться ACT, CON, PAT і звіти):",0,18,78,590,22,0);
        g_output=make(L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL,18,102,596,28,ID_OUTPUT);
        make(L"BUTTON",L"Огляд...",BS_PUSHBUTTON,622,102,118,28,ID_BROWSE_OUTPUT);
        make(L"BUTTON",L"Знайти файли маршруту",BS_PUSHBUTTON,18,146,180,34,ID_SCAN);
        g_analyze=make(L"BUTTON",L"Аналізувати ACT",BS_PUSHBUTTON,208,146,160,34,ID_ANALYZE);
        g_convert=make(L"BUTTON",L"Конвертувати сценарії",BS_PUSHBUTTON,378,146,190,34,ID_CONVERT);
        EnableWindow(g_analyze,FALSE); EnableWindow(g_convert,FALSE);
        g_files=make(L"LISTBOX",L"",WS_BORDER|WS_VSCROLL|LBS_NOTIFY,18,192,722,300,ID_FILES);
        g_status=make(L"STATIC",L"Вкажіть папку маршруту або знайдіть ROUTES через реєстр MSTS.",SS_LEFT,18,500,722,48,ID_STATUS);
        if(auto routes=msts_rts::find_msts_route_folder()) SetWindowTextW(g_source,routes->c_str());
        wchar_t docs[MAX_PATH]{};
        if(SUCCEEDED(SHGetFolderPathW(hwnd,CSIDL_PERSONAL,nullptr,SHGFP_TYPE_CURRENT,docs)))
            SetWindowTextW(g_output,(fs::path(docs)/L"OpenRTS-Converted").c_str());
        return 0;
    }
    if(msg==WM_COMMAND) {
        switch(LOWORD(wp)) {
        case ID_BROWSE_SOURCE: browse(g_source); break;
        case ID_BROWSE_OUTPUT: browse(g_output); break;
        case ID_REGISTRY: {
            if(auto routes=msts_rts::find_msts_route_folder()) {
                SetWindowTextW(g_source,routes->c_str());
                status(L"Знайдено папку ROUTES у реєстрі MSTS. Натисніть «Знайти файли маршруту».");
            } else status(L"Папку MSTS у реєстрі не знайдено. Виберіть її вручну.");
            break;
        }
        case ID_SCAN: scan(); break;
        case ID_ANALYZE: analyze_activities(); break;
        case ID_CONVERT: convert_activities(); break;
        } return 0;
    }
    if(msg==WM_DESTROY) { if(g_ui_font) DeleteObject(g_ui_font); PostQuitMessage(0); return 0; }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show) {
    INITCOMMONCONTROLSEX icc{sizeof(icc),ICC_STANDARD_CLASSES}; InitCommonControlsEx(&icc);
    const wchar_t cls[]=L"MstsRtsConverterWindow";
    WNDCLASSW wc{}; wc.lpfnWndProc=wndproc; wc.hInstance=instance; wc.lpszClassName=cls;
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW); wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
    if(!RegisterClassW(&wc)) return 1;
    HWND hwnd=CreateWindowExW(0,cls,L"MSTS → OpenRTS — Конвертер сценаріїв",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,760,590,nullptr,nullptr,instance,nullptr);
    if(!hwnd) return 1;
    ShowWindow(hwnd,show); UpdateWindow(hwnd);
    MSG m; while(GetMessageW(&m,nullptr,0,0)>0) { TranslateMessage(&m); DispatchMessageW(&m); }
    return (int)m.wParam;
}
