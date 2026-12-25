/*
 * Whaley -- raylib front end.
 *
 * Everything the game *is* lives in the portable core (core/whaley.h), and
 * what it looks like today in presentation/whaley_look.h.  This file is the
 * part a platform has to supply: a window, the pointer as a finger, a painter
 * for the draw list and a player for the sound requests.
 *
 *     gray-whale-c-raylib [--resources DIR] [--level N] [--mode M] [--scale S] [--mute]
 *                         [--look 2010|2026] [--reduced-motion] [--invincible]
 *                         [--save FILE] [--fresh] [--small-screen]
 *                         [--still N] [--script FILE | --trace FILE] [--shots DIR] [--shot-every N]
 *                         [--live] [--words] [--record FILE [--player NAME]] [--replay FILE RUN]
 *
 * --look 2010 draws exactly what the original drew.  --invincible, or the
 * key I or F1 while playing, takes the flames their sting, which the original
 * never did.
 *
 * The game starts where the app does, at its menu; --level N starts inside
 * a level instead.  Progress is kept in a file (whaley.sav in the current
 * directory unless --save names another; the browser build uses the page's
 * local storage); --fresh starts as a fresh install without reading it.
 * --small-screen is the 3.5-inch iPhone (320 x 480 points) instead of the
 * 4-inch one (320 x 568).
 *
 * A window that is not the active one is the app made inactive (the game
 * stands still, as it does behind an incoming call); a minimised window or
 * a hidden browser tab is the app in the background, and closing either is
 * leaving it there: the game is saved, as the original saves it then.
 *
 * --still N lets N display refreshes pass at once and then shows that frame
 * for good; it exists to compare what different graphics back ends draw.
 *
 * With --script the game is not played in real time: the file's steps (the
 * scenario language of Objective-C/Harness: wait, tap, drag, down, move, up) are
 * run one display refresh after another and screenshots are written.
 * --trace does the same with a recorded trace (Recordings/traces, unpacked):
 * its launch conditions, its saved game, its refreshes and its touches.
 * That is how rendering is checked on machines without a display.  A trace
 * never touches the save file, and a script only does if --save names one.
 *
 * --script - takes the script from standard input, line by line, so another
 * program can be at the controls: see frontends/common/session.c.
 * --live shows a script in the window at the game's own speed, with sound.
 * Closing the window ends the script.
 *
 * --record puts all that happens into an SQLite file, and --replay plays a run
 * from there: see runs/.
 *
 * --words writes down what happens, a line each, on standard output, or on
 * standard error while that belongs to the program at the controls.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "rlgl.h"

#include "session.h"
#if defined(WHALEY_RUNS)
#include "whaley_runs.h"
#endif

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#endif

/* ---------------------------------------------------------------------- */

static session playing;
static whaley *game;                    /* the session's */
static int game_w, game_h;
static char resources[512];
static RenderTexture2D target;
static bool muted;

static const char *resource_path(const char *file)
{
	static char path[1024];
	snprintf(path, sizeof path, "%s/%s", resources, file);
	return path;
}

static bool find_resources(const char *given)
{
	const char *app = GetApplicationDirectory();
	const char *candidates[] = {
		"resources", "Assets", "../Assets",
		"%sresources", "%s../Resources", "%s../../Assets", "%s../../../Assets",
	};
	if (given) {
		snprintf(resources, sizeof resources, "%s", given);
		return FileExists(resource_path("game_font.png"));
	}
	for (size_t i = 0; i < sizeof candidates / sizeof candidates[0]; i++) {
		if (strstr(candidates[i], "%s")) snprintf(resources, sizeof resources, candidates[i], app);
		else snprintf(resources, sizeof resources, "%s", candidates[i]);
		if (FileExists(resource_path("game_font.png"))) return true;
	}
	return false;
}

/* ---- textures ----------------------------------------------------------
 * The original loads its images with premultiplied alpha and blends with
 * (ONE, ONE_MINUS_SRC_ALPHA); so does this.  raylib's software renderer
 * only knows (SRC_ALPHA, ONE_MINUS_SRC_ALPHA), which gives the same picture
 * from images and colours that are not premultiplied. */

#if defined(GRAPHICS_API_OPENGL_SOFTWARE)
#define PREMULTIPLIED 0
#else
#define PREMULTIPLIED 1
#endif

static Texture2D *textures;
static bool *texture_loaded;

static Texture2D get_texture(int index)
{
	if (!texture_loaded[index]) {
		const char *file = whaley_look_texture_file(index);
		Image img = LoadImage(resource_path(file));
		if (img.data) {
			ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
			if (PREMULTIPLIED) ImageAlphaPremultiply(&img);
			textures[index] = LoadTextureFromImage(img);
			UnloadImage(img);
			/* cocos2d filters sprite textures linearly and tile sets not at all */
			SetTextureFilter(textures[index], whaley_look_texture_unsmoothed(index) ? TEXTURE_FILTER_POINT : TEXTURE_FILTER_BILINEAR);
			SetTextureWrap(textures[index], TEXTURE_WRAP_CLAMP);
		} else {
			TraceLog(LOG_WARNING, "WHALEY: missing image %s", file);
		}
		texture_loaded[index] = true;
	}
	return textures[index];
}

/* ---- painting the draw list -------------------------------------------- */

static void vertex(const whaley_draw *d, float x, float y, float u, float v)
{
	/* node space -> screen points, origin bottom-left -> raylib's top-left */
	float X = (float)(d->a * x + d->c * y + d->tx);
	float Y = (float)(d->b * x + d->d * y + d->ty);
	rlTexCoord2f(u, v);
	rlVertex2f(X, (float)game_h - Y);
}

static void quad(const whaley_draw *d, Texture2D tex, float x, float y, float w, float h,
                 float u0, float v0, float u1, float v1)
{
	unsigned char a = d->alpha, r = d->red, g = d->green, b = d->blue;
	if (PREMULTIPLIED) {                  /* as cocos2d computes the colour of its quads */
		r = (unsigned char)(r * a / 255);
		g = (unsigned char)(g * a / 255);
		b = (unsigned char)(b * a / 255);
	}
	rlSetTexture(tex.id);
	rlBegin(RL_QUADS);
	rlColor4ub(r, g, b, a);
	rlNormal3f(0.0f, 0.0f, 1.0f);
	vertex(d, x, y + h, u0, v0);          /* top left */
	vertex(d, x, y, u0, v1);              /* bottom left */
	vertex(d, x + w, y, u1, v1);          /* bottom right */
	vertex(d, x + w, y + h, u1, v0);      /* top right */
	rlEnd();
	rlSetTexture(0);
}

static void draw_tilemap(const whaley_draw *d)
{
	whaley_tilemap tm;
	whaley_level_tilemap(d->level, &tm);
	if (!tm.tiles) return;
	Texture2D tex = get_texture(d->texture);
	if (!tex.id) return;
	int per_row = (tex.width - tm.margin * 2 + tm.spacing) / (tm.tile_w + tm.spacing);
	if (per_row < 1) return;
	for (int row = 0; row < tm.map_h; row++) {
		for (int col = 0; col < tm.map_w; col++) {
			int gid = tm.tiles[row * tm.map_w + col];
			if (!gid) continue;
			int id = gid - tm.first_gid;
			float sx = (float)((id % per_row) * (tm.tile_w + tm.spacing) + tm.margin);
			float sy = (float)((id / per_row) * (tm.tile_h + tm.spacing) + tm.margin);
			quad(d, tex, (float)(col * tm.tile_w), (float)((tm.map_h - row - 1) * tm.tile_h), (float)tm.tile_w, (float)tm.tile_h,
			     sx / tex.width, sy / tex.height, (sx + tm.tile_w) / tex.width, (sy + tm.tile_h) / tex.height);
		}
	}
}

static void draw_one(const whaley_draw *d)
{
	switch (d->type) {
	case WHALEY_DRAW_QUAD: {
		if (d->texture < 0) break;
		Texture2D tex = get_texture(d->texture);
		if (!tex.id) break;
		float u0 = d->src_x / tex.width, u1 = (d->src_x + d->src_w) / tex.width;
		float v0 = d->src_y / tex.height, v1 = (d->src_y + d->src_h) / tex.height;
		if (d->flip_x) { float t = u0; u0 = u1; u1 = t; }
		if (d->flip_y) { float t = v0; v0 = v1; v1 = t; }
		/* Dust: the original's (SRC_ALPHA, ONE) on its premultiplied colours.
		 * (The software renderer cannot add; there dust is blended like
		 * everything else.) */
		if (d->additive) { rlDrawRenderBatchActive(); rlSetBlendMode(BLEND_ADDITIVE); }
		quad(d, tex, d->x, d->y, d->w, d->h, u0, v0, u1, v1);
		if (d->additive) { rlDrawRenderBatchActive(); rlSetBlendMode(PREMULTIPLIED ? BLEND_ALPHA_PREMULTIPLY : BLEND_ALPHA); }
		break;
	}
	case WHALEY_DRAW_RECT: {
		Texture2D tex = GetShapesTexture();
		Rectangle s = GetShapesTextureRectangle();
		quad(d, tex, d->x, d->y, d->w, d->h, s.x / tex.width, s.y / tex.height,
		     (s.x + s.width) / tex.width, (s.y + s.height) / tex.height);
		break;
	}
	case WHALEY_DRAW_TILEMAP:
		draw_tilemap(d);
		break;
	default:
		break;
	}
}

/* A pixel belongs to a tile when its centre does, as a GPU rasterises the
 * tile's quad. */
static int edge(double v) { return (int)ceil(v - 0.5); }

static void draw_range(const whaley_draw *d, int from, int to);

static void draw_grid(const whaley_draw *d, int begin, int end)
{
	const whaley_draw *gd = &d[begin];
	double step_x = (double)game_w / gd->grid_cols, step_y = (double)game_h / gd->grid_rows;
	for (int col = 0; col < gd->grid_cols; col++) {
		/* neighbouring tiles of a column that still show are painted in one go */
		for (int row = 0; row < gd->grid_rows;) {
			if (!gd->grid_on[col * gd->grid_rows + row]) { row++; continue; }
			int last = row;
			while (last + 1 < gd->grid_rows && gd->grid_on[col * gd->grid_rows + last + 1]) last++;
			int x0 = edge(col * step_x), x1 = edge((col + 1) * step_x);
			int y0 = edge(row * step_y), y1 = edge((last + 1) * step_y);     /* from the bottom */
			if (x1 > x0 && y1 > y0) {
				BeginScissorMode(x0, game_h - y1, x1 - x0, y1 - y0);
				draw_range(d, begin + 1, end);
				EndScissorMode();
			}
			row = last + 1;
		}
	}
}

static void draw_range(const whaley_draw *d, int from, int to)
{
	for (int i = from; i < to; i++) {
		if (d[i].type == WHALEY_DRAW_GRID_BEGIN) {
			int depth = 1, j = i + 1;
			for (; j < to; j++) {
				if (d[j].type == WHALEY_DRAW_GRID_BEGIN) depth++;
				else if (d[j].type == WHALEY_DRAW_GRID_END && --depth == 0) break;
			}
			draw_grid(d, i, j);
			i = j;
		} else {
			draw_one(&d[i]);
		}
	}
}

/* The game is painted at its own resolution, like the original (which ran
 * at one pixel per point), and that picture is scaled to the window. */
static void render_game(void)
{
	int n;
	const whaley_draw *d = playing.look ? whaley_look_draw_list(playing.look, game, &n) : whaley_draw_list(game, &n);
	BeginTextureMode(target);
	ClearBackground(BLACK);
	rlDisableBackfaceCulling();
	BeginBlendMode(PREMULTIPLIED ? BLEND_ALPHA_PREMULTIPLY : BLEND_ALPHA);
	draw_range(d, 0, n);
	EndBlendMode();
	rlEnableBackfaceCulling();
	EndTextureMode();
}

static Rectangle game_rect(void)
{
	float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
	float scale = fminf(sw / game_w, sh / game_h);
	Rectangle r = { (sw - game_w * scale) / 2, (sh - game_h * scale) / 2, game_w * scale, game_h * scale };
	return r;
}

static void present(void)
{
	Rectangle dst = game_rect();
	Rectangle src = { 0, 0, (float)game_w, -(float)game_h };      /* render textures are upside down */
	BeginDrawing();
	ClearBackground(BLACK);
	/* the finished picture is opaque whatever its alpha channel ended up as */
	rlDrawRenderBatchActive();
	rlDisableColorBlend();
	DrawTexturePro(target.texture, src, dst, (Vector2){ 0, 0 }, 0, WHITE);
	rlDrawRenderBatchActive();
	rlEnableColorBlend();
	EndDrawing();
}

/* ---- the saved game ------------------------------------------------------
 * The core says when the original writes its save file and hands over the
 * bytes; where they are kept is the platform's business. */

static const char *save_path = "whaley.sav";
static bool save_enabled = true;

#if defined(PLATFORM_WEB)
EM_JS_DEPS(whaley_save_deps, "$UTF8ToString,$stringToUTF8,$lengthBytesUTF8");

static char *read_saved_game(size_t *size)
{
	int n = EM_ASM_INT({
		try {
			var v = window.localStorage.getItem('whaley.save');
			return v === null ? -1 : lengthBytesUTF8(v);
		} catch (e) { return -1; }
	});
	if (n <= 0) return NULL;
	char *buf = malloc((size_t)n + 1);
	if (!buf) return NULL;
	EM_ASM({ stringToUTF8(window.localStorage.getItem('whaley.save'), $0, $1); }, buf, n + 1);
	*size = (size_t)n;
	return buf;
}

static void write_saved_game(const char *data, size_t size)
{
	EM_ASM({ try { window.localStorage.setItem('whaley.save', UTF8ToString($0, $1)); } catch (e) { } }, data, (int)size);
}
#endif

static void store_saved_game(void)
{
	if (!save_enabled || !whaley_save_size(game)) return;
#if defined(PLATFORM_WEB)
	size_t size = whaley_save_size(game);
	char *buf = malloc(size);
	if (!buf) return;
	whaley_save_data(game, buf, size);
	write_saved_game(buf, size);
	free(buf);
#else
	if (!session_write_save(&playing, save_path)) TraceLog(LOG_WARNING, "WHALEY: cannot write %s", save_path);
#endif
}

/* ---- sound -------------------------------------------------------------- */

typedef struct { int id; Sound alias; } voice;

static bool audio_ready;
static Sound samples[WHALEY_SND_COUNT];
static bool sample_loaded[WHALEY_SND_COUNT];
static voice *voices;
static int nvoices, capvoices;

/* The two long music tracks.  The original plays one of them once from the
 * start of the app, pauses it for a level and resumes it on the menu --
 * where "resume" starts a track over that has run out.  When the app is
 * not active its audio manager stops the music and picks it up again
 * afterwards.
 *
 * On the desktop raylib streams the files.  In a browser an audio element
 * does (web.js), so that 25 MB of music need not be downloaded before the
 * game starts. */
static bool music_enabled;
static bool music_wanted;               /* playing as far as the game is concerned */
static bool music_held;                 /* silenced because the app is not active */

#if defined(PLATFORM_WEB)
static void music_start(int sound, bool loop)
{
	EM_ASM({ if (Module.whaleyMusic) Module.whaleyMusic.play(UTF8ToString($0), $1); }, whaley_sound_file(sound), loop ? 1 : 0);
}
static void music_apply(void)
{
	EM_ASM({ if (Module.whaleyMusic) Module.whaleyMusic.set($0); }, music_wanted && !music_held ? 1 : 0);
}
static void music_update(void) { }
#else
static Music music[2];
static bool music_loaded[2];
static int music_current = -1;

static void music_start(int sound, bool loop)
{
	int m = sound == WHALEY_MUSIC_B ? 1 : 0;
	if (music_current >= 0) StopMusicStream(music[music_current]);
	if (!music_loaded[m]) {
		music[m] = LoadMusicStream(resource_path(whaley_sound_file(sound)));
		music_loaded[m] = true;
	}
	music_current = -1;
	if (IsMusicValid(music[m])) {
		music[m].looping = loop;
		PlayMusicStream(music[m]);
		music_current = m;
	}
}
static void music_apply(void)
{
	if (music_current < 0) return;
	if (music_wanted && !music_held) {
		ResumeMusicStream(music[music_current]);
		/* a track that has run out starts over, as AVAudioPlayer's does */
		if (!IsMusicStreamPlaying(music[music_current])) PlayMusicStream(music[music_current]);
	} else {
		PauseMusicStream(music[music_current]);
	}
}
static void music_update(void)
{
	if (music_current >= 0) UpdateMusicStream(music[music_current]);
}
#endif

static void music_event(const whaley_event *ev)
{
	if (!music_enabled) return;
	switch (ev->type) {
	case WHALEY_EV_MUSIC_PLAY:
		music_wanted = true;
		music_start(ev->arg, ev->value != 0);
		music_apply();
		break;
	case WHALEY_EV_MUSIC_PAUSE:
		music_wanted = false;
		music_apply();
		break;
	case WHALEY_EV_MUSIC_RESUME:
		music_wanted = true;
		music_apply();
		break;
	}
}

/* the app is (not) active */
static void music_hold(bool hold)
{
	if (!music_enabled || music_held == hold) return;
	music_held = hold;
	music_apply();
}

static Sound *sample(int sound)
{
	if (sound < 0 || sound >= WHALEY_SND_COUNT) return NULL;
	if (!sample_loaded[sound]) {
		samples[sound] = LoadSound(resource_path(whaley_sound_file(sound)));
		sample_loaded[sound] = true;
	}
	return IsSoundValid(samples[sound]) ? &samples[sound] : NULL;
}

static voice *find_voice(int id)
{
	for (int i = 0; i < nvoices; i++)
		if (voices[i].id == id) return &voices[i];
	return NULL;
}

static void handle_events(void)
{
	whaley_event ev;
	bool saved = false;
	while (whaley_poll_event(game, &ev)) {
		if (ev.type == WHALEY_EV_SAVE) saved = true;
		if (ev.type == WHALEY_EV_MUSIC_PLAY || ev.type == WHALEY_EV_MUSIC_PAUSE || ev.type == WHALEY_EV_MUSIC_RESUME) {
			music_event(&ev);
			continue;
		}
		if (!audio_ready) continue;
		voice *v = find_voice(ev.id);
		switch (ev.type) {
		case WHALEY_EV_SOURCE_NEW: {
			Sound *s = sample(ev.arg);
			if (!s) break;
			if (nvoices == capvoices) {
				capvoices = capvoices ? capvoices * 2 : 32;
				voices = realloc(voices, sizeof(voice) * (size_t)capvoices);
			}
			voices[nvoices].id = ev.id;
			voices[nvoices].alias = LoadSoundAlias(*s);
			nvoices++;
			break;
		}
		case WHALEY_EV_SOURCE_GAIN:
			if (v) SetSoundVolume(v->alias, (float)ev.value);
			break;
		case WHALEY_EV_SOURCE_PLAY:
			if (v) PlaySound(v->alias);
			break;
		case WHALEY_EV_SOURCE_PLAY_IF_IDLE:
			if (v && !IsSoundPlaying(v->alias)) PlaySound(v->alias);
			break;
		case WHALEY_EV_SOURCE_STOP:
			if (v) StopSound(v->alias);
			break;
		case WHALEY_EV_SOURCE_FREE:
			if (v) {
				StopSound(v->alias);
				UnloadSoundAlias(v->alias);
				*v = voices[--nvoices];
			}
			break;
		case WHALEY_EV_EFFECT: {
			Sound *s = sample(ev.arg);
			if (s) PlaySound(*s);
			break;
		}
		default:
			break;
		}
	}
	if (saved) store_saved_game();        /* the latest save is the one that counts */
	if (music_enabled) music_update();
}

/* ---- the pointer as a finger ------------------------------------------- */

static bool finger_down;
static double finger_x, finger_y;
static bool app_inactive;               /* see "the app's life" below */

static void finger(char what) { session_finger(&playing, what, finger_x, finger_y); }

static void pointer_input(void)
{
	bool down;
	Vector2 p;
	if (GetTouchPointCount() > 0) {
		down = true;
		p = GetTouchPosition(0);
	} else {
		down = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
		p = GetMousePosition();
	}
	Rectangle r = game_rect();
	double x = (p.x - r.x) * game_w / r.width, y = (p.y - r.y) * game_h / r.height;
	if (down && !finger_down) {
		if (app_inactive) return;         /* an inactive app is not touched */
		if (x < 0 || y < 0 || x >= game_w || y >= game_h) return;      /* a press beside the game */
		finger_down = true;
		finger_x = x;
		finger_y = y;
		finger('b');
	} else if (down && finger_down) {
		if (x != finger_x || y != finger_y) {
			finger_x = x;
			finger_y = y;
			finger('m');
		}
	} else if (!down && finger_down) {
		finger_down = false;
		finger('e');
	}
}

/* ---- the extra ------------------------------------------------------------ */

static void set_invincible(bool on)
{
	session_set_invincible(&playing, on);
	SetWindowTitle(on ? "Gray Whale (invincible)" : "Gray Whale");
}

/* ---- real-time loop ------------------------------------------------------ */

static double time_bank;
static long still_at = -1;              /* --still: stop the clock at this refresh */

#if defined(PLATFORM_WEB)
/* The canvas is kept at exactly the size of the page, one canvas pixel per
 * CSS pixel, so that pointer positions mean the same thing whichever of the
 * two the browser glue reports them in. */
static void fit_canvas_to_page(void)
{
	int w = EM_ASM_INT({ return window.innerWidth; }), h = EM_ASM_INT({ return window.innerHeight; });
	if (w > 0 && h > 0 && (w != GetScreenWidth() || h != GetScreenHeight())) SetWindowSize(w, h);
}
#endif

/* ---- the app's life ---------------------------------------------------------
 * The game was written for a phone, where an app can be made inactive (a
 * call comes in) and be sent to the background (the home button).  Here a
 * desktop window that loses the keyboard focus is the first, and a
 * minimised window or a hidden browser tab the second.  What the game does
 * then is the core's business; this only tells it, and does to the sound
 * what iOS and the original's audio manager do. */

static bool app_in_background;
static bool app_came_back;              /* the time spent away is not the game's */

static void app_resign(void)
{
	if (app_inactive) return;
	app_inactive = true;
	if (finger_down) {                    /* iOS takes a touch in progress away */
		finger_down = false;
		session_touch(&playing, 'c', 0, 0);
	}
	session_app(&playing, "resign");
	music_hold(true);
}

static void app_activate(void)
{
	if (!app_inactive) return;
	app_inactive = false;
	session_app(&playing, "activate");
	music_hold(false);
}

static void app_background(void)
{
	if (app_in_background) return;
	app_resign();
	app_in_background = true;
	session_app(&playing, "background");
	handle_events();                      /* the original saves the game here */
	if (audio_ready) SetMasterVolume(0);
}

static void app_foreground(void)
{
	if (!app_in_background) return;
	app_in_background = false;
	session_app(&playing, "foreground");
	if (audio_ready) SetMasterVolume(1);
	app_came_back = true;
}

#if defined(PLATFORM_WEB)
/* Called from the page (web.js) when the tab is hidden or shown.  A hidden
 * tab gets no more frames, so this cannot wait for the next one; and a tab
 * that is closed is hidden first, which is when the game is saved. */
EMSCRIPTEN_KEEPALIVE void whaley_page_hidden(int hidden)
{
	if (!game || still_at >= 0) return;
	if (hidden) {
		app_background();
	} else {
		app_foreground();
		app_activate();
	}
}
#endif

static void watch_window(void)
{
#if defined(PLATFORM_MEMORY)
	(void)app_activate;                   /* no window, nobody to send it anywhere */
	(void)app_background;
	(void)app_foreground;
#elif !defined(PLATFORM_WEB)
	if (still_at >= 0) return;
	if (IsWindowMinimized() || IsWindowHidden()) {
		app_background();
	} else {
		app_foreground();
		if (IsWindowFocused()) app_activate();
		else app_resign();
	}
#endif
}

static void frame(void)
{
#if defined(PLATFORM_WEB)
	fit_canvas_to_page();
#endif
	watch_window();
	if (app_in_background) {
		/* no display refresh reaches an app in the background: no time passes
		 * and nothing new is drawn */
		present();
#if !defined(PLATFORM_WEB)
		WaitTime(0.05);
#endif
		return;
	}
	pointer_input();
	if (IsKeyPressed(KEY_I) || IsKeyPressed(KEY_F1)) set_invincible(!whaley_invincible(game));

	/* The game expects a 60 Hz display; hand it one refresh per 1/60 s of
	 * real time whatever this display's rate is. */
	time_bank += GetFrameTime();
	if (time_bank > 0.25) time_bank = 0.25;
	if (still_at >= 0 || app_came_back) time_bank = 0;
	app_came_back = false;
	bool drew = false;
	while (time_bank >= 1.0 / 60.0) {
		time_bank -= 1.0 / 60.0;
		if (session_refresh(&playing)) drew = true;
	}
	handle_events();
	if (drew) render_game();
	present();
}

/* ---- scripted runs -------------------------------------------------------- */

static const char *shot_dir;
static int shot_every = 0;
static long shots_written;

static void shot(const char *label)
{
	if (!shot_dir) return;
	present();
	Image img = LoadImageFromScreen();
#if defined(GRAPHICS_API_OPENGL_SOFTWARE)
	/* raylib 6.2's software renderer hands the screen back bottom-up and as
	 * BGRA (its GPU back ends return top-down RGBA); put that right */
	ImageFlipVertical(&img);
	if (img.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) {
		unsigned char *px = img.data;
		for (int i = 0; i < img.width * img.height; i++) {
			unsigned char t = px[i * 4];
			px[i * 4] = px[i * 4 + 2];
			px[i * 4 + 2] = t;
		}
	}
#endif
	ExportImage(img, TextFormat("%s/%s.png", shot_dir, label));
	UnloadImage(img);
	shots_written++;
}

/* a script or a recording has had a refresh of the display */
static void show_refresh(session *s, int drew)
{
	if (drew) {
		handle_events();
		render_game();
		long f = (long)whaley_frame_count(game) - 1;
		if (shot_every > 0 && f % shot_every == 0) shot(TextFormat("frame_%05ld", f));
	}
	if (s->live) {
		present();                          /* waits until it is time for the next refresh */
		pointer_input();
	}
}

static void play_sounds(session *s) { (void)s; handle_events(); }
static bool window_closed(session *s) { return s->live && WindowShouldClose(); }

static void write_words(session *s, const char *line)
{
	FILE *f = s->live ? stderr : stdout;
	fprintf(f, "%s\n", line);
	fflush(f);
}

/* ---------------------------------------------------------------------- */

int main(int argc, char **argv)
{
	const char *res = NULL, *script = NULL, *trace = NULL, *record = NULL, *replay = NULL, *player = NULL;
	long long run = 0;
	double scale = 0;
	bool fresh = false, save_given = false, look_of_2010 = false, reduced_motion = false, invincible = false, words = false;
	whaley_config cfg;
	memset(&cfg, 0, sizeof cfg);
	cfg.titles = whaley_current_titles;   /* the paintings are today's, whatever the look */
	cfg.start_level = 0;                  /* the menu */
	cfg.start_mode = WHALEY_MODE_EXTRA_BOUNCE;

	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--resources") && i + 1 < argc) res = argv[++i];
		else if (!strcmp(argv[i], "--level") && i + 1 < argc) cfg.start_level = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--mode") && i + 1 < argc) cfg.start_mode = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atof(argv[++i]);
		else if (!strcmp(argv[i], "--save") && i + 1 < argc) { save_path = argv[++i]; save_given = true; }
		else if (!strcmp(argv[i], "--fresh")) fresh = true;
		else if (!strcmp(argv[i], "--small-screen")) { cfg.screen_width = 320; cfg.screen_height = 480; }
		else if (!strcmp(argv[i], "--still") && i + 1 < argc) still_at = atol(argv[++i]);
		else if (!strcmp(argv[i], "--script") && i + 1 < argc) script = argv[++i];
		else if (!strcmp(argv[i], "--trace") && i + 1 < argc) trace = argv[++i];
		else if (!strcmp(argv[i], "--shots") && i + 1 < argc) shot_dir = argv[++i];
		else if (!strcmp(argv[i], "--shot-every") && i + 1 < argc) shot_every = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--live")) playing.live = true;
		else if (!strcmp(argv[i], "--words")) words = true;
		else if (!strcmp(argv[i], "--record") && i + 1 < argc) record = argv[++i];
		else if (!strcmp(argv[i], "--player") && i + 1 < argc) player = argv[++i];
		else if (!strcmp(argv[i], "--replay") && i + 2 < argc) { replay = argv[++i]; run = atoll(argv[++i]); playing.live = true; }
		else if (!strcmp(argv[i], "--mute")) muted = true;
		else if (!strcmp(argv[i], "--look") && i + 1 < argc && (!strcmp(argv[i + 1], "2010") || !strcmp(argv[i + 1], "2026")))
			look_of_2010 = !strcmp(argv[++i], "2010");
		else if (!strcmp(argv[i], "--reduced-motion")) reduced_motion = true;
		else if (!strcmp(argv[i], "--invincible")) invincible = true;
		else {
			fprintf(stderr, "usage: %s [--resources DIR] [--level 1-6] [--mode 0|1|2] [--scale S] [--mute]\n"
			                "          [--look 2010|2026] [--reduced-motion] [--invincible]\n"
			                "          [--save FILE] [--fresh] [--small-screen]\n"
			                "          [--still N] [--script FILE | --trace FILE] [--shots DIR] [--shot-every N]\n"
			                "          [--live] [--words] [--record FILE [--player NAME]] [--replay FILE RUN]\n", argv[0]);
			return 2;
		}
	}
	if (record && replay) {
		fprintf(stderr, "%s: a run that is played again is on record already\n", argv[0]);
		return 2;
	}
	char *saved_game = NULL;
	/* a scripted run is its own world unless it is told where the save file is */
	if (trace || replay || (script && !save_given)) save_enabled = false;
	if (script && !session_open_script(&playing, script, &cfg)) return 1;
	if (trace && !session_open_recording(&playing, trace, &cfg)) return 1;
	if (save_enabled && !fresh) {
		size_t size = 0;
#if defined(PLATFORM_WEB)
		saved_game = read_saved_game(&size);
#else
		saved_game = session_read_save(save_path, &size);
#endif
		cfg.save_data = saved_game;
		cfg.save_size = saved_game ? size : 0;
	}

#if defined(WHALEY_RUNS)
	whaley_runs *runs = record || replay ? whaley_runs_open(record ? record : replay) : NULL;
	if ((record || replay) && !runs) return 1;
	if (replay && !whaley_runs_start(runs, run, &cfg)) { fprintf(stderr, "%s: there is no run %lld\n", replay, run); return 1; }
#else
	if (record || replay) {
		fprintf(stderr, "%s was built without SQLite, so there is no --record and no --replay: \"make gray-whale-c-runs\" says why\n", argv[0]);
		return 1;
	}
	(void)player; (void)run;
#endif
	playing.refreshed = show_refresh;
	playing.asked = play_sounds;
	playing.closed = window_closed;
	playing.told = write_words;
	session_start(&playing, &cfg, !look_of_2010, reduced_motion);
	game = playing.game;
	game_w = whaley_screen_width(game);
	game_h = whaley_screen_height(game);
#if defined(WHALEY_RUNS)
	if (!player) player = trace ? "recording" : script && !*playing.guard ? "script" : "person";
	if (record && !whaley_runs_record(runs, &playing, &cfg, player)) return 1;
#endif
	free(saved_game);
	if (!words) playing.told = NULL;
	if (words || record) session_tell(&playing);

	SetTraceLogLevel(LOG_WARNING);
#if defined(PLATFORM_MEMORY)
	InitWindow(game_w, game_h, "Gray Whale");
#elif defined(PLATFORM_WEB)
	SetConfigFlags(FLAG_WINDOW_RESIZABLE);
	InitWindow(game_w, game_h, "Gray Whale");
	fit_canvas_to_page();
#else
	SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
	InitWindow(game_w, game_h, "Gray Whale");
	if (scale <= 0) {
		/* the largest of a few sizes that fits this monitor */
		static const double sizes[] = { 2.0, 1.5, 1.25, 1.0 };
		int mh = GetMonitorHeight(GetCurrentMonitor());
		scale = 1.0;
		for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++)
			if (mh <= 0 || game_h * sizes[i] <= mh - 140) { scale = sizes[i]; break; }
	}
	SetWindowMinSize(game_w / 2, game_h / 2);
	SetWindowSize((int)(game_w * scale), (int)(game_h * scale));
	{
		int m = GetCurrentMonitor();
		SetWindowPosition((GetMonitorWidth(m) - (int)(game_w * scale)) / 2, (GetMonitorHeight(m) - (int)(game_h * scale)) / 2);
	}
	SetTargetFPS(60);
#endif
	(void)scale;

	if (!find_resources(res)) {
		fprintf(stderr, "%s: cannot find the game's images and sounds (Assets); pass --resources DIR\n", argv[0]);
		CloseWindow();
		return 1;
	}

	if (invincible) set_invincible(true);
	textures = calloc((size_t)whaley_look_texture_count(), sizeof *textures);
	texture_loaded = calloc((size_t)whaley_look_texture_count(), sizeof *texture_loaded);
	target = LoadRenderTexture(game_w, game_h);
	SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);

#if !defined(PLATFORM_MEMORY)
	if (!muted && ((!script && !trace) || playing.live)) {
		InitAudioDevice();
		audio_ready = IsAudioDeviceReady();
#if defined(PLATFORM_WEB)
		music_enabled = true;             /* the page plays it, whatever became of the audio device */
#else
		music_enabled = audio_ready;
#endif
	}
#endif

	int status = 0;
	if (script || trace || replay) {
		handle_events();
		render_game();
		if (shot_every > 0) shot("frame_00000");
#if defined(WHALEY_RUNS)
		if (replay) status = !whaley_runs_play(runs, run, &playing);
#endif
		if (!replay) status = script ? session_play_script(&playing, script) : session_play_recording(&playing, trace);
		if (!status) {
			shot("last");
			present();
			printf("%s done: %lu frames drawn, %ld screenshots\n", script ? "script" : trace ? "trace" : "run", whaley_frame_count(game), shots_written);
		}
	} else {
		for (long i = 0; i < still_at; i++) session_refresh(&playing);
		handle_events();
		render_game();
		if (still_at >= 0 && shot_dir) shot("still");
#if defined(PLATFORM_MEMORY)
		/* nothing to show it on and nobody to play: --still and --script are this build's uses */
		(void)frame;
		present();
#elif defined(PLATFORM_WEB)
		emscripten_set_main_loop(frame, 0, 1);
#else
		while (!WindowShouldClose()) frame();
		/* Closing the window is pressing the home button for the last time:
		 * the game is saved as it stands. */
		if (still_at < 0) app_background();
#endif
	}

	if (audio_ready) CloseAudioDevice();
	UnloadRenderTexture(target);
	CloseWindow();
#if defined(WHALEY_RUNS)
	if (runs && !whaley_runs_close(runs)) status = 1;
#endif
	session_end(&playing);
	return status;
}
