// SPDX-License-Identifier: GPL-2.0-or-later
// Local, read-only SDL input preview for the browser layout editor.
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#include <SDL3/SDL.h>
#include "core.hpp"
#include "input_devices.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace {
using Clock=std::chrono::steady_clock;
struct Devices {
    std::map<SDL_JoystickID,SDL_Gamepad*> pads;
    std::map<SDL_JoystickID,SDL_Joystick*> wheels;

    void close(){
        for(auto &d:pads)SDL_CloseGamepad(d.second);
        for(auto &d:wheels)SDL_CloseJoystick(d.second);
        pads.clear();wheels.clear();
    }
    ~Devices(){close();}
};
std::string quote(const char *input){
    std::ostringstream out;out<<'"';
    for(const unsigned char ch:std::string(input?input:"Unknown")){
        if(ch=='"'||ch=='\\')out<<'\\'<<char(ch);
        else if(ch<32)out<<"\\u00"<<std::hex<<std::setw(2)<<std::setfill('0')<<int(ch)<<std::dec;
        else out<<char(ch);
    }
    out<<'"';return out.str();
}
template<class F> void array(std::ostream &out,int count,F read){
    out<<'[';for(int i=0;i<count;++i){if(i)out<<',';out<<read(i);}out<<']';
}
std::string snapshot(Devices &d,bool ready,bool includeInput=true){
    if(!ready)return R"({"pads":[],"wheels":[],"error":"SDL unavailable"})";
    SDL_UpdateGamepads();SDL_UpdateJoysticks();
    std::ostringstream out;out.imbue(std::locale::classic());
    out<<"{\"pads\":[";
    int count=0;SDL_JoystickID *raw=SDL_GetGamepads(&count);
    std::vector<SDL_JoystickID> padIds;
    if(raw){for(int i=0;i<count&&i<4;++i)padIds.push_back(raw[i]);SDL_free(raw);}
    for(auto it=d.pads.begin();it!=d.pads.end();){
        if(std::find(padIds.begin(),padIds.end(),it->first)==padIds.end()||!SDL_GamepadConnected(it->second)){
            SDL_CloseGamepad(it->second);it=d.pads.erase(it);
        }else ++it;
    }
    bool first=true;
    for(size_t slot=0;slot<padIds.size();++slot){
        const auto id=padIds[slot];auto it=d.pads.find(id);
        if(it==d.pads.end()){
            if(auto *pad=SDL_OpenGamepad(id))it=d.pads.emplace(id,pad).first;
        }
        if(it==d.pads.end())continue;
        auto *pad=it->second;
        if(!first)out<<',';first=false;
        out<<"{\"slot\":"<<slot<<",\"id\":"<<id<<",\"name\":"<<quote(SDL_GetGamepadName(pad))<<",\"axes\":";
        array(out,SDL_GAMEPAD_AXIS_COUNT,[&](int i){return includeInput?shadows::axis(SDL_GetGamepadAxis(pad,static_cast<SDL_GamepadAxis>(i))):0.f;});
        out<<",\"buttons\":";array(out,SDL_GAMEPAD_BUTTON_COUNT,[&](int i){return includeInput?int(SDL_GetGamepadButton(pad,static_cast<SDL_GamepadButton>(i))):0;});out<<'}';
    }
    out<<"],\"wheels\":[";
    auto wheelIds=shadows::wheel_ids();if(wheelIds.size()>4)wheelIds.resize(4);
    for(auto it=d.wheels.begin();it!=d.wheels.end();){
        if(std::find(wheelIds.begin(),wheelIds.end(),it->first)==wheelIds.end()||!SDL_JoystickConnected(it->second)){
            SDL_CloseJoystick(it->second);it=d.wheels.erase(it);
        }else ++it;
    }
    first=true;
    for(size_t slot=0;slot<wheelIds.size();++slot){
        const auto id=wheelIds[slot];auto it=d.wheels.find(id);
        if(it==d.wheels.end()){
            if(auto *wheel=SDL_OpenJoystick(id))it=d.wheels.emplace(id,wheel).first;
        }
        if(it==d.wheels.end())continue;
        auto *wheel=it->second;
        if(!first)out<<',';first=false;
        out<<"{\"slot\":"<<slot<<",\"id\":"<<id<<",\"name\":"<<quote(SDL_GetJoystickName(wheel))
           <<",\"vendor\":"<<SDL_GetJoystickVendor(wheel)<<",\"product\":"<<SDL_GetJoystickProduct(wheel)
           <<",\"isWheel\":"<<(SDL_GetJoystickTypeForID(id)==SDL_JOYSTICK_TYPE_WHEEL?"true":"false")
           <<",\"axes\":";
        array(out,std::clamp(SDL_GetNumJoystickAxes(wheel),0,32),[&](int i){return includeInput?shadows::axis(SDL_GetJoystickAxis(wheel,i)):0.f;});
        out<<",\"buttons\":";array(out,std::clamp(SDL_GetNumJoystickButtons(wheel),0,128),[&](int i){return includeInput?int(SDL_GetJoystickButton(wheel,i)):0;});
        out<<",\"hats\":";array(out,std::clamp(SDL_GetNumJoystickHats(wheel),0,4),[&](int i){return includeInput?int(SDL_GetJoystickHat(wheel,i)):0;});
        out<<'}';
    }
    out<<"]}";return out.str();
}
bool send_all(SOCKET client,const std::string &data){
    size_t offset=0;
    while(offset<data.size()){
        const int count=send(client,data.data()+offset,int(std::min<size_t>(data.size()-offset,65536)),0);
        if(count<=0)return false;offset+=size_t(count);
    }
    return true;
}
void respond(SOCKET client,const std::string &status,const char *type,const std::string &body){
    std::ostringstream headers;
    headers<<"HTTP/1.1 "<<status<<"\r\nContent-Type: "<<type<<"\r\nContent-Length: "<<body.size()
        <<"\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer"
        <<"\r\nContent-Security-Policy: default-src 'self'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline'; img-src 'self' data: blob:; connect-src 'self'; object-src 'none'; frame-ancestors 'none'; base-uri 'none'"
        <<"\r\nConnection: close\r\n\r\n";
    if(send_all(client,headers.str()))send_all(client,body);
}
std::string token(){
    std::random_device rng;std::ostringstream result;
    for(int i=0;i<4;++i)result<<std::hex<<std::setw(8)<<std::setfill('0')<<rng();
    return result.str();
}
}
int wmain(int argc,wchar_t **argv){
    const bool noBrowser=argc>1&&std::wstring(argv[1])==L"--no-browser";
    wchar_t filename[32768]{};
    const DWORD n=GetModuleFileNameW(nullptr,filename,DWORD(std::size(filename)));
    if(!n||n==std::size(filename))return 1;
    auto path=std::filesystem::path(filename).parent_path()/L"layout-editor.html";
    std::ifstream file(path,std::ios::binary);
    if(!file){std::cerr<<"layout-editor.html must be in the same folder.\n";return 1;}
    std::string html((std::istreambuf_iterator<char>(file)),{});
    if(html.empty()||html.size()>2*1024*1024)return 1;
    WSADATA wsa{};if(WSAStartup(MAKEWORD(2,2),&wsa)!=0)return 2;
    const SOCKET server=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(server==INVALID_SOCKET){WSACleanup();return 2;}
    sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);addr.sin_port=htons(18765);
    BOOL exclusive=TRUE;setsockopt(server,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<const char*>(&exclusive),sizeof(exclusive));
    if(bind(server,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))!=0||listen(server,8)!=0){
        std::cerr<<"Local editor port 18765 is unavailable. Close the previous Live Editor window.\n";
        closesocket(server);WSACleanup();return 3;
    }
    int length=sizeof(addr);getsockname(server,reinterpret_cast<sockaddr*>(&addr),&length);
    const std::string base="/"+token()+"/",url="http://127.0.0.1:"+std::to_string(ntohs(addr.sin_port))+base;
    const std::string expectedHost="Host: 127.0.0.1:"+std::to_string(ntohs(addr.sin_port))+"\r\n";
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    const bool ready=SDL_InitSubSystem(SDL_INIT_GAMEPAD|SDL_INIT_JOYSTICK);
    if(ready){SDL_SetGamepadEventsEnabled(false);SDL_SetJoystickEventsEnabled(false);}
    std::cout<<"Shadows Input Live Editor\n"<<url<<"\nClose this window to stop the local preview.\n"<<std::flush;
    if(!noBrowser){
        const std::wstring wide(url.begin(),url.end());
        ShellExecuteW(nullptr,L"open",wide.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    }
    Devices devices;auto last=Clock::now();
    for(;;){
        fd_set readers;FD_ZERO(&readers);FD_SET(server,&readers);timeval timeout{0,200000};
        const int available=select(0,&readers,nullptr,nullptr,&timeout);
        if(Clock::now()-last>std::chrono::seconds(2))devices.close();
        if(available<0)break;
        if(available==0)continue;
        const SOCKET client=accept(server,nullptr,nullptr);if(client==INVALID_SOCKET)continue;
        DWORD socketTimeout=400;
        setsockopt(client,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&socketTimeout),sizeof(socketTimeout));
        setsockopt(client,SOL_SOCKET,SO_SNDTIMEO,reinterpret_cast<const char*>(&socketTimeout),sizeof(socketTimeout));
        std::string request;char chunk[1024];const auto begin=Clock::now();
        while(request.size()<8192&&Clock::now()-begin<std::chrono::seconds(1)&&request.find("\r\n\r\n")==std::string::npos){
            int received=recv(client,chunk,sizeof(chunk),0);if(received<=0)break;request.append(chunk,received);
        }
        std::istringstream line(request);std::string method,target,protocol;line>>method>>target>>protocol;
        if(method!="GET"||request.find(expectedHost)==std::string::npos||request.find("Sec-Fetch-Site: cross-site")!=std::string::npos){
            respond(client,"403 Forbidden","text/plain","Forbidden");
        }else if(target==base){
            respond(client,"200 OK","text/html; charset=utf-8",html);
        }else if(target==base+"devices"){
            last=Clock::now();respond(client,"200 OK","application/json",snapshot(devices,ready,false));
        }else if(target==base+"input"){
            last=Clock::now();respond(client,"200 OK","application/json",snapshot(devices,ready));
        }else respond(client,"404 Not Found","text/plain","Not found");
        closesocket(client);
    }
    devices.close();if(ready)SDL_QuitSubSystem(SDL_INIT_GAMEPAD|SDL_INIT_JOYSTICK);
    closesocket(server);WSACleanup();return 0;
}
