// SPDX-License-Identifier: GPL-2.0-or-later
// Shadows Input — Shadows Captains
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <SDL3/SDL.h>
#include <obs-module.h>
#include <graphics/graphics.h>
#include <QColor>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QTimer>
#include <QStringList>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <vector>
#include "core.hpp"
#include "appearance.hpp"
#include "game_presets.hpp"
#include "game_themes.hpp"
#include "input_devices.hpp"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("shadows-input", "en-US")
MODULE_EXPORT const char *obs_module_description(void)
{ return "Shadows Input — local input overlay by Shadows Captains"; }

namespace {
constexpr char ID[]="shadows_input_overlay_v1";
constexpr int MAX_CANVAS=2048;
// These numbers are persisted in OBS scenes. Keep them independent of menu order.
enum DeviceMode : int {
    KeyboardOnly=0, MouseOnly=1, GamepadOnly=2, Combined=3,
    SteeringOnly=4, CombinedWheel=5, KeyboardMouse=6
};
enum Kind { KEY, MOUSE, WHEEL, PAD, STICK, TRIGGER, LABEL, STEERING, PEDAL, JOYBUTTON, JOYHAT };
struct Item {
    Kind kind=KEY;
    int code=0;
    QRectF rect;
    QString label;
    QImage normal, pressed;
    bool inverted=false;
    float axisMin=-1.f,axisCenter=0.f,axisMax=1.f;
    int rotation=0;
    int deviceSlot=-1,deviceVendor=-1,deviceProduct=-1;
    QString deviceName;
};
struct Layout {
    int w=480,h=250;
    std::vector<Item> items;
    int design=-1;
    QString gameId;
    QColor idle,active,text;
};
struct Pad {
    bool connected=false;
    std::array<bool,SDL_GAMEPAD_BUTTON_COUNT> b{};
    std::array<int,SDL_GAMEPAD_AXIS_COUNT> a{};
};
constexpr int MAX_WHEEL_AXES=32,MAX_WHEEL_BUTTONS=128,MAX_WHEEL_HATS=4;
struct WheelState {
    bool connected=false;
    int axes=0,buttons=0,hats=0;
    int vendor=0,product=0;
    QString name;
    std::array<int,MAX_WHEEL_AXES> a{};
    std::array<bool,MAX_WHEEL_BUTTONS> b{};
    std::array<Uint8,MAX_WHEEL_HATS> h{};
};
struct Config {
    bool enabled=true, onlyLive=false;
    DeviceMode mode=KeyboardOnly;
    int keyboard=0, padType=0, slot=0, opacity=100, deadzone=15, fps=30;
    QColor idle{24,29,42,220}, active{124,72,255,255}, text{245,247,255,255};
    int language=shadows::English, design=shadows::Custom;
    int wheelSlot=0,rotation=900;
    bool isCustom=false, translateCustom=false;
    Layout layout;
    QString error;
};
struct Source {
    obs_source_t *source=nullptr;
    std::mutex lock;
    Config cfg;
    gs_texture_t *texture=nullptr;
    uint32_t tw=0,th=0;
    QImage previous;
    uint64_t last=0, revision=0, drawnRevision=~uint64_t(0);
};
std::atomic<uint64_t> wheelUp{0},wheelDown{0},wheelRequest{0},padRequest{0};
std::atomic<uint64_t> steeringRequest{0};
std::mutex wheelsLock;
std::array<WheelState,4> wheels{};
std::map<SDL_JoystickID,SDL_Joystick*> wheelDevices;
std::mutex padsLock;
std::array<Pad,4> pads{};
std::map<SDL_JoystickID,SDL_Gamepad*> devices;
QTimer *timer=nullptr;
HHOOK hook=nullptr;
bool sdlReady=false, hookWarned=false;

bool recent(uint64_t t,uint64_t now){return t!=0 && now-t<250;}
LRESULT CALLBACK mouse_hook(int n,WPARAM msg,LPARAM data) {
    if(n==HC_ACTION && msg==WM_MOUSEWHEEL && recent(wheelRequest.load(),GetTickCount64())){
        const auto *m=reinterpret_cast<const MSLLHOOKSTRUCT*>(data);
        const short delta=static_cast<short>(HIWORD(m->mouseData));
        if(delta>0) wheelUp.store(GetTickCount64()+150);
        else if(delta<0) wheelDown.store(GetTickCount64()+150);
    }
    return CallNextHookEx(nullptr,n,msg,data);
}
void close_pads(){
    for(auto &v:devices) SDL_CloseGamepad(v.second);
    devices.clear();
    std::lock_guard<std::mutex> l(padsLock); pads={};
}
using shadows::wheel_ids;
void close_wheels(){
    for(auto &device:wheelDevices)SDL_CloseJoystick(device.second);
    wheelDevices.clear();
    std::lock_guard<std::mutex> lock(wheelsLock);wheels={};
}
void poll_wheels(uint64_t now){
    if(!recent(steeringRequest.load(),now)){
        if(!wheelDevices.empty())close_wheels();
        return;
    }
    SDL_UpdateJoysticks();
    auto ids=wheel_ids();
    if(ids.size()>wheels.size())ids.resize(wheels.size());
    for(auto it=wheelDevices.begin();it!=wheelDevices.end();){
        if(!SDL_JoystickConnected(it->second)||std::find(ids.begin(),ids.end(),it->first)==ids.end()){
            SDL_CloseJoystick(it->second);it=wheelDevices.erase(it);
        }else ++it;
    }
    std::array<WheelState,4> next{};
    for(size_t n=0;n<ids.size();++n){
        auto it=wheelDevices.find(ids[n]);
        if(it==wheelDevices.end()){
            if(auto *device=SDL_OpenJoystick(ids[n]))it=wheelDevices.emplace(ids[n],device).first;
        }
        if(it==wheelDevices.end())continue;
        auto *device=it->second;auto &state=next[n];
        state.connected=SDL_JoystickConnected(device);
        if(!state.connected)continue;
        state.vendor=SDL_GetJoystickVendor(device);state.product=SDL_GetJoystickProduct(device);
        state.name=QString::fromUtf8(SDL_GetJoystickName(device));
        state.axes=std::clamp(SDL_GetNumJoystickAxes(device),0,MAX_WHEEL_AXES);
        state.buttons=std::clamp(SDL_GetNumJoystickButtons(device),0,MAX_WHEEL_BUTTONS);
        state.hats=std::clamp(SDL_GetNumJoystickHats(device),0,MAX_WHEEL_HATS);
        for(int i=0;i<state.axes;++i)state.a[i]=SDL_GetJoystickAxis(device,i);
        for(int i=0;i<state.buttons;++i)state.b[i]=SDL_GetJoystickButton(device,i);
        for(int i=0;i<state.hats;++i)state.h[i]=SDL_GetJoystickHat(device,i);
    }
    std::lock_guard<std::mutex> lock(wheelsLock);wheels=next;
}
void input_tick(){
    const auto now=GetTickCount64();
    if(recent(wheelRequest.load(),now)){
        if(!hook){
            HMODULE mod=nullptr;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(&mouse_hook),&mod);
            hook=SetWindowsHookExW(WH_MOUSE_LL,mouse_hook,mod,0);
            if(!hook && !hookWarned){blog(LOG_WARNING,"[Shadows Input] Mouse wheel unavailable");hookWarned=true;}
        }
    }else{
        if(hook){UnhookWindowsHookEx(hook);hook=nullptr;}
        wheelUp=0;wheelDown=0;
    }
    if(!sdlReady) return;
    poll_wheels(now);
    if(!recent(padRequest.load(),now)){if(!devices.empty())close_pads();return;}
    SDL_UpdateGamepads();
    int count=0; SDL_JoystickID *ids=SDL_GetGamepads(&count);
    for(auto it=devices.begin();it!=devices.end();){
        if(!SDL_GamepadConnected(it->second)){SDL_CloseGamepad(it->second);it=devices.erase(it);}
        else ++it;
    }
    std::array<Pad,4> next{};
    for(int i=0;ids && i<count && i<4;++i){
        auto it=devices.find(ids[i]);
        if(it==devices.end()){
            if(auto *g=SDL_OpenGamepad(ids[i]))it=devices.emplace(ids[i],g).first;
        }
        if(it==devices.end())continue;
        auto *g=it->second; auto &p=next[i];p.connected=SDL_GamepadConnected(g);
        if(!p.connected)continue;
        for(int j=0;j<SDL_GAMEPAD_BUTTON_COUNT;++j)p.b[j]=SDL_GetGamepadButton(g,static_cast<SDL_GamepadButton>(j));
        for(int j=0;j<SDL_GAMEPAD_AXIS_COUNT;++j)p.a[j]=SDL_GetGamepadAxis(g,static_cast<SDL_GamepadAxis>(j));
    }
    SDL_free(ids);
    std::lock_guard<std::mutex> lock(padsLock);pads=next;
}
QString tr(const char *s){return QString::fromUtf8(obs_module_text(s));}
void add(Layout &l,Kind k,int code,double x,double y,double w,double h,QString label){
    l.items.push_back({k,code,QRectF(x,y,w,h),std::move(label),{},{}});
}
void key(Layout &l,int c,double x,double y,double w,QString s){add(l,KEY,c,x,y,w,42,s);}
Layout gaming(){
    Layout l{440,214,{}};
    const int a=8,b=54,c=100,d=146,e=192,f=238,g=284,h=330;
    key(l,VK_ESCAPE,a,8,42,"Esc");key(l,'1',b,8,42,"1");key(l,'2',c,8,42,"2");key(l,'3',d,8,42,"3");key(l,'4',e,8,42,"4");key(l,'5',f,8,42,"5");key(l,'6',g,8,42,"6");
    key(l,VK_TAB,a,58,65,"Tab");key(l,'Q',80,58,42,"Q");key(l,'W',126,58,42,"W");key(l,'E',172,58,42,"E");key(l,'R',218,58,42,"R");key(l,'T',264,58,42,"T");key(l,'Y',310,58,42,"Y");
    key(l,VK_CAPITAL,a,108,78,"Caps");key(l,'A',94,108,42,"A");key(l,'S',140,108,42,"S");key(l,'D',186,108,42,"D");key(l,'F',232,108,42,"F");key(l,'G',278,108,42,"G");
    key(l,VK_LSHIFT,a,158,78,"Shift");key(l,'Z',94,158,42,"Z");key(l,'X',140,158,42,"X");key(l,'C',186,158,42,"C");key(l,'V',232,158,42,"V");key(l,VK_SPACE,278,158,145,"Space");
    key(l,VK_LCONTROL,335,108,88,"Ctrl");key(l,VK_LMENU,358,58,65,"Alt");key(l,'7',h,8,42,"7");key(l,'8',376,8,47,"8");
    return l;
}
Layout full(){
    Layout l{1080,330,{}};
    auto row=[&](double y,std::initializer_list<std::pair<int,const char*>> keys){
        double x=8;
        for(auto [c,s]:keys){double w=42; if(c==VK_BACK||c==VK_RETURN||c==VK_LSHIFT||c==VK_RSHIFT)w=84;else if(c==VK_TAB||c==VK_CAPITAL||c==VK_LCONTROL||c==VK_RCONTROL||c==VK_LMENU||c==VK_RMENU)w=62;else if(c==VK_SPACE)w=250;key(l,c,x,y,w,QString::fromLatin1(s));x+=w+4;}
    };
    row(8,{{VK_ESCAPE,"Esc"},{VK_F1,"F1"},{VK_F2,"F2"},{VK_F3,"F3"},{VK_F4,"F4"},{VK_F5,"F5"},{VK_F6,"F6"},{VK_F7,"F7"},{VK_F8,"F8"},{VK_F9,"F9"},{VK_F10,"F10"},{VK_F11,"F11"},{VK_F12,"F12"}});
    row(61,{{VK_OEM_3,"`"},{'1',"1"},{'2',"2"},{'3',"3"},{'4',"4"},{'5',"5"},{'6',"6"},{'7',"7"},{'8',"8"},{'9',"9"},{'0',"0"},{VK_OEM_MINUS,"-"},{VK_OEM_PLUS,"="},{VK_BACK,"Back"}});
    row(114,{{VK_TAB,"Tab"},{'Q',"Q"},{'W',"W"},{'E',"E"},{'R',"R"},{'T',"T"},{'Y',"Y"},{'U',"U"},{'I',"I"},{'O',"O"},{'P',"P"},{VK_OEM_4,"["},{VK_OEM_6,"]"},{VK_OEM_5,"\\"}});
    row(167,{{VK_CAPITAL,"Caps"},{'A',"A"},{'S',"S"},{'D',"D"},{'F',"F"},{'G',"G"},{'H',"H"},{'J',"J"},{'K',"K"},{'L',"L"},{VK_OEM_1,";"},{VK_OEM_7,"'"},{VK_RETURN,"Enter"}});
    row(220,{{VK_LSHIFT,"Shift"},{'Z',"Z"},{'X',"X"},{'C',"C"},{'V',"V"},{'B',"B"},{'N',"N"},{'M',"M"},{VK_OEM_COMMA,","},{VK_OEM_PERIOD,"."},{VK_OEM_2,"/"},{VK_RSHIFT,"Shift"}});
    row(273,{{VK_LCONTROL,"Ctrl"},{VK_LWIN,"Win"},{VK_LMENU,"Alt"},{VK_SPACE,"Space"},{VK_RMENU,"Alt"},{VK_RWIN,"Win"},{VK_APPS,"Menu"},{VK_RCONTROL,"Ctrl"}});
    const std::array<int,9> nav={VK_INSERT,VK_HOME,VK_PRIOR,VK_DELETE,VK_END,VK_NEXT,VK_LEFT,VK_DOWN,VK_RIGHT};
    const std::array<const char*,9> names={"Ins","Home","PgUp","Del","End","PgDn","Left","Down","Right"};
    for(int i=0;i<9;++i)key(l,nav[i],710+(i%3)*46,61+(i/3)*53,42,names[i]);
    key(l,VK_UP,756,273,42,"Up");
    key(l,VK_SNAPSHOT,710,8,42,"Prt");key(l,VK_SCROLL,756,8,42,"Scr");key(l,VK_PAUSE,802,8,42,"Pause");
    const int nums[20]={VK_NUMLOCK,VK_DIVIDE,VK_MULTIPLY,VK_SUBTRACT,VK_NUMPAD7,VK_NUMPAD8,VK_NUMPAD9,VK_ADD,VK_NUMPAD4,VK_NUMPAD5,VK_NUMPAD6,0,VK_NUMPAD1,VK_NUMPAD2,VK_NUMPAD3,0,VK_NUMPAD0,VK_DECIMAL,0,0};
    const char *nlabels[20]={"Num","/","*","-","7","8","9","+","4","5","6","","1","2","3","","0",".","",""};
    for(int i=0;i<20;++i)if(nums[i])key(l,nums[i],870+(i%4)*48,61+(i/4)*53,44,nlabels[i]);
    return l;
}
Layout mouse(){
    Layout l{252,214,{}};
    add(l,MOUSE,VK_LBUTTON,8,8,112,84,tr("LeftMouse"));
    add(l,MOUSE,VK_RBUTTON,132,8,112,84,tr("RightMouse"));
    add(l,MOUSE,VK_MBUTTON,8,104,76,48,"MMB");
    add(l,WHEEL,1,88,104,76,48,"Wheel +");
    add(l,WHEEL,-1,168,104,76,48,"Wheel -");
    add(l,MOUSE,VK_XBUTTON1,8,164,112,42,"MB4");
    add(l,MOUSE,VK_XBUTTON2,132,164,112,42,"MB5");
    return l;
}
Layout gamepad(bool ps){
    Layout l{420,244,{}};
    auto b=[&](int c,int x,int y,QString t){add(l,PAD,c,x,y,46,40,t);};
    add(l,TRIGGER,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,12,8,150,26,ps?"L2":"LT");
    add(l,TRIGGER,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,258,8,150,26,ps?"R2":"RT");
    add(l,PAD,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,12,42,150,32,ps?"L1":"LB");
    add(l,PAD,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,258,42,150,32,ps?"R1":"RB");
    b(SDL_GAMEPAD_BUTTON_DPAD_UP,62,82,"↑");b(SDL_GAMEPAD_BUTTON_DPAD_LEFT,12,126,"←");
    b(SDL_GAMEPAD_BUTTON_DPAD_DOWN,62,170,"↓");b(SDL_GAMEPAD_BUTTON_DPAD_RIGHT,112,126,"→");
    b(SDL_GAMEPAD_BUTTON_NORTH,310,82,ps?"△":"Y");b(SDL_GAMEPAD_BUTTON_WEST,260,126,ps?"□":"X");
    b(SDL_GAMEPAD_BUTTON_EAST,360,126,ps?"○":"B");b(SDL_GAMEPAD_BUTTON_SOUTH,310,170,ps?"×":"A");
    add(l,STICK,SDL_GAMEPAD_AXIS_LEFTX,162,116,46,46,"L");add(l,STICK,SDL_GAMEPAD_AXIS_RIGHTX,214,116,46,46,"R");
    add(l,PAD,SDL_GAMEPAD_BUTTON_BACK,165,82,42,28,ps?"Share":"Back");
    add(l,PAD,SDL_GAMEPAD_BUTTON_START,213,82,42,28,ps?"Opt":"Start");
    add(l,PAD,SDL_GAMEPAD_BUTTON_LEFT_STICK,162,170,46,30,"L3");
    add(l,PAD,SDL_GAMEPAD_BUTTON_RIGHT_STICK,214,170,46,30,"R3");
    return l;
}
Layout steering_layout(obs_data_t *settings){
    Layout l{480,264,{}};
    auto axisCode=[&](const char *key){return std::clamp(int(obs_data_get_int(settings,key)),0,MAX_WHEEL_AXES-1);};
    auto invert=[&](const char *key){l.items.back().inverted=obs_data_get_bool(settings,key);};
    add(l,STEERING,axisCode("steer_axis"),8,8,180,180,QString());invert("steer_invert");
    add(l,PEDAL,axisCode("gas_axis"),200,8,84,180,tr("Throttle"));invert("gas_invert");
    add(l,PEDAL,axisCode("brake_axis"),294,8,84,180,tr("Brake"));invert("brake_invert");
    add(l,PEDAL,axisCode("clutch_axis"),388,8,84,180,tr("Clutch"));invert("clutch_invert");
    for(int i=0;i<12;++i)add(l,JOYBUTTON,i,8+(i%8)*58,198+(i/8)*32,52,26,QString::number(i+1));
    for(int i=0;i<4;++i)add(l,JOYHAT,i,240+i*58,230,52,26,QString::fromUtf8(std::array<const char*,4>{"↑","→","↓","←"}[i]));
    return l;
}
void append(Layout &a,Layout b,int x,int y){for(auto &i:b.items){i.rect.translate(x,y);a.items.push_back(std::move(i));}a.w=std::max(a.w,x+b.w);a.h=std::max(a.h,y+b.h);}
Layout preset(DeviceMode mode,int keyboard,bool ps){
    if(mode==MouseOnly)return mouse();
    if(mode==GamepadOnly)return gamepad(ps);
    Layout l=keyboard?full():gaming();
    if(mode==KeyboardOnly)return l;
    append(l,mouse(),l.w+12,0);
    if(mode!=KeyboardMouse)append(l,gamepad(ps),0,l.h+12);
    return l;
}
QImage texture_image(const QString &base,const QString &path){
    if(path.isEmpty())return {};
    QImageReader reader(QFileInfo(base+"/"+path).absoluteFilePath()); 
    if(QFileInfo(path).isAbsolute())reader.setFileName(path);
    const QSize sz=reader.size();
    if(!sz.isValid() || sz.width()>2048 || sz.height()>2048)return {};
    return reader.read();
}
bool parse_layout(const QJsonObject &root,const QString &base,Layout &out){
    Layout l{root["width"].toInt(),root["height"].toInt(),{}};
    if(l.w<32||l.h<32||l.w>MAX_CANVAS||l.h>MAX_CANVAS)return false;
    auto items=root["items"].toArray();if(items.isEmpty()||items.size()>256)return false;
    uint64_t textureBudget=0;
    for(auto v:items){
        if(!v.isObject())return false;
        auto o=v.toObject();const auto kind=o["kind"].toString();Kind k;
        if(kind=="key")k=KEY;else if(kind=="mouse")k=MOUSE;else if(kind=="wheel")k=WHEEL;
        else if(kind=="pad")k=PAD;else if(kind=="stick")k=STICK;else if(kind=="trigger")k=TRIGGER;else if(kind=="label")k=LABEL;
        else if(kind=="steering")k=STEERING;else if(kind=="pedal")k=PEDAL;
        else if(kind=="joybutton")k=JOYBUTTON;else if(kind=="joyhat")k=JOYHAT;else return false;
        int c=o["code"].toInt(-999);
        if((k==KEY&&(c<8||c>254))||(k==MOUSE&&c!=1&&c!=2&&c!=4&&c!=5&&c!=6)||(k==WHEEL&&c!=1&&c!=-1)||(k==PAD&&(c<0||c>=SDL_GAMEPAD_BUTTON_COUNT))||(k==STICK&&c!=0&&c!=2)||(k==TRIGGER&&c!=4&&c!=5))return false;
        if(((k==STEERING||k==PEDAL)&&(c<0||c>=MAX_WHEEL_AXES))||
           (k==JOYBUTTON&&(c<0||c>=MAX_WHEEL_BUTTONS))||
           (k==JOYHAT&&(c<0||c>=MAX_WHEEL_HATS*4)))return false;
        double x=o["x"].toDouble(-1),y=o["y"].toDouble(-1),w=o["w"].toDouble(-1),h=o["h"].toDouble(-1);
        if(!shadows::valid_rect(x,y,w,h,l.w,l.h))return false;
        add(l,k,c,x,y,w,h,o["label"].toString().left(32));
        auto &i=l.items.back();
        i.inverted=o["inverted"].toBool(false);
        if(k>=STEERING){
            i.deviceSlot=o["deviceSlot"].toInt(-1);
            i.deviceVendor=o["deviceVendor"].toInt(-1);
            i.deviceProduct=o["deviceProduct"].toInt(-1);
            i.deviceName=o["deviceName"].toString().left(128);
            if(i.deviceSlot< -1||i.deviceSlot>3||i.deviceVendor< -1||i.deviceVendor>65535||
               i.deviceProduct< -1||i.deviceProduct>65535)return false;
        }
        if(k==STEERING||k==PEDAL){
            i.axisMin=float(o["axisMin"].toDouble(-1.0));
            i.axisMax=float(o["axisMax"].toDouble(1.0));
            i.axisCenter=float(o["axisCenter"].toDouble(0.0));
            if(!std::isfinite(i.axisMin)||!std::isfinite(i.axisMax)||!std::isfinite(i.axisCenter)||
               i.axisMin< -1.f||i.axisMax>1.f||i.axisMax-i.axisMin<.02f||
               (k==STEERING&&(i.axisCenter<=i.axisMin+.005f||i.axisCenter>=i.axisMax-.005f)))return false;
            i.rotation=o["rotation"].toInt(0);
            if(i.rotation!=0&&(i.rotation<90||i.rotation>2160))return false;
        }
        i.normal=texture_image(base,o["normal"].toString());i.pressed=texture_image(base,o["pressed"].toString());
        if((!o["normal"].toString().isEmpty()&&i.normal.isNull())||(!o["pressed"].toString().isEmpty()&&i.pressed.isNull()))return false;
        textureBudget+=uint64_t(i.normal.sizeInBytes())+uint64_t(i.pressed.sizeInBytes());
        if(textureBudget>64*1024*1024)return false;
    }
    const int savedDesign=root["design"].toInt(-1);
    if(savedDesign==shadows::AutoGameDesign||
       (savedDesign>=shadows::Custom&&savedDesign<=shadows::Light)||shadows::game_theme(savedDesign)){
        l.design=savedDesign;
        l.gameId=root["gamePreset"].toString().left(64);
        auto colors=root["colors"].toObject();
        auto readColor=[&](const char *key){return QColor(colors[key].toString());};
        l.idle=readColor("idle");l.active=readColor("active");l.text=readColor("text");
    }
    out=std::move(l);return true;
}
bool custom_layout(const QString &path,Layout &out){
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly)||f.size()>1024*1024)return false;
    QJsonParseError e;const auto doc=QJsonDocument::fromJson(f.readAll(),&e);
    return e.error==QJsonParseError::NoError&&doc.isObject()&&
        parse_layout(doc.object(),QFileInfo(path).absolutePath(),out);
}
bool game_layout(const QString &id,Layout &out){
    for(const auto &preset:shadows::gamePresets){
        if(id!=QString::fromUtf8(preset.id))continue;
        const auto doc=QJsonDocument::fromJson(QByteArray(preset.json));
        return doc.isObject()&&parse_layout(doc.object(),QString(),out);
    }
    return false;
}
QColor color(obs_data_t *s,const char *k){auto c=static_cast<uint32_t>(obs_data_get_int(s,k));return QColor(c&255,(c>>8)&255,(c>>16)&255,(c>>24)&255);}
void update(void *data,obs_data_t *s){
    auto *p=static_cast<Source*>(data);Config c;
    c.enabled=obs_data_get_bool(s,"enabled");c.onlyLive=obs_data_get_bool(s,"only_live");
    c.mode=static_cast<DeviceMode>(std::clamp(int(obs_data_get_int(s,"mode")),int(KeyboardOnly),int(KeyboardMouse)));
    c.keyboard=int(obs_data_get_int(s,"keyboard"));
    c.padType=int(obs_data_get_int(s,"pad_style"));c.slot=std::clamp(int(obs_data_get_int(s,"slot")),0,3);
    c.opacity=std::clamp(int(obs_data_get_int(s,"opacity")),0,100);c.deadzone=std::clamp(int(obs_data_get_int(s,"deadzone")),0,90);c.fps=std::clamp(int(obs_data_get_int(s,"fps")),15,60);
    c.language=std::clamp(int(obs_data_get_int(s,"key_language")),int(shadows::English),int(shadows::Spanish));
    const char *gameId=obs_data_get_string(s,"game_preset");
    c.design=shadows::resolve_design(int(obs_data_get_int(s,"design")),gameId);
    c.translateCustom=obs_data_get_bool(s,"translate_custom");
    c.idle=color(s,"idle");c.active=color(s,"active");c.text=color(s,"text");
    c.wheelSlot=std::clamp(int(obs_data_get_int(s,"wheel_slot")),0,3);
    c.rotation=std::clamp(int(obs_data_get_int(s,"steer_rotation")),90,2160);
    c.layout=c.mode==SteeringOnly?steering_layout(s):preset(c.mode,c.keyboard,c.padType==1);
    if(c.mode==CombinedWheel)append(c.layout,steering_layout(s),0,c.layout.h+12);
    QString path=QString::fromUtf8(obs_data_get_string(s,"layout"));
    if(!path.isEmpty()){
        c.isCustom=custom_layout(path,c.layout);
        if(!c.isCustom)c.error=tr("InvalidLayout");
        else if(obs_data_get_bool(s,"use_layout_design")&&c.layout.design>=0){
            const QByteArray savedGame=c.layout.gameId.toUtf8();
            c.design=shadows::resolve_design(c.layout.design,savedGame.constData());
            if(c.design==shadows::Custom){
                if(c.layout.idle.isValid())c.idle=c.layout.idle;
                if(c.layout.active.isValid())c.active=c.layout.active;
                if(c.layout.text.isValid())c.text=c.layout.text;
            }
        }
    }else if(c.mode!=SteeringOnly&&c.mode!=CombinedWheel&&gameId&&*gameId){
        const QString game=QString::fromUtf8(gameId);
        if(!game_layout(game,c.layout))c.error=tr("InvalidLayout");
        else if(c.mode==KeyboardMouse&&std::none_of(c.layout.items.begin(),c.layout.items.end(),
                [](const Item &i){return i.kind==MOUSE||i.kind==WHEEL;}))
            append(c.layout,mouse(),c.layout.w+12,0);
    }
    std::lock_guard<std::mutex> l(p->lock);p->cfg=std::move(c);++p->revision;
}
HKL foreground_layout(){
    HWND window=GetForegroundWindow();
    DWORD thread=window?GetWindowThreadProcessId(window,nullptr):0;
    return GetKeyboardLayout(thread);
}
int physical_vk(const Item &i, HKL hkl, bool physical){
    if(physical&&i.kind==KEY&&hkl){
        if(const auto *k=shadows::legend(i.code)){
            UINT vk=MapVirtualKeyExW(k->scan,MAPVK_VSC_TO_VK_EX,hkl);
            if(vk>0&&vk<=254)return int(vk);
        }
    }
    return i.code;
}
QString key_label(const Item &i, int language, HKL hkl, bool translate){
    if(i.kind!=KEY||!translate||language==shadows::English)return i.label;
    const auto *k=shadows::legend(i.code);
    if(!k)return i.label;
    if(language==shadows::Auto){
        if(!hkl)return i.label;
        // An empty, synthetic modifier state returns the unshifted legend,
        // not the user's typed text. Bit 2 prevents changes to dead-key state.
        BYTE state[256]{};
        wchar_t out[8]{};
        UINT vk=MapVirtualKeyExW(k->scan,MAPVK_VSC_TO_VK_EX,hkl);
        if(!vk)return i.label;
        int n=ToUnicodeEx(vk,k->scan,state,out,8,4,hkl);
        if(n==0)return i.label;
        QString label=QString::fromWCharArray(out,std::min(n<0?-n:n,8)).toUpper();
        return label.isEmpty()||label.at(0).isSpace()||!label.at(0).isPrint()?i.label:label;
    }
    const char *name=shadows::translated(*k,language);
    if(!name)return i.label;
    QString other=QString::fromUtf8(name);
    if(language==shadows::EnglishRussian||language==shadows::EnglishUkrainian){
        return other==i.label?i.label:i.label+"\n"+other;
    }
    return other;
}
QColor rgba(uint32_t c){return QColor((c>>24)&255,(c>>16)&255,(c>>8)&255,c&255);}
bool pressed(const Item &i,const Pad &p,uint64_t now,int vk){
    switch(i.kind){
    case KEY:case MOUSE: return (GetAsyncKeyState(vk)&0x8000)!=0;
    case WHEEL:return shadows::wheel_active(now,(i.code>0?wheelUp:wheelDown).load());
    case PAD:return p.connected&&p.b[i.code];
    case TRIGGER:return p.connected&&p.a[i.code]>2000;
    case STICK:return p.connected&&std::hypot(shadows::axis(p.a[i.code]),shadows::axis(p.a[i.code+1]))>.15;
    default:return false;
    }
}
QPainterPath key_shape(const QRectF &r,shadows::Frame frame,double radius){
    QPainterPath shape;
    const double corner=std::min({radius,r.width()/3.0,r.height()/3.0});
    const double l=r.left(),t=r.top(),w=r.right(),b=r.bottom();
    if(frame==shadows::Frame::Cut){
        shape.moveTo(l+corner,t);shape.lineTo(w-corner,t);
        shape.lineTo(w,t+corner);shape.lineTo(w,b-corner);
        shape.lineTo(w-corner,b);shape.lineTo(l+corner,b);
        shape.lineTo(l,b-corner);shape.lineTo(l,t+corner);
        shape.closeSubpath();
    }else if(frame==shadows::Frame::Pixel){
        shape.moveTo(l+corner,t);shape.lineTo(w-corner,t);
        shape.lineTo(w-corner,t+corner);shape.lineTo(w,t+corner);
        shape.lineTo(w,b-corner);shape.lineTo(w-corner,b-corner);
        shape.lineTo(w-corner,b);shape.lineTo(l+corner,b);
        shape.lineTo(l+corner,b-corner);shape.lineTo(l,b-corner);
        shape.lineTo(l,t+corner);shape.lineTo(l+corner,t+corner);
        shape.closeSubpath();
    }else{
        const double round=frame==shadows::Frame::Pill?std::min(r.width(),r.height())*.38:corner;
        shape.addRoundedRect(r,round,round);
    }
    return shape;
}

void draw_game_key(QPainter &painter,const QRectF &r,const shadows::GameTheme &game,
                   const QColor &fill,const QColor &edge,bool down){
    const auto &theme=game.theme;
    const auto shape=key_shape(r,game.frame,theme.radius);
    painter.save();
    if(theme.shadow){
        painter.setPen(Qt::NoPen);painter.setBrush(QColor(0,0,0,105));
        painter.translate(0,2);
        painter.drawPath(shape);
        painter.translate(0,-2);
    }
    if(theme.glow&&down){
        QColor glow=edge;glow.setAlpha(92);
        painter.setPen(QPen(glow,5));painter.setBrush(Qt::NoBrush);
        painter.drawPath(shape);
    }

    QLinearGradient gradient(r.topLeft(),r.bottomLeft());
    gradient.setColorAt(0,fill.lighter(down?108:122));
    gradient.setColorAt(1,fill.darker(down?104:128));
    painter.setPen(QPen(edge,theme.line));painter.setBrush(gradient);
    painter.drawPath(shape);

    // Decorative accents remain inside the key and leave the legend readable.
    painter.setClipPath(shape,Qt::IntersectClip);
    QColor accent=edge;accent.setAlpha(down?200:145);
    painter.setPen(Qt::NoPen);painter.setBrush(accent);
    const double inset=std::min(4.0,std::min(r.width(),r.height())*.1);
    if(game.frame==shadows::Frame::Stripe){
        painter.drawRoundedRect(QRectF(r.left()+inset,r.top()+inset,
            r.width()-2*inset,std::max(1.0,std::min(3.0,r.height()*.12))),1,1);
    }else if(game.frame==shadows::Frame::Rail){
        painter.drawRect(QRectF(r.left()+inset,r.bottom()-inset-2,
            r.width()-2*inset,2));
    }else if(game.frame==shadows::Frame::Bevel||game.frame==shadows::Frame::Pixel){
        const double rim=std::min(3.0,r.height()*.12);
        painter.fillRect(QRectF(r.left()+inset,r.top()+inset,r.width()-2*inset,rim),fill.lighter(155));
        painter.fillRect(QRectF(r.left()+inset,r.bottom()-inset-rim,r.width()-2*inset,rim),fill.darker(175));
    }else if(game.frame==shadows::Frame::Inset){
        painter.setBrush(Qt::NoBrush);painter.setPen(QPen(accent,1));
        const auto inner=r.adjusted(inset,inset,-inset,-inset);
        painter.drawRoundedRect(inner,std::max(1,theme.radius-2),std::max(1,theme.radius-2));
    }
    painter.restore();
}
float wheel_axis(const WheelState &wheel,const Item &item,bool pedal){
    if(!wheel.connected||item.code<0||item.code>=wheel.axes)return 0.f;
    const float raw=shadows::axis(wheel.a[item.code]);
    return shadows::calibrated_axis(raw,item.axisMin,item.axisCenter,item.axisMax,pedal,item.inverted);
}
bool wheel_pressed(const Item &item,const WheelState &wheel){
    if(!wheel.connected)return false;
    if(item.kind==JOYBUTTON)return item.code>=0&&item.code<wheel.buttons&&wheel.b[item.code];
    if(item.kind==JOYHAT){
        static constexpr Uint8 directions[]={SDL_HAT_UP,SDL_HAT_RIGHT,SDL_HAT_DOWN,SDL_HAT_LEFT};
        return item.code>=0&&item.code/4<wheel.hats&&(wheel.h[item.code/4]&directions[item.code%4]);
    }
    if(item.kind==STEERING)return std::abs(wheel_axis(wheel,item,false))>.04f;
    if(item.kind==PEDAL)return wheel_axis(wheel,item,true)>.04f;
    return false;
}
void draw_steering(QPainter &p,const QRectF &r,float value,int rotation,const QColor &idle,const QColor &active,const QColor &text){
    p.save();
    const double radius=std::max(2.0,std::min(r.width(),r.height())*.38);
    const QPointF center(r.center().x(),r.center().y()-r.height()*.06);
    const double angle=value*rotation*.5;
    p.translate(center);p.rotate(angle);
    p.setBrush(Qt::NoBrush);p.setPen(QPen(idle.lighter(175),std::max(2.0,radius*.20),Qt::SolidLine,Qt::RoundCap));
    p.drawEllipse(QPointF(0,0),radius,radius);
    p.setPen(QPen(text,std::max(1.0,radius*.105),Qt::SolidLine,Qt::RoundCap));
    p.drawLine(QPointF(-radius*.82,0),QPointF(radius*.82,0));
    p.drawLine(QPointF(0,0),QPointF(0,radius*.82));
    p.setBrush(idle.darker(180));p.setPen(QPen(active,1.5));p.drawEllipse(QPointF(0,0),radius*.28,radius*.28);
    p.setPen(QPen(active,std::max(2.0,radius*.13),Qt::SolidLine,Qt::RoundCap));
    p.drawLine(QPointF(0,-radius*.88),QPointF(0,-radius*1.07));
    p.restore();
    p.setPen(text);QFont font("Segoe UI");font.setPixelSize(std::clamp(int(r.height()*.085),8,18));p.setFont(font);
    p.drawText(QRectF(r.left(),r.bottom()-r.height()*.13,r.width(),r.height()*.12),
               Qt::AlignCenter,QString::number(int(std::round(angle)))+QString::fromUtf8("°"));
}
const WheelState &wheel_for_item(const Item &item,int defaultSlot,const std::array<WheelState,4> &states){
    static const WheelState disconnected{};
    const int fallback=item.deviceSlot>=0?item.deviceSlot:defaultSlot;
    const bool identified=(item.deviceVendor>0&&item.deviceProduct>=0)||!item.deviceName.isEmpty();
    if(!identified)return states[fallback];
    auto matches=[&](const WheelState &state){
        if(!state.connected)return false;
        if(item.deviceVendor>0&&item.deviceProduct>=0)
            return state.vendor==item.deviceVendor&&state.product==item.deviceProduct;
        return state.name.compare(item.deviceName,Qt::CaseInsensitive)==0;
    };
    if(matches(states[fallback])&&(item.deviceName.isEmpty()||
       states[fallback].name.compare(item.deviceName,Qt::CaseInsensitive)==0))return states[fallback];
    for(const auto &state:states)
        if(matches(state)&&state.name.compare(item.deviceName,Qt::CaseInsensitive)==0)return state;
    if(matches(states[fallback]))return states[fallback];
    for(const auto &state:states)if(matches(state))return state;
    return disconnected;
}
QImage paint(const Config &c,const Pad &pad,const std::array<WheelState,4> &wheelStates,uint64_t now){
    QImage img(c.layout.w,c.layout.h,QImage::Format_ARGB32_Premultiplied);img.fill(Qt::transparent);
    QPainter painter(&img);painter.setRenderHint(QPainter::Antialiasing);painter.setOpacity(c.opacity/100.0);
    const bool translate=!c.isCustom||c.translateCustom;
    HKL hkl=translate?foreground_layout():nullptr;
    const auto *gameTheme=shadows::game_theme(c.design);
    const auto *theme=shadows::theme_for_design(c.design);
    const QColor idle=theme?rgba(theme->idle):c.idle, active=theme?rgba(theme->active):c.active;
    const QColor text=theme?rgba(theme->text):c.text;
    for(const Item &i:c.layout.items){
        const QRectF r=i.rect.adjusted(1,1,-1,-1);
        const auto &wheel=wheel_for_item(i,c.wheelSlot,wheelStates);
        const bool down=i.kind>=STEERING?wheel_pressed(i,wheel):pressed(i,pad,now,physical_vk(i,hkl,translate));
        const QImage &skin=down&&!i.pressed.isNull()?i.pressed:i.normal;
        if(!skin.isNull()){painter.drawImage(r,skin);continue;}
        if(i.kind!=LABEL){
            const double rad=theme?theme->radius:7;
            const QColor edge=theme?rgba(down?theme->activeBorder:theme->border):(down?active.lighter(150):idle.lighter(155));
            if(gameTheme){
                draw_game_key(painter,r,*gameTheme,down?active:idle,edge,down);
            }else{
                if(theme&&theme->shadow){
                    painter.setPen(Qt::NoPen);painter.setBrush(QColor(0,0,0,110));
                    painter.drawRoundedRect(r.translated(0,2),rad,rad);
                }
                if(theme&&theme->glow&&down){
                    QColor glow=edge;glow.setAlpha(80);
                    painter.setPen(QPen(glow,5));painter.setBrush(Qt::NoBrush);
                    painter.drawRoundedRect(r,rad,rad);
                }
                painter.setPen(QPen(edge,theme?double(theme->line):1.5));painter.setBrush(down?active:idle);
                painter.drawRoundedRect(r,rad,rad);
            }
        }
        if(i.kind==STEERING){
            draw_steering(painter,r,wheel_axis(wheel,i,false),i.rotation?i.rotation:c.rotation,idle,active,text);
        }else if(i.kind==PEDAL){
            const float value=wheel_axis(wheel,i,true);
            auto track=r.adjusted(r.width()*.18,r.height()*.14,-r.width()*.18,-r.height()*.22);
            painter.setPen(Qt::NoPen);painter.setBrush(idle.darker(180));painter.drawRoundedRect(track,4,4);
            if(value>0){
                auto fill=track;fill.setTop(track.bottom()-track.height()*value);
                painter.setBrush(active);painter.drawRoundedRect(fill,4,4);
            }
            painter.setPen(down&&theme?rgba(theme->activeText):text);
            QFont font("Segoe UI");font.setPixelSize(std::clamp(int(r.width()*.17),8,17));painter.setFont(font);
            painter.drawText(QRectF(r.left(),r.top(),r.width(),r.height()*.14),Qt::AlignCenter,i.label);
            painter.drawText(QRectF(r.left(),track.bottom(),r.width(),r.bottom()-track.bottom()),Qt::AlignCenter,QString::number(int(std::round(value*100)))+"%");
        }else if(i.kind==STICK){
            const auto v=shadows::stick(pad.a[i.code],pad.a[i.code+1],c.deadzone/100.f);
            const QPointF center=r.center();double radius=std::min(r.width(),r.height())/2-4;
            painter.setBrush(idle.darker(150));painter.setPen(QPen(text,1));painter.drawEllipse(center,radius,radius);
            painter.setBrush(active);painter.setPen(Qt::NoPen);painter.drawEllipse(center+QPointF(v.x*radius*.65,v.y*radius*.65),radius*.32,radius*.32);
        }else{
            if(i.kind==TRIGGER){
                const double v=shadows::trigger(pad.a[i.code]);auto fill=r.adjusted(3,3,-3,-3);fill.setWidth(fill.width()*v);painter.setPen(Qt::NoPen);painter.setBrush(active);painter.drawRoundedRect(fill,4,4);
            }
            QString label=key_label(i,c.language,hkl,translate);
            const auto lines=label.split('\n');
            QFont font(gameTheme?gameTheme->font:(c.design==shadows::Retro?"Consolas":"Segoe UI"));
            font.setPixelSize(std::clamp(int(r.height()*(lines.size()>1?.29:.40)),8,20));
            font.setWeight(theme&&theme->bold?QFont::Bold:theme?QFont::Medium:QFont::DemiBold);
            painter.setFont(font);
            painter.setPen(theme&&down?rgba(theme->activeText):text);
            auto area=r.adjusted(3,2,-3,-2);
            const double lineHeight=area.height()/lines.size();
            for(int n=0;n<lines.size();++n){
                QRectF row(area.x(),area.y()+lineHeight*n,area.width(),lineHeight);
                painter.drawText(row,Qt::AlignCenter,painter.fontMetrics().elidedText(lines[n],Qt::ElideRight,std::max(0,int(row.width()))));
            }
        }
    }
    if(!c.error.isEmpty()){painter.setOpacity(1);painter.fillRect(QRect(0,0,img.width(),30),QColor(110,28,34,235));painter.setPen(Qt::white);QFont f("Segoe UI");f.setPixelSize(14);painter.setFont(f);painter.drawText(QRect(6,0,img.width()-12,30),Qt::AlignVCenter,c.error);}
    painter.end();return img.convertToFormat(QImage::Format_ARGB32);
}
const char *name(void*){return obs_module_text("SourceName");}
void *create(obs_data_t *s,obs_source_t *source){auto p=std::make_unique<Source>();p->source=source;update(p.get(),s);return p.release();}
void destroy(void *d){auto *p=static_cast<Source*>(d);obs_enter_graphics();if(p->texture)gs_texture_destroy(p->texture);obs_leave_graphics();delete p;}
uint32_t width(void*d){auto *p=static_cast<Source*>(d);std::lock_guard<std::mutex> l(p->lock);return p->cfg.layout.w;}
uint32_t height(void*d){auto *p=static_cast<Source*>(d);std::lock_guard<std::mutex> l(p->lock);return p->cfg.layout.h;}
void render(void*d,gs_effect_t*){
    auto *p=static_cast<Source*>(d);std::lock_guard<std::mutex> l(p->lock);const auto &c=p->cfg;
    if(!c.enabled||c.opacity==0||!obs_source_showing(p->source)||(c.onlyLive&&!obs_source_active(p->source))){p->previous=QImage();p->drawnRevision=~uint64_t(0);return;}
    const auto now=GetTickCount64();bool wantPad=false,wantWheel=false,wantSteering=false;
    for(const auto &i:c.layout.items){wantPad|=i.kind==PAD||i.kind==STICK||i.kind==TRIGGER;wantWheel|=i.kind==WHEEL;wantSteering|=i.kind>=STEERING;}
    if(wantPad)padRequest.store(now);if(wantWheel)wheelRequest.store(now);if(wantSteering)steeringRequest.store(now);
    if(!p->texture||p->drawnRevision!=p->revision||now-p->last>=uint64_t(1000/c.fps)){
        Pad pad{};
        if(wantPad){std::lock_guard<std::mutex> lock(padsLock);pad=pads[c.slot];}
        std::array<WheelState,4> wheelStates{};
        if(wantSteering){std::lock_guard<std::mutex> lock(wheelsLock);wheelStates=wheels;}
        auto image=paint(c,pad,wheelStates,now);
        if(p->tw!=uint32_t(image.width())||p->th!=uint32_t(image.height())||!p->texture){
            if(p->texture)gs_texture_destroy(p->texture);
            p->tw=image.width();p->th=image.height();p->texture=gs_texture_create(p->tw,p->th,GS_BGRA,1,nullptr,GS_DYNAMIC);p->previous=QImage();
        }
        if(p->texture&&image!=p->previous){gs_texture_set_image(p->texture,image.constBits(),uint32_t(image.bytesPerLine()),false);p->previous=std::move(image);}
        p->last=now;p->drawnRevision=p->revision;
    }
    if(p->texture)obs_source_draw(p->texture,0,0,0,0,false);
}
void defaults(obs_data_t *s){
    obs_data_set_default_bool(s,"enabled",true);obs_data_set_default_bool(s,"only_live",false);
    obs_data_set_default_int(s,"key_language",shadows::English);obs_data_set_default_int(s,"design",shadows::AutoGameDesign);
    obs_data_set_default_bool(s,"translate_custom",false);
    obs_data_set_default_bool(s,"use_layout_design",true);
    obs_data_set_default_int(s,"wheel_slot",0);
    obs_data_set_default_int(s,"steer_rotation",900);
    obs_data_set_default_int(s,"steer_axis",0);
    obs_data_set_default_int(s,"gas_axis",1);
    obs_data_set_default_int(s,"brake_axis",2);
    obs_data_set_default_int(s,"clutch_axis",3);
    obs_data_set_default_bool(s,"steer_invert",false);
    obs_data_set_default_bool(s,"gas_invert",true);
    obs_data_set_default_bool(s,"brake_invert",true);
    obs_data_set_default_bool(s,"clutch_invert",true);
    obs_data_set_default_string(s,"game_preset","");
    obs_data_set_default_int(s,"mode",0);obs_data_set_default_int(s,"keyboard",0);obs_data_set_default_int(s,"pad_style",0);
    obs_data_set_default_int(s,"slot",0);obs_data_set_default_int(s,"opacity",100);obs_data_set_default_int(s,"fps",30);obs_data_set_default_int(s,"deadzone",15);
    obs_data_set_default_int(s,"idle",0xDC2A1D18);obs_data_set_default_int(s,"active",0xFFFF487C);obs_data_set_default_int(s,"text",0xFFFFF7F5);
}
void option(obs_property_t *p,const char *label,int value){obs_property_list_add_int(p,obs_module_text(label),value);}
obs_properties_t *properties(void*){
    auto *p=obs_properties_create();
    obs_properties_add_bool(p,"enabled",obs_module_text("Enabled"));obs_properties_add_bool(p,"only_live",obs_module_text("OnlyLive"));
    auto *m=obs_properties_add_list(p,"mode",obs_module_text("Mode"),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_INT);
    option(m,"Keyboard",KeyboardOnly);option(m,"Mouse",MouseOnly);option(m,"KeyboardMouse",KeyboardMouse);
    option(m,"Gamepad",GamepadOnly);option(m,"Combined",Combined);
    option(m,"SteeringWheel",SteeringOnly);option(m,"CombinedWheel",CombinedWheel);
    auto *k=obs_properties_add_list(p,"keyboard",obs_module_text("Layout"),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_INT);option(k,"Gaming",0);option(k,"Full",1);
    auto *games=obs_properties_add_list(p,"game_preset",obs_module_text("GamePreset"),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_STRING);
    obs_property_list_add_string(games,obs_module_text("GamePresetNone"),"");
    for(const auto &game:shadows::gamePresets)obs_property_list_add_string(games,game.name,game.id);
    obs_properties_add_text(p,"game_note",obs_module_text("GamePresetNote"),OBS_TEXT_INFO);
    auto *lang=obs_properties_add_list(p,"key_language",obs_module_text("KeyLanguage"),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_INT);
    option(lang,"LangEnglish",shadows::English);option(lang,"LangRussian",shadows::Russian);option(lang,"LangUkrainian",shadows::Ukrainian);
    option(lang,"LangGerman",shadows::German);option(lang,"LangFrench",shadows::French);option(lang,"LangSpanish",shadows::Spanish);
    option(lang,"LangAuto",shadows::Auto);option(lang,"LangDualRU",shadows::EnglishRussian);option(lang,"LangDualUA",shadows::EnglishUkrainian);
    obs_properties_add_bool(p,"translate_custom",obs_module_text("TranslateCustom"));
    auto *design=obs_properties_add_list(p,"design",obs_module_text("Design"),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_INT);
    option(design,"DesignAutoGame",shadows::AutoGameDesign);
    option(design,"DesignCustom",shadows::Custom);option(design,"DesignNeon",shadows::Neon);
    option(design,"DesignShadow",shadows::Shadow);option(design,"DesignMinimal",shadows::Minimal);
    option(design,"DesignRetro",shadows::Retro);option(design,"DesignLight",shadows::Light);
    for(const auto &game:shadows::gamePresets){
        if(const auto *gameDesign=shadows::game_theme(game.id))
            obs_property_list_add_int(design,game.name,gameDesign->design);
    }
    auto *g=obs_properties_add_list(p,"pad_style",obs_module_text("PadStyle"),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_INT);option(g,"Xbox",0);option(g,"PlayStation",1);
    obs_properties_add_int_slider(p,"slot",obs_module_text("Slot"),0,3,1);
    obs_properties_add_int_slider(p,"deadzone",obs_module_text("Deadzone"),0,90,1);
    obs_properties_add_int_slider(p,"fps",obs_module_text("FPS"),15,60,1);
    obs_properties_add_int_slider(p,"opacity",obs_module_text("Opacity"),0,100,1);
    obs_properties_add_color_alpha(p,"idle",obs_module_text("Idle"));obs_properties_add_color_alpha(p,"active",obs_module_text("Active"));obs_properties_add_color_alpha(p,"text",obs_module_text("Text"));
    obs_properties_add_text(p,"theme_note",obs_module_text("ThemeNote"),OBS_TEXT_INFO);
    obs_properties_add_bool(p,"use_layout_design",obs_module_text("UseLayoutDesign"));
    auto *wheelSlot=obs_properties_add_list(p,"wheel_slot",obs_module_text("WheelSlot"),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_INT);
    const auto ids=sdlReady?wheel_ids():std::vector<SDL_JoystickID>{};
    for(int i=0;i<4;++i){
        QString label=QString::number(i);
        if(size_t(i)<ids.size())label+=" — "+QString::fromUtf8(SDL_GetJoystickNameForID(ids[i]));
        const auto name=label.toUtf8();obs_property_list_add_int(wheelSlot,name.constData(),i);
    }
    obs_properties_add_int_slider(p,"steer_rotation",obs_module_text("SteerRotation"),90,2160,30);
    obs_properties_add_int(p,"steer_axis",obs_module_text("SteerAxis"),0,MAX_WHEEL_AXES-1,1);
    obs_properties_add_bool(p,"steer_invert",obs_module_text("SteerInvert"));
    obs_properties_add_int(p,"gas_axis",obs_module_text("GasAxis"),0,MAX_WHEEL_AXES-1,1);
    obs_properties_add_bool(p,"gas_invert",obs_module_text("GasInvert"));
    obs_properties_add_int(p,"brake_axis",obs_module_text("BrakeAxis"),0,MAX_WHEEL_AXES-1,1);
    obs_properties_add_bool(p,"brake_invert",obs_module_text("BrakeInvert"));
    obs_properties_add_int(p,"clutch_axis",obs_module_text("ClutchAxis"),0,MAX_WHEEL_AXES-1,1);
    obs_properties_add_bool(p,"clutch_invert",obs_module_text("ClutchInvert"));
    obs_properties_add_text(p,"steering_note",obs_module_text("SteeringNote"),OBS_TEXT_INFO);
    obs_properties_add_path(p,"layout",obs_module_text("Custom"),OBS_PATH_FILE,"JSON (*.json)",nullptr);
    obs_properties_add_text(p,"warning",obs_module_text("Privacy"),OBS_TEXT_INFO);
    return p;
}
} // namespace

bool obs_module_load(void){
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    sdlReady=SDL_InitSubSystem(SDL_INIT_GAMEPAD|SDL_INIT_JOYSTICK);
    if(sdlReady){SDL_SetGamepadEventsEnabled(false);SDL_SetJoystickEventsEnabled(false);}else blog(LOG_WARNING,"[Shadows Input] SDL gamepad unavailable: %s",SDL_GetError());
    timer=new QTimer();timer->setTimerType(Qt::PreciseTimer);QObject::connect(timer,&QTimer::timeout,input_tick);timer->start(16);
    obs_source_info info{};info.id=ID;info.type=OBS_SOURCE_TYPE_INPUT;info.output_flags=OBS_SOURCE_VIDEO;
    info.get_name=name;info.create=create;info.destroy=destroy;info.update=update;info.get_defaults=defaults;info.get_properties=properties;info.get_width=width;info.get_height=height;info.video_render=render;
    obs_register_source(&info);blog(LOG_INFO,"[Shadows Input] 1.6.1 build for OBS 33.0.3 loaded");return true;
}
void obs_module_unload(void){
    if(timer){timer->stop();delete timer;timer=nullptr;}
    if(hook){UnhookWindowsHookEx(hook);hook=nullptr;}
    if(sdlReady){close_pads();close_wheels();SDL_QuitSubSystem(SDL_INIT_GAMEPAD|SDL_INIT_JOYSTICK);sdlReady=false;}
}

