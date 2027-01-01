#pragma once

enum GamePlatform { PLATFORM_UNKNOWN, PLATFORM_PS2, PLATFORM_PCSX2 };
constexpr u32 GAME_INFO = 0x00A80000, GAME_INFO_MARK_1 = 0x454D4147, GAME_INFO_MARK_2 = 0x4F464E49, GAME_INFO_VERSION = 1;
constexpr int NATIVE_SCALE = 100;
__attribute__((used)) inline constexpr char GAME_INFO_LIBRARY[] = "\0p3info";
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

__attribute__((noinline)) inline int find_game_platform()
{
	alignas(64) static volatile u32 probe[16];
	u32 status, uncached = 1;
	asm volatile("mfc0 %0,$12" : "=r"(status));
	if (status & 0x10000) asm volatile("1: di\n sync.p\n mfc0 $8,$12\n srl $8,$8,16\n andi $8,$8,1\n bnez $8,1b" ::: "$8");
	for (u32 i = 0; i < 8; i++) {
		probe[0] = i;
		asm volatile("sync.l");
		*(volatile u32 *)((u32)probe | 0x20000000) = i + 100;
		asm volatile("sync.l");
		uncached &= probe[0] == i + 100;
	}
	if (status & 0x10000) asm volatile("ei");
	return uncached ? PLATFORM_PCSX2 : PLATFORM_PS2;
}

__attribute__((noinline)) inline int game_platform()
{
	static int found;
	if (game_info_loaded()) return GAME_INFO_NOW.platform;
	return found ? found : found = find_game_platform();
}

inline int game_scale() { return game_info_loaded() ? GAME_INFO_NOW.scale : game_platform() == PLATFORM_PS2 ? NATIVE_SCALE : 0; }
inline void measure_game_scale() { if (game_info_loaded()) GAME_INFO_NOW.wanted = 1; }
#endif
