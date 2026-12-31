/*
 * Ms Gray Whale-Clooney in a window of the desks (see clooney_play.h)
 */
#include "clooney_play.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "stadium/appearance.h"
#include "stadium/frontend.h"
#include "stadium/phone.h"

#ifdef PLATFORM_WEB
#include <emscripten/html5.h>
#include "rlgl.h"
#endif

/* So many points high is the ride laid out, whatever the size of its window: as on the smallest iPhones. A bubble is as large beside the cart
 * as there, then. */
#define HIGH 667.0f

typedef struct {
	sc_session session;
	sc_appearance appearance;
	sc_frontend *frontend;
	sc_frontend_options options;
	sc_frontend_sound *sound;
	sc_touch_model touches;                /* the ride's finger, */
	sc_phone_touches phone;                /* and the one on the phone of a fan */
	RenderTexture2D target;
	bool drew, rests, touched;
} ride;

static int64_t new_seed(void)
{
	static uint64_t state;
	if (!state) state = (uint64_t)time(NULL) * 6364136223846793005u + (uint64_t)clock();
	state = state * 6364136223846793005u + 1442695040888963407u;
	return 1 + (int64_t)((state >> 33) % 2147483647u);
}

/* What is chosen in the stadium counts there. Here it is the first of its appearances that can be loaded. */
static bool load(ride *g, const char *assets)
{
	char chosen[65], mascots[1024], why[512];
	const sc_appearance_package *showing;
	sc_skin_preference_load("", chosen);
	sc_appearance_init(&g->appearance, assets, chosen, "");
	snprintf(mascots, sizeof mascots, "%s/mascots", assets);
	while ((showing = sc_appearance_active(&g->appearance))) {
		if ((g->frontend = sc_frontend_load(showing->dir, mascots, why, sizeof why))) return true;
		TraceLog(LOG_WARNING, "STADIUM: %s", why);
		if (!sc_appearance_unloadable(&g->appearance, why)) break;
	}
	return false;
}

static void leave(void *it)
{
	ride *g = it;
	sc_frontend_sound_close(g->sound);
	sc_frontend_unload(g->frontend);
	sc_appearance_free(&g->appearance);
	sc_session_free(&g->session);
	if (g->target.id) UnloadRenderTexture(g->target);
	free(g);
}

static void *enter(eventlog *log)
{
	const char *assets = sc_frontend_assets();
	sc_stadium_parameters p;
	ride *g = calloc(1, sizeof *g);
	(void)log;
	if (!g) return NULL;
	sc_session_base(HIGH, HIGH, new_seed(), &p);
	sc_session_init(&g->session, &p);
	g->options = sc_frontend_options_default();
	if (!load(g, assets)) {
		leave(g);
		return NULL;
	}
	if (IsAudioDeviceReady()) {
		const sc_audio_palette palette = sc_frontend_palette(g->frontend);
		g->sound = sc_frontend_sound_open(&palette, g->session.audio_output, assets);
	}
	return g;
}

/* What the ride is drawn into. The grass, the clay and the lines on them are millimetres apart. In a browser raylib gives its pictures 16 bits
 * of depth, with which the clay and the lines are gone. A texture for the depth has 24, in Chrome. */
static RenderTexture2D new_target(int wide, int high)
{
#ifdef PLATFORM_WEB
	if (emscripten_webgl_enable_extension(emscripten_webgl_get_current_context(), "WEBGL_depth_texture")) {
		RenderTexture2D p = LoadRenderTexture(wide, high);
		rlUnloadFramebuffer(p.id);
		p.id = rlLoadFramebuffer();
		p.depth.id = rlLoadTextureDepth(wide, high, false);
		rlFramebufferAttach(p.id, p.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
		rlFramebufferAttach(p.id, p.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
		return p;
	}
#endif
	return LoadRenderTexture(wide, high);
}

static void size(void *it, float width, float height)
{
	ride *g = it;
	const int wide = (int)width, high = (int)height;
	if (wide < 1 || high < 1 || (g->target.id && wide == g->target.texture.width && high == g->target.texture.height)) return;
	if (g->target.id) UnloadRenderTexture(g->target);
	g->target = new_target(wide, high);
	g->options.pixel_scale = (float)high / HIGH;
	/* Until somebody has touched it, it begins again in the new shape. */
	if (sc_session_view_resized(&g->session, (float)wide / g->options.pixel_scale, HIGH, new_seed())) sc_frontend_sound_silence(g->sound);
	g->drew = true;
}

static void touch(void *it, char what, float x, float y)
{
	ride *g = it;
	if (g->rests) return;
	x /= g->options.pixel_scale;
	y /= g->options.pixel_scale;
	g->touched = what != 'e';
	if (what == 'b' && !sc_phone_touch_began(&g->phone, &g->session, 0, x, y)) sc_touch_began(&g->touches, &g->session, 0, x, y);
	if (what == 'm' && !sc_phone_touch_moved(&g->phone, &g->session, 0, x, y)) sc_touch_moved(&g->touches, &g->session, 0, x, y);
	if (what == 'e' && !sc_phone_touch_ended(&g->phone, &g->session, 0, x, y)) sc_touch_ended(&g->touches, &g->session, 0, x, y);
}

/* What VoiceOver offers in the app, with the keys that whale-clooney has for it */
static void key(void *it, char letter)
{
	sc_session *s = &((ride *)it)->session;
	if (letter == 'f' || letter == 'F') sc_session_accessible_shot(s);
	if (letter == 'w' || letter == 'W') sc_session_accessible_whaley(s);
	if (letter == '[' || letter == ']') sc_session_accessible_bounce(s, letter == '[');
}

static void rest(void *it, bool rests)
{
	ride *g = it;
	/* A finger that is down is taken away. It hasn't gone up on the phone's Done, so it goes up beside the phone. */
	if (rests && g->touched && !sc_phone_touch_ended(&g->phone, &g->session, 0, -1, -1)) sc_touch_cancelled(&g->touches, &g->session, 0);
	g->touched = false;
	g->rests = rests;
	if (rests) sc_frontend_sound_silence(g->sound);
}

static bool on(void *it, int ticks, bool music)
{
	ride *g = it;
	sc_frontend_sound_music(g->sound, music);
	while (ticks-- > 0 && !g->rests) {
		sc_session_advance(&g->session);
		/* While the rules are open on the phone, the ride stands still, and so its last sounds are not to be heard again. */
		if (!g->session.reader.active) sc_frontend_sound_voices(g->sound, &g->session);
		g->drew = true;
	}
	return sc_frontend_sound_playing(g->sound);
}

static void show(void *it, Texture2D *to)
{
	ride *g = it;
	if (g->drew && g->target.id) {
		sc_frontend_prepare(g->frontend, &g->session, &g->options);
		BeginTextureMode(g->target);
		sc_frontend_draw(g->frontend, &g->session, &g->options);
		EndTextureMode();
	}
	g->drew = false;
	*to = g->target.texture;
}

/* A ballpark from above: the fence, the grass, and three bases */
static const char *const sign[SIGN_ROWS] = {
	"                                               ",
	"                   #########                   ",
	"              ###################              ",
	"            ######## # # # ########            ",
	"          ##### # # # # # # # # #####          ",
	"        #### # # # # # # # # # # # ####        ",
	"      ##### # # # # # # # # # # # # #####      ",
	"     ### # # # # # # # # # # # # # # # ###     ",
	"    ### # # # # # # # # # # # # # # # # ###    ",
	"   ### # # # # # # # # # # # # # # # # # ###   ",
	"  ### # # # # # # # # # # # # # # # # # # ###  ",
	"   ### # # # # # # #       # # # # # # # ###   ",
	"    ### # # # # #     ###     # # # # # ###    ",
	"     ### # # #        ###        # # # ###     ",
	"      ### # #         ###         # # ###      ",
	"       ###           #   #           ###       ",
	"        ##          #     #          ##        ",
	"         ##        #       #        ##         ",
	"          ##      #         #      ##          ",
	"           ##    #           #    ##           ",
	"            ##  #             #  ##            ",
	"             ###               ###             ",
	"             ###               ###             ",
	"             ####             ####             ",
	"                ##           ##                ",
	"                 ##         ##                 ",
	"                  ##       ##                  ",
	"                   ##     ##                   ",
	"                    ##   ##                    ",
	"                     ## ##                     ",
	"                      ###                      ",
	"                       #                       ",
};

const playable clooney_playable = {
	.who = "Whaley",
	.name = { TEXT_DESK_CLOONEY }, .icon = { TEXT_ICON_CLOONEY }, .says = { TEXT_ICON_CLOONEY_SAYS },
	.sign = sign, .help = HELP_RIDE,
	.slim = 0.46f, .broad = 1.5f,
	.open = enter, .close = leave, .size = size, .touch = touch, .key = key, .on = on, .rest = rest, .picture = show,
};
