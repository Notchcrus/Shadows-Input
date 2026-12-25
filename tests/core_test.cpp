// SPDX-License-Identifier: GPL-2.0-or-later
// Shadows Input — Shadows Captains
#include "../src/core.hpp"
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
 std::cout<<"Core tests passed\n";
}
