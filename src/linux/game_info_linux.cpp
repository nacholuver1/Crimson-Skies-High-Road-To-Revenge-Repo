// Linux milestone M0: what the runtime asks of the game, without the Windows only launcher, updater, keyboard and
// mouse, flight stick, overlays and Store import (src/common/game_info.cpp is the Windows file). Of its options only the
// cheats are here: in settings.toml, on the command line (--cheat_ammo) and on F5-F10 in game.
#include "app/game_info.h"
#include "common/cheats.h"
#include "common/frame_rate.h"

namespace {
void Startup() { frame_rate::Init(); }
}  // namespace

const app::GameInfo app::kGame = {
    .title = L"Crimson Skies: High Road to Revenge",
    .short_title = L"Crimson Skies",
    .name = L"CrimsonSkies",
    .log = "crimsonskies",
    .settings = "settings.toml",
    .splash = L"splash",
    .missing = L"Pass the game: its disc image (.iso), or the folder with default.xbe.",
    .images = {{"default.xbe", "CrimsonSkies"}},
    .options = {{"cheat_health", &cheats::g_health, nullptr},
                {"cheat_ammo", &cheats::g_ammo, nullptr},
                {"cheat_boost", &cheats::g_boost, nullptr},
                {"cheat_planes", &cheats::g_planes, nullptr},
                {"cheat_money", &cheats::g_money, nullptr},
                {"cheat_tokens", &cheats::g_tokens, nullptr},
                {"cheat_keys", &cheats::g_keys, nullptr}},
    .load = nullptr,
    .save = nullptr,
    .init = Startup,
    .loaded = nullptr,
    .window = nullptr,
    .message = cheats::Message,
    .ui = nullptr,
    .pad = nullptr,
    .rumble = nullptr,
    .releases = {{"default.xbe", "65f5d29d6ea165fdee110790040a569ca2aa6a5f"},
                 {"default.xbe", "05f06eee9c6d494a94cf8739db9501ad1eba7e0b"}},
    .version = CS_VERSION,
};
