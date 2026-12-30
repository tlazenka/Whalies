/*
 * Uses ada-engine as somebody at a terminal would, and has another version of the game do what the machine's finger did.
 *
 *     terminal path/to/ada-engine path/to/gray-whale-c-text path/to/programs path/to/Assets
 */
#include <fcntl.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct { char text[200000]; size_t size; } screen;

static const char *engine, *game, *programs, *assets;

static void check(bool right, const char *what, const char *text)
{
	printf("%s  %s\n", right ? "ok  " : "FAIL", what);
	if (right) return;
	printf("%s\n", text);
	exit(1);
}

static void add(screen *s, const char *text, size_t n)
{
	if (s->size + n >= sizeof s->text) check(false, "there is too much of it", s->text);
	memcpy(s->text + s->size, text, n);
	s->text[s->size += n] = 0;
}

/* What a command writes: a shell has it, so that it can be given something to read. */
static screen *output(const char *format, ...)
{
	char command[4000], some[4096];
	size_t n;
	va_list args;
	va_start(args, format);
	vsnprintf(command, sizeof command, format, args);
	va_end(args);
	screen *s = calloc(1, sizeof *s);
	FILE *f = popen(command, "r");
	while (s && f && (n = fread(some, 1, sizeof some, f)) > 0) add(s, some, n);
	if (!s || !f || pclose(f)) check(false, command, s ? s->text : "");
	return s;
}

/* What is on the screen in the end. A key is pressed when the program waits: a line is still open, and nothing more comes. */
static screen *at_terminal(const char *const *keys, const char *option, const char *path)
{
	screen *s = calloc(1, sizeof *s);
	int terminal = posix_openpt(O_RDWR | O_NOCTTY), status = 0;
	if (!s || terminal < 0 || grantpt(terminal) || unlockpt(terminal)) check(false, "there is a terminal", "");
	int theirs = open(ptsname(terminal), O_RDWR | O_NOCTTY);           /* it stays open here, so nothing gets lost at the end */
	pid_t pid = fork();
	if (pid == 0) {
		for (int fd = 0; fd < 3; fd++) dup2(theirs, fd);
		close(theirs);
		close(terminal);
		execl(engine, engine, option, path, (char *)NULL);
		_exit(127);
	}
	for (bool over = false; ; ) {
		fd_set there;
		struct timeval soon = { .tv_usec = 50000 };
		char some[4096];
		FD_ZERO(&there);
		FD_SET(terminal, &there);
		if (select(terminal + 1, &there, NULL, NULL, &soon) > 0) {
			ssize_t n = read(terminal, some, sizeof some);
			for (ssize_t i = 0; i < n; i++) if (some[i] != '\r') add(s, some + i, 1);
		} else if (over) {
			break;
		} else if (waitpid(pid, &status, WNOHANG) == pid) {
			over = true;                                       /* one more look for what is left */
		} else if (*keys && s->size && s->text[s->size - 1] != '\n') {
			if (write(terminal, *keys, strlen(*keys)) < 0) check(false, "the terminal takes a key", s->text);
			keys++;
		}
	}
	close(theirs);
	close(terminal);
	if (status || *keys) check(false, "it has waited for all of the keys, and ended well", s->text);
	return s;
}

/* The first key is for card 0, the second for card 1, and with the third come three cards. It is the terminal that shows what is typed,
 * so there are no lines but those of a trace, and one that says what the keys are. */
static void steps(void)
{
	static const char *const keys[] = { "\n", "\n", "3\n", "r\n", NULL }, *const quits[] = { "\n", "q\n", NULL };
	static const char *const typed[] = { "", "\nEnter does the next card, a number so many of them, r the rest, and q quits.  ",
		"  ", "  3", "", "", "  r" };
	char path[1000];
	snprintf(path, sizeof path, "%s/climb.cards", programs);
	screen *trace = output("'%s' --trace '%s'", engine, path), *stepped = at_terminal(keys, "--step", path);
	screen *expected = calloc(1, sizeof *expected);
	if (!expected) exit(2);
	size_t line = 0;
	for (const char *at = trace->text, *end; *at; at = end + 1, line++) {
		end = strchr(at, '\n');
		add(expected, at, (size_t)(end - at));
		if (line < sizeof typed / sizeof *typed) add(expected, typed[line], strlen(typed[line]));
		add(expected, "\n", 1);
	}
	check(!strcmp(stepped->text, expected->text), "steps are a trace, and what is typed", stepped->text);
	screen *left = at_terminal(quits, "--step", path);
	check(strstr(left->text, "LOAD_LITERAL 0") && !strstr(left->text, "HEIGHT") && !strstr(left->text, "Done"), "q quits", left->text);
	free(trace);
	free(stepped);
	free(expected);
	free(left);
}

/* Cards that are typed in. What is said about wrong ones is there, too, and they change nothing. A subprogram is finished when nothing can
 * come after it any more, which is only after its last RETURN here, as somebody has to get to that. */
static void typing(void)
{
	static const char *const cards[] = { "HEIGHT\n", "LOAD_LITERAL 10\n", "LESS_THAN_INTEGER\n", "ADD_INTEGER\n", "NOT\n", "POP_STACK\n",
		"LOAD_LITERAL -1\n", "WAIT\n", "POP_STACK\n", "again: LOAD_LITERAL 0\n", "TAP\n", "LOAD_LITERAL 30\n", "WAIT\n", "HEIGHT\n",
		"LOAD_LITERAL 10\n", "LESS_THAN_INTEGER\n", "BRANCH_IF_TRUE again\n", "over: BRANCH over\n", "PUT_TEXT \"Thar she blows\"\n",
		"NEW_LINE\n", "?\n", "LOAD_LITERAL 7\n", "ALLOCATE_REFERENCE\n", "NOP: SUBPROGRAM\n", "next: SUBPROGRAM [^N] T -> N\n", "RETURN\n",
		"LOAD_CAPTURED 0\n", "LOAD_INDIRECT_VALUE\n", "LOAD_VALUE 0\n", "BRANCH_IF_TRUE stay\n", "INCREMENT\n", "LOAD_VALUE 1\n",
		"LOAD_CAPTURED 0\n", "STORE_INDIRECT_VALUE\n", "RETURN\n", "stay: RETURN\n", "MAKE_CLOSURE next\n", "LOAD_LITERAL FALSE\n", "LOAD_VALUE 0\n",
		"CALL_CLOSURE\n", "no: SUBPROGRAM ->\n", "BRANCH somewhere\n", "\n", "MAKE_CLOSURE no\n", "\n", NULL };
	static const char *const comes[] = { "\n3 10 > LESS_THAN_INTEGER\n", "\nADD_INTEGER takes two numbers from the stack, and finds a truth.\n",
		"\nTRUE > NOT\n", "\nFALSE > POP_STACK\n", "\nCONSTRAINT_ERROR\n-1 > POP_STACK\n", "\n0:01 A coin. 37 are left.\n> over",
		"\nOut of steam, after 100000 cards.\n>", "\nThar she blows\n", "\n  SWAP                                ab -> ba\n",
		"\nSUBPROGRAM needs what it captures, takes and leaves, such as", "\n^7 > next: SUBPROGRAM [^N] T -> N\nnext: T > RETURN\nRETURN takes a number "
		"from the stack, and finds a truth.\nnext: T > LOAD_CAPTURED 0\nnext: T ^N > LOAD_INDIRECT_VALUE\nnext: T N > LOAD_VALUE 0\n",
		"\nnext: T N > RETURN\nnext: > stay: RETURN\n^7 > MAKE_CLOSURE next\nnext[^7] > LOAD_LITERAL FALSE\nnext[^7] FALSE > LOAD_VALUE 0\n"
		"next[^7] FALSE next[^7] > CALL_CLOSURE\nnext[^8] 8 > ",
		"\nno: > \nThere is no place called somewhere. So it is gone.\nnext[^8] 8 > MAKE_CLOSURE no\nThere is no subprogram called no.\n" };
	char text[4000] = "";
	for (size_t i = 0; cards[i]; i++) strcat(text, cards[i]);
	screen *typed = at_terminal(cards, NULL, NULL), *piped = output("printf %%s '%s' | '%s'", text, engine);
	for (size_t i = 0; i < sizeof comes / sizeof *comes; i++)
		if (!strstr(typed->text, comes[i])) check(false, comes[i] + 1, typed->text);
	check(true, "cards are done when they are typed in, and wrong ones are taken back", "");
	check(!strcmp(typed->text, piped->text), "without a terminal it is the same", piped->text);
	free(typed);
	free(piped);
}

/* In Ada the variables have their names on the stack. One without a value is a question mark until it gets one, and again whenever its block
 * begins anew. What the translator writes can be read again. */
static void in_ada(void)
{
	static const char program[] =
		"with Whaley; use Whaley;\nprocedure T is\n   A : Side;\n   B : constant Natural := Height;   --  3 \"at first\"\nbegin\n"
		"   for C in Side loop\n      declare\n         D : Boolean;\n      begin\n         A := C;\n         D := B = 3;\n      end;\n   end loop;\n"
		"   Tap (A);\nend T;\n";
	static const char *const comes[] = {
		"\nA : Side;                           0  LOAD_LITERAL 0          A=?\n"
		"B : constant Natural := Height;     1  HEIGHT                  A=? B=3\n"
		"for C in Side loop                  2  LOAD_LITERAL 1          A=? B=3 1\n"
		"                                    3  LOAD_LITERAL 0          A=? B=3 1 C=Left\n",
		"\n      D : Boolean;                  5  LOAD_LITERAL FALSE      A=? B=3 1 C=Left D=?\n"
		"      A := C;                       6  LOAD_VALUE 3            A=? B=3 1 C=Left D=? 0\n"
		"                                    7  STORE_VALUE 0           A=Left B=3 1 C=Left D=?\n",
		"  STORE_VALUE 4           A=Left B=3 1 C=Left D=TRUE\n",
		"\n      D : Boolean;                  5  LOAD_LITERAL FALSE      A=Left B=3 1 C=Right D=?\n",
	};
	char path[] = "/tmp/ada-engine-XXXXXX.adb";
	const int file = mkstemps(path, 4);
	if (file < 0 || write(file, program, sizeof program - 1) < 0 || close(file)) { perror(path); exit(2); }
	screen *trace = output("'%s' --trace '%s'", engine, path);
	for (size_t i = 0; i < sizeof comes / sizeof *comes; i++)
		if (!strstr(trace->text, comes[i])) check(false, comes[i], trace->text);
	check(true, "in Ada the variables have names, and a question mark until they have a value", "");
	screen *here = output("'%s' '%s'", engine, path), *again = output("'%s' --cards '%s' | '%s' -", engine, path, engine);
	check(strstr(here->text, "\nDone, after 31 cards.") && !strcmp(here->text, again->text), "the cards of the translator do the same by themselves", again->text);
	remove(path);
	free(trace);
	free(here);
	free(again);
}

/* Leaves only what has happened to the whale: the lines that begin with a time. */
static void story(screen *s)
{
	size_t n = 0;
	for (const char *at = s->text, *end; *at; at = end + 1) {
		end = strchr(at, '\n');
		if (at[1] != ':') continue;
		memmove(s->text + n, at, (size_t)(end + 1 - at));
		n += (size_t)(end + 1 - at);
	}
	s->text[s->size = n] = 0;
}

/* The machine writes a script of what the finger does, and with that the same has to happen in a version of the game that shows
 * something. There it goes on for a little longer. */
static void same_story(const char *what, const char *needs, screen *told, const char *script)
{
	screen *shown = output("'%s' --resources '%s' --script '%s' --words", game, assets, script);
	story(told);
	story(shown);
	check(strstr(told->text, needs) && !strncmp(shown->text, told->text, told->size), what, told->text);
	free(told);
	free(shown);
}

int main(int argc, char **argv)
{
	char script[] = "/tmp/ada-engine-XXXXXX";
	if (argc != 5) return 2;
	engine = argv[1], game = argv[2], programs = argv[3], assets = argv[4];
	steps();
	typing();
	in_ada();
	int file = mkstemp(script);
	if (file < 0) { perror(script); return 2; }
	close(file);
	same_story("the four coins are there in another version, too", "0:30 A coin. 34 are left.\n",
	           output("'%s' --script '%s' '%s/four_coins.adb'", engine, script, programs), script);
	same_story("and a flame, and what comes after it", "0:01 A flame burns the whale.\n0:00 Level 1, DRYDOCK AT LIVERPOOL: 38 coins.\n",
	           output("{ for i in 1 2 3; do printf 'LOAD_LITERAL 1\\nTAP\\nLOAD_LITERAL 30\\nWAIT\\n'; done\n"
	                  "printf 'LOAD_LITERAL 300\\nWAIT\\nLOAD_LITERAL 0\\nTAP\\nLOAD_LITERAL 60\\nWAIT\\n'; } | '%s' --script '%s'", engine, script), script);
	remove(script);
	return 0;
}
