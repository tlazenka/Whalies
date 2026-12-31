/* What the game asks to be heard (see sounds.h) */
#include "sounds.h"

#include <stdio.h>
#include <stdlib.h>

#include "raylib.h"

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#endif

typedef struct { int id; Sound alias; } voice;

struct whaley_sounds {
	char resources[512];
	bool audio;                            /* there is a device */
	Sound samples[WHALEY_SND_COUNT];
	bool sample_loaded[WHALEY_SND_COUNT];
	voice *voices;
	int nvoices, capvoices;

	bool music_enabled;
	bool music_wanted;                     /* playing as far as the game is concerned */
	bool music_held;                       /* silenced because the app is not active */
	bool music_off;                        /* or because nobody wants to hear it */
#if !defined(PLATFORM_WEB)
	Music music[2];
	bool music_loaded[2];
	int music_current;                     /* or -1 */
#endif
};

static const char *resource_path(const whaley_sounds *s, int sound)
{
	static char path[1024];
	snprintf(path, sizeof path, "%s/%s", s->resources, whaley_sound_file(sound));
	return path;
}

/* ---- the two long music tracks --------------------------------------------
 * The original plays one of them once from the start of the app, pauses it for
 * a level and resumes it on the menu -- where "resume" starts a track over that
 * has run out.  When the app is not active its audio manager stops the music
 * and picks it up again afterwards.
 *
 * On the desktop raylib streams the files.  In a browser an audio element
 * does (web.js), so that 25 MB of music need not be downloaded before the
 * game starts. */

#if defined(PLATFORM_WEB)
static void music_start(whaley_sounds *s, int sound, bool loop)
{
	(void)s;
	EM_ASM({ if (Module.whaleyMusic) Module.whaleyMusic.play(UTF8ToString($0), $1); }, whaley_sound_file(sound), loop ? 1 : 0);
}
static void music_apply(whaley_sounds *s)
{
	EM_ASM({ if (Module.whaleyMusic) Module.whaleyMusic.set($0); }, s->music_wanted && !s->music_held && !s->music_off ? 1 : 0);
}
#else
static void music_start(whaley_sounds *s, int sound, bool loop)
{
	int m = sound == WHALEY_MUSIC_B ? 1 : 0;
	if (s->music_current >= 0) StopMusicStream(s->music[s->music_current]);
	if (!s->music_loaded[m]) {
		s->music[m] = LoadMusicStream(resource_path(s, sound));
		s->music_loaded[m] = true;
	}
	s->music_current = -1;
	if (IsMusicValid(s->music[m])) {
		s->music[m].looping = loop;
		PlayMusicStream(s->music[m]);
		s->music_current = m;
	}
}
static void music_apply(whaley_sounds *s)
{
	if (s->music_current < 0) return;
	Music now = s->music[s->music_current];
	if (s->music_wanted && !s->music_held && !s->music_off) {
		ResumeMusicStream(now);
		/* a track that has run out starts over, as AVAudioPlayer's does */
		if (!IsMusicStreamPlaying(now)) PlayMusicStream(now);
	} else {
		PauseMusicStream(now);
	}
}
#endif

static bool music_event(whaley_sounds *s, const whaley_event *ev)
{
	if (ev->type != WHALEY_EV_MUSIC_PLAY && ev->type != WHALEY_EV_MUSIC_PAUSE && ev->type != WHALEY_EV_MUSIC_RESUME) return false;
	if (!s->music_enabled) return true;
	s->music_wanted = ev->type != WHALEY_EV_MUSIC_PAUSE;
	if (ev->type == WHALEY_EV_MUSIC_PLAY) music_start(s, ev->arg, ev->value != 0);
	music_apply(s);
	return true;
}

void whaley_sounds_hold(whaley_sounds *s, bool hold)
{
	if (!s || !s->music_enabled || s->music_held == hold) return;
	s->music_held = hold;
	music_apply(s);
}

bool whaley_sounds_music(whaley_sounds *s, bool on)
{
	if (!s || !s->music_enabled) return false;
	if (s->music_off == on) {
		s->music_off = !on;
		music_apply(s);
	}
#if defined(PLATFORM_WEB)
	return true;
#else
	return s->music_current >= 0;
#endif
}

/* ---- the short ones --------------------------------------------------------- */

static Sound *sample(whaley_sounds *s, int sound)
{
	if (sound < 0 || sound >= WHALEY_SND_COUNT) return NULL;
	if (!s->sample_loaded[sound]) {
		s->samples[sound] = LoadSound(resource_path(s, sound));
		s->sample_loaded[sound] = true;
	}
	return IsSoundValid(s->samples[sound]) ? &s->samples[sound] : NULL;
}

static voice *find_voice(whaley_sounds *s, int id)
{
	for (int i = 0; i < s->nvoices; i++)
		if (s->voices[i].id == id) return &s->voices[i];
	return NULL;
}

void whaley_sounds_play(whaley_sounds *s, const whaley_event *ev)
{
	voice *v;
	if (!s || music_event(s, ev) || !s->audio) return;
	v = find_voice(s, ev->id);
	switch (ev->type) {
	case WHALEY_EV_SOURCE_NEW: {
		Sound *of = sample(s, ev->arg);
		if (!of) break;
		if (s->nvoices == s->capvoices) {
			s->capvoices = s->capvoices ? s->capvoices * 2 : 32;
			s->voices = realloc(s->voices, sizeof(voice) * (size_t)s->capvoices);
			if (!s->voices) abort();
		}
		s->voices[s->nvoices].id = ev->id;
		s->voices[s->nvoices].alias = LoadSoundAlias(*of);
		s->nvoices++;
		break;
	}
	case WHALEY_EV_SOURCE_GAIN:
		if (v) SetSoundVolume(v->alias, (float)ev->value);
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
			*v = s->voices[--s->nvoices];
		}
		break;
	case WHALEY_EV_EFFECT: {
		Sound *of = sample(s, ev->arg);
		if (of) PlaySound(*of);
		break;
	}
	default:
		break;
	}
}

void whaley_sounds_frame(whaley_sounds *s)
{
#if defined(PLATFORM_WEB)
	(void)s;
#else
	if (s && s->music_current >= 0) UpdateMusicStream(s->music[s->music_current]);
#endif
}

/* ---- from beginning to end -------------------------------------------------- */

whaley_sounds *whaley_sounds_create(const char *resources)
{
	whaley_sounds *s = calloc(1, sizeof *s);
	if (!s) return NULL;
	snprintf(s->resources, sizeof s->resources, "%s", resources);
	s->audio = IsAudioDeviceReady();
#if defined(PLATFORM_WEB)
	s->music_enabled = true;               /* the page plays it, whatever became of the audio device */
#else
	s->music_enabled = s->audio;
	s->music_current = -1;
#endif
	return s;
}

void whaley_sounds_destroy(whaley_sounds *s)
{
	if (!s) return;
	for (int i = 0; i < s->nvoices; i++) {
		StopSound(s->voices[i].alias);
		UnloadSoundAlias(s->voices[i].alias);
	}
	for (int i = 0; i < WHALEY_SND_COUNT; i++)
		if (s->sample_loaded[i] && IsSoundValid(s->samples[i])) UnloadSound(s->samples[i]);
#if defined(PLATFORM_WEB)
	s->music_wanted = false;
	music_apply(s);
#else
	for (int i = 0; i < 2; i++)
		if (s->music_loaded[i] && IsMusicValid(s->music[i])) UnloadMusicStream(s->music[i]);
#endif
	free(s->voices);
	free(s);
}
