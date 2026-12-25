/*
 * autoplay -- finds a way through a level and writes it down as a scenario.
 *
 * The long scenarios in Recordings/scenarios (a whole level played from its
 * first frame to the next level's) were not typed by hand: this program
 * searched for them.  It drives the portable core, tries taps at the
 * moments that matter (the top of a jump, the start of a fall, standing
 * still), looks a little way ahead, and backs out of dead ends.  POSIX
 * only: it branches the simulation with fork().
 *
 * What it writes is only a list of inputs.  The reference harness then
 * plays those inputs on the ORIGINAL game to record the trace, so nothing
 * here needs to be trusted -- a poor search just yields a duller scenario.
 *
 *     autoplay LEVEL MODE OUT.txt [options]
 *
 *     LEVEL 0 starts the app at its menu instead of inside a level; --prefix
 *     then has to lead into one.
 *
 *     --screen WxH     the screen in points (default 320x568; 320x480 is the
 *                      3.5-inch one)
 *     --save FILE      the saved game to launch with (the D lines of a trace
 *                      the harness recorded from the same "save" lines)
 *     --header FILE    lines to copy to the top of the scenario (those "save"
 *                      lines, comments)
 *     --prefix FILE    scenario lines (wait, tap, down, move, up) to play
 *                      before the search begins
 *     --suffix FILE    scenario lines to append after the search's own ending
 *     --after N        refreshes to keep going after the end (default 150)
 *     --tap-win N      tap the score screen N refreshes after the goal is
 *                      reached instead of waiting for it to go away
 *     --pause-at K     at the K-th decision, pause, wait and continue
 *     --die-at K       from the K-th decision on, look for a flame instead
 *                      of the goal; the scenario then covers dying and the
 *                      level starting over, and plays on for --after
 *     --stop-at K      stop at the K-th decision (a level too long to finish)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>

#include "wy_game.h"

static whaley *g;
static long refresh;
static int level_no, mode_no;

/* ---- the scenario so far ------------------------------------------------- */

typedef struct { long wait; double x, y; int hold; int is_tap; } item;   /* is_tap: 1 tap, 2 down, 3 move, 4 up */
static item *items;
static int nitems, capitems;
static const char *header_path, *suffix_path;
static int screen_w = 320, screen_h = 568;

static void log_item(item it)
{
	if (!it.is_tap && nitems && !items[nitems - 1].is_tap) { items[nitems - 1].wait += it.wait; return; }
	if (nitems == capitems) { capitems = capitems ? capitems * 2 : 256; items = realloc(items, sizeof(item) * (size_t)capitems); }
	items[nitems++] = it;
}

static void drain(void)
{
	whaley_event ev;
	while (whaley_poll_event(g, &ev)) { }
}

static void step(int n)
{
	for (int i = 0; i < n; i++) {
		refresh++;
		whaley_vsync(g, (double)refresh * WHALEY_FRAME_TIME);
	}
	drain();
	if (n > 0) { item it = { n, 0, 0, 0, 0 }; log_item(it); }
}

static void tap(double x, double y, int hold)
{
	item it = { 0, x, y, hold, 1 };
	whaley_touch_began(g, x, y);
	for (int i = 0; i < hold; i++) { refresh++; whaley_vsync(g, (double)refresh * WHALEY_FRAME_TIME); }
	whaley_touch_ended(g);
	drain();
	log_item(it);
}

static void copy_lines(FILE *out, const char *path)
{
	char line[1024];
	FILE *in = path ? fopen(path, "r") : NULL;
	if (path && !in) { perror(path); exit(1); }
	if (!in) return;
	while (fgets(line, sizeof line, in)) fputs(line, out);
	fclose(in);
}

static void write_scenario(const char *path, const char *comment)
{
	FILE *f = fopen(path, "w");
	if (!f) { perror(path); exit(1); }
	fprintf(f, "# %s\n# (found by tests/tools/autoplay.c; do not edit by hand)\n", comment);
	if (screen_w != 320 || screen_h != 568) fprintf(f, "screen %d %d\n", screen_w, screen_h);
	copy_lines(f, header_path);
	if (level_no > 0) fprintf(f, "level %d %d\n", level_no, mode_no);
	for (int i = 0; i < nitems; i++) {
		switch (items[i].is_tap) {
		case 1: fprintf(f, "tap %.0f %.0f %d\n", items[i].x, items[i].y, items[i].hold); break;
		case 2: fprintf(f, "down %.0f %.0f\n", items[i].x, items[i].y); break;
		case 3: fprintf(f, "move %.0f %.0f\n", items[i].x, items[i].y); break;
		case 4: fprintf(f, "up\n"); break;
		default: fprintf(f, "wait %ld\n", items[i].wait); break;
		}
	}
	copy_lines(f, suffix_path);
	fclose(f);
}

/* plays scenario lines on the core and takes them into the scenario */
static void play_prefix(const char *path)
{
	char line[512];
	FILE *in = fopen(path, "r");
	if (!in) { perror(path); exit(1); }
	while (fgets(line, sizeof line, in)) {
		char cmd[32];
		double a = 0, b = 0, c = 0;
		char *hash = strchr(line, '#');
		if (hash) *hash = 0;
		int n = sscanf(line, "%31s %lf %lf %lf", cmd, &a, &b, &c);
		if (n < 1) continue;
		if (!strcmp(cmd, "wait")) step((int)a);
		else if (!strcmp(cmd, "tap")) tap(a, b, n >= 4 ? (int)c : 3);
		else if (!strcmp(cmd, "down")) { item it = { 0, a, b, 0, 2 }; whaley_touch_began(g, a, b); drain(); log_item(it); }
		else if (!strcmp(cmd, "move")) { item it = { 0, a, b, 0, 3 }; whaley_touch_moved(g, a, b); drain(); log_item(it); }
		else if (!strcmp(cmd, "up")) { item it = { 0, 0, 0, 0, 4 }; whaley_touch_ended(g); drain(); log_item(it); }
		else { fprintf(stderr, "autoplay: %s: cannot play '%s'\n", path, cmd); exit(1); }
	}
	fclose(in);
}

/* ---- looking at the game --------------------------------------------------- */

static wn *game_layer(void)
{
	wn *scene = g->runningScene;
	if (scene && scene->kind == WN_TRANSITION) scene = scene->inScene;
	if (!scene) return NULL;
	for (int i = 0; i < scene->nkids; i++)
		if (scene->kids[i] && scene->kids[i]->cls == WC_GAME) return scene->kids[i];
	return NULL;
}

static int *dist;                       /* tiles to the goal, walls in the way */
static const wy_levelinfo *map;

static void flood(void)
{
	int w = map->map_w, h = map->map_h;
	int *queue = malloc(sizeof(int) * (size_t)(w * h));
	int head = 0, tail = 0;
	dist = malloc(sizeof(int) * (size_t)(w * h));
	for (int i = 0; i < w * h; i++) dist[i] = 1 << 28;
	int gc = (map->goal_x + 16) / map->tile_w, gr = h - 1 - (map->goal_y + 16) / map->tile_h;
	dist[gr * w + gc] = 0;
	queue[tail++] = gr * w + gc;
	while (head < tail) {
		int c = queue[head++], x = c % w, y = c / w;
		static const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
		for (int k = 0; k < 4; k++) {
			int nx = x + dx[k], ny = y + dy[k];
			if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
			if (map->meta[ny * w + nx] == map->gid_wall) continue;
			if (dist[ny * w + nx] > dist[c] + 1) { dist[ny * w + nx] = dist[c] + 1; queue[tail++] = ny * w + nx; }
		}
	}
	free(queue);
}

static double score_now(void)
{
	wn *layer = game_layer();
	wy_game *gm = GAME(layer);
	wn *p = gm->player;
	int w = map->map_w, h = map->map_h;
	int c = (int)((p->position.x + 16) / map->tile_w), r = h - 1 - (int)((p->position.y + 16) / map->tile_h);
	if (c < 0) c = 0;
	if (c >= w) c = w - 1;
	if (r < 0) r = 0;
	if (r >= h) r = h - 1;
	double d = dist[r * w + c];
	/* inside a tile, prefer being nearer the goal */
	double gx = map->goal_x + 16, gy = map->goal_y + 16;
	double fine = fabs(p->position.x + 16 - gx) + fabs(p->position.y + 16 - gy);
	return -(d * 64 + fine * 0.5);
}

enum { ST_RUN, ST_DECIDE, ST_DEAD, ST_WON };

static int last_air = -1;
static long grounded_for, falling_for;

/* Runs the game up to the next moment worth a decision: the top of a jump,
 * the start of a fall, a long fall still going on, or standing still. */
static int advance(long limit)
{
	for (long i = 0; i < limit; i++) {
		wn *layer = game_layer();
		if (layer) {
			wy_game *gm = GAME(layer);
			wy_player *pl = PLAYER(gm->player);
			if (pl->hasWon) return ST_WON;
			if (pl->isDead) return ST_DEAD;
			int air = pl->airMode;
			bool falling = air == JUMPING_DOWN || air == FALLING;
			bool decide = false;
			if (falling) {
				if (!(last_air == JUMPING_DOWN || last_air == FALLING)) { decide = true; falling_for = 0; }
				else if (++falling_for >= 30) { decide = true; falling_for = 0; }
				grounded_for = 0;
			} else if (air == GROUNDED) {
				if (++grounded_for >= 16 && !pl->isMovingLaterally) { decide = true; grounded_for = 0; }
			} else {
				grounded_for = 0;
			}
			last_air = air;
			if (decide) return ST_DECIDE;
		}
		step(1);
	}
	return ST_DEAD;
}

typedef struct { int kind; double dx, dy; int delay; } action;   /* kind 0: wait, 1: tap at an offset from the whale */

static bool apply(action a)
{
	if (a.delay > 0) step(a.delay);
	if (a.kind == 0) return true;
	wn *layer = game_layer();
	wy_game *gm = GAME(layer);
	wn *p = gm->player;
	if (PLAYER(p)->isDead || PLAYER(p)->hasWon) return false;
	double nx = p->position.x + 16 + a.dx, ny = p->position.y + a.dy;
	double vx = nx + layer->position.x, vy = g->winSize.h - (ny + layer->position.y);
	vx = floor(vx + 0.5);
	vy = floor(vy + 0.5);
	if (vx < 2 || vx > g->winSize.w - 2 || vy < 40 || vy > g->winSize.h - 2) return false;
	tap(vx, vy, 2);
	/* the tap's two refreshes went by without a look at the whale */
	last_air = PLAYER(p)->airMode;
	return true;
}

/* ---- search ------------------------------------------------------------- */

#define VISITED_BITS 22
static unsigned char *visited;          /* shared between the forked branches */
static long *budget;                    /* shared count of branches still allowed */
static double *best;                    /* shared: the best score reached, for progress reports */
static const char *out_path;
static long after_frames = 150;
static long tap_win = -1;
static int pause_at = -1, die_at = -1, stop_at = -1;

static int shown_level, shown_mode;      /* the level the search plays, for the scenario's comment */
static const char *from_where = "from the first frame";

static bool seen_before(void)
{
	wn *layer = game_layer();
	wy_game *gm = GAME(layer);
	wn *p = gm->player;
	wy_player *pl = PLAYER(p);
	unsigned long key = (unsigned long)(p->position.x / 8) * 73856093UL ^ (unsigned long)(p->position.y / 8) * 19349663UL
	                  ^ (unsigned long)pl->airMode * 83492791UL ^ (unsigned long)((refresh % 240) / 30) * 2654435761UL;
	key &= (1UL << VISITED_BITS) - 1;
	if (visited[key]) return true;
	visited[key] = 1;
	return false;
}

static void finish(void)
{
	/* the win screen, the change of scene and a little of the next level */
	char comment[200];
	if (tap_win >= 0) {
		step((int)tap_win);
		tap(160, 300, 2);
		step(40);
		snprintf(comment, sizeof comment, "Level %d, mode %d: played %s to the goal; the score screen is tapped "
		         "%ld refreshes later; then on into the next scene.", shown_level, shown_mode, from_where, tap_win);
	} else {
		step(40 + 180 + 30);
		snprintf(comment, sizeof comment, "Level %d, mode %d: played %s to the goal and on into the next scene.",
		         shown_level, shown_mode, from_where);
	}
	step(60 + (int)after_frames);
	write_scenario(out_path, comment);
}

static void finish_dead(void)
{
	/* two seconds lying dead, the change of scene, and the level again */
	char comment[200];
	step(125 + 40 + (int)after_frames);
	snprintf(comment, sizeof comment, "Level %d, mode %d: played for a while, then into a flame; the level starts over%s.",
	         shown_level, shown_mode, GAME(game_layer())->level->ncaptured ? " from the last coin" : "");
	write_scenario(out_path, comment);
}

/* pause with a tap on the bar at the top, look at the paused game, tap again to go on */
static void pause_and_resume(void)
{
	tap(200, 16, 2);
	step(47);
	tap(200, 16, 2);
	wy_player *pl = PLAYER(GAME(game_layer())->player);
	last_air = pl->airMode;
}

static int solve(int depth)
{
	bool want_death = die_at >= 0 && depth >= die_at;
	int st = advance(2000);
	if (st == ST_WON) { if (want_death) return 0; finish(); return 1; }
	if (st == ST_DEAD) { if (!want_death) return 0; finish_dead(); return 1; }
	if (refresh > 60000 || depth > 1200) return 0;
	if (depth == stop_at) {
		char comment[200];
		step((int)after_frames);
		snprintf(comment, sizeof comment, "Level %d, mode %d: the first %ld refreshes of a run towards the goal.", shown_level, shown_mode, refresh);
		write_scenario(out_path, comment);
		return 1;
	}
	if (depth == pause_at) {
		pause_and_resume();
		st = advance(2000);
		if (st != ST_DECIDE) return 0;
	}
	if (seen_before()) return 0;
	if (__sync_sub_and_fetch(budget, 1) < 0) return 0;

	double here = score_now();
	if (here > *best) {
		*best = here;
		wn *p = GAME(game_layer())->player;
		fprintf(stderr, "  depth %d, refresh %ld: whale at (%g, %g), score %.0f\n", depth, refresh, p->position.x, p->position.y, here);
	}

	wy_player *pl = PLAYER(GAME(game_layer())->player);
	action cands[32];
	int n = 0;
	if (pl->airMode == GROUNDED) {
		cands[n++] = (action){ 1, -30, -10, 0 };  /* a bubble at the left foot: the whale walks right */
		cands[n++] = (action){ 1, 30, -10, 0 };
		cands[n++] = (action){ 1, 0, -10, 0 };
		cands[n++] = (action){ 0, 0, 0, 30 };
	} else {
		/* under water the whale only rises 45 points per jump, so the bubble has to sit close */
		bool water = GAME(game_layer())->waterLevel;
		const double dys[2] = { water ? -47 : -52, water ? -60 : -80 };
		static const int delays[] = { 0, 7 };
		for (int d = 0; d < 2; d++) {
			for (int k = 0; k < 2; k++) {
				cands[n++] = (action){ 1, 0, dys[k], delays[d] };
				cands[n++] = (action){ 1, -30, dys[k], delays[d] };
				cands[n++] = (action){ 1, 30, dys[k], delays[d] };
			}
		}
		cands[n++] = (action){ 0, 0, 0, 1 };
	}

	/* look ahead: where does each choice leave the whale at its next decision? */
	double scores[32];
	for (int i = 0; i < n; i++) {
		int fd[2];
		scores[i] = -1e18;
		if (pipe(fd)) continue;
		pid_t pid = fork();
		if (pid == 0) {
			double s = -1e18;
			close(fd[0]);
			if (apply(cands[i])) {
				int r = advance(600);
				if (want_death) {
					/* now a flame is the goal: any death will do, and failing that, anywhere new */
					if (r == ST_DEAD && PLAYER(GAME(game_layer())->player)->isDead) s = 1e9;
					else if (r == ST_DECIDE) s = (double)(rand() % 1000);
				} else if (r == ST_WON) s = 1e9;
				else if (r != ST_DEAD) s = score_now();
			}
			if (write(fd[1], &s, sizeof s) != sizeof s) _exit(2);
			_exit(0);
		}
		close(fd[1]);
		if (pid > 0) {
			if (read(fd[0], &scores[i], sizeof scores[i]) != sizeof scores[i]) scores[i] = -1e18;
			waitpid(pid, NULL, 0);
		}
		close(fd[0]);
	}

	int order[32];
	for (int i = 0; i < n; i++) order[i] = i;
	for (int i = 0; i < n; i++)
		for (int j = i + 1; j < n; j++)
			if (scores[order[j]] > scores[order[i]]) { int t = order[i]; order[i] = order[j]; order[j] = t; }

	for (int k = 0; k < n && k < 6; k++) {
		int i = order[k];
		if (scores[i] <= -1e17) break;
		pid_t pid = fork();
		if (pid == 0) {
			if (!apply(cands[i])) _exit(1);
			_exit(solve(depth + 1) ? 0 : 1);
		}
		int status = 0;
		waitpid(pid, &status, 0);
		if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return 1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	if (argc < 4) {
		fprintf(stderr, "usage: autoplay LEVEL MODE OUT.txt [--screen WxH] [--save FILE] [--header FILE] [--prefix FILE] [--suffix FILE]\n"
		                "                [--after N] [--tap-win N] [--pause-at K] [--die-at K] [--stop-at K]\n");
		return 2;
	}
	const char *save_path = NULL, *prefix_path = NULL;
	level_no = atoi(argv[1]);
	mode_no = atoi(argv[2]);
	out_path = argv[3];
	for (int i = 4; i < argc; i++) {
		if (!strcmp(argv[i], "--screen") && i + 1 < argc) {
			if (sscanf(argv[++i], "%dx%d", &screen_w, &screen_h) != 2) { fprintf(stderr, "autoplay: --screen wants WxH\n"); return 2; }
		}
		else if (!strcmp(argv[i], "--save") && i + 1 < argc) save_path = argv[++i];
		else if (!strcmp(argv[i], "--header") && i + 1 < argc) header_path = argv[++i];
		else if (!strcmp(argv[i], "--prefix") && i + 1 < argc) prefix_path = argv[++i];
		else if (!strcmp(argv[i], "--suffix") && i + 1 < argc) suffix_path = argv[++i];
		else if (!strcmp(argv[i], "--after") && i + 1 < argc) after_frames = atol(argv[++i]);
		else if (!strcmp(argv[i], "--tap-win") && i + 1 < argc) tap_win = atol(argv[++i]);
		else if (!strcmp(argv[i], "--pause-at") && i + 1 < argc) pause_at = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--die-at") && i + 1 < argc) die_at = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--stop-at") && i + 1 < argc) stop_at = atoi(argv[++i]);
	}

	whaley_config cfg;
	memset(&cfg, 0, sizeof cfg);
	cfg.start_level = level_no;
	cfg.start_mode = mode_no;
	cfg.screen_width = screen_w;
	cfg.screen_height = screen_h;
	char *save = NULL;
	if (save_path) {
		FILE *sf = fopen(save_path, "rb");
		if (!sf) { perror(save_path); return 1; }
		fseek(sf, 0, SEEK_END);
		long size = ftell(sf);
		fseek(sf, 0, SEEK_SET);
		save = malloc((size_t)size + 1);
		if (!save || fread(save, 1, (size_t)size, sf) != (size_t)size) { fprintf(stderr, "autoplay: cannot read %s\n", save_path); return 1; }
		fclose(sf);
		cfg.save_data = save;
		cfg.save_size = (size_t)size;
	}
	g = whaley_create(&cfg);
	free(save);
	drain();
	if (prefix_path) play_prefix(prefix_path);
	if (!game_layer()) { fprintf(stderr, "autoplay: the game is not inside a level (LEVEL 0 needs a --prefix that starts one)\n"); return 1; }
	map = GAME(game_layer())->map;
	shown_level = (int)GAME(game_layer())->level->num;
	shown_mode = (int)GAME(game_layer())->level->gameMode;
	if (GAME(game_layer())->level->checkpointIndex != -1) from_where = "from its last coin";
	else if (prefix_path) from_where = "from the menu";
	flood();

	visited = mmap(NULL, 1UL << VISITED_BITS, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	budget = mmap(NULL, sizeof(long), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	best = mmap(NULL, sizeof(double), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	if (visited == MAP_FAILED || budget == MAP_FAILED || best == MAP_FAILED) { perror("mmap"); return 1; }
	*budget = 200000;
	*best = -1e18;

	if (!solve(0)) {
		fprintf(stderr, "autoplay: no way to the goal found (%ld branches left)\n", *budget);
		return 1;
	}
	printf("autoplay: wrote %s\n", out_path);
	return 0;
}
