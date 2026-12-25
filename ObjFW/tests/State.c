#include "State.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
	size_t name, value;    /* where they start in the text */
} Entry;

typedef struct {
	char *text;
	size_t length, size;
	Entry *entries;
	size_t count, capacity;
} State;

static State now, before;

static char groups[128];
static size_t groupsLength, groupStarts[8];
static int depth;

static void *larger(void *memory, size_t bytes)
{
	memory = realloc(memory, bytes);
	if (memory == NULL)
		abort();
	return memory;
}

void beginGroup(const char *format, ...)
{
	va_list arguments;

	groupStarts[depth++] = groupsLength;
	va_start(arguments, format);
	groupsLength += (size_t)vsnprintf(groups + groupsLength, sizeof(groups) - groupsLength, format, arguments);
	va_end(arguments);
}

void endGroup(void)
{
	groupsLength = groupStarts[--depth];
	groups[groupsLength] = 0;
}

/* Starts an entry, and makes room for a value of up to `room` characters. */
static char *begin(const char *name, size_t room)
{
	size_t length = strlen(name);

	if (now.count == now.capacity) {
		now.capacity = now.capacity * 2 + 256;
		now.entries = larger(now.entries, now.capacity * sizeof(Entry));
	}
	if (now.length + groupsLength + length + room + 2 > now.size) {
		now.size = now.size * 2 + groupsLength + length + room + 2;
		now.text = larger(now.text, now.size);
	}

	Entry *entry = &now.entries[now.count++];

	entry->name = now.length;
	memcpy(now.text + now.length, groups, groupsLength);
	memcpy(now.text + now.length + groupsLength, name, length + 1);
	now.length += groupsLength + length + 1;
	entry->value = now.length;
	return now.text + now.length;
}

void putInteger(const char *name, long value)
{
	now.length += (size_t)sprintf(begin(name, 32), "%ld", value) + 1;
}

/* With these digits, two numbers are only written alike if they are the same. */
void putDouble(const char *name, double value)
{
	now.length += (size_t)sprintf(begin(name, 32), "%.17g", value) + 1;
}

void putFloat(const char *name, float value)
{
	now.length += (size_t)sprintf(begin(name, 32), "%.9g", value) + 1;
}

void putText(const char *name, const char *format, ...)
{
	va_list arguments;
	char text[2048];

	va_start(arguments, format);

	size_t length = (size_t)vsnprintf(text, sizeof(text), format, arguments);

	va_end(arguments);
	if (length >= sizeof(text))
		abort();
	memcpy(begin(name, length), text, length + 1);
	now.length += length + 1;
}

static int byName(const void *a, const void *b)
{
	return strcmp(now.text + ((const Entry *)a)->name, now.text + ((const Entry *)b)->name);
}

void endState(void (*write)(const char *format, ...))
{
	size_t i = 0, j = 0;

	qsort(now.entries, now.count, sizeof(Entry), byName);
	while (i < now.count || j < before.count) {
		const char *name = i < now.count ? now.text + now.entries[i].name : NULL;
		const char *value = i < now.count ? now.text + now.entries[i].value : NULL;
		const char *oldName = j < before.count ? before.text + before.entries[j].name : NULL;
		int order = name == NULL ? 1 : oldName == NULL ? -1 : strcmp(name, oldName);

		if (order > 0)
			write("S -%s", oldName);
		else if (order < 0 || strcmp(value, before.text + before.entries[j].value) != 0)
			write("S %s=%s", name, value);
		i += order <= 0;
		j += order >= 0;
	}

	State old = before;

	before = now;
	now = old;
	now.length = now.count = 0;
}
