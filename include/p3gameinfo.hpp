#pragma once

enum GamePlatform { PLATFORM_UNKNOWN, PLATFORM_PS2, PLATFORM_PCSX2, PLATFORM_PS3 };
constexpr bool is_console(int platform) { return platform == PLATFORM_PS2 || platform == PLATFORM_PS3; }
constexpr char GAME_INFO[] = "gameinfo.info";
constexpr u32 GAME_INFO_VERSION = 2;
constexpr int NATIVE_SCALE = 100;
constexpr u32 PS3_PROCESSOR = 0x2E00;
__attribute__((used)) inline constexpr char GAME_INFO_LIBRARY[] = "\0p3info";
struct GameInfo { u32 version; int platform, scale; u32 wanted; };

#ifdef _IOP
constexpr u32 NOT_LINKED = 0x03E00008;
inline bool names_work() { return *reinterpret_cast<const volatile u32 *>(reinterpret_cast<u32>(&irxme::published)) != NOT_LINKED; }
inline u32 find_published(const char *name) { return names_work() ? irxme::published(name) : 0; }
inline u32 find_game_info() { return find_published(GAME_INFO); }
inline bool game_info_loaded() { return find_game_info(); }
inline int game_platform() { const u32 at = find_game_info(); return at ? irxme::get<int>(at + __builtin_offsetof(GameInfo, platform)) : PLATFORM_UNKNOWN; }
inline int game_scale() { const u32 at = find_game_info(); return at ? irxme::get<int>(at + __builtin_offsetof(GameInfo, scale)) : 0; }
inline void measure_game_scale() { if (const u32 at = find_game_info()) irxme::put<u32>(at + __builtin_offsetof(GameInfo, wanted), 1); }
#else
#ifdef IRXME_RAM_PLUGIN
inline volatile GameInfo *find_game_info()
{
	static volatile GameInfo *found;
	return found ? found : found = irxme::published<volatile GameInfo>(GAME_INFO);
}
#else
extern "C" { __attribute__((used, externally_visible)) inline volatile GameInfo *volatile game_info_at; }
inline volatile GameInfo *find_game_info() { return game_info_at; }
#endif
inline bool game_info_loaded() { return find_game_info(); }

__attribute__((noinline)) inline int find_game_platform()
{
	alignas(64) static volatile u32 probe[16];
	u32 status, processor, uncached = 1;
	asm volatile("mfc0 %0,$15" : "=r"(processor));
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
	return !uncached ? PLATFORM_PS2 : processor == PS3_PROCESSOR ? PLATFORM_PS3 : PLATFORM_PCSX2;
}

__attribute__((noinline)) inline int game_platform()
{
	static int found;
	if (const volatile GameInfo *info = find_game_info()) return info->platform;
	return found ? found : found = find_game_platform();
}

inline int game_scale() { const volatile GameInfo *info = find_game_info(); return info ? info->scale : is_console(game_platform()) ? NATIVE_SCALE : 0; }
inline void measure_game_scale() { if (volatile GameInfo *info = find_game_info()) info->wanted = 1; }
#endif
