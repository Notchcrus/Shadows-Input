// SPDX-License-Identifier: GPL-2.0-or-later
// Run from the repository root, with the OBS runtime on PATH, after packaging.
#include <obs.h>
#include <windows.h>
#include <QtCore/QCoreApplication>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include "../src/game_presets.hpp"

static constexpr char id[] = "shadows_input_overlay_v1";
static void check(bool ok, const char *what)
{
    if (!ok) {
        std::fprintf(stderr, "FAILED: %s\n", what);
        std::exit(1);
    }
}

static void check_layout(int mode, int keyboard, int width, int height,
                         const char *game = "", const char *json = "")
{
    obs_data_t *settings = obs_data_create();
    obs_data_set_int(settings, "mode", mode);
    obs_data_set_int(settings, "keyboard", keyboard);
    obs_data_set_string(settings, "game_preset", game);
    obs_data_set_string(settings, "layout", json);
    obs_source_t *source = obs_source_create_private(id, "test", settings);
    check(source != nullptr, "create source");
    if (obs_source_get_width(source) != width || obs_source_get_height(source) != height) {
        std::fprintf(stderr, "mode %d, keyboard %d, game %s: expected %dx%d, got %ux%u\n",
                     mode, keyboard, game, width, height, obs_source_get_width(source), obs_source_get_height(source));
        std::exit(1);
    }
    obs_source_release(source);
    obs_data_release(settings);
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    // OBS loads plugins with LOAD_LIBRARY_SEARCH_DEFAULT_DIRS, excluding PATH.
    wchar_t qtPath[MAX_PATH];
    check(GetModuleFileNameW(GetModuleHandleW(L"Qt6Core.dll"), qtPath, MAX_PATH) > 0, "Qt runtime");
    *wcsrchr(qtPath, L'\\') = 0;
    check(AddDllDirectory(qtPath) != nullptr, "Qt library directory");
    check(obs_startup("ru-RU", nullptr, nullptr), "OBS startup");
    obs_module_t *module = nullptr;
    check(obs_open_module(&module, "dist/shadows-input/shadows-input.dll",
                          "dist/shadows-input/data") == MODULE_SUCCESS, "load plugin DLL");
    check(obs_init_module(module), "plugin initialization");
    auto *properties = obs_get_source_properties(id);
    check(properties != nullptr, "properties");
    auto *modes = obs_properties_get(properties, "mode");
    auto *games = obs_properties_get(properties, "game_preset");
    auto *designs = obs_properties_get(properties, "design");
    check(obs_property_list_item_count(modes) == 7, "device modes");
    check(obs_property_list_item_int(modes, 2) == 6 &&
          std::string_view(obs_property_list_item_name(modes, 2)) == "Клавиатура + мышь", "combined mode");
    check(obs_property_list_item_count(games) == 37, "game count including default");
    check(obs_property_list_item_count(designs) == 43, "design count");
    check_layout(0, 0, 440, 214);
    check_layout(1, 0, 252, 214);
    check_layout(2, 0, 420, 244);
    check_layout(3, 0, 704, 470);
    check_layout(4, 0, 480, 264, "palworld");
    check_layout(5, 0, 704, 746, "palworld");
    check_layout(6, 0, 704, 214);
    check_layout(6, 1, 1344, 330);
    check_layout(6, 0, 304, 160, "palworld", "layouts/wasd-mouse.json");
    size_t index = 1;
    for (const auto &game : shadows::gamePresets) {
        check(std::string_view(obs_property_list_item_string(games, index++)) == game.id, game.id);
        const auto root = QJsonDocument::fromJson(game.json).object();
        bool mouse = false;
        for (const auto &item : root["items"].toArray())
            mouse |= item.toObject()["kind"].toString() == "mouse";
        int w = root["width"].toInt(), h = root["height"].toInt();
        check_layout(0, 0, w, h, game.id);
        check_layout(6, 0, mouse ? w : w+264, mouse ? h : std::max(h, 214), game.id);
    }
    obs_properties_destroy(properties);
    obs_wait_for_destroy_queue();
    obs_shutdown();
    std::printf("PASS: libobs %s, 7 device modes, 36 games, 43 designs, JSON priority\n", obs_get_version_string());
}
