#pragma once

enum GamePlatform { PLATFORM_UNKNOWN, PLATFORM_PS2, PLATFORM_PCSX2 };
constexpr u32 GAME_INFO = 0x00A80000, GAME_INFO_MARK_1 = 0x454D4147, GAME_INFO_MARK_2 = 0x4F464E49, GAME_INFO_VERSION = 1;
constexpr int NATIVE_SCALE = 100;
struct GameInfo { u32 mark_1, mark_2, version; int platform, scale; u32 wanted; };

#ifdef _IOP
inline GameInfo game_info() { return irxme::get<GameInfo>(GAME_INFO); }
inline bool game_info_loaded() { const GameInfo info = game_info(); return info.mark_1 == GAME_INFO_MARK_1 && info.mark_2 == GAME_INFO_MARK_2; }
inline int game_platform() { return game_info_loaded() ? game_info().platform : PLATFORM_UNKNOWN; }
inline int game_scale() { return game_info_loaded() ? game_info().scale : 0; }
inline void measure_game_scale() { if (game_info_loaded()) irxme::put<u32>(GAME_INFO + __builtin_offsetof(GameInfo, wanted), 1); }
#else
#define GAME_INFO_NOW (*(volatile GameInfo *)GAME_INFO)
inline bool game_info_loaded() { return GAME_INFO_NOW.mark_1 == GAME_INFO_MARK_1 && GAME_INFO_NOW.mark_2 == GAME_INFO_MARK_2; }
inline int game_platform() { return game_info_loaded() ? GAME_INFO_NOW.platform : PLATFORM_UNKNOWN; }
inline int game_scale() { return game_info_loaded() ? GAME_INFO_NOW.scale : 0; }
inline void measure_game_scale() { if (game_info_loaded()) GAME_INFO_NOW.wanted = 1; }
#endif
