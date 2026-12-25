/*
 * What happens in a trace (presentation/whaley_story.h), held to what the
 * original did there: it asked for a sound whenever the whale jumped, a coin
 * was taken, a flame burnt the whale or the whale was at the goal, and every
 * one of these is in the trace.
 *
 *     whaley_words TRACE...
 */
#include <stdio.h>
#include <string.h>

#include "session.h"

static whaley_story *story;
static long counted[WHALEY_HAPPENINGS];

static void count(session *s)
{
	whaley_happening h;
	whaley_event ev;
	whaley_story_watch(story, s->game);
	while (whaley_story_next(story, &h)) counted[h.kind]++;
	while (whaley_poll_event(s->game, &ev)) { }
}

static void refreshed(session *s, int drew) { (void)drew; count(s); }

int main(int argc, char **argv)
{
	static const struct { int kind; const char *sound; } heard[] = {
		{ WHALEY_BUBBLE_BOUNCE, "jump01.wav" }, { WHALEY_COIN_COLLECTED, "coin01.wav" },
		{ WHALEY_DIED, "flame01.wav" }, { WHALEY_LEVEL_COMPLETED, "goal01.wav" }
	};
	enum { SOUNDS = sizeof heard / sizeof heard[0] };
	static int plays[100000];                    /* which of these each source has, from 1 on */
	long sums[WHALEY_HAPPENINGS] = { 0 };
	int bad = 0;
	for (int i = 1; i < argc; i++) {
		session s = { 0 };
		whaley_config cfg = { 0 };
		long asked[SOUNDS] = { 0 };
		static char line[4096];
		FILE *f = fopen(argv[i], "r");
		if (!f || !session_open_recording(&s, argv[i], &cfg)) { perror(argv[i]); return 1; }
		while (fgets(line, sizeof line, f)) {
			/* "O snd.source 2 jump01.wav", and later "O snd.play 2" */
			int source;
			char sound[64];
			if (sscanf(line, "O snd.source %d %63s", &source, sound) == 2 && source >= 0 && source < 100000) {
				plays[source] = 0;
				for (int k = 0; k < SOUNDS; k++) if (!strcmp(sound, heard[k].sound)) plays[source] = k + 1;
			} else if (sscanf(line, "O snd.play %d", &source) == 1 && source >= 0 && source < 100000 && plays[source]) {
				asked[plays[source] - 1]++;
			}
		}
		fclose(f);
		memset(counted, 0, sizeof counted);
		s.refreshed = refreshed;
		s.asked = count;
		session_start(&s, &cfg, false, false);
		story = whaley_story_create();
		count(&s);
		session_play_recording(&s, argv[i]);
		whaley_story_destroy(story);
		session_end(&s);
		for (int k = 0; k < SOUNDS; k++) {
			if (counted[heard[k].kind] == asked[k]) continue;
			printf("%s: %s %ld times, but the original asked for %s %ld times\n", argv[i], whaley_happening_name(heard[k].kind),
			       counted[heard[k].kind], heard[k].sound, asked[k]);
			bad = 1;
		}
		for (int k = 0; k < WHALEY_HAPPENINGS; k++) sums[k] += counted[k];
	}
	printf("%d traces:", argc - 1);
	for (int k = 0; k < WHALEY_HAPPENINGS; k++) printf(" %s %ld%s", whaley_happening_name(k), sums[k], k < WHALEY_HAPPENINGS - 1 ? "," : "\n");
	return bad;
}
