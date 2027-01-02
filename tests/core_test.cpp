// SPDX-License-Identifier: GPL-2.0-or-later
// Shadows Input — Shadows Captains
#include "../src/core.hpp"
#include "../src/appearance.hpp"
#include "../src/game_presets.hpp"
#include "../src/game_themes.hpp"
#include <set>
#include <string_view>
#include <cassert>
#include <cmath>
#include <iostream>
int main(){
 using namespace shadows;
 assert(axis(-32768)==-1);assert(axis(32767)==1);assert(axis(0)==0);
 assert(trigger(-1)==0);assert(trigger(32767)==1);
 assert(stick(100,100,.15).x==0);assert(stick(0,0,0).y==0);
 auto v=stick(32767,32767,.15);assert(std::abs(std::hypot(v.x,v.y)-1)<.0001);
 assert(stick(-32768,0,.15).x==-1);
 assert(std::abs(calibrated_axis(.35f,-.8f,.1f,.6f,false,false)-.5f)<.0001f);
 assert(calibrated_axis(-1.f,-.8f,.1f,.6f,false,false)==-1.f);
 assert(calibrated_axis(.6f,-.8f,.1f,.6f,false,true)==-1.f);
 assert(calibrated_axis(.8f,-.4f,0.f,.8f,true,true)==0.f);
 assert(calibrated_axis(-.4f,-.4f,0.f,.8f,true,true)==1.f);
 assert(wheel_active(100,101));assert(!wheel_active(100,100));assert(!wheel_active(100,0));
 assert(valid_rect(0,0,12,12,32,32));assert(!valid_rect(-1,0,12,12,32,32));assert(!valid_rect(20,20,20,20,32,32));assert(!valid_rect(0,0,0,12,32,32));
 std::set<int> scancodes, vkeys;
 for(const auto &k:legends){
     assert(scancodes.insert(k.scan).second); assert(vkeys.insert(k.vk).second);
     for(int lang:{Russian,Ukrainian,German,French,Spanish}) assert(translated(k,lang)&&*translated(k,lang));
 }
 assert(vkeys.size()==47);assert(!legend(0x20));
 assert(std::string_view(translated(*legend('W'),Russian))=="Ц");
 assert(std::string_view(translated(*legend('S'),Ukrainian))=="І");
 assert(std::string_view(translated(*legend('Y'),German))=="Z");
 assert(std::string_view(translated(*legend('Q'),French))=="A");
 assert(std::string_view(translated(*legend(0xBA),Spanish))=="Ñ");
 assert(themes.size()==Light-Custom);
 for(auto &t:themes){assert(t.radius>0&&t.line>0);assert(t.idle!=t.active);assert(t.activeText!=t.active);}
 std::set<int> designIds;
 std::set<std::string_view> gameIds;
 for(const auto &game:gamePresets){
     const auto *style=game_theme(game.id);
     assert(style&&designIds.insert(style->design).second);
     assert(gameIds.insert(style->id).second);
     assert(resolve_design(AutoGameDesign,game.id)==style->design);
     assert(resolve_design(Neon,game.id)==Neon);
     assert(resolve_design(Custom,game.id)==Custom);
     assert(resolve_design(style->design,"")==style->design);
     assert(theme_for_design(style->design)==&style->theme);
     assert(style->theme.idle!=style->theme.active);
     assert(style->theme.radius>0&&style->theme.line>0);
     assert((style->theme.text&255)==255&&(style->theme.activeText&255)==255);
 }
 assert(designIds.size()==36&&gameIds.size()==std::size(gameThemes));
 assert(resolve_design(AutoGameDesign,"")==Custom);
 assert(resolve_design(AutoGameDesign,"unknown")==Custom);
 assert(resolve_design(999,"rust")==Custom);
 assert(theme_for_design(Custom)==nullptr);
 std::cout<<"Core tests passed\n";
}

