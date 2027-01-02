/*
 * Scripts for Gray Whale at the desks (see whaley_script.h)
 */
#include "whaley_script.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "climb_pas.h"
#include "fourcoin_pas.h"
#include "painter.h"
#include "whaley_log.h"
#include "whaley_pas.h"
#include "whaley_unit.h"

enum { CARDS_IN_A_TURN = 10000, KEPT = 4000 };

typedef struct {
	whale whale;                           /* first, as the unit takes this for one */
	script_status is;
	demandada_program *program;
	demandada_script *script;
	char *text;                            /* of the script */
	eventlog *log;                         /* beside that of the desk, as it has a session of its own; or NULL */
	whaley_painter *painter;               /* NULL: the pictures aren't here. A script runs without them, too. */
	RenderTexture2D target;
	bool drew;
	char written[KEPT + 1];
	size_t n;
} stage;

/* ---- what it is written in ---- */

static int words_in(const char *text, word *words, int cap)
{
	static const word_kind kinds[] = {
		[DEMANDADA_RESERVED] = WORD_KEYWORD, [DEMANDADA_NAME] = WORD_NAME, [DEMANDADA_NUMBER] = WORD_NUMBER, [DEMANDADA_TEXT] = WORD_TEXT,
		[DEMANDADA_SIGN] = WORD_SIGN, [DEMANDADA_REMARK] = WORD_REMARK, [DEMANDADA_OPEN] = WORD_OPEN
	};
	int n = 0;
	for (int at = 0, length = 0;; at += length) {
		const demandada_kind kind = demandada_word(text, &at, &length);
		if (!kind) return n;
		if (n < cap) words[n] = (word){ at, length, kinds[kind] };
		n++;
	}
}

/* What a script calls itself: the name after PROGRAM. Without that it is called as Turbo Pascal calls a text that has no name yet. */
static void name_of(const char *text, char *name, size_t size)
{
	word first[2] = { { 0, 0, WORD_SIGN } };
	int at = 0, n = 0;
	for (int length = 0; n < 2; at += length) {
		const demandada_kind kind = demandada_word(text, &at, &length);
		if (!kind) break;
		if (kind != DEMANDADA_REMARK) first[n++] = (word){ at, length, kind == DEMANDADA_NAME ? WORD_NAME : WORD_KEYWORD };
	}
	if (n == 2 && first[1].kind == WORD_NAME && word_is(text, &first[0], "program")) snprintf(name, size, "%.*s", first[1].n, text + first[1].at);
	else snprintf(name, size, "noname");
}

/* ---- the game ---- */

static void writes(void *it, char letter)
{
	stage *g = it;
	if (letter == '\t') letter = ' ';
	if ((letter >= 0 && letter < ' ' && letter != '\n') || letter == 127) return;             /* a bell, or where the next line begins */
	if (g->n == KEPT) {
		/* The first half goes, up to the end of a line. */
		const char *from = memchr(g->written + KEPT / 2, '\n', KEPT / 2);
		from = from ? from + 1 : g->written + KEPT / 2;
		g->n -= (size_t)(from - g->written);
		memmove(g->written, from, g->n);
	}
	g->written[g->n++] = letter;
	g->written[g->n] = 0;
}

static const demandada_world world = { .name = "whaley", .unit = whaley_pas, .things = whaley_unit, .writes = writes };

/* What was there goes, and the whale is at the beginning of the level: the same one as in Ada/engine/whale.c, which only has another look. */
static void begin(stage *g, bool logged)
{
	const whaley_config cfg = { .start_level = 1, .start_mode = WHALEY_MODE_NORMAL, .titles = whaley_current_titles };
	demandada_script_free(g->script);
	demandada_program_free(g->program);
	g->script = NULL;
	g->program = NULL;
	if (g->whale.session.game) session_end(&g->whale.session);
	g->whale = (whale){ .down = false };
	g->is = (script_status){ .state = SCRIPT_NONE };
	g->written[g->n = 0] = 0;
	session_start(&g->whale.session, &cfg, true, false);
	if (logged && g->log && whaley_log_watch(g->log, &g->whale.session, &cfg)) {
		g->is.session = eventlog_session(g->log);
		whaley_log_world(g->log, &g->whale.session);
		session_tell(&g->whale.session);
	}
	whale_look(&g->whale);
	g->drew = true;
}

static void leave(void *it)
{
	stage *g = it;
	demandada_script_free(g->script);
	demandada_program_free(g->program);
	free(g->text);
	if (g->whale.session.game) session_end(&g->whale.session);
	eventlog_close(g->log);
	whaley_painter_destroy(g->painter);
	if (g->target.id) UnloadRenderTexture(g->target);
	free(g);
}

static void *enter(eventlog *log)
{
	const char *images = whaley_painter_images(NULL);
	stage *g = calloc(1, sizeof *g);
	if (!g) return NULL;
	g->painter = images ? whaley_painter_create(images) : NULL;
	g->log = eventlog_beside(log);
	begin(g, false);
	return g;
}

/* ---- a script ---- */

static int place_in(const char *text, demandada_place at)
{
	const char *c = text;
	for (int line = 1; line < at.line && strchr(c, '\n'); line++) c = strchr(c, '\n') + 1;
	return (int)(c - text) + at.column - 1;
}

static void wrong_at(stage *g, const char *text, demandada_place at)
{
	if (at.file || !at.line) return;
	g->is.line = at.line;
	g->is.at = place_in(text, at);
	g->is.n = at.length;
}

static const script_status *run(void *it, const char *text)
{
	stage *g = it;
	demandada_complaint wrong = { .at = { 0 } };
	char name[sizeof g->is.name];
	demandada_program *program = demandada_program_new("", text, &world, &wrong);
	name_of(text, name, sizeof name);
	free(g->text);
	g->text = copy_of(text);
	begin(g, program != NULL);
	memcpy(g->is.name, name, sizeof name);
	g->program = program;
	g->script = program ? demandada_script_new(program, g) : NULL;
	g->is.state = g->script ? SCRIPT_RUNS : SCRIPT_WRONG;
	if (g->script) return &g->is;
	snprintf(g->is.error, sizeof g->is.error, "%s", program ? "There isn't enough memory." : wrong.words);
	wrong_at(g, text, wrong.at);
	return &g->is;
}

static void end(stage *g, script_state how)
{
	g->is.state = how;
	eventlog_end(g->log);                  /* The game stays as it is now, so that it can be seen. */
}

static void stop(void *it) { end(it, SCRIPT_STOPPED); }

static void on(void *it, int ticks)
{
	stage *g = it;
	for (; ticks > 0 && g->is.state == SCRIPT_RUNS; ticks--) {
		const demandada_state state = demandada_turn(g->script, CARDS_IN_A_TURN);
		if (state < DEMANDADA_OVER) {
			whale_pass(&g->whale, 1);
			g->is.ticks++;
			g->drew = true;
			continue;
		}
		if (state == DEMANDADA_RAISED) {
			snprintf(g->is.error, sizeof g->is.error, "%s.", engine_exception_name(demandada_script_raised(g->script)));
			wrong_at(g, g->text, demandada_script_place(g->script));
		}
		end(g, state == DEMANDADA_RAISED ? SCRIPT_RAISED : SCRIPT_DONE);
	}
}

static const char *written(void *it) { return ((stage *)it)->written; }

static void show(void *it, Texture2D *to)
{
	stage *g = it;
	if (!g->painter) return;
	if (!g->target.id) {
		g->target = LoadRenderTexture(whaley_screen_width(g->whale.session.game), whaley_screen_height(g->whale.session.game));
		SetTextureFilter(g->target.texture, TEXTURE_FILTER_BILINEAR);
	}
	if (g->drew) whaley_painter_render(g->painter, g->target, g->whale.session.game, g->whale.session.look);
	g->drew = false;
	*to = g->target.texture;
}

/* ---- */

static const char *const examples[] = { climb_pas, fourcoin_pas, NULL };
static const char *const usual[] = {
	"tap", "wait", "left", "right", "begin", "end", "while", "if", "height", "across", "coins", "burnt", "do", "then", "else", "repeat", "until", "for", "to",
	"downto", "not", "and", "or", "div", "mod", "writeln", "inc", "dec", "var", "const", "type", "integer", "boolean", "array", "of", "case", "procedure",
	"function", "program", "uses", "whaley", "true", "false", "write", "record", "string", "longint", "word", "byte", "char", NULL
};

const scripting whaley_scripting = {
	.is = { examples, usual, words_in },
	.name = { TEXT_SCRIPT_NAME }, .icon = { TEXT_SCRIPT_ICON }, .says = { TEXT_SCRIPT_SAYS },
	.unit = whaley_pas, .unit_name = "WHALEY.PAS",
	.game = { TEXT_DESK_WHALEY }, .shape = 320.0f / 568,
	.open = enter, .close = leave, .run = run, .on = on, .stop = stop, .written = written, .picture = show,
};
