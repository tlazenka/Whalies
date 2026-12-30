/*
 * The proofs that lie in the reading room, and one evening at the first of them. They are in proofs.txt and evening.txt.
 */
#ifndef CULLEN_PROOF_H
#define CULLEN_PROOF_H

#include <stdbool.h>

#include <sqlite3.h>

/* What the printer has set wrong. A sheet comes first by itself, as line 0. */
typedef struct {
    int sheet, line;                               /* both from 1 */
    char title[120], right[60], wrong[60];
} misprint;

/* All of them, one after the other. `it` begins as zero, and `at` as the text. False if there is none any more. */
const char *proofs_text(void);
bool next_misprint(const char **at, misprint *it);

/* Beside the shelf, in the same database: the first sheet, as it comes from the printer, and the evening. With `part` some of what they
 * have done there is missing. shelf_make() does this. */
bool proof_make(sqlite3 *db, const char *schema, bool part);

#endif
