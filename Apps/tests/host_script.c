/*
 * An app without UIKit, for the tests: a script says what somebody does (../UIKit/host.h). It has main(), and calls the game's.
 *
 *     HOST_VIEW=393x852@3       the view: points, and pixels a point. Without it 390 x 844 at 1
 *     HOST_BARS=59,0,34,0       so many points of it are under a bar: top, left, bottom, right
 *     HOST_SCRIPT=FILE          what happens. Without it there are ten frames.
 *     HOST_SHOTS=FOLDER         where the pictures go
 *     HOST_ENDS=1               The app can be left, as on a Mac.
 *
 * A line of the script is one of these. # begins a remark.
 *
 *     frames N                  so many frames, a sixtieth of a second each
 *     touch began|moved|ended|cancelled FINGER X Y
 *     pointer X Y | button N down|up | wheel X Y
 *     key USAGE down|up [LETTERS]                 the usage is a hexadecimal number: 28 is Return
 *     type TEXT                 a key for each letter, down and up
 *     view WIDTH HEIGHT DENSITY
 *     active yes|no | hidden yes|no
 *     clipboard TEXT            is what was copied elsewhere
 *     opens TEXT                an address that begins like that is opened in the browser, within five seconds
 *     pixel X Y RRGGBB          at that point the last frame has to have about this colour
 *     launch X Y WIDTH HEIGHT FILE                this part of the last frame is what the launch screen has there: the picture in FILE, again and
 *                               again from the upper left of the view
 *     shot NAME                 the picture of the last frame, as NAME.png
 */
#include "../UIKit/host.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "raylib.h"
#include "../UIKit/uikit.h"
#undef main

#include "host_script.h"

static host_view view = { .width = 390, .height = 844, .density = 1, .screen_width = 390, .screen_height = 844, .rate = 60 };
static double now = 100;
static char copied[2000], opened[1000];
static bool ends, over, hidden;

host_view host_look(void) { return view; }
double host_seconds(void) { return now; }
void host_whole_screen(void) { }
void host_title(const char *title) { (void)title; }
void host_resize(int width, int height) { (void)width, (void)height; }
void host_least(int width, int height) { (void)width, (void)height; }
bool host_ends(void) { return ends; }
const char *host_clipboard(void) { return copied[0] ? copied : NULL; }
void host_copy(const char *text) { snprintf(copied, sizeof copied, "%s", text); }
void host_open(const char *url) { snprintf(opened, sizeof opened, "%s", url); }

void script_wait(double seconds) { now += seconds; }

void script_view(float width, float height, float density)
{
    view.width = view.screen_width = width;
    view.height = view.screen_height = height;
    view.density = density;
    uikit_resized();
}

static void frames(int n)
{
    while (n-- > 0 && !over) {
        now += 1.0 / 60;
        over = !uikit_frame();
    }
}

static void shot(const char *name)
{
    const char *folder = getenv("HOST_SHOTS");
    char path[1000];
    Image picture = LoadImageFromScreen();
    snprintf(path, sizeof path, "%s/%s.png", folder ? folder : ".", name);
    ExportImage(picture, path);
    UnloadImage(picture);
}

static bool has_colour(float x, float y, unsigned wanted)
{
    Image picture = LoadImageFromScreen();
    const Color c = GetImageColor(picture, (int)(x * view.density), (int)(y * view.density));
    const int off[3] = { c.r - (int)(wanted >> 16), c.g - (int)(wanted >> 8 & 255), c.b - (int)(wanted & 255) };
    UnloadImage(picture);
    for (int i = 0; i < 3; i++)
        if (off[i] > 12 || off[i] < -12) {
            fprintf(stderr, "At %g, %g it is %02x%02x%02x, and not %06x.\n", x, y, c.r, c.g, c.b, wanted);
            return false;
        }
    return true;
}

/* Nothing may be seen of the change from the launch screen to the game: each pixel has to be the same. */
static bool as_at_launch(const float *part, const char *path)
{
    Image picture = LoadImageFromScreen(), launch = LoadImage(path);
    const int left = (int)(part[0] * view.density), top = (int)(part[1] * view.density), right = (int)((part[0] + part[2]) * view.density),
              bottom = (int)((part[1] + part[3]) * view.density);
    int off = launch.data && right <= picture.width && bottom <= picture.height ? 0 : -1;
    for (int y = top; y < bottom && off >= 0; y++)
        for (int x = left; x < right; x++) off += GetImageColor(picture, x, y).r != GetImageColor(launch, x % launch.width, y % launch.height).r;
    UnloadImage(picture);
    UnloadImage(launch);
    if (off) fprintf(stderr, "At %g, %g it isn't %s: %d pixels are others.\n", part[0], part[1], path, off);
    return !off;
}

/* What opens it may be another program, which takes its own time. */
static bool opens(const char *address)
{
    bool so;
    for (int i = 0; i < 1000 && !opened[0]; i++) {
        nanosleep(&(struct timespec){0, 5000000}, NULL);
        frames(1);
    }
    so = opened[0] && !strncmp(opened, address, strlen(address));
    if (!so) fprintf(stderr, "What it opens is \"%s\", and not %s.\n", opened, address);
    opened[0] = 0;
    return so;
}

static bool yes(const char *word) { return !strcmp(word, "yes") || !strcmp(word, "down"); }

static bool one_line(char *line)
{
    char word[40] = "", what[40] = "";
    float x = 0, y = 0, z = 0, part[4];
    int n = 0, at = 0;
    unsigned usage = 0;
    line[strcspn(line, "\n")] = 0;
    if (sscanf(line, "%39s %n", word, &at) < 1 || word[0] == '#') return true;
    if (!strcmp(word, "frames") && sscanf(line + at, "%d", &n) == 1) frames(n);
    else if (!strcmp(word, "touch") && sscanf(line + at, "%39s %d %f %f", what, &n, &x, &y) == 4)
        uikit_touch(!strcmp(what, "began") ? HOST_BEGAN : !strcmp(what, "moved") ? HOST_MOVED : !strcmp(what, "ended") ? HOST_ENDED : HOST_CANCELLED, n, x, y);
    else if (!strcmp(word, "pointer") && sscanf(line + at, "%f %f", &x, &y) == 2) uikit_pointer(x, y);
    else if (!strcmp(word, "button") && sscanf(line + at, "%d %39s", &n, what) == 2) uikit_button(n, yes(what));
    else if (!strcmp(word, "wheel") && sscanf(line + at, "%f %f", &x, &y) == 2) uikit_wheel(x, y);
    else if (!strcmp(word, "key") && sscanf(line + at, "%x %39s %n", &usage, what, &n) >= 2) uikit_key((int)usage, yes(what), n ? line + at + n : NULL);
    else if (!strcmp(word, "type"))
        for (const char *p = line + at; *p; p++) {
            const char letter[2] = { *p, 0 };
            const int key = *p >= 'a' && *p <= 'z' ? 0x04 + *p - 'a' : *p >= 'A' && *p <= 'Z' ? 0x04 + *p - 'A' : *p == ' ' ? 0x2C : 0x38;
            uikit_key(key, true, letter);
            uikit_key(key, false, NULL);
            frames(2);
        }
    else if (!strcmp(word, "view") && sscanf(line + at, "%f %f %f", &x, &y, &z) == 3) script_view(x, y, z);
    else if (!strcmp(word, "active") && sscanf(line + at, "%39s", what) == 1) uikit_active(yes(what));
    else if (!strcmp(word, "hidden") && sscanf(line + at, "%39s", what) == 1) {
        hidden = yes(what);
        uikit_hidden(hidden);
        if (hidden) frames(1);
    } else if (!strcmp(word, "clipboard")) snprintf(copied, sizeof copied, "%s", line + at);
    else if (!strcmp(word, "opens")) return opens(line + at);
    else if (!strcmp(word, "pixel") && sscanf(line + at, "%f %f %x", &x, &y, &usage) == 3) return has_colour(x, y, usage);
    else if (!strcmp(word, "launch") && sscanf(line + at, "%f %f %f %f %n", &part[0], &part[1], &part[2], &part[3], &n) == 4) return as_at_launch(part, line + at + n);
    else if (!strcmp(word, "shot") && sscanf(line + at, "%39s", what) == 1) shot(what);
    else {
        fprintf(stderr, "The script has a line that isn't one: %s\n", line);
        return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    const char *size = getenv("HOST_VIEW"), *bars = getenv("HOST_BARS"), *path = getenv("HOST_SCRIPT");
    char line[1000];
    int status;
    if (size && sscanf(size, "%fx%f@%f", &view.width, &view.height, &view.density) < 2) return 2;
    if (bars && sscanf(bars, "%f,%f,%f,%f", &view.top, &view.left, &view.bottom, &view.right) != 4) return 2;
    view.screen_width = view.width;
    view.screen_height = view.height;
    ends = getenv("HOST_ENDS") != NULL;
    status = uikit_main(argc, argv);
    if (status) return status;
    if (path) {
        FILE *f = fopen(path, "r");
        if (!f) {
            perror(path);
            return 2;
        }
        while (!over && fgets(line, sizeof line, f))
            if (!one_line(line)) return 2;
        fclose(f);
    } else frames(10);
    uikit_leave();
    return 0;
}
