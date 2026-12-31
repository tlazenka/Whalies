/*
 * Fossil itself, as pages in a browser (see pages.h).
 */
#if !defined(_POSIX_C_SOURCE) && !defined(__APPLE__)
#define _POSIX_C_SOURCE 200809L
#endif
#include "pages.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(_WIN32) || defined(__EMSCRIPTEN__) || (defined(__APPLE__) && TARGET_OS_IPHONE && !TARGET_OS_MACCATALYST)

void pages_begin(pages *p, const char *folder)
{
    (void)folder;
    memset(p, 0, sizeof *p);
    p->line = -1;
}
bool pages_open(pages *p, const char *repository) { return (void)p, (void)repository, false; }
bool pages_look(pages *p) { return (void)p, false; }
void pages_update(pages *p) { (void)p; }
void pages_close(pages *p) { (void)p; }

#else

#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0                             /* A Mac has SO_NOSIGPIPE for that. */
#endif

extern char **environ;

/* Before it can show anything, Fossil has to work out its tables from what has been added, and again after every line that comes: another shell
 * waits for these beside it. When there is nobody at the other end any more, that one stops Fossil, which is $$. "over" says that it has ended
 * already. Without the 3, the shell would have nothing to read from, as with everything that is started by an &. */
static const char script[] =
    "\"$1\" rebuild \"$2\" > /dev/null || exit\n"
    "exec 3<&0 < /dev/null\n"
    "{\n"
    "    while read -r line; do\n"
    "        [ \"$line\" = over ] && exit\n"
    "        \"$1\" rebuild \"$2\" > /dev/null\n"
    "    done\n"
    "    kill $$\n"
    "} <&3 &\n"
    "exec \"$1\" server --localhost --nossl \"$2\" 3<&-\n";

static bool is_program(const char *path)
{
    struct stat it;
    return !stat(path, &it) && S_ISREG(it.st_mode) && !access(path, X_OK);
}

void pages_begin(pages *p, const char *folder)
{
    const char *given = getenv("FOSSIL"), *path = getenv("PATH");
    memset(p, 0, sizeof *p);
    p->line = -1;
    if (given && *given) snprintf(p->program, sizeof p->program, "%s", given);
    else if (folder && *folder) snprintf(p->program, sizeof p->program, "%s%sfossil", folder, folder[strlen(folder) - 1] == '/' ? "" : "/");
    while (!is_program(p->program) && path && *path && !(given && *given)) {
        const size_t n = strcspn(path, ":");
        snprintf(p->program, sizeof p->program, "%.*s/fossil", (int)n, path);
        path += n + (path[n] == ':');
    }
    if (!is_program(p->program)) p->program[0] = 0;
}

/* What the environment has is Fossil's as well, but for two things. What it writes down for whoever uses it goes into the folder of the repository,
 * and not into theirs. And the libraries that a debugger has put there are for this program, and not for Fossil. */
static char **surroundings(const char *repository, char home[1300])
{
    const char *slash = strrchr(repository, '/');
    size_t n = 0, kept = 0;
    char **to;
    snprintf(home, 1300, "FOSSIL_HOME=%.*s", slash ? (int)(slash - repository) + (slash == repository) : 1, slash ? repository : ".");
    while (environ[n]) n++;
    to = malloc((n + 2) * sizeof *to);
    if (!to) abort();
    for (size_t i = 0; i < n; i++)
        if (strncmp(environ[i], "FOSSIL_HOME=", 12) && strncmp(environ[i], "DYLD_", 5)) to[kept++] = environ[i];
    to[kept++] = home;
    to[kept] = NULL;
    return to;
}

bool pages_open(pages *p, const char *repository)
{
    char *const words[] = {"sh", "-c", (char *)script, "sh", p->program, (char *)repository, NULL};
    char home[1300], **around;
    posix_spawn_file_actions_t to;
    int ends[2], error;
    pid_t process = 0;
    pages_close(p);
    p->said[0] = 0;
    if (!p->program[0] || socketpair(AF_UNIX, SOCK_STREAM, 0, ends)) return false;
    /* No other program that is started from here has these ends, or nobody would be told when this one is gone. */
    for (int i = 0; i < 2; i++) fcntl(ends[i], F_SETFD, FD_CLOEXEC);
#ifdef SO_NOSIGPIPE
    setsockopt(ends[0], SOL_SOCKET, SO_NOSIGPIPE, &(int){1}, sizeof(int));
#endif
    around = surroundings(repository, home);
    posix_spawn_file_actions_init(&to);
    for (int i = 0; i < 3; i++) posix_spawn_file_actions_adddup2(&to, ends[1], i);
    error = posix_spawn(&process, "/bin/sh", &to, NULL, words, around);
    posix_spawn_file_actions_destroy(&to);
    free(around);
    close(ends[1]);
    if (error) {
        close(ends[0]);
        snprintf(p->said, sizeof p->said, "%s", strerror(error));
        return false;
    }
    p->line = ends[0];
    p->process = (int)process;
    return true;
}

static bool has_ended(pages *p)
{
    if (p->process && waitpid((pid_t)p->process, NULL, WNOHANG)) p->process = 0;
    return !p->process;
}

bool pages_look(pages *p)
{
    char some[256];
    ssize_t n = -1;
    bool ended;
    if (p->line < 0) return false;
    ended = has_ended(p);                          /* What it has said before that is there by now. */
    while ((n = recv(p->line, some, sizeof some, MSG_DONTWAIT)) > 0) {
        const size_t had = strlen(p->said), room = sizeof p->said - 1, all = had + (size_t)n, gone = all > room ? all - room : 0;
        const char *at;
        /* The latest is what counts, and once it serves pages there is nothing more to know. */
        if (p->port) continue;
        if (gone < had) memmove(p->said, p->said + gone, had - gone);
        memcpy(p->said + (gone < had ? had - gone : 0), some, (size_t)n);
        p->said[all - gone] = 0;
        at = strstr(p->said, "TCP port localhost:");
        if (at && strchr(at, '\n')) p->port = atoi(at + 19);
    }
    if (!ended && n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return true;
    pages_close(p);
    return false;
}

static bool say(const pages *p, const char *line)
{
    const size_t n = strlen(line);
    return send(p->line, line, n, MSG_NOSIGNAL | MSG_DONTWAIT) == (ssize_t)n;
}

void pages_update(pages *p)
{
    if (p->line >= 0 && !say(p, "\n")) pages_close(p);
}

void pages_close(pages *p)
{
    if (p->line < 0) return;
    if (has_ended(p)) say(p, "over\n");
    close(p->line);
    /* It takes a few milliseconds. Whatever goes wrong there, nobody waits for it longer than half a second. */
    for (int i = 0; i < 100 && !has_ended(p); i++) nanosleep(&(struct timespec){0, 5000000}, NULL);
    p->line = -1;
    p->process = p->port = 0;
}

#endif
