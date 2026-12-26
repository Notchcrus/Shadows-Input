// SPDX-License-Identifier: GPL-2.0-or-later
// Shadows Input — Shadows Captains
#include "../src/core.hpp"
#include "../src/appearance.hpp"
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
 std::cout<<"Core tests passed\n";
}
