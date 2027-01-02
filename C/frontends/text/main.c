/*
 * Whaley -- the game as text.
 *
 * A front end for a terminal, and only for that: no window, no graphics
 * library, no sound.  It shows the game in three ways,
 *
 *   --words     what happens, a sentence each
 *   --letters   where everything is, in letters
 *   --blocks    what it looks like, in blocks of colour, two, four or six to
 *               a character
 *
 * and the last two have the words beside them if there is room.  The mouse is
 * the finger, if the terminal says where it is; the arrow keys tap as well.
 *
 *     gray-whale-c-text [--resources DIR] [--level N] [--mode M]
 *                       [--look 2010|2026] [--reduced-motion] [--invincible]
 *                       [--save FILE] [--fresh] [--small-screen]
 *                       [--script FILE | --trace FILE] [--live] [--still N]
 *                       [--log FILE] [--record FILE [--player NAME]] [--replay FILE RUN]
 *                       [--words | --letters | --blocks [2|4|6]]
 *                       [--colors none|16|256|all] [--fps N] [--size COLSxROWS]
 *
 * Most of these are those of gray-whale-c-raylib (frontends/raylib/main.c).  Where standard
 * output is not a terminal there is nothing to play on: the words go there,
 * and with --letters or --blocks the last picture, that of a --script, of a
 * --trace, or of refresh N with --still N, on 80 x 71 characters or --size.
 *
 * What happens in a game that somebody plays goes to Ada's event log, a row for
 * each thing: see Ada/whaley/whaley_log.h.  --log names another, or "none", and
 * logs what else is played as well.
 *
 * --record puts all of it into an SQLite file, and --replay plays a run from
 * there: see runs/.
 *
 * With --script - another program is at the controls (frontends/common), and
 * has standard input and output for itself; the game is on /dev/tty.
 */
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include "letters.h"
#include "picture.h"
#include "screen.h"
#include "session.h"
#if defined(WHALEY_RUNS)
#include "whaley_log.h"
#include "whaley_runs.h"
#endif

enum { WORDS, LETTERS, BLOCKS };

static session playing;
static int showing = -1, division = SCREEN_HALVES, colors = -1, fps = 30;
static const char *save_path;            /* NULL: nothing is kept */
static bool pictures;                    /* the images are there, so blocks can be shown */

/* ---- what happens ---- */

#define KEPT 256
static char kept[KEPT][160];             /* the last lines, for the column beside the picture */
static int nkept;
static FILE *words_to;                   /* or where they go at once */

static void keep_words(session *s, const char *line)
{
	(void)s;
	if (words_to) {
		fprintf(words_to, "%s\n", line);
		fflush(words_to);
	}
	snprintf(kept[nkept++ % KEPT], sizeof kept[0], "%s", line);
}

/* ---- the screen ---------------------------------------------------------- */

static viewport view;
static int cols = 80, rows = 71;         /* of the terminal */
static int column;                       /* where the words begin; 0 if there is no room for them */

/* The whale's middle on the game's screen, from the top left: false if there is none */
static bool find_whale(double *x, double *y)
{
	int n;
	const whaley_draw *d = whaley_draw_list(playing.game, &n);
	for (int i = 0; i < n; i++) {
		if (d[i].role != WHALEY_ROLE_WHALE) continue;
		*x = d[i].tx + d[i].w / 2;
		*y = whaley_screen_height(playing.game) - d[i].ty - d[i].h / 2;
		return true;
	}
	return false;
}

/* As large as it fits, in letters by whole fractions of a tile.  What doesn't fit is cut off where the whale isn't, by whole rows
 * and not before the whale is three of them away from the middle: otherwise nothing would ever stand still. */
static void lay_out(void)
{
	double w = whaley_screen_width(playing.game), h = whaley_screen_height(playing.game), x, y;
	int room = cols >= 80 ? cols - 32 : cols;
	for (int again = 0; again < 2; again++) {
		view.height = 32.0 / 2;
		if (showing == LETTERS) {
			for (int k = 3; k <= 4; k++) if (h / 32 * k <= rows && w / 16 * k <= room) view.height = 32.0 / k;
		} else {
			view.height = fmin(view.height, fmax(4, fmax(h / rows, 2 * w / room)));
		}
		view.width = view.height / 2;
		view.cols = (int)fmin(cols, ceil(w / view.width - 1e-6));
		view.rows = (int)fmin(rows, ceil(h / view.height - 1e-6));
		column = cols - view.cols >= 26 ? view.cols + 2 : 0;
		if (column) break;
		room = cols;
	}
	if (!column && view.rows == rows && rows > 4) view.rows--;       /* the last row is for the last words */
	if (showing == BLOCKS) view.width = w / view.cols;                /* no half columns */
	view.bar = (int)(32 / view.height + 0.5);
	double hidden = h - view.rows * view.height, middle = find_whale(&x, &y) ? y - (view.rows + view.bar) * view.height / 2 : hidden / 2;
	double rows_off = (middle - view.skipped) / view.height;
	if (fabs(rows_off) > 3) view.skipped += (rows_off > 0 ? floor(rows_off - 2) : ceil(rows_off + 2)) * view.height;
	view.skipped = fmax(0, fmin(view.skipped, hidden));
}

/* A line of words, on as many rows as it takes; how many those are.  With `row` below 0 they are only counted. */
static int wrapped(int col, int row, int width, const char *text, unsigned color)
{
	int n = 0;
	while (*text) {
		int len = (int)strlen(text), indent = n ? 5 : 0;
		if (len > width - indent) {
			len = width - indent;
			for (int k = len; k > 0; k--) if (text[k] == ' ') { len = k; break; }
		}
		char part[160];
		snprintf(part, sizeof part, "%.*s", len, text);
		if (row >= 0) screen_text(col + indent, row + n, width, part, color);
		text += len;
		while (*text == ' ') text++;
		n++;
	}
	return n;
}

static void draw_words(void)
{
	static const char *const keys[] = {
		"mouse    your finger", "\xe2\x86\x90 \xe2\x86\x92      tap", "space    pause", "v        letters, blocks", "q        leave" };
	whaley_level_view v;
	int width = cols - column, level = whaley_level_views(playing.game, &v, 1), help = rows > 20 ? 5 : 0, row;
	char line[100];
	if (!column) {
		if (nkept) screen_text(0, view.rows, cols, kept[(nkept - 1) % KEPT], SCREEN_OWN);
		return;
	}
	snprintf(line, sizeof line, level ? "Level %d, %s" : "GRAY WHALE", level ? v.level % 6 + 1 : 0, level ? whaley_current_titles[v.level % 6] : "");
	screen_text(column, 0, width, line, 0xFFFF00u);
	if (level) {
		snprintf(line, sizeof line, "%lu:%02lu   %d coins left%s", v.updates / 3600, v.updates / 60 % 60, v.ncoins,
		         v.paused ? "   paused" : whaley_invincible(playing.game) ? "   invincible" : "");
		screen_text(column, 1, width, line, SCREEN_OWN);
	}
	row = rows - help - (help ? 1 : 0);
	for (int i = nkept - 1; i >= 0 && i > nkept - KEPT; i--) {
		int n = wrapped(column, -1, width - 1, kept[i % KEPT], 0);
		if (row - n < 3) break;
		row -= n;
		wrapped(column, row, width - 1, kept[i % KEPT], i == nkept - 1 ? 0xFFFFFFu : 0xA8A8A8u);
	}
	for (int i = 0; i < help; i++) screen_text(column, rows - help + i, width, keys[i], 0x87AFD7u);
}

static void draw(void)
{
	screen_clear();
	lay_out();
	if (showing == BLOCKS) {
		static unsigned char rgb[1 << 20];
		int n, across = division == SCREEN_HALVES ? 1 : 2, down = division == SCREEN_SIXTHS ? 3 : 2, w = view.cols * across, bar = view.bar * down;
		const whaley_draw *list = playing.look ? whaley_look_draw_list(playing.look, playing.game, &n) : whaley_draw_list(playing.game, &n);
		if (w * view.rows * down * 3 > (int)sizeof rgb) return;
		picture_paint(list, n, view.height <= 1.5 * down);           /* smaller than that it can't be read */
		picture_shrink(0, 0, view.cols * view.width, view.bar * view.height, w, bar, rgb);
		picture_shrink(0, viewport_y(&view, view.bar), view.cols * view.width, (view.rows - view.bar) * view.height, w, view.rows * down - bar, rgb + bar * w * 3);
		screen_picture(0, 0, view.cols, view.rows, division, rgb);
		if (view.height > 1.5 * down) letters_write(playing.game, &view);
	} else {
		letters_draw(playing.game, &view);
	}
	draw_words();
}

/* ---- the terminal ---------------------------------------------------------- */

static int terminal = -1;
static struct termios as_it_was;
static volatile sig_atomic_t resized, leaving, stopping;

static void on_signal(int sig)
{
	if (sig == SIGWINCH) resized = 1;
	else if (sig == SIGTSTP) stopping = 1;
	else leaving = 1;
}

static void send_terminal(const char *s) { if (write(terminal, s, strlen(s)) < 0) leaving = 1; }

static void measure(void)
{
	struct winsize size;
	resized = 0;
	if (ioctl(terminal, TIOCGWINSZ, &size) == 0 && size.ws_col && size.ws_row) { cols = size.ws_col; rows = size.ws_row; }
	screen_size(cols, rows);
}

/* Another screen, so that this one comes back; no cursor; where the mouse is while its button is down; and whether the terminal
 * is the one that is being typed into. */
static void enter_terminal(void)
{
	struct termios raw = as_it_was;
	raw.c_lflag &= ~(tcflag_t)(ICANON | ECHO);
	raw.c_iflag &= ~(tcflag_t)(ICRNL | IXON);
	raw.c_cc[VMIN] = 0;
	raw.c_cc[VTIME] = 0;
	/* Ctrl-Z would stop the program at the controls, but not this one, which is its child. */
	if (playing.live) raw.c_cc[VSUSP] = _POSIX_VDISABLE;
	tcsetattr(terminal, TCSANOW, &raw);
	send_terminal("\033[?1049h\033[?25l\033[2J\033[?1002h\033[?1006h\033[?1004h");
	measure();
}

static void leave_terminal(void)
{
	send_terminal("\033[?1004l\033[?1006l\033[?1002l\033[m\033[?25h\033[?1049l");
	tcsetattr(terminal, TCSANOW, &as_it_was);
}

static bool open_terminal(void)
{
	static const int signals[] = { SIGWINCH, SIGTSTP, SIGINT, SIGTERM, SIGHUP };
	terminal = open("/dev/tty", O_RDWR | O_NOCTTY);
	if (terminal < 0 || tcgetattr(terminal, &as_it_was)) return false;
	struct sigaction act;
	memset(&act, 0, sizeof act);
	act.sa_handler = on_signal;
	for (size_t i = 0; i < sizeof signals / sizeof signals[0]; i++) sigaction(signals[i], &act, NULL);
	signal(SIGPIPE, SIG_IGN);                /* if the program at the controls is gone, the terminal still has to be put in order */
	enter_terminal();
	return true;
}

/* ---- the finger -------------------------------------------------------------- */

static bool finger_down, inactive;
static double finger_x, finger_y;
static int lift_in;                      /* a key has put it down; it goes up again after so many refreshes */

static void finger(char what, double x, double y)
{
	if (what == 'b' ? finger_down || inactive : !finger_down) return;
	if (what != 'e') { finger_x = x; finger_y = y; }
	finger_down = what != 'e';
	lift_in = 0;
	session_finger(&playing, what, finger_x, finger_y);
}

static void tap(double x, double y)
{
	finger('e', 0, 0);
	finger('b', x, y);
	lift_in = 4;
}

/* It lands where the lessons say (Idris/src/HowToPlay.idr): on the upper half of the whale, or with a third bounce beside it, since a
 * finger close to its middle blows a bubble right under it then. */
static void tap_whale(int side)
{
	double x, y;
	whaley_level_view v;
	if (!find_whale(&x, &y) || !whaley_level_views(playing.game, &v, 1)) return;
	tap(x + side * (v.middle ? 26 : 8), y - 8);
}

static void tap_picture(int level)
{
	int n, of;
	const whaley_draw *d = whaley_draw_list(playing.game, &n);
	for (int i = 0; i < n; i++) {
		if (d[i].type != WHALEY_DRAW_QUAD || d[i].texture < 0 || d[i].role == WHALEY_ROLE_PAINTING) continue;
		if (sscanf(whaley_texture_file(d[i].texture), "level%d", &of) != 1 || of != level) continue;
		tap(d[i].a * d[i].w / 2 + d[i].c * d[i].h / 2 + d[i].tx, whaley_screen_height(playing.game) - (d[i].b * d[i].w / 2 + d[i].d * d[i].h / 2 + d[i].ty));
		return;
	}
}

static void set_active(bool active)
{
	if (inactive == !active || playing.live) return;
	if (!active && finger_down) { finger_down = false; session_touch(&playing, 'c', 0, 0); }
	inactive = !active;
	session_app(&playing, active ? "activate" : "resign");
}

/* the mouse, in characters from 1 on */
static void mouse(int button, int col, int row, bool down)
{
	double x = (col - 0.5) * view.width, y = viewport_y(&view, row - 1) + view.height / 2;
	bool on_it = col <= view.cols && row <= view.rows;
	if (button == 0 && down) { if (on_it) finger('b', x, y); }
	else if (button == 0) finger('e', 0, 0);
	else if (button == 32 && finger_down && !lift_in && (x != finger_x || y != finger_y)) finger('m', x, y);
}

static void key(int k)
{
	whaley_level_view v;
	switch (k) {
	case 'q': case 27: case 3: case 4: leaving = 1; break;
	case 'A': tap_whale(0); break;                            /* the arrows: up, right and left */
	case 'C': tap_whale(-1); break;                           /* a bubble on its left sends it to the right */
	case 'D': tap_whale(1); break;
	case ' ': if (!playing.live) tap(160, 16); break;          /* the bar */
	case '\r': tap(160, whaley_screen_height(playing.game) * 0.7); break;
	case 'i': if (!playing.live) session_set_invincible(&playing, !whaley_invincible(playing.game)); break;
	case 'v': if (pictures) showing = showing == BLOCKS ? LETTERS : BLOCKS; break;
	case 'b': division = (division + 1) % 3; break;
	default: if (k >= '1' && k <= '6' && !whaley_level_views(playing.game, &v, 1)) tap_picture(k - '0'); break;
	}
}

/* What the terminal sends: keys, and what begins with an escape */
static void read_terminal(void)
{
	static char in[4096];
	static int n;
	ssize_t got = read(terminal, in + n, sizeof in - (size_t)n - 1);
	int at = 0;
	if (got <= 0) { if (!got || (errno != EAGAIN && errno != EINTR)) leaving = 1; return; }        /* there was something: that it is gone */
	n += (int)got;
	while (at < n) {
		int button, col, row, used = 0;
		char last;
		in[n] = 0;
		if (in[at] != 27) { key((unsigned char)in[at++]); continue; }
		if (at + 1 == n) { key(27); at++; continue; }                        /* nothing comes with it: the key itself */
		if (in[at + 1] != '[' && in[at + 1] != 'O') { at += 2; continue; }
		int end = at + 2;
		while (end < n && (in[end] < '@' || in[end] > '~')) end++;
		if (end == n) break;                                             /* the rest is still to come */
		if (sscanf(in + at, "\033[<%d;%d;%d%c%n", &button, &col, &row, &last, &used) == 4 && used) mouse(button, col, row, last == 'M');
		else if (in[end] == 'I' || (in[end] == 'O' && end == at + 2)) set_active(in[end] == 'I');
		else if (in[end] >= 'A' && in[end] <= 'D') key(in[end]);
		at = end + 1;
	}
	n -= at;
	memmove(in, in + at, (size_t)n);
}

/* ---- playing ------------------------------------------------------------------- */

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

static double due;                       /* when the next refresh is */

/* Ctrl-Z is the home button: the game is saved, and goes on when it is fetched back. */
static void go_to_background(void)
{
	stopping = 0;
	set_active(false);
	session_app(&playing, "background");
	playing.asked(&playing);
	leave_terminal();
	signal(SIGTSTP, SIG_DFL);
	kill(0, SIGTSTP);
	sigset_t set;
	sigemptyset(&set);
	sigaddset(&set, SIGTSTP);
	sigprocmask(SIG_UNBLOCK, &set, NULL);            /* it stops here */
	struct sigaction act;
	memset(&act, 0, sizeof act);
	act.sa_handler = on_signal;
	sigaction(SIGTSTP, &act, NULL);
	enter_terminal();
	session_app(&playing, "foreground");
	set_active(true);
	due = now();
}

/* a refresh of the pretend display, 60 a second: shows what is new, and listens until the next one is due */
static void refreshed(session *s, int drew)
{
	(void)drew;
	s->asked(s);
	if (lift_in && !--lift_in) { lift_in = 0; finger('e', 0, 0); }
	if (terminal < 0) return;
	if (resized) measure();
	if (stopping && !s->live) go_to_background();
	/* a terminal that is too slow for it gets fewer pictures, not a slower game */
	static int left_out;
	bool in_time = s->live || !s->script;                    /* else a script is being gone through as fast as it can be */
	if (++left_out * fps >= 60 && (!in_time || now() < due + 1.0 / 60 || left_out > 30)) {
		draw();
		screen_show(terminal, colors);
		left_out = 0;
	}
	if (!in_time || leaving) return;
	due += 1.0 / 60;
	if (due < now() - 0.25) due = now();
	for (double left = 1; left > 0 && !leaving;) {
		/* select() and not poll(), which macOS doesn't have for terminals */
		fd_set heard;
		struct timeval until = { 0, 0 };
		left = due - now();
		if (left > 0) until.tv_usec = (int)fmin(left * 1e6, 999999);
		FD_ZERO(&heard);
		FD_SET(terminal, &heard);
		if (select(terminal + 1, &heard, NULL, NULL, &until) > 0) read_terminal();
	}
}

static void asked(session *s)
{
	whaley_event ev;
	bool save = false;
	while (whaley_poll_event(s->game, &ev)) if (ev.type == WHALEY_EV_SAVE) save = true;
	if (save && save_path && !session_write_save(s, save_path)) keep_words(s, "The game could not be saved.");
}

static bool closed(session *s) { (void)s; return leaving; }

/* ---------------------------------------------------------------------- */

static const char *find_resources(const char *given)
{
	static const char *const places[] = { "Assets", "resources", "../Assets", "../../Assets" };
	int w = whaley_screen_width(playing.game), h = whaley_screen_height(playing.game);
	if (given) return picture_open(given, w, h) ? given : NULL;
	for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) if (picture_open(places[i], w, h)) return places[i];
	return NULL;
}

static int usage(const char *name)
{
	fprintf(stderr, "usage: %s [--resources DIR] [--level 1-6] [--mode 0|1|2]\n"
	                "          [--look 2010|2026] [--reduced-motion] [--invincible]\n"
	                "          [--save FILE] [--fresh] [--small-screen]\n"
	                "          [--script FILE | --trace FILE] [--live] [--still N]\n"
	                "          [--log FILE] [--record FILE [--player NAME]] [--replay FILE RUN]\n"
	                "          [--words | --letters | --blocks [2|4|6]] [--colors none|16|256|all] [--fps N]\n"
	                "          [--size COLSxROWS]\n", name);
	return 2;
}

int main(int argc, char **argv)
{
	const char *res = NULL, *script = NULL, *trace = NULL, *save = "whaley.sav", *record = NULL, *replay = NULL, *player = NULL, *log_path = NULL;
	long long run = 0;
	bool fresh = false, save_given = false, look = true, reduced_motion = false, invincible = false;
	long still = -1;
	whaley_config cfg;
	memset(&cfg, 0, sizeof cfg);
	cfg.titles = whaley_current_titles;
	cfg.start_mode = WHALEY_MODE_EXTRA_BOUNCE;

	for (int i = 1; i < argc; i++) {
		const char *a = argv[i], *next = i + 1 < argc ? argv[i + 1] : NULL;
		if (!strcmp(a, "--fresh")) fresh = true;
		else if (!strcmp(a, "--small-screen")) { cfg.screen_width = 320; cfg.screen_height = 480; }
		else if (!strcmp(a, "--reduced-motion")) reduced_motion = true;
		else if (!strcmp(a, "--invincible")) invincible = true;
		else if (!strcmp(a, "--live")) playing.live = true;
		else if (!strcmp(a, "--words")) showing = WORDS;
		else if (!strcmp(a, "--letters")) showing = LETTERS;
		else if (!strcmp(a, "--blocks")) {
			showing = BLOCKS;
			if (next && strlen(next) == 1 && strchr("246", *next)) { division = (*next - '2') / 2; i++; }
		}
		else if (!next) return usage(argv[0]);
		else if (!strcmp(a, "--resources")) res = argv[++i];
		else if (!strcmp(a, "--level")) cfg.start_level = atoi(argv[++i]);
		else if (!strcmp(a, "--mode")) cfg.start_mode = atoi(argv[++i]);
		else if (!strcmp(a, "--look") && (!strcmp(next, "2010") || !strcmp(next, "2026"))) look = strcmp(argv[++i], "2010") != 0;
		else if (!strcmp(a, "--save")) { save = argv[++i]; save_given = true; }
		else if (!strcmp(a, "--script")) script = argv[++i];
		else if (!strcmp(a, "--trace")) trace = argv[++i];
		else if (!strcmp(a, "--still")) still = atol(argv[++i]);
		else if (!strcmp(a, "--log")) log_path = argv[++i];
		else if (!strcmp(a, "--record")) record = argv[++i];
		else if (!strcmp(a, "--player")) player = argv[++i];
		else if (!strcmp(a, "--replay") && i + 2 < argc) { replay = argv[++i]; run = atoll(argv[++i]); playing.live = true; }
		else if (!strcmp(a, "--fps")) fps = atoi(argv[++i]);
		else if (!strcmp(a, "--size") && sscanf(next, "%dx%d", &cols, &rows) == 2 && cols > 0 && rows > 0 && cols <= 1000 && rows <= 1000) i++;
		else if (!strcmp(a, "--colors")) {
			static const char *const names[] = { "none", "16", "256", "all" };
			for (int k = 0; k < 4; k++) if (!strcmp(next, names[k])) colors = k;
			if (colors < 0) return usage(argv[0]);
			i++;
		}
		else return usage(argv[0]);
	}

	if (record && replay) {
		fprintf(stderr, "%s: a run that is played again is on record already\n", argv[0]);
		return 2;
	}

	/* a script or a recording is its own world unless it is told where the save file is */
	if (!trace && !replay && still < 0 && (!script || save_given)) save_path = save;
	if (script && !session_open_script(&playing, script, &cfg)) return 1;
	if (trace && !session_open_recording(&playing, trace, &cfg)) return 1;
	char *saved_game = NULL;
	if (save_path && !fresh) {
		size_t size = 0;
		saved_game = session_read_save(save_path, &size);
		cfg.save_data = saved_game;
		cfg.save_size = size;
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
	(void)player; (void)run; (void)log_path;
#endif
	playing.refreshed = refreshed;
	playing.asked = asked;
	playing.closed = closed;
	playing.told = keep_words;
	session_start(&playing, &cfg, look, reduced_motion);
#if defined(WHALEY_RUNS)
	if (!player) player = trace ? "recording" : script && !*playing.guard ? "script" : "person";
	if (record && !whaley_runs_record(runs, &playing, &cfg, player)) return 1;
#endif
	session_set_invincible(&playing, invincible);
	pictures = find_resources(res) != NULL;

	bool asks = script && !strcmp(script, "-");              /* standard input and output are the other program's */
	bool on_terminal = showing != WORDS && still < 0 && (asks ? playing.live : isatty(STDOUT_FILENO) && isatty(STDIN_FILENO));
#if defined(WHALEY_RUNS)
	bool somebody_plays = on_terminal && !script && !trace && !replay;
	eventlog *log = log_path || somebody_plays ? whaley_log_play(log_path, &playing, &cfg) : NULL;
	if (somebody_plays) whaley_log_world(log, &playing);
#endif
	free(saved_game);                        /* the log has it as well, as what the game began with */
	if (on_terminal && !open_terminal()) { fprintf(stderr, "%s: there is no terminal to play on\n", argv[0]); return 1; }
	if (colors < 0) {
		const char *term = getenv("TERM"), *many = getenv("COLORTERM"), *none = getenv("NO_COLOR");
		colors = !on_terminal || (none && *none) || (term && !strcmp(term, "dumb")) ? SCREEN_PLAIN
		       : many && (strstr(many, "truecolor") || strstr(many, "24bit")) ? SCREEN_ALL : term && strstr(term, "256") ? SCREEN_256 : SCREEN_16;
	}
	if (showing < 0) showing = !on_terminal ? WORDS : pictures && colors >= SCREEN_256 ? BLOCKS : LETTERS;
	if (showing == BLOCKS && !pictures) {
		fprintf(stderr, "%s: cannot find the game's images (Assets); pass --resources DIR\n", argv[0]);
		return 1;
	}
	if (showing == WORDS) words_to = asks ? stderr : stdout;
	if (fps < 1 || fps > 60) fps = 30;
	session_tell(&playing);

	int status = 0;
	due = now();
	if (script) status = session_play_script(&playing, script);
	else if (trace) status = session_play_recording(&playing, trace);
#if defined(WHALEY_RUNS)
	else if (replay) status = !whaley_runs_play(runs, run, &playing);
#endif
	else for (long i = 0; !leaving && (still < 0 || i < still) && (on_terminal || still >= 0); i++) refreshed(&playing, session_refresh(&playing));

	if (on_terminal) {
		if (save_path) {                       /* leaving is pressing the home button for the last time */
			set_active(false);
			session_app(&playing, "background");
			asked(&playing);
		}
		leave_terminal();
	} else if (showing != WORDS) {
		screen_size(cols, rows);
		draw();
		screen_print(stdout, colors);
	}
#if defined(WHALEY_RUNS)
	if (runs && !whaley_runs_close(runs)) status = 1;
	eventlog_close(log);
#endif
	session_end(&playing);
	picture_close();
	return status;
}
