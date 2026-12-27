// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cstdint>

namespace shadows {
enum Language { English, Russian, Ukrainian, Auto, EnglishRussian, EnglishUkrainian, German, French, Spanish };
enum Design { Custom, Neon, Shadow, Minimal, Retro, Light };
struct KeyLegend { int vk, scan; const char *ru, *uk, *de, *fr, *es; };
// ANSI key positions; Russian and Ukrainian (enhanced), German QWERTZ,
// classic French AZERTY, and Spanish (Spain) unshifted legends.
inline constexpr KeyLegend legends[] = {
    {0xC0,0x29,"Ё","'","^","²","º"},
    {'1',0x02,"1","1","1","&","1"},{'2',0x03,"2","2","2","É","2"},
    {'3',0x04,"3","3","3","\"","3"},{'4',0x05,"4","4","4","'","4"},
    {'5',0x06,"5","5","5","(","5"},{'6',0x07,"6","6","6","-","6"},
    {'7',0x08,"7","7","7","È","7"},{'8',0x09,"8","8","8","_","8"},
    {'9',0x0A,"9","9","9","Ç","9"},{'0',0x0B,"0","0","0","À","0"},
    {0xBD,0x0C,"-","-","ß",")","'"},{0xBB,0x0D,"=","=","´","=","¡"},
    {'Q',0x10,"Й","Й","Q","A","Q"},{'W',0x11,"Ц","Ц","W","Z","W"},
    {'E',0x12,"У","У","E","E","E"},{'R',0x13,"К","К","R","R","R"},
    {'T',0x14,"Е","Е","T","T","T"},{'Y',0x15,"Н","Н","Z","Y","Y"},
    {'U',0x16,"Г","Г","U","U","U"},{'I',0x17,"Ш","Ш","I","I","I"},
    {'O',0x18,"Щ","Щ","O","O","O"},{'P',0x19,"З","З","P","P","P"},
    {0xDB,0x1A,"Х","Х","Ü","^","`"},{0xDD,0x1B,"Ъ","Ї","+","$","+"},
    {0xDC,0x2B,"\\","\\","#","*","Ç"},
    {'A',0x1E,"Ф","Ф","A","Q","A"},{'S',0x1F,"Ы","І","S","S","S"},
    {'D',0x20,"В","В","D","D","D"},{'F',0x21,"А","А","F","F","F"},
    {'G',0x22,"П","П","G","G","G"},{'H',0x23,"Р","Р","H","H","H"},
    {'J',0x24,"О","О","J","J","J"},{'K',0x25,"Л","Л","K","K","K"},
    {'L',0x26,"Д","Д","L","L","L"},{0xBA,0x27,"Ж","Ж","Ö","M","Ñ"},
    {0xDE,0x28,"Э","Є","Ä","Ù","´"},
    {'Z',0x2C,"Я","Я","Y","W","Z"},{'X',0x2D,"Ч","Ч","X","X","X"},
    {'C',0x2E,"С","С","C","C","C"},{'V',0x2F,"М","М","V","V","V"},
    {'B',0x30,"И","И","B","B","B"},{'N',0x31,"Т","Т","N","N","N"},
    {'M',0x32,"Ь","Ь","M",",","M"},{0xBC,0x33,"Б","Б",",",";",","},
    {0xBE,0x34,"Ю","Ю",".",":","."},{0xBF,0x35,".",".","-","!","-"}
};
inline constexpr const KeyLegend *legend(int vk) {
    for (const auto &k : legends) if (k.vk == vk) return &k;
    return nullptr;
}
inline constexpr const char *translated(const KeyLegend &k, int language) {
    switch(language) {
    case Russian: case EnglishRussian: return k.ru;
    case Ukrainian: case EnglishUkrainian: return k.uk;
    case German: return k.de;
    case French: return k.fr;
    case Spanish: return k.es;
    default: return nullptr;
    }
}
// RGBA, independent of Qt / OBS's ABGR setting format.
struct Theme {
    uint32_t idle, active, text, activeText, border, activeBorder;
    int radius, line;
    bool bold, glow, shadow;
};
inline constexpr std::array<Theme,5> themes={{
    {0x071B28E8,0x36E0F3FF,0xB9F9FFFF,0x05232DFF,0x1486A4FF,0xC2FFFFFF,9,2,true,true,false},
    {0x1C132FEF,0x884BF3FF,0xF8F1FFFF,0xFFFFFFFF,0x59408AFF,0xD5B6FFFF,10,2,true,false,true},
    {0x10131A55,0xF4F7FFFF,0xF4F7FFFF,0x111827FF,0xE2E8F0B0,0xFFFFFFFF,3,1,false,false,false},
    {0x30251AFF,0xFFC260FF,0xFFE5A7FF,0x30200AFF,0x806642FF,0xFFE2A8FF,2,2,true,false,true},
    {0xF0F3F8F5,0x245BC7FF,0x202B41FF,0xFFFFFFFF,0xA5B2C6FF,0x153B8DFF,8,1,false,false,true}
}};
}

