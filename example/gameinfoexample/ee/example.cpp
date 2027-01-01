#include <irxme_ram.hpp>
#include "../../../include/p3gameinfo.hpp"
using namespace irxme;

IRXME_RAM_PLUGIN("gameinfoexample")
{
	static constexpr const char *names[] = { "unknown, gameinfo.irx is missing", "PS2", "PCSX2" };
	print("[example] platform: %s\n", names[game_platform()]);
}

IRXME_EVERY_FRAME
{
	static int known = -1;
	const int scale = game_scale();
	if (scale == known) return;
	known = scale;
	if (!scale) print("[example] resolution unknown\n");
	else if (scale == NATIVE_SCALE) print("[example] native resolution\n");
	else print("[example] upscaled %d.%02dx\n", scale / 100, scale % 100);
}
