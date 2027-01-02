#include <irxme_ee.hpp>
#include "../../include/p3gameinfo.hpp"
#include "../../../p3-mod-settings-lib/include/p3settings.hpp"
#include "../cheats.hpp"
#include "../resolutions.hpp"

struct alignas(16) Command { u32 low, high, reg, unused; };
enum { PRIM, COLOR, UV = 3, VERTEX = 5, TEXTURE = 7, CLAMP = 9, TEXTURE_MODE = 0x15, OFFSET = 0x19, FLUSH = 0x3F, SCISSOR = 0x41, TEST = 0x48, FRAME = 0x4D, DEPTH = 0x4F };
enum { SPRITE = 0x206, SHADED_STRIP = 0x20C, TEXTURED_SPRITE = 0x316, ONLY_ALPHA = 0xFFFFFF };
enum { LINE = 446, LINES = 2, SCREEN_WIDTH = 10, FIRST_SCREEN = 0, SECOND_SCREEN = 0x1180, FRAME_BLOCKS = 32 };
enum { RAMP = 4, GAP = 2, ZOOM = 64, MARK = ZOOM, READ = MARK + (RAMP + GAP) * ZOOM, FULL = 128 };
constexpr u32 SECOND = 294912000, REPEAT = 10u * SECOND;
enum { FAILED = -1, MAX_FAILURES = 4, STEP = 25 };
#define AREA IRXME_VARIABLE(int *, 0x007CD540)
#define REG(address) IRXME_VARIABLE(u32, address)
#define UNCACHED(pointer) ((volatile u32 *)((u32)(pointer) | 0x20000000))

IRXME_FUNCTION(int, sync_path, 0x004F99D0, int, int);
IRXME_FUNCTION(void, set_store_image, 0x004F9CE8, void *, int, int, int, int, int, int, int);
IRXME_FUNCTION(int, store_image, 0x004F9E28, void *, void *);
IRXME_FUNCTION(void, sync_cache, 0x00503A58, void *, void *);
IRXME_FUNCTION(int, game_printf, 0x00541760, const char *, ...);
IRXME_ORIGINAL(void, run_frame);

static int resolution = AUTOMATIC, detected, unknown, used;
static Command commands[40], transfer[8];
static u32 pixels[READ] __attribute__((aligned(64)));

static u32 now() { u32 count; asm volatile("mfc0 %0,$9" : "=r"(count)); return count; }
static int lock() { u32 status; asm volatile("mfc0 %0,$12" : "=r"(status)); if (status & 0x10000) asm volatile("1: di\n sync.p\n mfc0 $8,$12\n srl $8,$8,16\n andi $8,$8,1\n bnez $8,1b" ::: "$8"); return status & 0x10000; }
static void unlock(int enabled) { if (enabled) asm volatile("ei"); }
static int drawing() { return (REG(0x10009000) | REG(0x1000A000)) & 0x100 || REG(0x10003C00) & 0x1F000003 || REG(0x10003020) & 0x1F000C00; }

IRXME_SHARED(GameInfo, game_info);
IRXME_EXPORT int find_platform() { return find_game_platform(); }

IRXME_SHARED(u32, cheat_pages[CHEAT_WORDS]);
IRXME_EXPORT int find_cheats(const u32 *from, const u32 *end)
{
	static u32 upper[32];
	int found = 0;
	const u32 first = reinterpret_cast<u32>(from) / CHEAT_PAGE, last = reinterpret_cast<u32>(end) / CHEAT_PAGE;
	const auto keep = [&](u32 address) {
		const u32 page = address / CHEAT_PAGE - first;
		if (page < last - first + 1 && page < CHEAT_WORDS * 32) { cheat_pages[page >> 5] |= 1u << (page & 31); found = 1; }
	};
	for (const u32 *at = from; at < end; at++) {
		const u32 op = *at >> 26, base = *at >> 21 & 31, low = *at & 0xFFFF;
		if (*at) keep(reinterpret_cast<u32>(at));
		if (op == LUI) upper[*at >> 16 & 31] = low << 16;
		else if (upper[base] && (op == ADDIU || op == ORI || op >= FIRST_LOAD)) keep(upper[base] + (op == ORI ? low : low - (low >> 15 << 16)));
	}
	return found;
}

static void add(u32 reg, u32 low, u32 high = 0) { commands[used++] = Command{ low, high, reg, 0 }; }
static void add_corner(int x, int y) { add(VERTEX, x * 16 | y * 16 << 16); }

static void add_box(int left, int right, int alpha)
{
	add(PRIM, SPRITE);
	add(COLOR, alpha << 24);
	add_corner(left, LINE);
	add_corner(right, LINE + LINES);
}

static void build(int source, int target, int mark)
{
	used = 1;
	add(DEPTH, 0, 1);
	add(TEST, 0x30000);
	add(SCISSOR, 639 << 16, 447 << 16);
	add(OFFSET, 0);
	add(FRAME, source / FRAME_BLOCKS | SCREEN_WIDTH << 16, ONLY_ALPHA);
	add_box(0, RAMP + GAP + 1, 0);
	add(PRIM, SHADED_STRIP);
	for (int i = 0; i < 4; i++) {
		add(COLOR, (i & 1 ? FULL : 0) << 24);
		add_corner(i & 1 ? RAMP : 0, LINE + (i >> 1) * LINES);
	}
	add(FRAME, target / FRAME_BLOCKS | SCREEN_WIDTH << 16, ONLY_ALPHA);
	add_box(0, MARK, mark);
	add(FLUSH, 0);
	add(TEXTURE, source | SCREEN_WIDTH << 14 | 10u << 26 | 9u << 30, 9 >> 2 | 1 << 2 | 1 << 3);
	add(TEXTURE_MODE, 1);
	add(CLAMP, 5);
	add(PRIM, TEXTURED_SPRITE);
	add(UV, (LINE + 1) * 16 << 16);
	add_corner(MARK, LINE);
	add(UV, (RAMP + GAP) * 16 | (LINE + 1) * 16 << 16);
	add_corner(READ, LINE + LINES);
	add(FLUSH, 0);
	commands[0] = Command{ (u32)(used - 1) | 0x8000, 0x10000000, 0xE, 0 };
}

static int draw(int target)
{
	int result = FAILED;
	for (int i = 0, idle = 0; i < 200000 && idle < 500; i++) idle = drawing() ? 0 : idle + 1;
	const int enabled = lock();
	if (!drawing() && !sync_path(0, 0)) {
		for (int i = 0; i < used; i++) {
			for (int idle = 0; REG(0x10003020) & 0x08000000 && idle < 10000; idle++) ;
			asm volatile("lq $8,0(%0)\n sq $8,0(%1)\n sync" :: "r"(&commands[i]), "r"(0x10006000) : "$8", "memory");
		}
		set_store_image(transfer, target, SCREEN_WIDTH, 0, 0, LINE + 1, READ, 1);
		sync_cache(transfer, transfer + 8);
		sync_cache(pixels, pixels + READ);
		if (!sync_path(0, 0)) result = store_image(transfer, pixels);
		sync_cache(pixels, pixels + READ);
	}
	unlock(enabled);
	return result;
}

static int level(int at) { return UNCACHED(pixels)[MARK + at] >> 24; }

static int read_scale(int mark)
{
	enum { END = (RAMP + GAP) * ZOOM };
	int peak = 0, top = 0, first = 0, last = 0, steps = 0, edge, end, scale;
	for (int i = 8; i < MARK - 8; i += 8) if ((int)(UNCACHED(pixels)[i] >> 24) != mark) return FAILED;
	for (int i = 1; i < END; i++) if (level(i) > level(i - 1)) first = steps++ ? first : i, last = i;
	for (int i = 0; i < END; i++) if (level(i) >= peak) peak = level(i), top = i;
	if (peak < FULL / 2 || steps < 2 || top + 2 >= END) return FAILED;
	for (edge = end = top + 1; end + 1 < END && level(end + 1); end++) ;
	const int smooth = level(edge) && end > edge;
	scale = smooth ? (level(edge) - level(end)) * ZOOM * 100 / (peak * (end - edge)) : (steps - 1) * ZOOM * 100 / (last - first);
	const int step = smooth && scale > 300 ? 100 : STEP, near = smooth ? step : scale / 100 + 3, whole = (scale + step / 2) / step * step, apart = scale - whole;
	return apart <= near && apart >= -near ? whole : scale;
}

IRXME_EXPORT int measure(int source, int target)
{
	const int mark = (now() >> 4 & 63) + 1;
	build(source, target, mark);
	return draw(target) ? FAILED : read_scale(mark);
}

static char resolution_help[48] = "Not detected. Choose yours.";

static char *add_text(char *out, const char *text) { while ((*out = *text++)) out++; return out; }

static void show_detected(int scale)
{
	if (!scale) { add_text(resolution_help, "Not detected. Choose yours."); return; }
	char number[8], *out = number;
	if (scale >= 1000) *out++ = '0' + scale / 1000;
	*out++ = '0' + scale / 100 % 10;
	if (scale % 100) *out++ = '.', *out++ = '0' + scale / 10 % 10;
	if (scale % 10) *out++ = '0' + scale % 10;
	*out = 0;
	add_text(add_text(add_text(resolution_help, "Detected: "), number), "x. Change it if that's wrong.");
}

static void measure_scale(volatile GameInfo &info)
{
	static int major, minor, started, failures;
	static u32 since;
	volatile int *area = AREA;
	const int moved = area && (area[0] != major || area[1] != minor), retry = failures && failures < MAX_FAILURES && now() - since > SECOND;
	if (started && !moved && !retry && !info.wanted && now() - since < REPEAT) return;
	if (area) major = area[0], minor = area[1];
	started = 1;
	info.wanted = 0;
	const int scale = measure(FIRST_SCREEN, SECOND_SCREEN), before = detected;
	since = now();
	failures = scale < 0 ? moved ? 1 : failures + 1 : 0;
	if (scale >= 0) detected = scale;
	else if (failures >= MAX_FAILURES) detected = 0;
	unknown = !detected && failures >= MAX_FAILURES;
	if (detected != before) show_detected(detected);
}

static void update_scale()
{
	static int told = FAILED;
	volatile GameInfo &info = game_info;
	if (!is_console(info.platform)) measure_scale(info);
	const int chosen = is_console(info.platform) ? NATIVE_SCALE : scales[resolution], scale = chosen ? chosen : detected;
	info.scale = scale;
	if (scale == told || (!scale && !unknown)) return;
	told = scale;
	if (scale) game_printf("[gameinfo] resolution %d.%02dx\n", scale / 100, scale % 100);
	else game_printf("[gameinfo] can't tell the resolution\n");
}

IRXME_EXPORT void each_frame()
{
	update_scale();
	run_frame();
}

static constexpr const char *resolutions[] = { "Automatic", "Native", "1.25x", "1.5x", "1.75x", "2x", "2.5x", "3x", "4x", "5x", "6x", "7x", "8x", "10x", "12x" };
static_assert(sizeof(resolutions) / sizeof(*resolutions) == RESOLUTIONS);

P3_SETTINGS("gameinfo", "Game Info", nullptr, nullptr,
	p3s::choice("resolution", "PCSX2: resolution", resolution_help, resolution, resolutions, AUTOMATIC));
