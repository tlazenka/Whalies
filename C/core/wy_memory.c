/*
 * Whaley portable core -- where a game's memory comes from (see whaley_region in whaley.h).
 *
 * A region has blocks one after the other. A block that is given back is kept for the next one of its size, and there are only four
 * sizes from one power of two to the next, so that it will come.
 */
#include "wy_internal.h"

#include <stdlib.h>
#include <string.h>

enum { SIZES = 128 };

/* What a block begins with. After that is what the game has in it, or if it is free, which is the next of its size. */
typedef union block block;
union block {
	size_t size;                          /* all of it, with this */
	block *next;
	double aligned[2];
};

struct whaley_region {
	size_t size, used;                    /* bytes, from the beginning of this on */
	block *kept[SIZES];
	double aligned[2];                    /* here the blocks begin */
};

static whaley_region *in_use;

whaley_region *whaley_region_create(size_t size)
{
	whaley_region *r = malloc(sizeof *r + size);
	if (!r) return NULL;
	memset(r, 0, sizeof *r);
	r->size = sizeof *r + size;
	r->used = offsetof(whaley_region, aligned);
	return r;
}

void whaley_region_destroy(whaley_region *r)
{
	if (in_use == r) in_use = NULL;
	free(r);
}

void whaley_region_use(whaley_region *r) { in_use = r; }

const void *whaley_region_memory(const whaley_region *r, size_t *size)
{
	*size = r->used;
	return r;
}

void whaley_region_put_back(whaley_region *r, const void *memory, size_t size) { memcpy(r, memory, size); }

static bool is_in(const whaley_region *r, const void *p) { return r && (uintptr_t)p > (uintptr_t)r && (uintptr_t)p < (uintptr_t)r + r->size; }

/* The size of a block for so many bytes, and which of the lists it goes to */
static size_t rounded(size_t n, int *list)
{
	size_t step = sizeof(block);
	int k = 0;
	n += sizeof(block);
	for (; step * 8 < n; step *= 2) k++;
	n = (n + step - 1) / step;
	*list = k * 4 + (int)n;
	return n * step;
}

static void *take(whaley_region *r, size_t n)
{
	int list;
	const size_t size = rounded(n, &list);
	block *b;
	if (list >= SIZES) return NULL;
	b = r->kept[list];
	if (b) r->kept[list] = b[1].next;
	else {
		if (size > r->size - r->used) return NULL;
		b = (block *)(void *)((char *)r + r->used);
		r->used += size;
	}
	b->size = size;
	return b + 1;
}

static void give_back(whaley_region *r, void *p)
{
	block *b = (block *)p - 1;
	int list;
	rounded(b->size - sizeof(block), &list);
	b[1].next = r->kept[list];
	r->kept[list] = b;
}

void *whaley_memory(void *old, size_t size)
{
	void *p;
	size_t had;
	if (!old && !size) return NULL;
	if (!is_in(in_use, old) && (old || !in_use)) {
		if (size) return realloc(old, size);
		free(old);
		return NULL;
	}
	if (!size) {
		give_back(in_use, old);
		return NULL;
	}
	had = old ? ((block *)old - 1)->size - sizeof(block) : 0;
	if (old && size <= had) return old;
	p = take(in_use, size);
	if (p && old) {
		memcpy(p, old, had);
		give_back(in_use, old);
	}
	return p;
}

void *wy_resize(void *p, size_t n)
{
	p = whaley_memory(p, n ? n : 1);
	if (!p) abort();
	return p;
}

void *wy_alloc(size_t n) { return memset(wy_resize(NULL, n), 0, n ? n : 1); }
void wy_free(void *p) { whaley_memory(p, 0); }
