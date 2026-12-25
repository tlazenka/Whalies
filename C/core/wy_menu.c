/*
 * Whaley portable core -- MainMenu.m.
 *
 * The scene the app opens with and returns to: the title, whose letters
 * turn to dust when touched; a framed picture per level, which swings when
 * the wall is knocked on, opens when held and starts its level when tapped;
 * and the bubble that stands for the extra bounce.
 *
 * Two things the original leaves to its platform are fixed here as in the
 * reference harness.  It walks its dictionary of level pictures with
 * for-in, whose order Foundation does not define: the pictures are taken in
 * the order they were put in, 1 to 6.  And the touch a held picture is
 * zoomed for is a UITouch object the menu keeps: it is read where the
 * finger was last seen.
 */
#include "wy_game.h"
#include "wy_particles.h"

#include <stdio.h>
#include <string.h>

void wy_dump_put(void *dumper, const char *key, const char *fmt, ...);

#define CharacterTransparency 100
#define GameName1 "Gray Whale"
#define GameName2 "Glad Whale"

typedef struct {
	wn *label1;                           /* retained properties */
	wn *levelImages[NumLevels];           /* the dictionary, keys "1" to "6" in insertion order */
	wn *bubble, *extraBounceBubble, *zoomedLevelImage;
	long zoomTouch;                       /* serial of the retained touch, 0 for nil */
	bool wonGame, zoomLevelImage;
	long currentTouchedLevelIndex;
	bool zoomIsScheduled;
	int knockSound;
} wy_menu;

/* http://pocketworx.com/?p=147 */
static void create_explosion(wn *self, cgf x, cgf y)
{
	wn *emitter = wy_particle_dust_new(self->g);
	wy_set_position(emitter, wp(x, y));
	wy_add_child(self, emitter, 10, emitter->tag);
	wy_particles_set_auto_remove(emitter, true);
}

static void zoom_level_image(wn *self, double dt);

static void schedule_zoom(wn *self)
{
	wy_menu *m = self->data;
	if (!m->zoomIsScheduled) {
		wy_schedule(self, zoom_level_image, 1.0f);
		m->zoomIsScheduled = true;
	}
}

static void unschedule_zoom(wn *self)
{
	wy_menu *m = self->data;
	wy_unschedule(self, zoom_level_image);
	m->zoomIsScheduled = false;
}

static void clear_highlight_overlays(wn *self)
{
	wy_menu *m = self->data;
	for (int k = 0; k < NumLevels; k++) {
		wn *layer = wy_child_by_tag(m->levelImages[k], HighlightOverlayTag);
		if (layer && layer->kind == WN_LAYERCOLOR) layer->visible = false;
	}
}

static long valid_level_image_for_touch(wn *self, wpt touchLocation)
{
	wy_menu *m = self->data;
	whaley *g = self->g;
	for (int k = 0; k < NumLevels; k++) {
		long levelNum = k + 1;            /* [(NSString *)theKey intValue] */
		if ((levelNum <= g->gs.levelsAchieved)
		    && wy_rect_contains_point(wy_sprite_rectangle(m->levelImages[k]), touchLocation)) {
			return levelNum;
		}
	}
	return -1;
}

/* [touch locationInView:[touch view]] for the touch the menu retained */
static wpt zoom_touch_location(wn *self)
{
	wy_menu *m = self->data;
	whaley *g = self->g;
	return m->zoomTouch == g->touchSerial ? g->touchLocation : g->prevTouchLocation;
}

static wpt node_location(wn *self, wpt ui)
{
	wpt touchLocation = wy_convert_to_gl(self->g, ui);
	return wy_convert_to_node_space(self, touchLocation);
}

/* the selector the menu schedules to open a held picture */
static void zoom_level_image(wn *self, double dt)
{
	wy_menu *m = self->data;
	whaley *g = self->g;
	(void)dt;
	unschedule_zoom(self);
	m->zoomLevelImage = false;

	if (m->zoomTouch) {
		wsz size = g->winSize;
		wpt touchLocation = node_location(self, zoom_touch_location(self));

		long levelIndex = valid_level_image_for_touch(self, touchLocation);

		if ((levelIndex != -1) && (levelIndex == m->currentTouchedLevelIndex)) {
			int file = (g->isiPhone5 ? WY_TEX_LEVEL1_568H : WY_TEX_LEVEL1) + (int)(levelIndex - 1);

			wn *sprite = wy_sprite_new_file(g, file);
			wy_retain(sprite);            /* self.zoomedLevelImage = ... */
			wy_release(m->zoomedLevelImage);
			m->zoomedLevelImage = sprite;
			m->zoomLevelImage = true;
			wy_set_position(sprite, wp(size.w / 2, size.h / 2));
			wy_run_action(sprite, wy_fade_in(0.1f));
			wy_set_opacity(sprite, 0);
			wy_add_child0(self, sprite);
			m->currentTouchedLevelIndex = -1;
		}
	}
}

static void set_current_overlay(wn *self)
{
	wy_menu *m = self->data;
	long cur = m->currentTouchedLevelIndex;
	wn *image = (cur >= 1 && cur <= NumLevels) ? m->levelImages[cur - 1] : NULL;
	wn *layer = wy_child_by_tag(image, HighlightOverlayTag);
	if (layer && layer->kind == WN_LAYERCOLOR) layer->visible = true;
}

/* ABS() */
static cgf abs_cgf(cgf a) { return a < 0 ? -a : a; }

static bool menu_touch_began(wn *self, wpt ui)
{
	wy_menu *m = self->data;
	whaley *g = self->g;
	unschedule_zoom(self);
	if (!m->zoomLevelImage) {
		wpt touchLocation = node_location(self, ui);

		wrc touchRect = wr(touchLocation.x, touchLocation.y, 1, 1);

		m->zoomTouch = 0;

		m->currentTouchedLevelIndex = valid_level_image_for_touch(self, touchLocation);
		if (m->currentTouchedLevelIndex != -1) {
			set_current_overlay(self);
			schedule_zoom(self);
			m->zoomTouch = g->touchSerial;
		}

		if (m->currentTouchedLevelIndex == -1) {
			bool poppedBubble = false;

			if (m->extraBounceBubble->visible
			    && wy_rect_intersects_circle(touchRect, wy_sprite_rectangle(m->extraBounceBubble), 20, 0, 0)) {
				m->extraBounceBubble->visible = false;
				g->gs.hasExtraBounce = false;
				wy_gamestate_save(g);
				poppedBubble = true;
			}

			if (!poppedBubble) {
				wy_sound_play(g, m->knockSound);

				for (int k = 0; k < NumLevels; k++) {
					wn *levelImage = m->levelImages[k];
					cgf angle = 0;
					if (levelImage->rotationX != 0) {
						angle = -(levelImage->rotationX);
					} else {
						angle = wy_random_level_image_angle(g);
					}

					g->gs.levels[levelImage->tag].levelImageRotation = (levelImage->rotationX + angle);

					wy_run_action(levelImage, wy_rotate_by(0.1f, (float)angle));
				}

				/* The loop counts the label's children but looks each one
				 * up by tag, as the original does. */
				for (long i = 0; i < m->label1->nkids; i++) {
					wn *child = wy_child_by_tag(m->label1, i);
					/* messages to nil answer zero */
					wpt position = child ? child->position : wp(0, 0);
					wsz contentSize = child ? child->contentSize : ws(0, 0);

					wpt childPosition = wp(position.x - (contentSize.w / 2), position.y - (contentSize.h / 2));

					wpt labelPosition = wp(m->label1->position.x, m->label1->position.y);

					childPosition = wp(childPosition.x + labelPosition.x, childPosition.y + labelPosition.y);

					wrc childRect = wr(childPosition.x, childPosition.y, contentSize.w, contentSize.h);

					if (wy_rect_intersects_rect(touchRect, childRect)
					    && child && (child->realOpacity == 255)) {
						if (child->tag >= 0 && child->tag < 10) g->gs.titleTransparent[child->tag] = true;
						wy_run_action(child, wy_fade_to(0.1f, CharacterTransparency));
						create_explosion(self, touchLocation.x, touchLocation.y);
					}
				}

				bool allAtZero = true;
				for (int k = 0; k < NumLevels; k++) {
					wn *levelImage = m->levelImages[k];
					if (abs_cgf(g->gs.levels[levelImage->tag].levelImageRotation) > 0.5f) {
						allAtZero = false;
						break;
					}
				}

				if (allAtZero && !m->wonGame) {
					g->gs.hasExtraBounce = true;
					m->extraBounceBubble->visible = true;
				}
			}
		}
		wy_gamestate_save(g);
	} else {
		m->zoomLevelImage = false;
		wy_run_action(m->zoomedLevelImage, wy_fade_out(0.1f));
		clear_highlight_overlays(self);
		return false;
	}

	return true;
}

static void menu_touch_ended(wn *self, wpt ui)
{
	wy_menu *m = self->data;
	whaley *g = self->g;
	unschedule_zoom(self);
	if (!m->zoomLevelImage) {
		wpt touchLocation = node_location(self, ui);

		bool startingLevel = false;

		long levelNum = valid_level_image_for_touch(self, touchLocation);
		if ((levelNum != -1) && (m->currentTouchedLevelIndex == levelNum)) {
			wy_level *level = &g->gs.levels[levelNum - 1];

			long gameMode = WY_NORMAL_BUBBLE;

			startingLevel = true;

			if (g->gs.hasExtraBounce) {
				gameMode = WY_EXTRA_BOUNCE;
			} else if (m->wonGame) {
				gameMode = WY_INFINITE_BUBBLE;
			}

			wy_replace_scene(g, wy_transition_new(g, 0.5f, wy_game_scene(g, level, gameMode)));
		}

		m->currentTouchedLevelIndex = -1;

		if (!startingLevel) {
			clear_highlight_overlays(self);
		}
	}
}

static void menu_touch_moved(wn *self, wpt ui)
{
	wy_menu *m = self->data;
	whaley *g = self->g;
	if (!m->zoomLevelImage && (m->currentTouchedLevelIndex != -1)) {
		wpt touchLocation = node_location(self, ui);

		if (m->currentTouchedLevelIndex != valid_level_image_for_touch(self, touchLocation)) {
			unschedule_zoom(self);
			m->zoomTouch = 0;
			clear_highlight_overlays(self);
		} else {
			set_current_overlay(self);
			m->zoomTouch = g->touchSerial;
			schedule_zoom(self);
		}
	}
}

static const wy_touch_vt menu_touch = { menu_touch_began, menu_touch_moved, menu_touch_ended };

/* -dealloc */
static void menu_dealloc(wn *self)
{
	wy_menu *m = self->data;
	whaley *g = self->g;
	wy_release(m->label1);
	m->label1 = NULL;
	wy_sound_stop(g, m->knockSound);
	wy_sound_free(g, m->knockSound);
	for (int k = 0; k < NumLevels; k++) {
		wy_release(m->levelImages[k]);
		m->levelImages[k] = NULL;
	}
	wy_release(m->bubble);
	m->bubble = NULL;
	wy_release(m->extraBounceBubble);
	m->extraBounceBubble = NULL;
	wy_release(m->zoomedLevelImage);
	m->zoomedLevelImage = NULL;
	m->zoomTouch = 0;
}

/* +initWithLevelsAchieved: */
wn *wy_menu_scene(whaley *g, bool firstLaunch)
{
	(void)firstLaunch;                    /* only the credits line, which is commented out, used it */

	/* [MainMenu node] */
	wn *result = wy_layer_new(g);
	wy_menu *m = wy_alloc(sizeof *m);
	result->cls = WC_MENU;
	result->data = m;
	result->touch = &menu_touch;
	result->on_dealloc = menu_dealloc;

	m->knockSound = wy_sound_source(g, WHALEY_SND_KNOCK);
	wy_sound_set_gain(g, m->knockSound, 0.5f);

	m->zoomIsScheduled = false;

	m->currentTouchedLevelIndex = -1;

	m->zoomLevelImage = false;

	m->wonGame = g->gs.levelsAchieved > NumLevels;

	wy_emit(g, WHALEY_EV_MUSIC_RESUME, 0, 0, 0);

	wy_set_touch_enabled(result, true);

	/* "Default-568h@2x.png", or on the shorter screen "Default.png" -- which
	 * the Xcode project lists but the repository does not contain.  A sprite
	 * of a missing file is nil, and -addChild: (its assertion compiled out)
	 * puts that nil into the array of children. */
	wn *back = wy_sprite_new_file(g, g->isiPhone5 ? WY_TEX_MENU_BACK : -1);
	if (back) {
		wy_set_anchor(back, wp(0, 0));
		wy_set_position(back, wp(0, 0));
	}
	wy_add_child0(result, back);

	cgf yPadding = 20;
	wsz size = g->winSize;

	if (m->wonGame) {
		m->label1 = wy_label_new(g, GameName2, WY_FONT_TITLE2);
	} else {
		m->label1 = wy_label_new(g, GameName1, WY_FONT_TITLE);
	}
	wy_retain(m->label1);

	/* hard coded because of ligatures */
	wy_set_anchor(m->label1, wp(0, 0));
	wy_set_position(m->label1, wp(24, (size.h - m->label1->contentSize.h) - yPadding));

	wy_set_opacity(m->label1, 0);
	wy_add_child0(result, m->label1);

	for (long i = 0; i < m->label1->nkids; i++) {
		wn *child = wy_child_by_tag(m->label1, i);
		long tag = child ? child->tag : 0;
		if (!child) continue;             /* [nil runAction:] */
		if (!(tag >= 0 && tag < 10 && g->gs.titleTransparent[tag])) {
			wy_run_action(child, wy_fade_in(0.1f));
		} else {
			wy_run_action(child, wy_fade_to(0.1f, CharacterTransparency));
		}
	}

	cgf iconScale = 0.2f;
	cgf yOffset = m->label1->position.y;
	cgf xOffset = 0;

	yPadding = 15;
	cgf xPadding = 20;
	cgf contentXdiv = 320 / 1.6;
	cgf contentYdiv = 480 / 1.6;

	for (long i = 1; i <= NumLevels; ++i) {
		wn *levelImage = wy_node_new(g, WN_NODE);

		wn *frame = wy_sprite_new_file(g, WY_TEX_FRAME);
		wy_set_anchor(frame, wp(0, 0));
		wy_set_position(frame, wp(0, 0));
		wy_set_content_size(levelImage, frame->contentSize);
		wy_set_rotation(levelImage, (float)g->gs.levels[i - 1].levelImageRotation);
		levelImage->tag = i - 1;

		if (i <= g->gs.levelsAchieved) {
			wn *levelIcon = wy_sprite_new_file(g, WY_TEX_LEVEL1 + (int)(i - 1));
			levelIcon->scaleX = (float)(contentXdiv / levelIcon->contentSize.w);
			levelIcon->scaleY = (float)(contentYdiv / levelIcon->contentSize.h);
			wy_set_position(levelIcon, wp((frame->contentSize.w / 2) * frame->scaleX,
			                              (frame->contentSize.h / 2) * frame->scaleY));

			wy_add_child0(levelImage, levelIcon);
		}
		wy_add_child0(levelImage, frame);
		levelImage->scaleX = levelImage->scaleY = (float)iconScale;

		if ((i == 1) || (i == 4)) {
			yOffset -= ((levelImage->contentSize.h * levelImage->scaleY) + yPadding);
			xOffset = ((size.w - (((levelImage->contentSize.w * levelImage->scaleX) + xPadding) * 3)) / 2) + (xPadding / 2);
		}

		wy_set_position(levelImage, wp(xOffset, yOffset));

		xOffset += ((levelImage->contentSize.w * levelImage->scaleX) + xPadding);

		m->levelImages[i - 1] = levelImage;
		wy_retain(levelImage);            /* the dictionary keeps it */
		wy_add_child0(result, levelImage);

		wn *layer = wy_layercolor_new(g, wc(0, 0, 0), 100, (float)levelImage->contentSize.w, (float)levelImage->contentSize.h);
		layer->tag = HighlightOverlayTag;
		layer->visible = false;
		wy_add_child0(levelImage, layer);
	}

	if (m->wonGame) {
		m->bubble = wy_sprite_new_file(g, WY_TEX_BUBBLE);
		m->bubble->role = WHALEY_ROLE_TITLE_BUBBLE;
		wy_retain(m->bubble);
		wy_set_anchor(m->bubble, wp(0.5, 0.5));
		m->bubble->scaleX = (float)0.0625;
		m->bubble->scaleY = (float)0.0625;
		wy_set_position(m->bubble, wp(m->label1->position.x + m->label1->contentSize.w + 14,
		                              m->label1->position.y + 52));
		wy_add_child0(result, m->bubble);
	}
	m->extraBounceBubble = wy_sprite_new_file(g, WY_TEX_BUBBLE);
	wy_retain(m->extraBounceBubble);
	wy_set_color(m->extraBounceBubble, COLOR_MAGENTA);
	wy_set_anchor(m->extraBounceBubble, wp(0.5, 0.5));
	m->extraBounceBubble->scaleX = (float)0.125;
	m->extraBounceBubble->scaleY = (float)0.125;
	wy_set_opacity(m->extraBounceBubble, 150);
	m->extraBounceBubble->visible = false;
	wy_set_position(m->extraBounceBubble, wp(result->contentSize.w / 2 - 19, m->label1->position.y + 65));
	wy_add_child0(result, m->extraBounceBubble);

	if (g->gs.hasExtraBounce) {
		m->extraBounceBubble->visible = true;
	}

	return result;
}

/* ---- the state dump: the same keys as the reference harness's dump_menu() ---- */

void wy_dump_menu(void *d, wn *menu)
{
	wy_menu *m = menu->data;
	char k[64];
	wy_dump_put(d, "kind", "%s", "menu");
	wy_dump_put(d, "running", "%d", menu->isRunning ? 1 : 0);
	wy_dump_put(d, "touch", "%d", menu->touchEnabled ? 1 : 0);
	wy_dump_put(d, "x", "%.17g", menu->position.x);
	wy_dump_put(d, "y", "%.17g", menu->position.y);
	wy_dump_put(d, "won", "%d", m->wonGame ? 1 : 0);
	wy_dump_put(d, "zoom", "%d", m->zoomLevelImage ? 1 : 0);
	wy_dump_put(d, "cur", "%ld", m->currentTouchedLevelIndex);
	wy_dump_put(d, "zs", "%d", m->zoomIsScheduled ? 1 : 0);
	wy_dump_put(d, "ztouch", "%d", m->zoomTouch != 0 ? 1 : 0);

	const wn *label = m->label1;
	wy_dump_put(d, "title.x", "%.17g", label->position.x);
	wy_dump_put(d, "title.y", "%.17g", label->position.y);
	wy_dump_put(d, "title.v", "%d", label->visible ? 1 : 0);
	wy_dump_put(d, "title.s", "%s", label->string ? label->string : "");
	wy_dump_put(d, "title.w", "%.17g", label->contentSize.w);
	wy_dump_put(d, "title.h", "%.17g", label->contentSize.h);
	wy_dump_put(d, "title.ax", "%.17g", label->anchorPoint.x);
	wy_dump_put(d, "title.ay", "%.17g", label->anchorPoint.y);
	wy_dump_put(d, "title.op", "%ld", (long)label->realOpacity);
	wy_dump_put(d, "title.n", "%ld", (long)label->nkids);
	for (long i = 0; i < label->nkids; i++) {
		const wn *ch = wy_child_by_tag(m->label1, i);
		if (!ch) continue;
		snprintf(k, sizeof k, "t%ld.x", i); wy_dump_put(d, k, "%.17g", ch->position.x);
		snprintf(k, sizeof k, "t%ld.y", i); wy_dump_put(d, k, "%.17g", ch->position.y);
		snprintf(k, sizeof k, "t%ld.w", i); wy_dump_put(d, k, "%.17g", ch->contentSize.w);
		snprintf(k, sizeof k, "t%ld.h", i); wy_dump_put(d, k, "%.17g", ch->contentSize.h);
		snprintf(k, sizeof k, "t%ld.op", i); wy_dump_put(d, k, "%ld", (long)ch->realOpacity);
		snprintf(k, sizeof k, "t%ld.v", i); wy_dump_put(d, k, "%d", ch->visible ? 1 : 0);
		snprintf(k, sizeof k, "t%ld.fr", i); wy_dump_put(d, k, "%g,%g,%g,%g", ch->rect.o.x, ch->rect.o.y, ch->rect.s.w, ch->rect.s.h);
	}
	for (long i = 1; i <= NumLevels; i++) {
		const wn *img = m->levelImages[i - 1];
		if (!img) continue;
		snprintf(k, sizeof k, "i%ld.x", i); wy_dump_put(d, k, "%.17g", img->position.x);
		snprintf(k, sizeof k, "i%ld.y", i); wy_dump_put(d, k, "%.17g", img->position.y);
		snprintf(k, sizeof k, "i%ld.w", i); wy_dump_put(d, k, "%.17g", img->contentSize.w);
		snprintf(k, sizeof k, "i%ld.h", i); wy_dump_put(d, k, "%.17g", img->contentSize.h);
		snprintf(k, sizeof k, "i%ld.sx", i); wy_dump_put(d, k, "%.9g", (double)img->scaleX);
		snprintf(k, sizeof k, "i%ld.sy", i); wy_dump_put(d, k, "%.9g", (double)img->scaleY);
		snprintf(k, sizeof k, "i%ld.rot", i); wy_dump_put(d, k, "%.9g", (double)img->rotationX);
		snprintf(k, sizeof k, "i%ld.kids", i); wy_dump_put(d, k, "%ld", (long)img->nkids);
		const wn *ov = wy_child_by_tag(m->levelImages[i - 1], HighlightOverlayTag);
		snprintf(k, sizeof k, "i%ld.ov", i); wy_dump_put(d, k, "%d", ov && ov->visible ? 1 : 0);
	}
	wy_dump_put(d, "xb.v", "%d", m->extraBounceBubble->visible ? 1 : 0);
	wy_dump_put(d, "xb.x", "%.17g", m->extraBounceBubble->position.x);
	wy_dump_put(d, "xb.y", "%.17g", m->extraBounceBubble->position.y);
	wy_dump_put(d, "bubble", "%d", m->bubble ? 1 : 0);
	if (m->bubble) {
		wy_dump_put(d, "bubble.x", "%.17g", m->bubble->position.x);
		wy_dump_put(d, "bubble.y", "%.17g", m->bubble->position.y);
	}
	const wn *z = m->zoomedLevelImage;
	wy_dump_put(d, "z", "%d", z ? 1 : 0);
	if (z) {
		wy_dump_put(d, "z.in", "%d", z->parent ? 1 : 0);
		wy_dump_put(d, "z.op", "%ld", (long)z->realOpacity);
		wy_dump_put(d, "z.w", "%.17g", z->contentSize.w);
		wy_dump_put(d, "z.h", "%.17g", z->contentSize.h);
	}
	/* dust emitters, in child order */
	int np = 0;
	for (int c = 0; c < menu->nkids; c++) {
		const wn *child = menu->kids[c];
		if (!child || child->kind != WN_PARTICLES) continue;
		wy_particles_info info;
		wy_particles_info_get(child, &info);
		snprintf(k, sizeof k, "ps%d.x", np); wy_dump_put(d, k, "%.17g", child->position.x);
		snprintf(k, sizeof k, "ps%d.y", np); wy_dump_put(d, k, "%.17g", child->position.y);
		snprintf(k, sizeof k, "ps%d.n", np); wy_dump_put(d, k, "%ld", (long)info.particleCount);
		snprintf(k, sizeof k, "ps%d.active", np); wy_dump_put(d, k, "%d", info.active ? 1 : 0);
		snprintf(k, sizeof k, "ps%d.el", np); wy_dump_put(d, k, "%.9g", (double)info.elapsed);
		snprintf(k, sizeof k, "ps%d.ec", np); wy_dump_put(d, k, "%.9g", (double)info.emitCounter);
		snprintf(k, sizeof k, "ps%d.h", np); wy_dump_put(d, k, "%016llx", (unsigned long long)info.digest);
		snprintf(k, sizeof k, "ps%d.sum", np); wy_dump_put(d, k, "%.17g,%.17g,%.17g", info.sumX, info.sumY, info.sumLife);
		np++;
	}
	wy_dump_put(d, "ps.n", "%ld", (long)np);
	wy_dump_put(d, "kids", "%ld", (long)menu->nkids);

	/* the children in the order they are held */
	char order[512] = "";
	size_t o = 0;
	for (int c = 0; c < menu->nkids; c++) {
		const wn *child = menu->kids[c];
		const char *what = "?";
		char tmp[32];
		if (!child) what = "-";
		else if (child == m->label1) what = "T";
		else if (child == m->extraBounceBubble) what = "X";
		else if (child == m->bubble) what = "U";
		else if (child->kind == WN_PARTICLES) what = "P";
		else if (child->kind == WN_SPRITE) what = (child->anchorPoint.x == 0 && child->anchorPoint.y == 0) ? "G" : "Z";
		else {
			for (long i = 1; i <= NumLevels; i++)
				if (m->levelImages[i - 1] == child) {
					snprintf(tmp, sizeof tmp, "I%ld", i);
					what = tmp;
				}
		}
		if (o < sizeof order - 8) o += (size_t)snprintf(order + o, sizeof order - o, "%s%s", o ? " " : "", what);
	}
	wy_dump_put(d, "order", "%s", order);
}
