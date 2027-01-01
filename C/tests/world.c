/*
 * The sizes in the game's world: whaley_set_world() in whaley.h. What changes with each of them, and that whaley_hitboxes() shows where the
 * rules have things meet. That the game is the original's without them is for replay.c, and that it can be played again with them for again.c.
 */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "whaley.h"

static int failures, checks;

#define CHECK(it) do { checks++; if (!(it)) { failures++; printf("%s:%d: not so: %s\n", __FILE__, __LINE__, #it); } } while (0)

static whaley *game;
static long refresh;

/* From low to high, without rand(): so the same games are played on every computer. */
static unsigned long long seed;
static int number(int low, int high)
{
	seed = seed * 6364136223846793005ULL + 1;
	return low + (int)((seed >> 33) % (unsigned long long)(high - low + 1));
}

static void pass(int n)
{
	while (n-- > 0) whaley_vsync(game, (double)++refresh * WHALEY_FRAME_TIME);
}

static void begin(int level)
{
	const whaley_config cfg = { 320, 568, level, WHALEY_MODE_EXTRA_BOUNCE, NULL, 0, NULL };
	whaley_destroy(game);
	game = whaley_create(&cfg);
	refresh = 0;
}

static whaley_level_view view(void)
{
	whaley_level_view v;
	memset(&v, 0, sizeof v);
	whaley_level_views(game, &v, 1);
	return v;
}

/* A place of the level as a finger has it */
static double finger_x(const whaley_level_view *v, double x) { return x + v->layer_x; }
static double finger_y(const whaley_level_view *v, double y) { return 568 - (y + v->layer_y); }

static const whaley_bubble_view *bubble(const whaley_level_view *v, int id)
{
	for (int i = 0; i < v->nbubbles; i++)
		if (v->bubbles[i].id == id) return &v->bubbles[i];
	return NULL;
}

static double radius(int id)
{
	const whaley_level_view v = view();
	const whaley_bubble_view *b = bubble(&v, id);
	return b ? b->radius : -1;
}

static bool near(double a, double b) { return fabs(a - b) < 1e-4; }

static void test_names(void)
{
	static const int original[WHALEY_WORLD_COUNT] = { 44, 128, 5, -1, -1, -4, -1, 0, -2 };
	begin(1);
	for (int i = 0; i < WHALEY_WORLD_COUNT; i++) {
		const whaley_world_size *size = whaley_world_info(i);
		CHECK(size && size->original == original[i] && whaley_world(game, i) == original[i]);
		CHECK(size->least < size->original && size->original < size->most && whaley_world_find(size->name) == i);
		whaley_set_world(game, i, 1 << 20);
		CHECK(whaley_world(game, i) == size->most);
		whaley_set_world(game, i, -(1 << 20));
		CHECK(whaley_world(game, i) == size->least);
	}
	CHECK(!whaley_world_info(-1) && !whaley_world_info(WHALEY_WORLD_COUNT) && whaley_world_find("bubble") == -1 && whaley_world_find("began") == -1);
	whaley_set_world(game, -1, 3);
	whaley_set_world(game, WHALEY_WORLD_COUNT, 3);
	CHECK(whaley_world(game, -1) == 0);
}

/* The whale rests at last, and the first two bubbles are below him then. */
enum { RESTS = 200, SECOND = 2 };

static void test_bubble(void)
{
	whaley_level_view v;
	double x, y;
	begin(1);
	pass(RESTS);
	v = view();
	CHECK(v.air_mode == WHALEY_GROUNDED && v.nbubbles == 3 && near(radius(SECOND), 22));
	/* at once, and for all of them */
	whaley_set_world(game, WHALEY_WORLD_BUBBLE_SIZE, 30);
	for (int i = 1; i <= 3; i++) CHECK(near(radius(i), 15));
	pass(5);
	CHECK(near(radius(SECOND), 15));
	/* A finger takes one: it swells to what it has now, also if that is changed on the way, or later. */
	v = view();
	x = finger_x(&v, bubble(&v, SECOND)->x);
	y = finger_y(&v, bubble(&v, SECOND)->y);
	whaley_touch_began(game, x, y);
	pass(3);
	CHECK(radius(SECOND) > 16 && radius(SECOND) < 63);
	whaley_set_world(game, WHALEY_WORLD_BUBBLE_EXPANDED, 60);
	pass(10);
	CHECK(near(radius(SECOND), 30) && near(radius(1), 15));
	whaley_set_world(game, WHALEY_WORLD_BUBBLE_EXPANDED, 200);
	CHECK(near(radius(SECOND), 100));
	pass(1);
	CHECK(near(radius(SECOND), 100));
	/* It goes along with the finger, and shrinks to the small size. */
	whaley_touch_moved(game, x + 100, y - 20);
	v = view();
	CHECK(near(finger_x(&v, bubble(&v, SECOND)->x), x + 100) && near(finger_y(&v, bubble(&v, SECOND)->y), y - 20));
	whaley_touch_ended(game);
	pass(3);
	whaley_set_world(game, WHALEY_WORLD_BUBBLE_SIZE, 50);
	pass(10);
	CHECK(near(radius(SECOND), 25) && near(radius(3), 25));
	/* A new one has that size as well. */
	v = view();
	whaley_touch_began(game, finger_x(&v, v.x + 60), finger_y(&v, v.y - 40));
	pass(10);
	whaley_touch_ended(game);
	pass(20);
	v = view();
	CHECK(v.nbubbles >= 3);
	for (int i = 0; i < v.nbubbles; i++) CHECK(near(v.bubbles[i].radius, 25));
}

/* So far beside its edge a finger still takes it. */
static void test_reach(void)
{
	for (int reach = 0; reach <= 40; reach += 10)
		for (int off = -1; off <= 1; off += 2) {
			whaley_level_view v;
			begin(1);
			whaley_set_world(game, WHALEY_WORLD_BUBBLE_REACH, reach);
			pass(RESTS);
			v = view();
			whaley_touch_began(game, finger_x(&v, bubble(&v, SECOND)->x + 22 + reach + off), finger_y(&v, bubble(&v, SECOND)->y));
			v = view();
			CHECK(bubble(&v, SECOND)->held == (off < 0));
		}
}

static bool meet(const whaley_hitbox *box, const whaley_hitbox *circle)
{
	const double r = circle->w / 2, x = circle->x + r, y = circle->y + r;
	const double dx = x - fmax(box->x, fmin(box->x + box->w, x)), dy = y - fmax(box->y, fmin(box->y + box->h, y));
	return dx * dx + dy * dy < r * r;
}

/* Somebody taps about in every level, with other sizes again and again. After every update the hitboxes say who has met whom in it: a bubble that is
 * there in its full size, and no coin that is still there. In a flame the whale is dead one update later, if that still burns then. */
static void test_hitboxes(void)
{
	static whaley_hitbox boxes[2000];
	long met = 0, not_met = 0, coins = 0, burnt = 0;
	seed = 5;
	for (int level = 1; level <= 6; level++)
		for (int round = 0; round < 12; round++) {
			unsigned long updates = 0;
			int in[16], flames = 0;
			long changed = 0;
			begin(level);
			for (int i = 0; i < 900; i++) {
				whaley_level_view v;
				whaley_hitbox *whale, *for_flames;
				int n;
				if (i % 150 == 0) {
					for (int k = 0; k < WHALEY_WORLD_COUNT; k++) {
						const whaley_world_size *size = whaley_world_info(k);
						const int least = size->least < -12 ? -12 : size->least, most = size->most > 200 ? 200 : size->most > 30 ? 30 : size->most;
						whaley_set_world(game, k, round % 3 == 0 ? size->original : number(least, most));
					}
					changed = i;
					flames = 0;
				}
				if (i % 31 == 7 || (i % 31 == 13 && i % 2)) {
					const int x = number(0, 319), y = number(60, 559);
					if (i % 31 == 7) whaley_touch_began(game, x, y);
					else whaley_touch_moved(game, x, y);
				}
				if (i % 31 == 24) whaley_touch_ended(game);
				pass(1);
				v = view();
				n = whaley_hitboxes(game, &v, boxes, 2000);
				if (v.updates <= updates || v.won) {
					updates = v.updates;
					flames = 0;
					continue;
				}
				CHECK(n > 2 && boxes[0].meets == WHALEY_MEETS_WHALE && boxes[1].meets == WHALEY_MEETS_WHALE_FLAMES);
				whale = &boxes[0];
				for_flames = &boxes[1];
				for (int k = 0; k < flames; k++)
					if (v.flames[in[k]].active) {
						CHECK(v.dead);
						burnt++;
						break;
					}
				flames = 0;
				updates = v.updates;
				for (int k = 2; k < n; k++) {
					const whaley_hitbox *b = &boxes[k];
					if (b->meets == WHALEY_MEETS_COIN && !v.dead) {
						CHECK(!meet(whale, b));
						coins++;
					}
					if (b->meets == WHALEY_MEETS_FLAME && v.flames[b->index].active && !v.dead && meet(for_flames, b) && flames < 16) in[flames++] = b->index;
					if (b->meets != WHALEY_MEETS_BUBBLE || v.dead) continue;
					const whaley_bubble_view *u = &v.bubbles[b->index];
					const double full = (u->held ? whaley_world(game, WHALEY_WORLD_BUBBLE_EXPANDED) : whaley_world(game, WHALEY_WORLD_BUBBLE_SIZE)) / 2.0;
					bool contact = false;
					for (int c = 0; c < v.ncontacts; c++) contact = contact || v.contacts[c].bubble == u->id;
					/* One that grows or moves does that after the rules have run, and the whale meets none on his way up. */
					if (contact) CHECK(v.air_mode == WHALEY_JUMPING_UP || u->held || !near(u->radius, full) || i - changed < 8 || meet(whale, b));
					if (contact) met++;
					if (!contact && !u->held && near(u->radius, full) && i - changed > 8 && v.air_mode != WHALEY_JUMPING_UP && i % 31 > 2 && i % 31 < 7) {
						CHECK(!meet(whale, b) || b->w <= 0);
						not_met++;
					}
				}
			}
		}
	printf("%ld times a bubble was met, and %ld times it wasn't; %ld coins were left, and %ld times there was a flame\n", met, not_met, coins, burnt);
	CHECK(met > 1000 && not_met > 10000 && coins > 10000 && burnt > 20);
}

/* There is room for so many, and no more are written. */
static void test_room(void)
{
	whaley_hitbox few[4];
	whaley_level_view v;
	begin(1);
	pass(3);
	v = view();
	memset(few, 0, sizeof few);
	CHECK(whaley_hitboxes(game, &v, few, 3) == 3 && few[2].meets == WHALEY_MEETS_BUBBLE && few[3].w == 0);
	CHECK(whaley_hitboxes(game, &v, NULL, 0) == 0);
}

int main(void)
{
	test_names();
	test_bubble();
	test_reach();
	test_hitboxes();
	test_room();
	whaley_destroy(game);
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
