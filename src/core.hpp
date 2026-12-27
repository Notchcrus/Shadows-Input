// SPDX-License-Identifier: GPL-2.0-or-later
// Shadows Input — Shadows Captains
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace shadows {
struct Vec { float x, y; };
inline float axis(int value) { return std::clamp(value < 0 ? value / 32768.f : value / 32767.f, -1.f, 1.f); }
inline float trigger(int value) { return std::clamp(value / 32767.f, 0.f, 1.f); }
inline Vec stick(int x, int y, float deadzone) {
    Vec v{axis(x),axis(y)};
    const float r=std::hypot(v.x,v.y);
    deadzone=std::clamp(deadzone,0.f,.95f);
    if (r<=deadzone) return {0,0};
    const float m=std::clamp((r-deadzone)/(1-deadzone),0.f,1.f)/r;
    return {v.x*m,v.y*m};
}
inline float calibrated_axis(float raw,float minimum,float center,float maximum,bool pedal,bool inverted){
    if(pedal){
        const float value=std::clamp((raw-minimum)/(maximum-minimum),0.f,1.f);
        return inverted?1.f-value:value;
    }
    const float value=raw<center?(raw-center)/(center-minimum):(raw-center)/(maximum-center);
    return std::clamp(inverted?-value:value,-1.f,1.f);
}
inline bool wheel_active(uint64_t now, uint64_t until) { return until!=0 && now<until; }
inline bool valid_rect(double x,double y,double w,double h,int cw,int ch) {
    return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(w)&&std::isfinite(h)&&
           x>=0&&y>=0&&w>=12&&h>=12&&x+w<=cw&&y+h<=ch;
}
}

