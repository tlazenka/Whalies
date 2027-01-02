/*
 * The PC in a window (see window.h).
 */
#include "window.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "code_otf.h"

/* ---- the keyboard ---- */

/* The keys, and the numbers that they have on the PC's keyboard. Those that came later say that by a 224 before their number. */
enum { LATER = 0x100 };
#define KEYS(X) \
	X(ESCAPE, 1, "esc") X(ONE, 2, "1") X(TWO, 3, "2") X(THREE, 4, "3") X(FOUR, 5, "4") X(FIVE, 6, "5") X(SIX, 7, "6") X(SEVEN, 8, "7") \
	X(EIGHT, 9, "8") X(NINE, 10, "9") X(ZERO, 11, "0") X(MINUS, 12, "-") X(EQUAL, 13, "=") X(BACKSPACE, 14, "backspace") X(TAB, 15, "tab") \
	X(Q, 16, "q") X(W, 17, "w") X(E, 18, "e") X(R, 19, "r") X(T, 20, "t") X(Y, 21, "y") X(U, 22, "u") X(I, 23, "i") X(O, 24, "o") \
	X(P, 25, "p") X(LEFT_BRACKET, 26, "[") X(RIGHT_BRACKET, 27, "]") X(ENTER, 28, "enter") X(LEFT_CONTROL, 29, "ctrl") X(A, 30, "a") \
	X(S, 31, "s") X(D, 32, "d") X(F, 33, "f") X(G, 34, "g") X(H, 35, "h") X(J, 36, "j") X(K, 37, "k") X(L, 38, "l") \
	X(SEMICOLON, 39, ";") X(APOSTROPHE, 40, "'") X(GRAVE, 41, "`") X(LEFT_SHIFT, 42, "shift") X(BACKSLASH, 43, "\\") X(Z, 44, "z") \
	X(X, 45, "x") X(C, 46, "c") X(V, 47, "v") X(B, 48, "b") X(N, 49, "n") X(M, 50, "m") X(COMMA, 51, ",") X(PERIOD, 52, ".") \
	X(SLASH, 53, "/") X(RIGHT_SHIFT, 54, "right-shift") X(KP_MULTIPLY, 55, "*") X(LEFT_ALT, 56, "alt") X(SPACE, 57, "space") \
	X(CAPS_LOCK, 58, "caps-lock") X(F1, 59, "f1") X(F2, 60, "f2") X(F3, 61, "f3") X(F4, 62, "f4") X(F5, 63, "f5") X(F6, 64, "f6") \
	X(F7, 65, "f7") X(F8, 66, "f8") X(F9, 67, "f9") X(F10, 68, "f10") X(NUM_LOCK, 69, "num-lock") X(SCROLL_LOCK, 70, "scroll-lock") \
	X(KP_7, 71, NULL) X(KP_8, 72, NULL) X(KP_9, 73, NULL) X(KP_SUBTRACT, 74, NULL) X(KP_4, 75, NULL) X(KP_5, 76, NULL) X(KP_6, 77, NULL) \
	X(KP_ADD, 78, NULL) X(KP_1, 79, NULL) X(KP_2, 80, NULL) X(KP_3, 81, NULL) X(KP_0, 82, NULL) X(KP_DECIMAL, 83, NULL) \
	X(F11, 87, "f11") X(F12, 88, "f12") X(KP_ENTER, LATER | 28, NULL) X(RIGHT_CONTROL, LATER | 29, "right-ctrl") \
	X(KP_DIVIDE, LATER | 53, NULL) X(RIGHT_ALT, LATER | 56, "right-alt") X(HOME, LATER | 71, "home") X(UP, LATER | 72, "up") \
	X(PAGE_UP, LATER | 73, "page-up") X(LEFT, LATER | 75, "left") X(RIGHT, LATER | 77, "right") X(END, LATER | 79, "end") \
	X(DOWN, LATER | 80, "down") X(PAGE_DOWN, LATER | 81, "page-down") X(INSERT, LATER | 82, "insert") X(DELETE, LATER | 83, "delete")

static struct { int key, number; const char *name; int other; } keys[] = {
#define X(key, number, name) { KEY_##key, number, name, 0 },
	KEYS(X)
#undef X
};
enum { KEY_COUNT = sizeof keys / sizeof *keys };

bool window_key(const char *from_to)
{
	const char *sign = strchr(from_to, '=');
	int from = -1, to = -1;
	if (sign == from_to) sign = strchr(from_to + 1, '=');              /* The key itself can be "=". */
	for (int i = 0; sign && i < KEY_COUNT; i++) {
		if (!keys[i].name) continue;
		if (strlen(keys[i].name) == (size_t)(sign - from_to) && !strncmp(keys[i].name, from_to, (size_t)(sign - from_to))) from = i;
		if (!strcmp(keys[i].name, sign + 1)) to = i;
	}
	if (from < 0 || to < 0) return false;
	keys[from].other = keys[to].number;
	return true;
}

static void say(pc *p, int which, int up)
{
	const int numbers[] = { keys[which].number, keys[which].other };
	for (int i = 0; i < 2 && numbers[i]; i++) {
		if (numbers[i] & LATER) pc_key(p, 224);
		pc_key(p, (uint8_t)((numbers[i] & 127) | up));
	}
}

/* A key that stays down says so again and again, as often as this keyboard does it. */
static void tell_keys(pc *p)
{
	for (int i = 0; i < KEY_COUNT; i++) {
		if (IsKeyPressed(keys[i].key) || IsKeyPressedRepeat(keys[i].key)) say(p, i, 0);
		if (IsKeyReleased(keys[i].key)) say(p, i, 128);
	}
}

/* ---- the picture ---- */

/* The PC's picture is as wide as four thirds of its height, whatever it is made of. */
static Rectangle place(void)
{
	const float wide = (float)GetScreenWidth(), high = (float)GetScreenHeight(), w = fminf(wide, high * 4 / 3), h = w * 3 / 4;
	return (Rectangle){ floorf((wide - w) / 2), floorf((high - h) / 2), w, h };
}

/* So many pixels of this screen are in one of its points. */
static float density(void) { return GetScreenWidth() > 0 ? (float)GetRenderWidth() / (float)GetScreenWidth() : 1; }

static Color colour_of(uint32_t c) { return (Color){ (unsigned char)c, (unsigned char)(c >> 8), (unsigned char)(c >> 16), 255 }; }

/* A point of the PC is not as wide as it is high. So the picture is first made larger by whole numbers, and then it is fitted in. */
static void draw_points(const uint32_t *picture, Texture2D points, RenderTexture2D *larger, Rectangle to)
{
	const int wide = (int)ceilf(to.width * density() / PC_WIDE) * PC_WIDE, high = (int)ceilf(to.height * density() / PC_HIGH) * PC_HIGH;
	if (larger->texture.width != wide || larger->texture.height != high) {
		if (larger->id) UnloadRenderTexture(*larger);
		*larger = LoadRenderTexture(wide, high);
		SetTextureFilter(larger->texture, TEXTURE_FILTER_BILINEAR);
	}
	UpdateTexture(points, picture);
	BeginTextureMode(*larger);
	DrawTexturePro(points, (Rectangle){ 0, 0, PC_WIDE, PC_HIGH }, (Rectangle){ 0, 0, (float)wide, (float)high }, (Vector2){ 0 }, 0, WHITE);
	EndTextureMode();
	BeginDrawing();
	ClearBackground(BLACK);
	DrawTexturePro(larger->texture, (Rectangle){ 0, 0, (float)wide, -(float)high }, to, (Vector2){ 0 }, 0, WHITE);
}

/* A letter of this font is so wide for its height. All are. */
#define LETTER_WIDE 0.525f

/* The PC's own letters are not here. These are as large as fits into one of its 80 columns. Of what isn't a letter there is a triangle. */
static void draw_letters(const pc *p, Font *font, int *size, Rectangle to, double now)
{
	const float wide = to.width / PC_COLUMNS, high = to.height / PC_ROWS, points = wide / LETTER_WIDE;
	const int cursor = pc_cursor(p), pixels = (int)(points * density());
	if (*size != pixels) {
		if (font->glyphCount) UnloadFont(*font);
		*size = pixels;
		*font = LoadFontFromMemory(".otf", code_otf, code_otf_size, pixels, NULL, 0);
		SetTextureFilter(font->texture, TEXTURE_FILTER_BILINEAR);
	}
	BeginDrawing();
	ClearBackground(BLACK);
	for (int i = 0; i < PC_COLUMNS * PC_ROWS; i++) {
		const uint8_t letter = p->store[0xB8000 + i * 2], colours = p->store[0xB8001 + i * 2];
		const Color ink = colour_of(pc_colour(p, colours & 15)), paper = colour_of(pc_colour(p, colours >> 4 & 7));
		const float x = to.x + wide * (float)(i % PC_COLUMNS), y = to.y + high * (float)(i / PC_COLUMNS);
		if (colours >> 4 & 7) DrawRectangleRec((Rectangle){ x, y, wide, high }, paper);
		if (letter > 32 && letter < 127) DrawTextCodepoint(*font, letter, (Vector2){ x, y + (high - points) / 2 }, points, ink);
		else if (letter == 16)
			DrawTriangle((Vector2){ x, y + high * 0.25f }, (Vector2){ x, y + high * 0.75f }, (Vector2){ x + wide, y + high * 0.5f }, ink);
		if (i == cursor && fmod(now, 0.5) < 0.25) DrawRectangleRec((Rectangle){ x, y + high * 0.85f, wide, high * 0.1f }, ink);
	}
}

/* ---- the time ---- */

enum { LOOK_EVERY = 500000 };

/* The PC goes on up to this time. What the beam has painted until it was last at the bottom is the picture. */
static void go_on(engine *e, uint64_t until, uint32_t *painted, uint32_t *picture)
{
	while (e->state == ENGINE_RUNS && e->pc->clock < until) {
		const uint64_t next = e->pc->clock + LOOK_EVERY;
		engine_run(e, next < until ? next : until);
		if (e->pc->mode != 3 && pc_paint(e->pc, painted)) memcpy(picture, painted, PC_WIDE * PC_HIGH * sizeof *picture);
	}
}

void window_run(engine *e, const char *title, long most)
{
	static uint32_t painted[PC_WIDE * PC_HIGH], picture[PC_WIDE * PC_HIGH];
	RenderTexture2D larger = { 0 };
	Font font = { 0 };
	int size = 0;
	uint64_t until = e->pc->clock;

	SetTraceLogLevel(LOG_WARNING);
#if !defined(PLATFORM_MEMORY)
	SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI | FLAG_VSYNC_HINT);
#endif
	InitWindow(960, 720, title);
#if !defined(PLATFORM_MEMORY)
	SetWindowMinSize(320, 240);
	SetTargetFPS(60);
#endif
	SetExitKey(KEY_NULL);
	const Texture2D points = LoadTextureFromImage((Image){ picture, PC_WIDE, PC_HIGH, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 });

	double last = GetTime();
	for (long i = 0; e->state == ENGINE_RUNS && (most ? i < most : !WindowShouldClose()); i++) {
		const double now = GetTime();
		until += most ? 16666667 : (uint64_t)(fmin(now - last, 0.1) * 1e9);      /* After a longer pause it goes on from where it was. */
		last = now;
		tell_keys(e->pc);
		go_on(e, until, painted, picture);
		if (e->pc->mode == 3) draw_letters(e->pc, &font, &size, place(), now);
		else draw_points(picture, points, &larger, place());
		EndDrawing();
	}
	if (font.glyphCount) UnloadFont(font);
	if (larger.id) UnloadRenderTexture(larger);
	UnloadTexture(points);
	CloseWindow();
}
