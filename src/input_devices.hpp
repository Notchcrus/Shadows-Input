// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <vector>
namespace shadows {
inline std::vector<SDL_JoystickID> wheel_ids(){
    int count=0;SDL_JoystickID *ids=SDL_GetJoysticks(&count);
    std::vector<SDL_JoystickID> result;
    if(ids){
        for(int n=0;n<count;++n)result.push_back(ids[n]);
        SDL_free(ids);
    }
    auto rank=[](SDL_JoystickID id){
        if(SDL_GetJoystickTypeForID(id)==SDL_JOYSTICK_TYPE_WHEEL)return 0;
        return SDL_IsGamepad(id)?2:1;
    };
    std::stable_sort(result.begin(),result.end(),[&](auto a,auto b){return rank(a)<rank(b);});
    return result;
}
}