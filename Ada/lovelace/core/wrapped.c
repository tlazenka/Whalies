/*
 * Scrubapped (see wrapped.h).
 */
#include "wrapped.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void wrap_free(wrap *it)
{
    free(it->title);
    free(it->sql);
    answer_free(&it->answer);
    memset(it, 0, sizeof *it);
}

void wrapped_free(wrapped *w)
{
    for (int i = 0; i < w->n; i++) wrap_free(&w->list[i]);
    free(w->list);
    memset(w, 0, sizeof *w);
}

static bool is_number(const cell *c) { return c->type == CELL_INTEGER || c->type == CELL_REAL; }

/* A chart takes the first column that isn't a number for the labels, or else the first of all, and the first number after that for the
 * bars. Rows without one, or with one below 0, are for a table. */
static bool can_be_chart(wrap *it)
{
    const table *t = &it->answer.rows;
    it->label = it->number = -1;
    for (int k = 0; k < t->columns && it->label < 0; k++)
        if (t->rows && !is_number(table_at(t, 0, k))) it->label = k;
    if (it->label < 0) it->label = 0;
    for (int k = 0; k < t->columns && it->number < 0; k++)
        if (k != it->label && t->rows && is_number(table_at(t, 0, k))) it->number = k;
    if (it->number < 0) return false;
    for (int row = 0; row < t->rows; row++)
        if (!is_number(table_at(t, row, it->number)) || atof(table_at(t, row, it->number)->text) < 0) return false;
    return true;
}

bool wrap_card(wrap *it, sqlite3 *db, const char *json, const char *game, char *why, size_t size)
{
    char *id = json_text(db, json, "$.id"), *about = json_text(db, json, "$.game"), *as = json_text(db, json, "$.presentation");
    const table *t;
    bool empty = true;
    memset(it, 0, sizeof *it);
    it->title = json_text(db, json, "$.title");
    if (!it->title) it->title = json_text(db, json, "$.eyebrow");
    if (!it->title) it->title = copy_of(id ? id : "");
    it->sql = json_text(db, json, "$.sql");
    if (!it->sql) it->sql = copy_of("");
    ask(db, it->sql, &it->answer);                 /* and not as the program itself: anybody may have written it */
    t = &it->answer.rows;
    if (why) snprintf(why, size, "%s", it->answer.good ? "" : it->answer.error);
    for (int row = 0; it->answer.good && row < t->rows; row++)
        for (int k = 0; k < t->columns; k++) empty = empty && table_at(t, row, k)->type == CELL_NULL;
    snprintf(it->game, sizeof it->game, "%s", about ? about : game);
    snprintf(it->id, sizeof it->id, "%s", id ? id : "");
    it->chart = !empty && as && !strcmp(as, "chart") && can_be_chart(it);
    free(id);
    free(about);
    free(as);
    return !empty;
}

void wrapped_load(wrapped *w, sqlite3 *db, const look *l)
{
    answer cards;
    int game, card;
    memset(&cards, 0, sizeof cards);
    wrapped_free(w);
    if (!l->scrubapped.items) return;
    ask(db, l->scrubapped.items, &cards);
    game = table_column(&cards.rows, "game");
    card = table_column(&cards.rows, "card");
    w->list = calloc((size_t)cards.rows.rows + 1, sizeof *w->list);
    if (!w->list) abort();
    for (int i = 0; i < cards.rows.rows && card >= 0; i++) {
        wrap *it = &w->list[w->n];
        if (wrap_card(it, db, table_at(&cards.rows, i, card)->text, game >= 0 ? table_at(&cards.rows, i, game)->text : "", NULL, 0)) w->n++;
        else wrap_free(it);
    }
    answer_free(&cards);
}
