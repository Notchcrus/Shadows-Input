// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "appearance.hpp"
#include <cstddef>
#include <string_view>

namespace shadows {

// Game designs use stable setting values so existing OBS scenes retain their choices.
inline constexpr int AutoGameDesign=6;
enum class Frame { Panel, Cut, Bevel, Stripe, Inset, Pixel, Pill, Rail };

struct GameTheme {
    int design;
    const char *id;
    Theme theme;
    Frame frame;
    const char *font;
};

// Original palettes and geometric key treatments inspired by each game's setting.
// Values are RGBA. Six standard colors are idle, active, text, active text,
// border, and active border.
inline constexpr GameTheme gameThemes[] = {
    {100,"cs2",       {0x27323CED,0xF4A43EFF,0xE7EDF0FF,0x21170AFF,0x687C8EFF,0xFFE1A2FF,4,2,true,false,true},Frame::Cut,"Segoe UI"},
    {101,"valorant",  {0x192431F4,0xFF5368FF,0xF9F3F2FF,0x201922FF,0x82606DFF,0xFFB1BAFF,3,2,true,true,false},Frame::Cut,"Segoe UI"},
    {102,"apex",      {0x351B1BF0,0xE84934FF,0xFFF2E5FF,0xFFFFFFFF,0xA65E54FF,0xFFD0A3FF,3,2,true,false,true},Frame::Stripe,"Segoe UI"},
    {103,"fortnite",  {0x292151F5,0x53D8F6FF,0xF5E7FFFF,0x17254AFF,0x876CE9FF,0xD0FFFFFF,12,2,true,true,true},Frame::Pill,"Segoe UI"},
    {104,"pubg",      {0x302A19F4,0xEFB230FF,0xF8E9BDFF,0x2B210BFF,0x8D7842FF,0xFFE3A1FF,3,2,true,false,true},Frame::Bevel,"Consolas"},
    {105,"warzone",   {0x202823F0,0x91B85AFF,0xEAF0DFFF,0x15220DFF,0x65795CFF,0xD8F4AFFF,3,2,true,false,true},Frame::Rail,"Consolas"},
    {106,"overwatch", {0x242C38F5,0xFF9E38FF,0xF5F7FFFF,0x32200BFF,0x64768FFF,0xFFDCABFF,9,2,true,true,false},Frame::Stripe,"Segoe UI"},
    {107,"r6",        {0x172C38F2,0x60A8D2FF,0xE2F2FAFF,0x102431FF,0x456F85FF,0xADE3FFFF,3,2,true,false,true},Frame::Inset,"Segoe UI"},
    {108,"tarkov",    {0x282C24F5,0xC0B082FF,0xF0EBD9FF,0x2C291CFF,0x757961FF,0xE7D8A8FF,2,1,false,false,true},Frame::Rail,"Consolas"},
    {109,"lol",       {0x102F40F5,0xDAB66CFF,0xF7EBC9FF,0x1B3440FF,0x947A45FF,0xFFE3A4FF,5,2,true,true,false},Frame::Inset,"Cambria"},
    {110,"dota",      {0x341E28F2,0xA9313EFF,0xFBE9DCFF,0xFFFFFFFF,0x93614FFF,0xF7B88BFF,5,2,true,false,true},Frame::Cut,"Cambria"},
    {111,"wow",       {0x1D294AF4,0xE6B74FFF,0xFFF0C7FF,0x29220FFF,0xA3884FFF,0xFFF0B2FF,7,2,true,true,true},Frame::Bevel,"Cambria"},
    {112,"starcraft", {0x10273AF5,0x4EA8F4FF,0xBCEBFFFF,0x0C243BFF,0x397FA5FF,0xB9F3FFFF,4,2,true,true,false},Frame::Cut,"Consolas"},
    {113,"aoe",       {0x403324F2,0xBD9253FF,0xFFF2CFFF,0x2E210FFF,0x8A7452FF,0xF4D4A2FF,5,2,true,false,true},Frame::Inset,"Cambria"},
    {114,"minecraft", {0x2E3E2DF2,0x79B95BFF,0xF0FBE7FF,0x203614FF,0x628154FF,0xD8F9AFFF,2,2,true,false,true},Frame::Pixel,"Consolas"},
    {115,"rust",      {0x302B27F4,0xB94C32FF,0xF5DFC9FF,0xFFFFFFFF,0x8B6650FF,0xF4A071FF,3,2,true,false,true},Frame::Bevel,"Consolas"},
    {116,"dayz",      {0x272B2CF4,0xA89472FF,0xE9E9DEFF,0x25261EFF,0x62675BFF,0xE2D0A8FF,2,1,false,false,true},Frame::Rail,"Consolas"},
    {117,"gta",       {0x202D28F5,0x5FB879FF,0xF1F8EFFF,0x102717FF,0x5F846CFF,0xB7F6BFFF,7,2,true,false,true},Frame::Panel,"Segoe UI"},
    {118,"rdr",       {0x382119F5,0xB6412FFF,0xFFE7BFFF,0xFFFFFFFF,0xA46F4BFF,0xFFD6A0FF,4,2,true,false,true},Frame::Inset,"Cambria"},
    {119,"genshin",   {0xE7F2F5F2,0x7AC7DAFF,0x304B63FF,0x153749FF,0x91AFC1FF,0xDBF8FFFF,13,1,false,true,true},Frame::Pill,"Cambria"},
    {120,"forza",     {0x251E3FF2,0xF15DABFF,0xFDEAFFFF,0x341C35FF,0x9C65AFFF,0xFFD2F1FF,9,2,true,true,false},Frame::Stripe,"Segoe UI"},
    {121,"assetto",   {0x28292DF5,0xE43F3FFF,0xF7F7FAFF,0xFFFFFFFF,0x71747CFF,0xFFA8A8FF,3,2,true,false,true},Frame::Cut,"Segoe UI"},
    {122,"rocket",    {0x182A46F5,0xFFAA49FF,0xE1F5FFFF,0x30200BFF,0x427FB6FF,0xFFDF9BFF,10,2,true,true,true},Frame::Pill,"Segoe UI"},
    {123,"fifa",      {0x172F28F0,0x73F2A8FF,0xEAFFF3FF,0x123A2AFF,0x3C9375FF,0xCCFFE2FF,6,2,true,true,false},Frame::Stripe,"Segoe UI"},
    {124,"osu",       {0x422C48F2,0xF58BC3FF,0xFFF4FAFF,0x44263CFF,0xC384B1FF,0xFFE0F2FF,14,2,true,true,true},Frame::Pill,"Segoe UI"},
    {125,"mania",     {0x132F39F2,0x58E4C5FF,0xE5FFF9FF,0x102D29FF,0x408E85FF,0xC1FFF1FF,5,2,true,true,false},Frame::Rail,"Consolas"},
    {126,"geometry",  {0x18344CF5,0xB1E853FF,0xF5FFE8FF,0x1E350EFF,0x5B9FC8FF,0xDFFF98FF,2,2,true,true,false},Frame::Pixel,"Consolas"},
    {127,"platformer",{0x382B4BF2,0xFFCB71FF,0xFFF3DDFF,0x362638FF,0x9A78B7FF,0xFFEBBCFF,3,2,true,false,true},Frame::Pixel,"Consolas"},
    {128,"doom-dark-ages", {0x251615F7,0xFF5527FF,0xFFE1B4FF,0x250D07FF,0xA14D2CFF,0xFFCB66FF,3,2,true,true,false},Frame::Cut,"Cambria"},
    {129,"serious-sam", {0x342833F5,0xFFDA48FF,0xFFF5CFFF,0x332004FF,0xB37B4AFF,0xFFF5AEFF,6,2,true,false,true},Frame::Bevel,"Segoe UI"},
    {130,"serious-sam-4", {0x192C42F5,0xFFA52BFF,0xEEF9FFFF,0x241700FF,0x528DB7FF,0xFFDB86FF,4,2,true,false,true},Frame::Stripe,"Consolas"},
    {131,"palworld", {0x103844F5,0x4EE8C9FF,0xE8FFF6FF,0x063338FF,0x4FAEBAFF,0xE5FF9AFF,12,2,true,true,true},Frame::Pill,"Segoe UI"},
    {132,"cyberpunk", {0x141626F7,0xFCEE27FF,0x64F4FFFF,0x191932FF,0xEF4466FF,0x2BF5FFFF,2,2,true,true,false},Frame::Rail,"Consolas"},
    {133,"witcher3", {0x24242AF5,0xA71F37FF,0xF6EBDCFF,0xFFF5E8FF,0x989283FF,0xFFAB88FF,5,2,true,false,true},Frame::Inset,"Cambria"},
    {134,"metro-exodus", {0x272920F7,0xFF9137FF,0xF0EED6FF,0x291308FF,0x868664FF,0xFFDF93FF,2,1,true,false,true},Frame::Rail,"Consolas"},
    {135,"hl2", {0x202B33F4,0xFF8F24FF,0xFFDEA3FF,0x2A1707FF,0x697883FF,0xFFE3ACFF,6,2,true,true,false},Frame::Panel,"Segoe UI"}
};

inline constexpr const GameTheme *game_theme(std::string_view id) {
    for (const auto &entry : gameThemes)
        if (id == entry.id) return &entry;
    return nullptr;
}

inline constexpr const GameTheme *game_theme(int design) {
    for (const auto &entry : gameThemes)
        if (design == entry.design) return &entry;
    return nullptr;
}

inline constexpr int resolve_design(int design, std::string_view gameId) {
    if (design == AutoGameDesign) {
        const auto *entry=game_theme(gameId);
        return entry ? entry->design : Custom;
    }
    if ((design >= Custom && design <= Light) || game_theme(design)) return design;
    return Custom;
}

inline constexpr const Theme *theme_for_design(int design) {
    if (design > Custom && design <= Light) return &themes[design-1];
    const auto *entry=game_theme(design);
    return entry ? &entry->theme : nullptr;
}

} // namespace shadows