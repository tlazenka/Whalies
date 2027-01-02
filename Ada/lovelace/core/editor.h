/*
 * Where somebody writes SQL, or a script: a text, a cursor in it, what is selected, and the way back.
 */
#ifndef ADA_EDITOR_H
#define ADA_EDITOR_H

#include <stdbool.h>

enum { WRITTEN = 4000, STEPS_BACK = 48 };

typedef struct {
    char s[WRITTEN + 1];                           /* UTF-8 */
    int n, cursor, mark;                           /* what is between the cursor and the mark is selected */
} writing;

typedef struct {
    writing now;
    bool space;                                    /* a word was put in whole: what comes next is a word of its own */
    bool taken;                                    /* and nothing has been done since */
    bool changed;                                  /* since somebody has looked. Theirs to clear. */
    writing past[STEPS_BACK];
    int steps, step;                               /* back, and where in them this is */
    char last;                                     /* what kind of change the last step was */
} editor;

void editor_set(editor *e, const char *s);         /* with no way back from there */
void editor_replace(editor *e, const char *s);     /* and with one */
void editor_type(editor *e, const char *s);        /* at the cursor, instead of what is selected */
void editor_new_line(editor *e);                   /* there, too. It begins with as many spaces as this one. */

/* A word from the keys: it stands for what is written from `from` to the cursor, and gets the space that it needs. */
void editor_take(editor *e, const char *word, int from);

void editor_back(editor *e, bool word);            /* deletes what is before the cursor, or selected */
void editor_delete(editor *e, bool word);          /* after it */
void editor_go(editor *e, int to, bool select);
void editor_step(editor *e, int way, bool word, bool select);         /* -1 or 1 */
void editor_undo(editor *e);
void editor_redo(editor *e);
void editor_go_back(editor *e, int step);          /* or forward, to where it was after so many steps: 0 is the beginning, and e->steps the end */
void editor_select_all(editor *e);
int editor_selected(const editor *e, int *from);   /* how much, and from where */

#endif
