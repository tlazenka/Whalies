/*
 * Gray Whale in a window of the desks (see whaley_play.h)
 */
#include "whaley_play.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "painter.h"
#include "sounds.h"
#include "whaley_log.h"

typedef struct {
	session session;
	eventlog *log;                         /* beside that of the desk, as it has a session of its own; or NULL */
	whaley_painter *painter;
	whaley_sounds *sounds;
	RenderTexture2D target;
	char saved[800];                       /* where; "" if the log is in no file */
	bool drew, rests, touched;
} played;

static void find_saved(eventlog *log, char *path, size_t size)
{
	const char *given = getenv("WHALEY_SAVE"), *file = sqlite3_db_filename(eventlog_sqlite(log), "main"), *slash = file ? strrchr(file, '/') : NULL;
	path[0] = 0;
	if (given && *given) snprintf(path, size, "%s", strcmp(given, "none") ? given : "");
	else if (file && *file) snprintf(path, size, "%.*swhaley.sav", slash ? (int)(slash - file) + 1 : 0, file);
}

/* What the game asks for: to be saved, and to be heard */
static void see_to(played *g)
{
	whaley_event event;
	bool saves = false;
	while (whaley_poll_event(g->session.game, &event)) {
		if (event.type == WHALEY_EV_SAVE) saves = true;
		else whaley_sounds_play(g->sounds, &event);
	}
	if (saves && g->saved[0] && !session_write_save(&g->session, g->saved)) TraceLog(LOG_WARNING, "WHALEY: cannot write %s", g->saved);
	whaley_sounds_frame(g->sounds);
}

static void rest(void *it, bool rests)
{
	played *g = it;
	if (rests == g->rests) return;
	g->rests = rests;
	/* As when the phone rings: a finger that is down is taken away. */
	if (rests && g->touched) session_touch(&g->session, 'c', 0, 0);
	g->touched = false;
	session_app(&g->session, rests ? "resign" : "activate");
	if (!rests) whaley_log_world(g->log, &g->session);         /* Somebody may have been in the Builder meanwhile. */
	whaley_sounds_hold(g->sounds, rests);
}

static void leave(void *it)
{
	played *g = it;
	if (g->session.game) {
		rest(g, true);
		session_app(&g->session, "background");        /* The original saves the game then. */
		see_to(g);
		session_end(&g->session);
	}
	eventlog_close(g->log);
	whaley_sounds_destroy(g->sounds);
	whaley_painter_destroy(g->painter);
	if (g->target.id) UnloadRenderTexture(g->target);
	free(g);
}

static void *enter(eventlog *log)
{
	const char *images = whaley_painter_images(NULL);
	whaley_config cfg = { 320, 568, 0, WHALEY_MODE_EXTRA_BOUNCE, NULL, 0, whaley_current_titles };
	played *g = images ? calloc(1, sizeof *g) : NULL;
	char *saved;
	if (!g) return NULL;
	if (!(g->painter = whaley_painter_create(images))) {
		leave(g);
		return NULL;
	}
	if (IsAudioDeviceReady()) g->sounds = whaley_sounds_create(images);
	find_saved(log, g->saved, sizeof g->saved);
	saved = g->saved[0] ? session_read_save(g->saved, &cfg.save_size) : NULL;
	cfg.save_data = saved;
	session_start(&g->session, &cfg, true, false);
	g->log = eventlog_beside(log);
	if (g->log && whaley_log_watch(g->log, &g->session, &cfg)) {
		whaley_log_world(g->log, &g->session);
		session_tell(&g->session);
	}
	free(saved);
	g->target = LoadRenderTexture(whaley_screen_width(g->session.game), whaley_screen_height(g->session.game));
	SetTextureFilter(g->target.texture, TEXTURE_FILTER_BILINEAR);
	g->drew = true;
	return g;
}

static void touch(void *it, char what, float x, float y)
{
	played *g = it;
	if (g->rests) return;
	g->touched = what != 'e';
	session_finger(&g->session, what, x, y);
}

static bool on(void *it, int ticks, bool music)
{
	played *g = it;
	whaley_sounds_music(g->sounds, music);         /* first, so that nothing is heard of a piece that begins just now */
	while (ticks-- > 0 && !g->rests)
		if (session_refresh(&g->session)) g->drew = true;
	see_to(g);
	return whaley_sounds_music(g->sounds, music);
}

static void show(void *it, Texture2D *to)
{
	played *g = it;
	if (g->drew) whaley_painter_render(g->painter, g->target, g->session.game, g->session.look);
	g->drew = false;
	*to = g->target.texture;
}

/* The whale as it is in Assets/player.png, in black dots: grey is a dot in four, and the blue of the flag one in two. */
static const char *const sign[SIGN_ROWS] = {
	"#     # # #     # # # # #       ",
	"## # # # # # #                  ",
	"# # # # # # # # # # # # # # #   ",
	"## # ####### #                  ",
	"############### # # #     #   # ",
	"##############          #   #   ",
	"############### # #    ## # ##  ",
	"# ###      ####        ##   ##  ",
	"#               # #    ## # ##  ",
	"#                      ##   ##  ",
	"#     # # #     # #    ## # ##  ",
	"#                       #   #   ",
	"#     # # # # # # #       #     ",
	"#                               ",
	"#   # # # # # # # # # # # # # # ",
	"#                             ##",
	"#   # # # # # # # # # # # # # ##",
	"#                         ##  ##",
	"#   # # # # # # # # # ######### ",
	"#                   ##########  ",
	"#   # # # # # # # # # ### ##### ",
	"#   #         #         #       ",
	"# # # # # # # # # # # # # # # # ",
	"   ###       ###       ###      ",
	"######### ######### ########   #",
	"######### ######### ######### ##",
	"################################",
	"################################",
	"################################",
	"################################",
	"################################",
	"################################",
};

const playable whaley_playable = {
	.who = "Whaley",
	.name = { TEXT_DESK_WHALEY }, .icon = { TEXT_ICON_WHALEY }, .says = { TEXT_ICON_WHALEY_SAYS },
	.sign = sign, .help = HELP_PLAYED,
	.slim = 320.0f / 568, .broad = 320.0f / 568,
	.open = enter, .close = leave, .touch = touch, .on = on, .rest = rest, .picture = show,
};
