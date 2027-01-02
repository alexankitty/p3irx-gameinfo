#include <irxme.hpp>
#include <ee.hpp>
#include <sysclib.h>
#include "../include/p3gameinfo.hpp"
#include "../../p3-mod-settings-lib/include/p3settings.hpp"
#include "cheats.hpp"
#include "resolutions.hpp"
using namespace irxme;

constexpr u32 RUN_FRAME = 0x001983A0;

asm(".text\n .globl p3info_exports\n .type p3info_exports, @object\np3info_exports:\n"
    " .word 0x41c00000, 0\n .byte 0, 1, 0, 0\n .ascii \"p3info\\0\\0\"\n"
    " .word _start, p3info_nothing, p3info_nothing, p3info_nothing\n .word 0\n .size p3info_exports, . - p3info_exports\n");
extern "C" void p3info_nothing() {}

static int read_scale(const char *text)
{
	int value = 0, digits = -1;
	for (; *text; text++) {
		if (*text == '.' && digits < 0) { digits = 0; continue; }
		if (*text < '0' || *text > '9') return 0;
		if (digits < 2) value = value * 10 + *text - '0';
		if (digits >= 0) digits++;
		if (value > 9999) return 0;
	}
	for (digits = digits < 0 ? 0 : digits; digits < 2; digits++) value *= 10;
	return value;
}

static int find_resolution(int scale)
{
	int found = AUTOMATIC;
	for (int i = 1; i < RESOLUTIONS && scale >= scales[i]; i++) found = i;
	return found;
}

static int set_default(int value)
{
	const u32 option = get<u32>(ee::p3_settings_mod + __builtin_offsetof(p3s::Mod, options));
	const int r = put(option + __builtin_offsetof(p3s::Option, otherwise), value);
	return r < 0 ? r : put(get<u32>(option + __builtin_offsetof(p3s::Option, value)), value);
}

static void keep_cheats()
{
	static u32 pages[CHEAT_WORDS];
	if (call(ee::find_cheats, game.heap(), game.heap_end()) <= 0 || read(pages, ee::cheat_pages, sizeof(pages)) < 0) return;
	for (u32 i = 0; i < CHEAT_WORDS * 32 * (CHEAT_PAGE / CHEAT_BLOCK); i++) {
		const u32 page = i / (CHEAT_PAGE / CHEAT_BLOCK), at = game.heap() / CHEAT_PAGE * CHEAT_PAGE + i * CHEAT_BLOCK;
		if (pages[page >> 5] >> (page & 31) & 1 && at >= game.heap() && at < game.heap_end()) reserve(at, CHEAT_BLOCK);
	}
}

static int tell_others(int platform, int scale)
{
	const GameInfo info = { GAME_INFO_VERSION, platform, scale, 0 };
	const int r = put(ee::game_info, info);
	if (r < 0 || names_work()) return r < 0 ? r : publish(GAME_INFO, ee::game_info);
	printf("[gameinfo] other mods can't find it before PS2-IRX-ME 1.2.0\n");
	return 0;
}

IRXME_PLUGIN("p3gameinfo", 1, 2)
{
	static const char *const names[] = { "unknown platform", "PS2", "PCSX2", "PS3" };
	const int chosen = find_resolution(argc > 1 ? read_scale(argv[1]) : 0);
	if (argc > 1 && chosen == AUTOMATIC) printf("[gameinfo] %s is not a resolution multiplier, finding it out instead\n", argv[1]);
	if (get<u32>(RUN_FRAME) == 0) {
		printf("[gameinfo] unexpected game code, not installed\n");
		return MODULE_NO_RESIDENT_END;
	}
	int r = install(ee::payload);
	const int platform = r >= 0 ? call(ee::find_platform) : 0;
	if (platform == PLATFORM_PCSX2) keep_cheats();
	if (r >= 0) r = tell_others(platform, is_console(platform) ? NATIVE_SCALE : scales[chosen]);
	if (r >= 0) r = set_default(chosen);
	if (r >= 0 && is_console(platform)) r = put<int>(ee::p3_settings_mod + __builtin_offsetof(p3s::Mod, count), 0);
	if (r >= 0) r = hook_native(RUN_FRAME, ee::each_frame, ee::run_frame_slot);
	if (r < 0) printf("[gameinfo] could not install (%x)\n", r);
	else printf("[gameinfo] %s, %d bytes at %x\n", names[platform >= 0 && platform <= PLATFORM_PS3 ? platform : 0], static_cast<int>(ee::payload.size), static_cast<int>(ee::payload.base));
	return MODULE_NO_RESIDENT_END;
}
