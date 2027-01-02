/*
 * The translator: values, and statements (see parts.h).
 *
 * A value is punched as soon as it is known what it is. A number that is known stays in the translator as long as it can, and so does a place
 * in the store. So 2 * 8 is no card at all, and what has a fixed place has a single one for its address.
 */
#include "parts.h"

#include <inttypes.h>
#include <stdio.h>

static item expression(translator *t);
static item designator(translator *t, object *o, int at_level);

/* ---- types ---- */

bool dd_countable(const type *is) { return is && is->form <= FORM_LIST; }
static bool is_number(const item *i) { return i->type && i->type->form == FORM_INTEGER; }
static bool is_truth(const item *i) { return i->type && i->type->form == FORM_TRUTH; }
static int64_t smallest(int64_t a, int64_t b) { return a < b ? a : b; }
static int64_t largest(int64_t a, int64_t b) { return a > b ? a : b; }
static bool is_large(const type *is) { return is->form == FORM_ARRAY || is->form == FORM_RECORD || is->form == FORM_STRING; }

/* What a type is called in a complaint */
static const char *called(const type *is, char room[64])
{
	static const char *const forms[] = { "a number", "a truth", "a character", "a name from a list", "a string", "an array", "a record", "a pointer", "a subprogram", "anything" };
	if (!is) return "nothing";
	if (!is->name) return forms[is->form];
	snprintf(room, 64, "%.60s", is->name);
	return room;
}

static bool complain_types(translator *t, demandada_place at, const char *format, const type *a, const type *b)
{
	char one[64], other[64];
	return dd_complain(t, at, format, called(a, one), called(b, other));
}

/* ---- getting things onto the stack ---- */

static item number_item(translator *t, int64_t n, const type *is)
{
	return (item){ .kind = ITEM_NUMBER, .type = is ? is : n >= INT16_MIN && n <= INT16_MAX ? t->integer : n >= 0 && n <= UINT16_MAX ? t->word_type : t->longint,
	               .number = n, .low = n, .high = n, .when_true = -1, .when_false = -1, .at = t->last.at };
}

static item no_item(translator *t) { item i = number_item(t, 0, t->integer); i.kind = ITEM_NONE; return i; }

static item value_item(const type *is, demandada_place at)
{
	item i = { .kind = is->form == FORM_TRUTH ? ITEM_CONDITION : ITEM_VALUE, .type = is, .when_true = -1, .when_false = -1, .at = at };
	const int64_t many = INT64_C(1) << 8 * (is->size < 4 ? is->size : 4);
	const bool less = is->form == FORM_INTEGER && (is->low < 0 || (is->size == 2 && is->high <= INT16_MAX));
	i.low = less ? -many / 2 : 0;
	i.high = less ? many / 2 - 1 : many - 1;
	return i;
}

int dd_text_place(translator *t, const char *text, int length)
{
	int at = 0;
	for (; at < t->text_size; at += t->texts[at] + 1) if (t->texts[at] == length && !memcmp(t->texts + at + 1, text, (size_t)length)) return at;
	if (at + length + 1 > (int)sizeof t->texts) { dd_complain(t, t->last.at, "The texts in quotes are too much. A segment has room for 65536 bytes."); return 0; }
	t->texts[at] = (uint8_t)length;
	memcpy(t->texts + at + 1, text, (size_t)length);
	t->text_size = at + length + 1;
	return at;
}

void dd_load_address(translator *t, item *i)
{
	if (i->kind == ITEM_TEXT) {
		if (i->length > 255) dd_complain(t, i->at, "This text is too long. A string has room for 255 characters.");
		else i->offset = dd_text_place(t, i->text, i->length);
		i->base = AT_TEXTS;
		i->kind = ITEM_PLACE;
		i->type = t->string;
	}
	switch (i->base) {
	case AT_DATA: dd_put_number(t, CARD_LOAD_ADDRESS, i->offset); break;
	case AT_TEXTS: dd_put_number(t, CARD_LOAD_LITERAL, pc_address(PC_TEXTS, (unsigned)i->offset)); break;
	case AT_FRAME: dd_put_number(t, CARD_LOCAL_ADDRESS, i->offset); break;
	case AT_KEPT:
		dd_put_number(t, CARD_LOCAL_ADDRESS, i->number);
		dd_put(t, CARD_LOAD_POINTER);
		if (i->offset) dd_put_number(t, CARD_OFFSET, i->offset);
		break;
	case AT_ADDRESS: if (i->offset) dd_put_number(t, CARD_OFFSET, i->offset); break;
	}
	i->base = AT_ADDRESS;
	i->offset = 0;
}

/* The card that gets something of this type from its address, or that brings it there */
static engine_kind load_card(const type *is)
{
	if (is->form == FORM_TRUTH) return CARD_LOAD_TRUTH;
	if (is->form == FORM_POINTER || is->form == FORM_ROUTINE) return CARD_LOAD_POINTER;
	if (is->size == 1) return is->form == FORM_INTEGER && is->low < 0 ? CARD_LOAD_SHORT : CARD_LOAD_BYTE;
	return is->size == 4 ? CARD_LOAD_LONG : is->high > INT16_MAX ? CARD_LOAD_WORD : CARD_LOAD_INTEGER;
}

static engine_kind store_card(const type *is)
{
	return is->form == FORM_TRUTH ? CARD_STORE_TRUTH : is->size == 1 ? CARD_STORE_BYTE : is->size == 2 ? CARD_STORE_WORD : CARD_STORE_LONG;
}

void dd_load(translator *t, item *i)
{
	if (i->kind == ITEM_NUMBER) {
		if (is_truth(i)) { dd_put_truth(t, i->number); i->kind = ITEM_CONDITION; return; }
		dd_put_number(t, CARD_LOAD_LITERAL, i->number);
		i->kind = ITEM_VALUE;
		i->literal = true;
	} else if (i->kind == ITEM_PLACE) {
		char room[64];
		if (is_large(i->type) || i->type->form == FORM_ANYTHING) { dd_complain(t, i->at, "There has to be a single value here, and not %s.", called(i->type, room)); return; }
		const demandada_place at = i->at;
		dd_load_address(t, i);
		dd_put(t, load_card(i->type));
		*i = value_item(i->type, at);
	} else if (i->kind == ITEM_TEXT) dd_complain(t, i->at, "There has to be a single value here, and not a text.");
	else if (i->kind == ITEM_ROUTINE) dd_complain(t, i->at, "This is a procedure, and it gives no value.");
}

/* ---- conditions ---- */

/* Makes of a condition its opposite. */
static void turn(item *i)
{
	const int other = i->when_true;
	i->when_true = i->when_false;
	i->when_false = other;
	i->opposite = !i->opposite;
}

/* Goes to a label if the condition is `when`, and otherwise on. */
static void jump(translator *t, item *i, bool when, int to)
{
	dd_load(t, i);
	if (!t->failed && !is_truth(i)) { complain_types(t, i->at, "There has to be a condition here, and not %s.", i->type, NULL); return; }
	int *same = when ? &i->when_true : &i->when_false, *other = when ? &i->when_false : &i->when_true;
	dd_go(t, when != i->opposite ? CARD_BRANCH_IF_TRUE : CARD_BRANCH_IF_FALSE, to);
	if (*same >= 0) dd_both(t, to, *same);
	if (*other >= 0) dd_place_label(t, *other);
}

/* The condition itself gets onto the stack, as a truth. */
static void settle(translator *t, item *i)
{
	dd_load(t, i);
	if (i->kind != ITEM_CONDITION) return;
	if (i->opposite) dd_put(t, CARD_NOT);
	if (i->when_true >= 0 || i->when_false >= 0) {
		const int done = dd_label(t, "done");
		dd_go(t, CARD_BRANCH, done);
		if (i->when_true >= 0) {
			dd_place_label(t, i->when_true);
			dd_put_truth(t, true);
			if (i->when_false >= 0) dd_go(t, CARD_BRANCH, done);
		}
		if (i->when_false >= 0) {
			dd_place_label(t, i->when_false);
			dd_put_truth(t, false);
		}
		dd_place_label(t, done);
	}
	i->when_true = i->when_false = -1;
	i->opposite = false;
}

/* A truth as 1 or 0, and everything else that can be counted as the number that it is */
static void load_number(translator *t, item *i)
{
	if (i->kind == ITEM_NUMBER) { dd_put_number(t, CARD_LOAD_LITERAL, i->number); i->kind = ITEM_VALUE; return; }
	settle(t, i);
	if (i->kind != ITEM_CONDITION) return;
	dd_put(t, CARD_TRUTH_NUMBER);
	*i = (item){ .kind = ITEM_VALUE, .type = i->type, .low = 0, .high = 1, .when_true = -1, .when_false = -1, .at = i->at };
}

/* ---- trying ---- */

/* Whether something is known is only found out by reading it. So what has to come before it is punched first, and taken back if it wasn't
 * needed. There is no place in between that anybody could go to, as what is known has no cards. */
typedef struct { int cards, height; } mark;

static mark marked(const translator *t) { return (mark){ t->card_count, t->height }; }

static void take_back(translator *t, mark to)
{
	if (t->failed || !t->reached) return;
	t->card_count = to.cards;
	t->height = to.height;
}

/* ---- numbers ---- */

/* The type in which two numbers are calculated: the smallest of Integer, Word and Longint that has room for both. Of a number that is known
 * only that one counts, and of everything else all that its type has room for. */
static const type *common(const translator *t, const item *a, const item *b)
{
	int64_t low = 0, high = 0;
	const item *both[] = { a, b };
	for (int i = 0; i < 2; i++) {
		const bool known = both[i]->kind == ITEM_NUMBER || both[i]->literal;
		const type *host = both[i]->type->host;
		low = smallest(low, known ? both[i]->low : host->low);
		high = largest(high, known ? both[i]->high : host->high);
	}
	return low >= INT16_MIN && high <= INT16_MAX ? t->integer : low >= 0 && high <= UINT16_MAX ? t->word_type : t->longint;
}

/* A number has been calculated, and can be anything from low to high. What is more than the type has room for goes round, or is an error for
 * whoever wants to know: {$Q+}. */
static void fit(translator *t, item *i, const type *is, int64_t low, int64_t high)
{
	i->type = is;
	if (low < is->low || high > is->high) {
		dd_put_range(t, t->overflow_checks ? CARD_CHECK_RANGE : CARD_WRAP, is->low, is->high);
		low = is->low;
		high = is->high;
	}
	i->low = low;
	i->high = high;
}

/* 2, 4, 8, ... minus 1, so that there is room for this number */
static int64_t all_bits(int64_t n)
{
	int64_t all = 1;
	while (all < n) all = all * 2 + 1;
	return all;
}

/* What is known is calculated here. False: there is no result. */
static bool calculate(word_kind sign, int64_t a, int64_t b, int64_t *n)
{
	switch (sign) {
	case SIGN_PLUS: *n = a + b; return true;
	case SIGN_MINUS: *n = a - b; return true;
	case SIGN_TIMES: *n = a * b; return true;
	case WORD_div: if (b) *n = a / b; return b != 0;
	case WORD_mod: if (b) *n = a % b; return b != 0;
	case WORD_and: *n = a & b; return true;
	case WORD_or: *n = a | b; return true;
	case WORD_xor: *n = a ^ b; return true;
	case WORD_shl: *n = b < 0 || b > 31 ? 0 : (int64_t)((uint64_t)a << b); return true;
	default: *n = b < 0 || b > 31 ? 0 : (int64_t)((uint64_t)a >> b); return true;
	}
}

static engine_kind card_for(word_kind sign)
{
	switch (sign) {
	case SIGN_PLUS: return CARD_ADD_INTEGER;
	case SIGN_MINUS: return CARD_SUBTRACT_INTEGER;
	case SIGN_TIMES: return CARD_MULTIPLY_INTEGER;
	case WORD_div: return CARD_DIVIDE_INTEGER;
	case WORD_mod: return CARD_REM_INTEGER;
	case WORD_and: return CARD_AND_BITS;
	case WORD_or: return CARD_OR_BITS;
	case WORD_xor: return CARD_XOR_BITS;
	case WORD_shl: return CARD_SHIFT_LEFT;
	case WORD_shr: return CARD_SHIFT_RIGHT;
	case SIGN_EQUAL: return CARD_EQUALS_INTEGER;
	case SIGN_NOT_EQUAL: return CARD_NOT_EQUALS_INTEGER;
	case SIGN_LESS: return CARD_LESS_THAN_INTEGER;
	case SIGN_LESS_EQUAL: return CARD_LESS_THAN_OR_EQUALS_INTEGER;
	case SIGN_GREATER: return CARD_GREATER_THAN_INTEGER;
	default: return CARD_GREATER_THAN_OR_EQUALS_INTEGER;
	}
}

/* Between which numbers the result is, if it isn't cut off */
static void between(word_kind sign, const item *a, const item *b, int64_t *low, int64_t *high)
{
	const int64_t corners[] = { a->low * b->low, a->low * b->high, a->high * b->low, a->high * b->high };
	const int64_t most = largest(largest(-a->low, a->high), 0), divisor = largest(largest(-b->low, b->high), 1) - 1;
	*low = INT64_MIN;
	*high = INT64_MAX;
	switch (sign) {
	case SIGN_PLUS: *low = a->low + b->low; *high = a->high + b->high; break;
	case SIGN_MINUS: *low = a->low - b->high; *high = a->high - b->low; break;
	case SIGN_TIMES:
		*low = smallest(smallest(corners[0], corners[1]), smallest(corners[2], corners[3]));
		*high = largest(largest(corners[0], corners[1]), largest(corners[2], corners[3]));
		break;
	case WORD_div: *low = a->low >= 0 && b->low >= 0 ? 0 : -most; *high = most; break;
	case WORD_mod: *low = a->low >= 0 ? 0 : -smallest(most, divisor); *high = smallest(most, divisor); break;
	case WORD_and: if (a->low >= 0 || b->low >= 0) { *low = 0; *high = a->low < 0 ? b->high : b->low < 0 ? a->high : smallest(a->high, b->high); } break;
	case WORD_or: case WORD_xor: if (a->low >= 0 && b->low >= 0) { *low = 0; *high = all_bits(largest(a->high, b->high)); } break;
	case WORD_shr: if (a->low >= 0) { *low = 0; *high = a->high; } break;
	default: break;
	}
}

/* a sign b: the first is on the stack, and the second may still be anywhere. If both are known, neither is on the stack. */
static void combine(translator *t, item *a, const word *sign, item *b)
{
	const word_kind kind = sign->kind;
	const bool shifts = kind == WORD_shl || kind == WORD_shr;
	int64_t low, high;
	if (t->failed) return;
	if (!is_number(a) || !is_number(b) || a->kind == ITEM_TEXT || b->kind == ITEM_TEXT) {
		char one[64], other[64];
		dd_complain(t, sign->at, "\"%s\" is for two numbers, and not for %s and %s.", dd_word_name(kind), called(a->kind == ITEM_TEXT ? t->string : a->type, one),
		            called(b->kind == ITEM_TEXT ? t->string : b->type, other));
		return;
	}
	const type *is = shifts ? common(t, a, a) : common(t, a, b);
	const int64_t with_sign_bit = is->low < 0 ? is->high * 2 + 1 : is->high;       /* when that is a bit like the others */
	if (a->kind == ITEM_NUMBER && b->kind == ITEM_NUMBER) {
		int64_t n = 0;
		if (!calculate(kind, kind == WORD_shr ? a->number & with_sign_bit : a->number, b->number, &n)) { dd_complain(t, sign->at, "Nothing can be divided by 0."); return; }
		if (kind == WORD_shl) n = (int32_t)n;
		if (n < INT32_MIN || n > INT32_MAX) { dd_complain(t, sign->at, "This is too large a number. There is room for 32 bits."); return; }
		*a = number_item(t, n, NULL);
		return;
	}
	if (kind == WORD_shr && a->low < 0) {
		const mark before = marked(t);
		dd_load(t, b);
		if (t->card_count != before.cards) dd_put(t, CARD_SWAP);
		dd_put_range(t, CARD_WRAP, 0, with_sign_bit);
		dd_put(t, CARD_SWAP);
		a->low = 0;
		a->high = with_sign_bit;
	}
	dd_load(t, b);
	between(kind, a, b, &low, &high);
	dd_put(t, card_for(kind));
	a->kind = ITEM_VALUE;
	a->literal = false;
	fit(t, a, is, low, high);
}

/* ---- comparing ---- */

/* A text with one letter can be a character, too. */
static void as_character(translator *t, item *i)
{
	if (i->kind == ITEM_TEXT && i->length == 1) *i = number_item(t, (uint8_t)*i->text, t->character);
}

/* -x. Of a Word, the result can only be a Longint. */
static void negate(translator *t, item *i, demandada_place at)
{
	if (t->failed) return;
	if (!is_number(i) || i->kind == ITEM_TEXT) { complain_types(t, at, "A sign is for a number, and not for %s.", i->kind == ITEM_TEXT ? t->string : i->type, NULL); return; }
	if (i->kind == ITEM_NUMBER) { *i = number_item(t, -i->number, NULL); return; }
	const type *is = common(t, i, i);
	dd_load(t, i);
	dd_put(t, CARD_NEGATE_INTEGER);
	if (!t->failed) fit(t, i, is->low < 0 ? is : t->longint, -i->high, -i->low);
}

static bool is_string(const item *i) { return i->kind == ITEM_TEXT || (i->type && i->type->form == FORM_STRING); }

/* What a procedure gives has no type, as it is nothing. Neither has a text, as nobody knows yet which string it will be. */
static bool has_value(translator *t, const item *i)
{
	return t->failed ? false : i->type || i->kind == ITEM_TEXT ? true : dd_complain(t, i->at, "This is a procedure, and it gives no value.");
}

/* A character can be given where a string is wanted. If nobody knows yet which one, it gets a string of its own in the frame. */
static void as_string(translator *t, item *i)
{
	if (t->failed || i->kind == ITEM_TEXT || !i->type || i->type->form != FORM_CHAR) return;
	if (i->kind == ITEM_NUMBER) {
		char *text = dd_keep(t, 2);
		*text = (char)i->number;
		i->kind = ITEM_TEXT;
		i->text = text;
		i->length = 1;
		return;
	}
	const int at = dd_room_in_frame(t, 2);
	dd_load(t, i);
	dd_put_number(t, CARD_LOCAL_ADDRESS, at + 1);
	dd_put(t, CARD_SWAP);
	dd_put(t, CARD_STORE_BYTE);
	dd_put_number(t, CARD_LOCAL_ADDRESS, at);
	dd_put_number(t, CARD_LOAD_LITERAL, 1);
	dd_put(t, CARD_STORE_BYTE);
	*i = (item){ .kind = ITEM_PLACE, .type = t->string, .base = AT_FRAME, .offset = at, .when_true = -1, .when_false = -1, .at = i->at };
}

/* Two strings: SYSTEM says which one comes first, as -1, 0 or 1. The address of the first has been pushed already. */
static void compare_strings(translator *t, item *a, word_kind sign, item *b)
{
	dd_load_address(t, b);
	dd_put(t, CARD_PUSH_LONG);
	dd_call_system(t, "comparetexts");
	dd_put_number(t, CARD_LOAD_LITERAL, 0);
	dd_put(t, card_for(sign));
	*a = value_item(t->boolean, a->at);
}

static bool comparable(const item *a, const item *b)
{
	const type *x = a->type, *y = b->type;
	if (!x || !y || a->kind == ITEM_TEXT || b->kind == ITEM_TEXT) return false;
	if (x->form == FORM_POINTER && y->form == FORM_POINTER) return true;
	return x->form == y->form && dd_countable(x) && (x->form != FORM_LIST || x->host == y->host);
}

/* False comes before True. So x = y is not (x xor y), x < y is not x and y, and x > y is x and not y. */
static void compare_truths(translator *t, item *a, word_kind sign, item *b)
{
	const bool equal = sign == SIGN_EQUAL || sign == SIGN_NOT_EQUAL, less = sign == SIGN_LESS || sign == SIGN_LESS_EQUAL;
	if (a->kind == ITEM_NUMBER) {
		settle(t, b);
		dd_put_truth(t, a->number);
		dd_put(t, CARD_SWAP);
	} else settle(t, b);
	if (less) dd_put(t, CARD_SWAP);
	if (!equal) dd_put(t, CARD_NOT);
	dd_put(t, equal ? CARD_XOR : sign == SIGN_LESS || sign == SIGN_GREATER ? CARD_AND : CARD_OR);
	*a = value_item(t->boolean, a->at);
	if (sign == SIGN_EQUAL) turn(a);
}

/* The first is on the stack, or known, and the second may still be anywhere. */
static void compare(translator *t, item *a, const word *sign, item *b)
{
	const word_kind kind = sign->kind;
	if (t->failed) return;
	if (is_string(a) && a->kind == ITEM_PLACE) as_string(t, b);
	if (is_string(a) && is_string(b)) { compare_strings(t, a, kind, b); return; }
	as_character(t, a);
	as_character(t, b);
	if (!comparable(a, b)) { complain_types(t, sign->at, "%s can't be compared with %s.", a->kind == ITEM_TEXT ? t->string : a->type, b->kind == ITEM_TEXT ? t->string : b->type); return; }
	if (a->type->form == FORM_POINTER && kind != SIGN_EQUAL && kind != SIGN_NOT_EQUAL) { dd_complain(t, sign->at, "Of two pointers can only be asked whether they are the same."); return; }
	if (a->kind == ITEM_NUMBER && b->kind == ITEM_NUMBER) {
		const int64_t x = a->number, y = b->number;
		const bool is = kind == SIGN_EQUAL ? x == y : kind == SIGN_NOT_EQUAL ? x != y : kind == SIGN_LESS ? x < y : kind == SIGN_LESS_EQUAL ? x <= y : kind == SIGN_GREATER ? x > y : x >= y;
		*a = number_item(t, is, t->boolean);
		return;
	}
	if (is_truth(a) && (a->kind == ITEM_NUMBER || b->kind == ITEM_NUMBER) && (kind == SIGN_EQUAL || kind == SIGN_NOT_EQUAL)) {
		/* x = True is x, and x = False is not x. */
		const bool same = (a->kind == ITEM_NUMBER ? a->number : b->number) == (kind == SIGN_EQUAL);
		if (a->kind == ITEM_NUMBER) *a = *b;
		dd_load(t, a);
		if (!same) turn(a);
		return;
	}
	if (is_truth(a)) { compare_truths(t, a, kind, b); return; }
	load_number(t, b);
	dd_put(t, card_for(kind));
	*a = value_item(t->boolean, a->at);
}

/* x in ['a'..'z', '_']: what is in the brackets has to be known. */
static void is_in(translator *t, item *a)
{
	as_character(t, a);
	if (!t->failed && !dd_countable(a->type)) { complain_types(t, a->at, "IN is for something that can be counted, and not for %s.", a->type, NULL); return; }
	load_number(t, a);
	const int slot = t->height - 1;
	bool more = false;
	dd_expect(t, SIGN_OPEN_INDEX, " after IN");
	if (t->word.kind == SIGN_CLOSE_INDEX) dd_put_truth(t, false);
	while (!t->failed && t->word.kind != SIGN_CLOSE_INDEX) {
		const item low = dd_constant(t), high = dd_take(t, SIGN_TO) ? dd_constant(t) : low;
		const int64_t from = dd_number_of(t, &low, a->type->host), to = dd_number_of(t, &high, a->type->host);
		dd_put_number(t, CARD_LOAD_VALUE, slot);
		dd_put_range(t, CARD_IN_INTEGER, from, to);
		if (more) dd_put(t, CARD_OR);
		more = true;
		if (!dd_take(t, SIGN_COMMA)) break;
	}
	dd_expect(t, SIGN_CLOSE_INDEX, " after what it can be");
	dd_put(t, CARD_SWAP);
	dd_put(t, CARD_POP_STACK);
	*a = value_item(t->boolean, a->at);
}

/* ---- what has to be of a type ---- */

/* Whether something can be given to a variable of this type */
static bool gives(const item *i, const type *wanted)
{
	const type *is = i->type;
	if (!is || i->kind == ITEM_TEXT) return false;
	if (is == wanted) return true;
	if (wanted->form == FORM_POINTER || wanted->form == FORM_ROUTINE) return is->form == FORM_POINTER && (!is->name || !wanted->name || !is->to || !wanted->to || is->to == wanted->to);
	return dd_countable(wanted) && is->form == wanted->form && (is->form != FORM_LIST || is->host == wanted->host);
}

int64_t dd_number_of(translator *t, const item *i, const type *wanted)
{
	item c = *i;
	as_character(t, &c);
	if (t->failed) return 0;
	if (c.kind != ITEM_NUMBER || !gives(&c, wanted)) { complain_types(t, i->at, "There has to be %s here, and not %s.", wanted, i->kind == ITEM_TEXT ? t->string : i->type); return 0; }
	if (c.number < wanted->low || c.number > wanted->high) dd_complain(t, i->at, "%" PRId64 " is too much here. It can be from %" PRId64 " to %" PRId64 ".", c.number, wanted->low, wanted->high);
	return c.number;
}

/* Brings a value onto the stack that a variable of this type can have. */
static void load_as(translator *t, item *i, const type *wanted)
{
	if (t->failed) return;
	as_character(t, i);
	if (i->kind == ITEM_ROUTINE && wanted->form == FORM_ROUTINE) {
		dd_put_number(t, CARD_SUBPROGRAM_ADDRESS, i->routine->which);
		*i = value_item(t->pointer, i->at);
		return;
	}
	if (!gives(i, wanted)) { complain_types(t, i->at, "There has to be %s here, and not %s.", wanted, i->kind == ITEM_TEXT ? t->string : i->type); return; }
	if (i->kind == ITEM_NUMBER && dd_countable(wanted)) dd_number_of(t, i, wanted);
	if (is_truth(i)) settle(t, i);
	else dd_load(t, i);
	if (t->range_checks && dd_countable(wanted) && !is_truth(i) && (i->low < wanted->low || i->high > wanted->high)) dd_put_range(t, CARD_CHECK_RANGE, wanted->low, wanted->high);
}

/* ---- places ---- */

static item place_item(const type *is, base base, int64_t offset, demandada_place at)
{
	return (item){ .kind = ITEM_PLACE, .type = is, .base = base, .offset = offset, .when_true = -1, .when_false = -1, .at = at };
}

static item variable_item(const object *o, demandada_place at)
{
	item i = place_item(o->type, o->by_reference ? AT_KEPT : o->global ? AT_DATA : AT_FRAME, o->by_reference ? 0 : o->offset, at);
	i.number = o->by_reference ? o->offset : 0;
	return i;
}

/* [i, j] */
static void select_index(translator *t, item *place)
{
	do {
		const type *array = place->type;
		if (array->form != FORM_ARRAY && array->form != FORM_STRING) { complain_types(t, t->last.at, "What is before the \"[\" has to be an array or a string, and not %s.", array, NULL); return; }
		const bool is_array = array->form == FORM_ARRAY;
		const type *host = is_array ? array->index->host : t->integer, *element = is_array ? array->element : t->character;
		const int64_t low = is_array ? array->index->low : 0, high = is_array ? array->index->high : array->size - 1;
		const item before = *place;
		const mark without = marked(t);
		dd_load_address(t, place);
		item index = expression(t);
		as_character(t, &index);
		if (t->failed) return;
		if (!gives(&index, host) || !dd_countable(index.type)) { complain_types(t, index.at, "This is counted with %s, and not with %s.", host, index.type); return; }
		if (index.kind == ITEM_NUMBER) {
			if (index.number < low || index.number > high) { dd_complain(t, index.at, "%" PRId64 " is not in this array. It goes from %" PRId64 " to %" PRId64 ".", index.number, low, high); return; }
			take_back(t, without);
			*place = before;
			place->offset += (index.number - low) * element->size;
		} else {
			load_number(t, &index);
			if (t->range_checks && (index.low < low || index.high > high)) dd_put_range(t, CARD_CHECK_RANGE, low, high);
			dd_put_range(t, CARD_INDEX, low, element->size);
		}
		place->type = element;
	} while (dd_take(t, SIGN_COMMA));
	dd_expect(t, SIGN_CLOSE_INDEX, " after what the array is counted with");
}

/* What comes after the name of a variable: [i], .field, and ^ for what it leads to */
static item selected(translator *t, item place)
{
	while (!t->failed && place.kind == ITEM_PLACE) {
		if (dd_take(t, SIGN_OPEN_INDEX)) select_index(t, &place);
		else if (t->word.kind == SIGN_POINT) {
			dd_next(t);
			const object *field = place.type->form == FORM_RECORD && t->word.kind == WORD_NAME ? dd_field(place.type, t->word.name) : NULL;
			if (place.type->form != FORM_RECORD) complain_types(t, t->last.at, "What is before the \".\" has to be a record, and not %s.", place.type, NULL);
			else if (!field) dd_complain(t, t->word.at, "There is no such field in this record.");
			else { place.offset += field->offset; place.type = field->type; dd_next(t); }
		} else if (dd_take(t, SIGN_POINTS_TO)) {
			if (place.type->form != FORM_POINTER) { complain_types(t, t->last.at, "What is before the \"^\" has to be a pointer, and not %s.", place.type, NULL); break; }
			const type *to = place.type->to ? place.type->to : t->anything;       /* Of a pointer without a type only the place is known. */
			dd_load_address(t, &place);
			dd_put(t, CARD_LOAD_POINTER);
			place = place_item(to, AT_ADDRESS, 0, place.at);
		} else break;
	}
	return place;
}

/* Mem[segment:offset], and the same for words and long ones */
static item absolute_place(translator *t, const type *is)
{
	const demandada_place at = t->last.at;
	dd_expect(t, SIGN_OPEN_INDEX, " before the segment");
	item segment = expression(t);
	if (segment.kind == ITEM_NUMBER && is_number(&segment)) dd_put_number(t, CARD_LOAD_LITERAL, pc_address((unsigned)segment.number, 0));
	else {
		load_as(t, &segment, t->longint);
		dd_put_number(t, CARD_LOAD_LITERAL, 16);
		dd_put(t, CARD_SHIFT_LEFT);
	}
	dd_expect(t, SIGN_COLON, " between the segment and the offset");
	item offset = expression(t);
	load_as(t, &offset, t->longint);
	dd_put_range(t, CARD_INDEX, 0, 1);
	dd_expect(t, SIGN_CLOSE_INDEX, " after the offset");
	return place_item(is, AT_ADDRESS, 0, at);
}

/* A name that stands for a place, and what comes after it. In a WITH it can be a field. */
static item designator(translator *t, object *o, int at_level)
{
	const demandada_place at = t->last.at;
	if (o->kind == IS_FIELD) {
		item record = t->levels[at_level].record;
		record.at = at;
		record.offset += o->offset;
		record.type = o->type;
		return selected(t, record);
	}
	return selected(t, variable_item(o, at));
}

/* A variable, for whoever wants to change it or know where it is */
static item read_place(translator *t, const char *what)
{
	char room[64];
	int at_level = 0;
	object *o = t->word.kind == WORD_NAME ? dd_find(t, t->word.name, &at_level) : NULL;
	if (o && o->kind == IS_BUILT_IN && (o->number == BUILT_IN_mem || o->number == BUILT_IN_memw || o->number == BUILT_IN_meml)) {
		dd_next(t);
		return selected(t, absolute_place(t, o->number == BUILT_IN_mem ? t->byte : o->number == BUILT_IN_memw ? t->word_type : t->longint));
	}
	if (!o || (o->kind != IS_VARIABLE && o->kind != IS_FIELD)) {
		if (t->word.kind == WORD_NAME && !o) dd_complain(t, t->word.at, "There is no %.60s.", t->word.name);
		else dd_complain(t, t->word.at, "%s needs a variable, and not %s.", what, dd_shown(&t->word, room));
		return no_item(t);
	}
	dd_next(t);
	return designator(t, o, at_level);
}

/* ---- subprograms ---- */

void dd_call_system(translator *t, const char *name)
{
	const object *o = dd_find_in(t->system, dd_name(t, name, strlen(name)));
	if (!o || o->kind != IS_ROUTINE) { dd_complain(t, t->at, "The unit SYSTEM has no %s, and the translator needs it.", name); return; }
	dd_put_number(t, CARD_CALL, o->which);
	t->height += o->type != NULL && t->reached;
}

/* A subprogram as a place: where it begins */
static item address_of(translator *t, const demandada_place at)
{
	int at_level = 0;
	object *o = t->word.kind == WORD_NAME ? dd_find(t, t->word.name, &at_level) : NULL;
	if (o && o->kind == IS_ROUTINE) {
		dd_next(t);
		dd_put_number(t, CARD_SUBPROGRAM_ADDRESS, o->which);
		return value_item(t->pointer, at);
	}
	item place = read_place(t, "\"@\"");
	if (t->failed) return no_item(t);
	/* A subprogram that is in a variable is meant itself, and not the variable. Whoever wants that says it twice, in Turbo Pascal. */
	if (place.type->form == FORM_ROUTINE) { place.type = t->pointer; return place; }
	dd_load_address(t, &place);
	return value_item(t->pointer, at);
}

/* What a parameter with VAR gets: where a variable is. It has to be of the same type, but for what takes anything, or any pointer. */
static void give_place(translator *t, const object *parameter)
{
	const type *wanted = parameter->type;
	const demandada_place at = t->word.at;
	item place;
	if (!wanted || wanted->form == FORM_ANYTHING || wanted == t->pointer) {
		place = dd_take(t, SIGN_ADDRESS) ? address_of(t, at) : read_place(t, "A parameter with VAR");
	} else place = read_place(t, "A parameter with VAR");
	if (t->failed) return;
	const type *is = place.type;
	const bool good = place.kind == ITEM_PLACE && (wanted->form == FORM_ANYTHING || is == wanted || (wanted == t->pointer && (is->form == FORM_POINTER || is->form == FORM_ROUTINE))
	                                               || (dd_countable(is) && is->form == wanted->form && is->host == wanted->host && is->size == wanted->size && is->low == wanted->low));
	if (!good) { complain_types(t, at, "There has to be a variable of the type %s here, and not %s.", wanted, is); return; }
	dd_load_address(t, &place);
	dd_put(t, CARD_PUSH_LONG);
}

/* What any other parameter gets: a value, or for what is larger than four bytes where it is */
static void give_value(translator *t, const object *parameter, bool any)
{
	const type *wanted = parameter->type;
	item i = expression(t);
	if (t->failed) return;
	if (wanted->form == FORM_STRING) as_string(t, &i);
	if (wanted->form == FORM_STRING || (i.type && is_large(wanted))) {
		if (wanted->form == FORM_STRING ? !is_string(&i) : i.kind != ITEM_PLACE || i.type != wanted) { complain_types(t, i.at, "There has to be %s here, and not %s.", wanted, i.type); return; }
		dd_load_address(t, &i);
		if (wanted->size == 1 || wanted->size == 2 || wanted->size == 4) {
			dd_put(t, wanted->size == 1 ? CARD_LOAD_BYTE : wanted->size == 2 ? CARD_LOAD_WORD : CARD_LOAD_LONG);
			dd_put(t, wanted->size == 4 ? CARD_PUSH_LONG : CARD_PUSH_WORD);
		} else dd_put(t, CARD_PUSH_LONG);
		return;
	}
	as_character(t, &i);
	if (any && dd_countable(i.type)) load_number(t, &i);                     /* FillChar takes whatever can be counted */
	else {
		load_as(t, &i, wanted);
		if (wanted->form == FORM_TRUTH) dd_put(t, CARD_TRUTH_NUMBER);
	}
	dd_put(t, wanted->size == 4 ? CARD_PUSH_LONG : CARD_PUSH_WORD);
}

/* (a, b): what a subprogram is given, from the first to the last */
static void give_all(translator *t, const object *parameters, bool any)
{
	char room[64];
	if (!parameters) return;
	if (t->word.kind != SIGN_OPEN) { dd_complain(t, t->word.at, "This subprogram is given something, in brackets. The first is %.60s.", parameters->name); return; }
	dd_next(t);
	for (const object *p = parameters; p && !t->failed; p = p->next) {
		if (p->by_reference && !p->constant) give_place(t, p);
		else give_value(t, p, any);
		if (p->next && !t->failed && !dd_take(t, SIGN_COMMA)) { dd_complain(t, t->word.at, "There is more to be given to this subprogram: %.60s. But here is %s.", p->next->name, dd_shown(&t->word, room)); return; }
	}
	if (t->word.kind == SIGN_COMMA) dd_complain(t, t->word.at, "This subprogram isn't given so much.");
	dd_expect(t, SIGN_CLOSE, " after what the subprogram is given");
}

/* Of a function the result is on the stack then. */
static item call_routine(translator *t, object *o)
{
	const demandada_place at = t->last.at;
	if (o->answers_interrupts) { dd_complain(t, at, "%.60s answers to an interrupt, and can't be called.", o->name); return no_item(t); }
	const int room = o->gives_string ? dd_room_in_frame(t, o->type->size) : 0;
	if (o->gives_string) { dd_put_number(t, CARD_LOCAL_ADDRESS, room); dd_put(t, CARD_PUSH_LONG); }
	give_all(t, o->parameters, dd_find_in(t->system, o->name) == o);
	dd_put_number(t, CARD_CALL, o->which);
	if (o->gives_string) return place_item(o->type, AT_FRAME, room, at);
	t->height += o->type != NULL && t->reached;
	return o->type ? value_item(o->type, at) : no_item(t);
}

/* A subprogram that is in a variable. The machine only calls those that give nothing back. */
static void call_variable(translator *t, item *place)
{
	const type *is = place->type;
	if (is->result) { dd_complain(t, place->at, "A function in a variable is not in Demandada yet."); return; }
	give_all(t, is->parameters, false);
	dd_load_address(t, place);
	dd_put(t, CARD_LOAD_POINTER);
	dd_put(t, CARD_CALL_ADDRESS);
}

/* ---- what is built in ---- */

static item in_brackets(translator *t)
{
	dd_expect(t, SIGN_OPEN, " before what this is about");
	item i = expression(t);
	dd_expect(t, SIGN_CLOSE, " after what this is about");
	return i;
}

static item number_in_brackets(translator *t)
{
	item i = in_brackets(t);
	if (!t->failed && (!is_number(&i) || i.kind == ITEM_TEXT)) complain_types(t, i.at, "There has to be a number here, and not %s.", i.kind == ITEM_TEXT ? t->string : i.type, NULL);
	return i;
}

/* Its type, whether it is the name of one or that of a variable. Nothing of it is punched. */
static const type *type_in_brackets(translator *t)
{
	dd_expect(t, SIGN_OPEN, " before what this is about");
	const object *o = t->word.kind == WORD_NAME ? dd_find(t, t->word.name, NULL) : NULL;
	const type *is;
	if (t->word.kind == WORD_string || (o && o->kind == IS_TYPE)) is = dd_type(t);
	else {
		const mark before = marked(t);
		const item place = read_place(t, "This");
		take_back(t, before);
		is = place.type;
	}
	dd_expect(t, SIGN_CLOSE, " after what this is about");
	return is;
}

/* One of the halves of a word: the lower one by these bits, and the upper one shifted down before */
static item half(translator *t, bool upper)
{
	item i = number_in_brackets(t);
	if (t->failed) return i;
	if (i.kind == ITEM_NUMBER) return number_item(t, (i.number >> (upper ? 8 : 0)) & 255, NULL);
	dd_load(t, &i);
	dd_put_range(t, CARD_WRAP, 0, UINT16_MAX);
	if (upper) {
		dd_put_number(t, CARD_LOAD_LITERAL, 8);
		dd_put(t, CARD_SHIFT_RIGHT);
	} else dd_put_range(t, CARD_WRAP, 0, 255);
	i.type = t->byte;
	i.low = 0;
	i.high = 255;
	return i;
}

static item from_port(translator *t, bool whole)
{
	dd_expect(t, SIGN_OPEN_INDEX, " before the number of the port");
	item port = expression(t);
	load_as(t, &port, t->word_type);
	dd_expect(t, SIGN_CLOSE_INDEX, " after the number of the port");
	dd_put_number(t, CARD_STORE_REGISTER, PC_DX);
	dd_instruct(t, whole ? "in ax, dx" : "in al, dx");
	dd_put_number(t, CARD_LOAD_REGISTER, PC_AX);
	if (!whole) dd_put_range(t, CARD_WRAP, 0, 255);
	return value_item(whole ? t->word_type : t->byte, port.at);
}

/* The next one, or the one before */
static item neighbour(translator *t, bool next)
{
	item i = in_brackets(t);
	as_character(t, &i);
	if (t->failed) return i;
	if (!dd_countable(i.type)) { complain_types(t, i.at, "This is for what can be counted, and not for %s.", i.type, NULL); return i; }
	const type *is = i.type;
	if (i.kind == ITEM_NUMBER) return number_item(t, i.number + (next ? 1 : -1), is_number(&i) ? NULL : is);
	load_number(t, &i);
	dd_put(t, next ? CARD_INCREMENT : CARD_DECREMENT);
	i.type = is;
	if (is_number(&i)) fit(t, &i, common(t, &i, &i), i.low + (next ? 1 : -1), i.high + (next ? 1 : -1));
	else if (is_truth(&i)) { dd_put_number(t, CARD_LOAD_LITERAL, 0); dd_put(t, CARD_NOT_EQUALS_INTEGER); i = value_item(is, i.at); }
	return i;
}

static item segment_or_offset(translator *t, bool segment)
{
	const demandada_place at = t->word.at;
	dd_expect(t, SIGN_OPEN, " before what this is about");
	item i = address_of(t, at);
	if (!t->failed && i.kind == ITEM_PLACE) dd_load_address(t, &i);
	dd_expect(t, SIGN_CLOSE, " after what this is about");
	if (segment) {
		dd_put_number(t, CARD_LOAD_LITERAL, 16);
		dd_put(t, CARD_SHIFT_RIGHT);
	} else dd_put_range(t, CARD_WRAP, 0, UINT16_MAX);
	return value_item(t->word_type, at);
}

/* A function that is built in. Its name has been read. */
static item function(translator *t, built_in which)
{
	const demandada_place at = t->last.at;
	item i;
	switch (which) {
	case BUILT_IN_abs:
		i = number_in_brackets(t);
		if (i.kind == ITEM_NUMBER) return number_item(t, i.number < 0 ? -i.number : i.number, NULL);
		dd_load(t, &i);
		dd_put(t, CARD_ABS_INTEGER);
		if (!t->failed) fit(t, &i, common(t, &i, &i), 0, largest(-i.low, i.high));
		return i;
	case BUILT_IN_addr: dd_expect(t, SIGN_OPEN, " before what this is about"); i = address_of(t, at); dd_expect(t, SIGN_CLOSE, " after what this is about"); return i;
	case BUILT_IN_chr:
		i = number_in_brackets(t);
		if (i.kind == ITEM_NUMBER) return number_item(t, i.number & 255, t->character);
		dd_load(t, &i);
		if (i.low < 0 || i.high > 255) dd_put_range(t, CARD_WRAP, 0, 255);
		return value_item(t->character, at);
	case BUILT_IN_cseg: return number_item(t, PC_CODE, NULL);
	case BUILT_IN_dseg: return number_item(t, PC_DATA, NULL);
	case BUILT_IN_sseg: return number_item(t, PC_STACK, NULL);
	case BUILT_IN_sptr: dd_put_number(t, CARD_LOAD_REGISTER, PC_SP); return value_item(t->word_type, at);
	case BUILT_IN_hi: return half(t, true);
	case BUILT_IN_lo: return half(t, false);
	case BUILT_IN_high: case BUILT_IN_low: {
		const type *is = type_in_brackets(t);
		if (t->failed) return no_item(t);
		if (is->form == FORM_ARRAY) is = is->index;
		if (is->form == FORM_STRING) return number_item(t, which == BUILT_IN_high ? is->size - 1 : 0, NULL);
		if (!dd_countable(is)) { complain_types(t, at, "This is for what can be counted, and not for %s.", is, NULL); return no_item(t); }
		return number_item(t, which == BUILT_IN_high ? is->high : is->low, is->form == FORM_INTEGER ? NULL : is->host);
	}
	case BUILT_IN_length:
		i = in_brackets(t);
		if (t->failed) return i;
		if (!is_string(&i)) { complain_types(t, i.at, "Only a string has a length, and not %s.", i.type, NULL); return i; }
		if (i.kind == ITEM_TEXT) return number_item(t, i.length, NULL);
		i.type = t->byte;
		return i;
	case BUILT_IN_mem: case BUILT_IN_memw: case BUILT_IN_meml:
		return selected(t, absolute_place(t, which == BUILT_IN_mem ? t->byte : which == BUILT_IN_memw ? t->word_type : t->longint));
	case BUILT_IN_port: case BUILT_IN_portw: return from_port(t, which == BUILT_IN_portw);
	case BUILT_IN_odd:
		i = number_in_brackets(t);
		if (i.kind == ITEM_NUMBER) return number_item(t, i.number & 1, t->boolean);
		dd_load(t, &i);
		dd_put_number(t, CARD_LOAD_LITERAL, 1);
		dd_put(t, CARD_AND_BITS);
		dd_put_number(t, CARD_LOAD_LITERAL, 0);
		dd_put(t, CARD_NOT_EQUALS_INTEGER);
		return value_item(t->boolean, at);
	case BUILT_IN_ord:
		i = in_brackets(t);
		as_character(t, &i);
		if (t->failed) return i;
		if (!dd_countable(i.type)) { complain_types(t, i.at, "This is for what can be counted, and not for %s.", i.type, NULL); return i; }
		if (i.kind == ITEM_NUMBER) return number_item(t, i.number, NULL);
		load_number(t, &i);
		if (!is_number(&i)) i.type = t->byte;
		return i;
	case BUILT_IN_pred: return neighbour(t, false);
	case BUILT_IN_succ: return neighbour(t, true);
	case BUILT_IN_ofs: return segment_or_offset(t, false);
	case BUILT_IN_seg: return segment_or_offset(t, true);
	case BUILT_IN_ptr:
		dd_expect(t, SIGN_OPEN, " before the segment");
		i = expression(t);
		load_as(t, &i, t->longint);
		dd_put_number(t, CARD_LOAD_LITERAL, 16);
		dd_put(t, CARD_SHIFT_LEFT);
		dd_expect(t, SIGN_COMMA, " between the segment and the offset");
		i = expression(t);
		load_as(t, &i, t->longint);
		dd_put_range(t, CARD_INDEX, 0, 1);
		dd_expect(t, SIGN_CLOSE, " after the offset");
		return value_item(t->pointer, at);
	case BUILT_IN_round: case BUILT_IN_trunc:                          /* There are no numbers with a point, so there is nothing to leave out. */
		i = number_in_brackets(t);
		if (i.kind == ITEM_NUMBER) return i;
		dd_load(t, &i);
		i.type = t->longint;
		return i;
	case BUILT_IN_sizeof: { const type *is = type_in_brackets(t); return t->failed ? no_item(t) : number_item(t, is->size, NULL); }
	case BUILT_IN_swap:
		i = number_in_brackets(t);
		if (t->failed) return i;
		dd_load(t, &i);
		dd_put_number(t, CARD_STORE_REGISTER, PC_AX);
		dd_instruct(t, "xchg al, ah");
		dd_put_number(t, CARD_LOAD_REGISTER, PC_AX);
		return value_item(t->word_type, at);
	default: dd_complain(t, at, "This gives no value."); return no_item(t);
	}
}

/* ---- values ---- */

/* Byte (x): what is in the brackets, as something of another type */
static item converted(translator *t, const type *is)
{
	item i = in_brackets(t);
	as_character(t, &i);
	if (!has_value(t, &i)) return i;
	if (!i.type) { dd_complain(t, i.at, "There has to be a single value here, and not a text."); return i; }
	const bool from = dd_countable(i.type), to = dd_countable(is), pointers = is->form == FORM_POINTER || i.type->form == FORM_POINTER;
	if ((!from && i.type->form != FORM_POINTER) || (!to && is->form != FORM_POINTER) || (pointers && (is_truth(&i) || is->form == FORM_TRUTH))) {
		complain_types(t, i.at, "%s can't be made of %s.", is, i.type);
		return i;
	}
	if (i.kind == ITEM_NUMBER) {
		const int64_t many = INT64_C(1) << 8 * is->size;
		int64_t n = i.number & (many - 1);
		if (is->form == FORM_INTEGER && is->low < 0 && n >= many / 2) n -= many;
		if (is->form == FORM_TRUTH) n = n != 0;
		if (to) return number_item(t, n, is->form == FORM_INTEGER ? NULL : is);
	}
	load_number(t, &i);
	if (is->form == FORM_TRUTH) {
		dd_put_number(t, CARD_LOAD_LITERAL, 0);
		dd_put(t, CARD_NOT_EQUALS_INTEGER);
		return value_item(is, i.at);
	}
	const item whole = value_item(is, i.at);
	if (i.low < whole.low || i.high > whole.high) dd_put_range(t, CARD_WRAP, whole.low, whole.high);
	return whole;
}

static item name(translator *t)
{
	int at_level = 0;
	object *o = dd_find(t, t->word.name, &at_level);
	if (!o) { dd_complain(t, t->word.at, "There is no %.60s.", t->word.name); return no_item(t); }
	dd_next(t);
	switch (o->kind) {
	case IS_CONSTANT: {
		item i = number_item(t, o->number, o->type);
		if (o->text) { i.kind = ITEM_TEXT; i.text = o->text; i.length = o->length; }
		return i;
	}
	case IS_VARIABLE: case IS_FIELD: return designator(t, o, at_level);
	case IS_ROUTINE:
		if (!o->type) return (item){ .kind = ITEM_ROUTINE, .routine = o, .at = t->last.at, .when_true = -1, .when_false = -1 };
		return call_routine(t, o);
	case IS_BUILT_IN: return function(t, (built_in)o->number);
	case IS_TYPE: return converted(t, o->type);
	case IS_UNIT: {
		dd_expect(t, SIGN_POINT, " after the name of a unit");
		object *in = t->word.kind == WORD_NAME ? dd_find_in(o->scope, t->word.name) : NULL;
		if (!in) { dd_complain(t, t->word.at, "There is no such name in the unit %.60s.", o->name); return no_item(t); }
		dd_next(t);
		if (in->kind == IS_VARIABLE) return selected(t, variable_item(in, t->last.at));
		if (in->kind == IS_ROUTINE && in->type) return call_routine(t, in);
		if (in->kind == IS_CONSTANT) { item i = number_item(t, in->number, in->type); if (in->text) { i.kind = ITEM_TEXT; i.text = in->text; i.length = in->length; } return i; }
		break;
	}
	case IS_LATER: break;
	}
	dd_complain(t, t->last.at, "%.60s is no value.", o->name);
	return no_item(t);
}

static item factor(translator *t)
{
	char room[64];
	const demandada_place at = t->word.at;
	item i;
	if (t->failed) return no_item(t);
	if (++t->deep > DEEPEST) { dd_complain(t, at, "Too much is in one another here."); return no_item(t); }
	t->at = at;
	if (dd_take(t, WORD_NUMBER)) i = number_item(t, t->last.number, NULL);
	else if (dd_take(t, WORD_TEXT)) { i = number_item(t, 0, NULL); i.kind = ITEM_TEXT; i.text = t->last.text; i.length = t->last.length; }
	else if (t->word.kind == WORD_NAME) i = name(t);
	else if (dd_take(t, SIGN_OPEN)) { i = expression(t); dd_expect(t, SIGN_CLOSE, " for the bracket before"); }
	else if (dd_take(t, SIGN_MINUS)) { i = factor(t); negate(t, &i, at); }      /* 2 * -x */
	else if (dd_take(t, WORD_not)) {
		i = factor(t);
		if (is_truth(&i)) {
			if (i.kind == ITEM_NUMBER) i = number_item(t, !i.number, t->boolean);
			else { dd_load(t, &i); turn(&i); }
		} else if (is_number(&i)) {
			const type *is = common(t, &i, &i);
			if (i.kind == ITEM_NUMBER) i = number_item(t, is->low < 0 ? ~i.number : is->high - i.number, NULL);
			else {
				dd_load(t, &i);
				dd_put_number(t, CARD_LOAD_LITERAL, is->low < 0 ? -1 : is->high);
				dd_put(t, CARD_XOR_BITS);
				fit(t, &i, is, is->low, is->high);
			}
		} else if (!t->failed) complain_types(t, i.at, "NOT is for a condition or a number, and not for %s.", i.type, NULL);
	} else if (dd_take(t, SIGN_ADDRESS)) i = address_of(t, at);
	else if (dd_take(t, WORD_nil)) { i = number_item(t, 0, t->pointer); dd_load(t, &i); }
	else { dd_complain(t, at, "There has to be a value here, and not %s.", dd_shown(&t->word, room)); i = no_item(t); }
	if (i.kind != ITEM_NONE) i.at = at;
	t->deep--;
	return i;
}

/* a and b, a or b: if the first says it all, nobody asks the second. */
static void short_circuit(translator *t, item *a, const word *sign, item (*operand)(translator *))
{
	const bool stops = sign->kind == WORD_or;                            /* what the first has to be for that */
	const int out = dd_label(t, stops ? "yes" : "no");
	jump(t, a, stops, out);
	item b = operand(t);
	if (t->failed) return;
	if (!is_truth(&b)) { complain_types(t, b.at, "There has to be a condition on both sides, and not %s.", b.kind == ITEM_TEXT ? t->string : b.type, NULL); return; }
	dd_load(t, &b);
	if (stops) b.when_true = dd_both(t, out, b.when_true);
	else b.when_false = dd_both(t, out, b.when_false);
	b.at = a->at;
	*a = b;
}

/* a sign b, for everything but what is between two conditions */
static void operate(translator *t, item *a, const word *sign, item (*operand)(translator *), bool compares)
{
	const item first = *a;
	const mark before = marked(t);
	const demandada_place at = sign->at;
	if (compares && is_string(a) && !(a->kind == ITEM_TEXT && a->length == 1)) {
		dd_load_address(t, a);
		dd_put(t, CARD_PUSH_LONG);
		a->type = t->string;
		a->kind = ITEM_PLACE;
	} else {
		as_character(t, a);
		if (is_truth(a)) { if (a->kind != ITEM_NUMBER) settle(t, a); }
		else if (compares) load_number(t, a);
		else dd_load(t, a);
	}
	item b = operand(t);
	t->at = at;
	if (t->failed) return;
	if (first.kind == ITEM_NUMBER || first.kind == ITEM_TEXT) {
		item second = b;
		as_character(t, &second);
		item one = first;
		as_character(t, &one);
		if (one.kind == ITEM_NUMBER && second.kind == ITEM_NUMBER) { take_back(t, before); *a = one; b = second; }
		else if (one.kind == ITEM_NUMBER && is_string(&b)) {               /* 'x' = s: the letter is a text after all */
			if (b.kind == ITEM_PLACE && b.base == AT_ADDRESS) { dd_complain(t, at, "The string has to be on the left of this, and the letter on the right."); return; }
			take_back(t, before);
			*a = first;
			dd_load_address(t, a);
			dd_put(t, CARD_PUSH_LONG);
		}
	}
	if (compares) compare(t, a, sign, &b);
	else combine(t, a, sign, &b);
}

static item term(translator *t)
{
	item a = factor(t);
	for (;;) {
		const word sign = t->word;
		switch (sign.kind) {
		case SIGN_TIMES: case WORD_div: case WORD_mod: case WORD_shl: case WORD_shr: dd_next(t); operate(t, &a, &sign, factor, false); break;
		case WORD_and:
			dd_next(t);
			if (is_truth(&a)) short_circuit(t, &a, &sign, factor);
			else operate(t, &a, &sign, factor, false);
			break;
		case SIGN_OVER:
			if (t->in_inline) return a;
			dd_complain(t, sign.at, "\"/\" gives a number with a point, and there are none in Demandada. DIV leaves out what would be behind it.");
			return a;
		default: return a;
		}
		if (t->failed) return a;
	}
}

/* a + b, for two strings: both get into a string that the frame has room for, one after the other. If both are known, so is the result. */
static void join(translator *t, item *a)
{
	if (a->kind == ITEM_NUMBER) as_string(t, a);
	const item first = *a;
	const mark before = marked(t);
	const demandada_place at = t->last.at;
	item whole = { .kind = ITEM_PLACE, .type = t->string, .base = AT_FRAME, .when_true = -1, .when_false = -1, .at = a->at, .text = "joined" };
	if (a->kind == ITEM_PLACE && a->text) whole = *a;                      /* It is such a string already, and gets longer. */
	else {
		whole.offset = dd_room_in_frame(t, t->string->size);
		if (a->kind == ITEM_PLACE) dd_load_address(t, a);              /* before the other address, if it is on the stack */
		else { as_string(t, a); dd_load_address(t, a); }
		dd_put_number(t, CARD_LOCAL_ADDRESS, whole.offset);
		dd_put(t, CARD_PUSH_LONG);
		dd_put(t, CARD_PUSH_LONG);
		dd_put_number(t, CARD_LOAD_LITERAL, t->string->size - 1);
		dd_put(t, CARD_PUSH_WORD);
		dd_call_system(t, "copytext");
	}
	item b = term(t);
	as_string(t, &b);
	if (t->failed) return;
	if (!is_string(&b)) { complain_types(t, at, "A string can only be joined with another one, and not with %s.", b.type, NULL); return; }
	if (first.kind == ITEM_TEXT && b.kind == ITEM_TEXT) {
		char *text = dd_keep(t, (size_t)(first.length + b.length) + 1);
		memcpy(text, first.text, (size_t)first.length);
		memcpy(text + first.length, b.text, (size_t)b.length);
		take_back(t, before);
		*a = first;
		a->text = text;
		a->length = first.length + b.length;
		return;
	}
	dd_load_address(t, &b);
	dd_put_number(t, CARD_LOCAL_ADDRESS, whole.offset);
	dd_put(t, CARD_PUSH_LONG);
	dd_put(t, CARD_PUSH_LONG);
	dd_call_system(t, "jointext");
	*a = whole;
}

static item simple(translator *t)
{
	const demandada_place at = t->word.at;
	const bool minus = dd_take(t, SIGN_MINUS), sign_there = minus || dd_take(t, SIGN_PLUS);
	item a = term(t);
	if (minus) negate(t, &a, at);
	else if (sign_there && !t->failed && (!is_number(&a) || a.kind == ITEM_TEXT))
		complain_types(t, at, "A sign is for a number, and not for %s.", a.kind == ITEM_TEXT ? t->string : a.type, NULL);
	for (;;) {
		const word sign = t->word;
		switch (sign.kind) {
		case SIGN_PLUS:
			if (is_string(&a) || (a.type && a.type->form == FORM_CHAR)) { dd_next(t); join(t, &a); break; }
			/* fallthrough */
		case SIGN_MINUS: dd_next(t); operate(t, &a, &sign, term, false); break;
		case WORD_or:
			dd_next(t);
			if (is_truth(&a)) short_circuit(t, &a, &sign, term);
			else operate(t, &a, &sign, term, false);
			break;
		case WORD_xor:
			dd_next(t);
			if (is_truth(&a)) {
				settle(t, &a);
				item b = term(t);
				if (!t->failed && !is_truth(&b)) { complain_types(t, b.at, "There has to be a condition on both sides, and not %s.", b.type, NULL); return a; }
				settle(t, &b);
				dd_put(t, CARD_XOR);
			} else operate(t, &a, &sign, term, false);
			break;
		default: return a;
		}
		if (t->failed) return a;
	}
}

static item expression(translator *t)
{
	item a = simple(t);
	const word sign = t->word;
	switch (sign.kind) {
	case SIGN_EQUAL: case SIGN_NOT_EQUAL: case SIGN_LESS: case SIGN_LESS_EQUAL: case SIGN_GREATER: case SIGN_GREATER_EQUAL:
		dd_next(t);
		operate(t, &a, &sign, simple, true);
		return a;
	case WORD_in: dd_next(t); is_in(t, &a); return a;
	default: return a;
	}
}

item dd_expression(translator *t) { return expression(t); }

item dd_constant(translator *t)
{
	const mark before = marked(t);
	const demandada_place at = t->word.at;
	item i = expression(t);
	if (!t->failed && i.kind != ITEM_NUMBER && i.kind != ITEM_TEXT) dd_complain(t, at, "This has to be known before the program runs.");
	take_back(t, before);
	return i;
}

/* One of something that can be counted: of a text with one letter that letter */
item dd_counted_constant(translator *t)
{
	item i = dd_constant(t);
	as_character(t, &i);
	return i;
}

/* ---- statements ---- */

static void statement(translator *t);

/* a := b. What a is has been read. */
static void assign(translator *t, item to)
{
	const type *is = to.type;
	dd_load_address(t, &to);
	if (is->form == FORM_STRING) dd_put(t, CARD_PUSH_LONG);
	item from = expression(t);
	if (t->failed) return;
	if (is->form == FORM_STRING) {
		as_string(t, &from);
		if (!is_string(&from)) { complain_types(t, from.at, "There has to be %s here, and not %s.", is, from.type); return; }
		dd_load_address(t, &from);
		dd_put(t, CARD_PUSH_LONG);
		dd_put_number(t, CARD_LOAD_LITERAL, is->size - 1);
		dd_put(t, CARD_PUSH_WORD);
		dd_call_system(t, "copytext");
	} else if (is_large(is)) {
		if (from.kind != ITEM_PLACE || from.type != is) { complain_types(t, from.at, "There has to be %s here, and not %s.", is, from.kind == ITEM_TEXT ? t->string : from.type); return; }
		dd_load_address(t, &from);
		dd_put_number(t, CARD_COPY_BLOCK, is->size);
	} else {
		load_as(t, &from, is);
		dd_put(t, store_card(is));
	}
}

static void to_port(translator *t, bool whole)
{
	dd_expect(t, SIGN_OPEN_INDEX, " before the number of the port");
	item port = expression(t);
	load_as(t, &port, t->word_type);
	dd_expect(t, SIGN_CLOSE_INDEX, " after the number of the port");
	dd_expect(t, SIGN_BECOMES, " before what goes to the port");
	item n = expression(t);
	load_as(t, &n, whole ? t->word_type : t->byte);
	dd_put_number(t, CARD_STORE_REGISTER, PC_AX);
	dd_put_number(t, CARD_STORE_REGISTER, PC_DX);
	dd_instruct(t, whole ? "out dx, ax" : "out dx, al");
}

/* Inc (x), Dec (x, n) */
static void count(translator *t, bool up)
{
	dd_expect(t, SIGN_OPEN, " before what is counted");
	item place = read_place(t, up ? "INC" : "DEC");
	if (t->failed) return;
	const type *is = place.type;
	if (!dd_countable(is) || is->form == FORM_TRUTH) { complain_types(t, place.at, "This is for what can be counted, and not for %s.", is, NULL); return; }
	dd_load_address(t, &place);
	dd_put_number(t, CARD_LOAD_VALUE, t->height - 1);
	dd_put(t, load_card(is));
	if (dd_take(t, SIGN_COMMA)) {
		item n = expression(t);
		load_as(t, &n, t->longint);
		dd_put(t, up ? CARD_ADD_INTEGER : CARD_SUBTRACT_INTEGER);
	} else dd_put(t, up ? CARD_INCREMENT : CARD_DECREMENT);
	if (t->range_checks || t->overflow_checks) dd_put_range(t, CARD_CHECK_RANGE, t->range_checks ? is->low : is->host->low, t->range_checks ? is->high : is->host->high);
	dd_put(t, store_card(is));
	dd_expect(t, SIGN_CLOSE, " after what is counted");
}

/* Write (a, b : 5) */
static void write(translator *t, bool line)
{
	if (dd_take(t, SIGN_OPEN)) {
		do {
			item i = expression(t);
			if (!has_value(t, &i)) return;
			const bool string = is_string(&i) && !(i.kind == ITEM_TEXT && i.length == 1), number = is_number(&i) && i.kind != ITEM_TEXT, truth = is_truth(&i);
			as_character(t, &i);
			if (string) dd_load_address(t, &i);
			else if (!number && !truth && i.type->form != FORM_CHAR) { complain_types(t, i.at, "%s can't be written.", i.type, NULL); return; }
			else load_number(t, &i);
			dd_put(t, string || number ? CARD_PUSH_LONG : CARD_PUSH_WORD);
			if (dd_take(t, SIGN_COLON)) {
				item wide = expression(t);
				load_as(t, &wide, t->integer);
			} else dd_put_number(t, CARD_LOAD_LITERAL, 0);
			dd_put(t, CARD_PUSH_WORD);
			dd_call_system(t, string ? "writetext" : number ? "writenumber" : truth ? "writetruth" : "writeletter");
		} while (dd_take(t, SIGN_COMMA));
		dd_expect(t, SIGN_CLOSE, " after what is written");
	}
	if (line) dd_call_system(t, "writeline");
}

/* New (p), Dispose (p) */
static void make(translator *t, bool new)
{
	dd_expect(t, SIGN_OPEN, " before the pointer");
	item place = read_place(t, new ? "NEW" : "DISPOSE");
	if (t->failed) return;
	if (place.type->form != FORM_POINTER || !place.type->to) { complain_types(t, place.at, "This is for a pointer with a type, and not for %s.", place.type, NULL); return; }
	const int size = place.type->to->size;
	dd_load_address(t, &place);
	dd_put(t, CARD_PUSH_LONG);
	dd_put_number(t, CARD_LOAD_LITERAL, size);
	dd_put(t, CARD_PUSH_WORD);
	dd_call_system(t, new ? "getmem" : "freemem");
	dd_expect(t, SIGN_CLOSE, " after the pointer");
}

static void halt(translator *t)
{
	item code = number_item(t, 0, NULL);
	if (dd_take(t, SIGN_OPEN)) {
		code = expression(t);
		dd_expect(t, SIGN_CLOSE, " after the number with which the program ends");
	}
	load_as(t, &code, t->word_type);
	dd_put(t, CARD_PUSH_WORD);
	dd_call_system(t, "finish");
}

static void built_in_statement(translator *t, built_in which)
{
	const demandada_place at = t->last.at;
	switch (which) {
	case BUILT_IN_inc: case BUILT_IN_dec: count(t, which == BUILT_IN_inc); return;
	case BUILT_IN_write: case BUILT_IN_writeln: write(t, which == BUILT_IN_writeln); return;
	case BUILT_IN_new: case BUILT_IN_dispose: make(t, which == BUILT_IN_new); return;
	case BUILT_IN_halt: halt(t); return;
	case BUILT_IN_exit: dd_go(t, CARD_BRANCH, t->way_out); return;
	case BUILT_IN_break: case BUILT_IN_continue: {
		const int to = which == BUILT_IN_break ? t->leave : t->go_on;
		if (to < 0) dd_complain(t, at, "There is no loop around this.");
		else dd_go(t, CARD_BRANCH, to);
		return;
	}
	case BUILT_IN_port: case BUILT_IN_portw: to_port(t, which == BUILT_IN_portw); return;
	case BUILT_IN_mem: case BUILT_IN_memw: case BUILT_IN_meml: {
		const item place = absolute_place(t, which == BUILT_IN_mem ? t->byte : which == BUILT_IN_memw ? t->word_type : t->longint);
		dd_expect(t, SIGN_BECOMES, " after a place in the store");
		if (!t->failed) assign(t, place);
		return;
	}
	default: dd_complain(t, at, "This is a value, and something has to be done with it.");
	}
}

static void name_statement(translator *t)
{
	char room[64];
	int at_level = 0;
	object *o = dd_find(t, t->word.name, &at_level);
	if (!o) { dd_complain(t, t->word.at, "There is no %.60s.", t->word.name); return; }
	dd_next(t);
	if (o->kind == IS_UNIT) {
		dd_expect(t, SIGN_POINT, " after the name of a unit");
		o = t->word.kind == WORD_NAME ? dd_find_in(o->scope, t->word.name) : NULL;
		if (!o) { dd_complain(t, t->word.at, "There is no such name in this unit."); return; }
		dd_next(t);
	}
	if (o->kind == IS_BUILT_IN) { built_in_statement(t, (built_in)o->number); return; }
	if (o->kind == IS_ROUTINE) {
		if (t->word.kind == SIGN_BECOMES) {
			if (o != t->routine || !o->result) { dd_complain(t, t->last.at, "Only inside of a function its name can get a value."); return; }
			dd_next(t);
			assign(t, variable_item(o->result, t->last.at));
			return;
		}
		call_routine(t, o);
		if (o->type && !o->gives_string) dd_put(t, CARD_POP_STACK);      /* Nobody wants to know what it gives back. */
		return;
	}
	if (o->kind != IS_VARIABLE && o->kind != IS_FIELD) { dd_complain(t, t->last.at, "A statement can't begin with %.60s.", o->name); return; }
	item place = designator(t, o, at_level);
	if (t->failed) return;
	if (dd_take(t, SIGN_BECOMES)) assign(t, place);
	else if (place.type->form == FORM_ROUTINE) call_variable(t, &place);
	else dd_complain(t, t->word.at, "After a variable comes \":=\", and not %s.", dd_shown(&t->word, room));
}

static void if_statement(translator *t)
{
	const int otherwise = dd_label(t, "else");
	item when = expression(t);
	jump(t, &when, false, otherwise);
	dd_expect(t, WORD_then, " after the condition");
	statement(t);
	if (dd_take(t, WORD_else)) {
		const int done = dd_label(t, "done");
		dd_go(t, CARD_BRANCH, done);
		dd_place_label(t, otherwise);
		statement(t);
		dd_place_label(t, done);
	} else dd_place_label(t, otherwise);
}

/* A loop with what it does. BREAK and CONTINUE go to its own labels. */
static void body(translator *t, int leave, int go_on, void (*does)(translator *))
{
	const int outer_leave = t->leave, outer_go_on = t->go_on;
	t->leave = leave;
	t->go_on = go_on;
	does(t);
	t->leave = outer_leave;
	t->go_on = outer_go_on;
}

static void while_statement(translator *t)
{
	const int loop = dd_label(t, "while"), done = dd_label(t, "done");
	dd_place_label(t, loop);
	item when = expression(t);
	if (when.kind != ITEM_NUMBER || !when.number || !is_truth(&when)) jump(t, &when, false, done);      /* WHILE TRUE asks nothing */
	dd_expect(t, WORD_do, " after the condition");
	body(t, done, loop, statement);
	dd_go(t, CARD_BRANCH, loop);
	dd_place_label(t, done);
}

static void until(translator *t) { dd_statements(t, WORD_until); }

static void repeat_statement(translator *t)
{
	const int loop = dd_label(t, "repeat"), go_on = dd_label(t, "until"), done = dd_label(t, "done");
	dd_place_label(t, loop);
	body(t, done, go_on, until);
	dd_place_label(t, go_on);
	t->at = t->word.at;
	item when = expression(t);
	if (when.kind == ITEM_NUMBER && is_truth(&when)) { if (!when.number) dd_go(t, CARD_BRANCH, loop); }
	else jump(t, &when, false, loop);
	dd_place_label(t, done);
}

/* What is on the stack gets to a place in the frame, for as long as the statement takes. */
static item keep(translator *t, const type *is)
{
	const item place = place_item(is, AT_FRAME, dd_room_in_frame(t, is->size), t->at);
	dd_put_number(t, CARD_LOCAL_ADDRESS, place.offset);
	dd_put(t, CARD_SWAP);
	dd_put(t, store_card(is));
	return place;
}

static void for_statement(translator *t)
{
	char room[64];
	const int loop = dd_label(t, "for"), next = dd_label(t, "next"), done = dd_label(t, "done");
	const object *o = t->word.kind == WORD_NAME ? dd_find(t, t->word.name, NULL) : NULL;
	if (!o || o->kind != IS_VARIABLE || !dd_countable(o->type)) { dd_complain(t, t->word.at, "FOR needs a variable that can be counted, and not %s.", dd_shown(&t->word, room)); return; }
	const demandada_place at = t->word.at;
	dd_next(t);
	dd_expect(t, SIGN_BECOMES, " after the variable of the loop");
	item first = expression(t);
	if (first.kind == ITEM_NUMBER || first.kind == ITEM_TEXT) { as_character(t, &first); dd_number_of(t, &first, o->type); }
	else { load_as(t, &first, o->type); load_number(t, &first); first = keep(t, t->longint); }
	const bool up = t->word.kind == WORD_to;
	if (!dd_take(t, WORD_to) && !dd_take(t, WORD_downto)) dd_complain(t, t->word.at, "There has to be TO or DOWNTO here, and not %s.", dd_shown(&t->word, room));
	item last = expression(t);
	if (last.kind == ITEM_NUMBER || last.kind == ITEM_TEXT) { as_character(t, &last); dd_number_of(t, &last, o->type); }
	else { load_as(t, &last, o->type); load_number(t, &last); last = keep(t, t->longint); }
	dd_expect(t, WORD_do, " after the last value");
	if (t->failed) return;

	/* If the first is behind the last, nothing is done at all, and the variable stays as it is. */
	t->at = at;
	if (first.kind == ITEM_NUMBER && last.kind == ITEM_NUMBER) { if (up ? first.number > last.number : first.number < last.number) dd_go(t, CARD_BRANCH, done); }
	else {
		item a = first, b = last;
		load_number(t, &a);
		load_number(t, &b);
		dd_put(t, up ? CARD_LESS_THAN_OR_EQUALS_INTEGER : CARD_GREATER_THAN_OR_EQUALS_INTEGER);
		dd_go(t, CARD_BRANCH_IF_FALSE, done);
	}
	item place = variable_item(o, at), a = first;
	const bool truth = o->type->form == FORM_TRUTH;
	dd_load_address(t, &place);
	load_number(t, &a);
	dd_put(t, truth ? CARD_STORE_BYTE : store_card(o->type));
	dd_place_label(t, loop);
	body(t, done, next, statement);
	dd_place_label(t, next);
	t->at = at;
	place = variable_item(o, at);
	load_number(t, &place);
	a = last;
	load_number(t, &a);
	dd_put(t, CARD_EQUALS_INTEGER);
	dd_go(t, CARD_BRANCH_IF_TRUE, done);
	place = variable_item(o, at);
	dd_load_address(t, &place);
	dd_put_number(t, CARD_LOAD_VALUE, t->height - 1);
	dd_put(t, truth ? CARD_LOAD_BYTE : load_card(o->type));
	dd_put(t, up ? CARD_INCREMENT : CARD_DECREMENT);
	dd_put(t, truth ? CARD_STORE_BYTE : store_card(o->type));
	dd_go(t, CARD_BRANCH, loop);
	dd_place_label(t, done);
}

/* The value stays on the stack while it is compared, and whoever has it takes it away. */
static void case_statement(translator *t)
{
	const int done = dd_label(t, "done");
	item which = expression(t);
	as_character(t, &which);
	if (!t->failed && !dd_countable(which.type)) { complain_types(t, which.at, "CASE is for what can be counted, and not for %s.", which.type, NULL); return; }
	if (t->failed) return;
	const type *is = which.type->host;
	load_number(t, &which);
	const int slot = t->height - 1;
	dd_expect(t, WORD_of, " after what CASE is about");
	while (!t->failed && t->word.kind != WORD_end && t->word.kind != WORD_else) {
		const int when = dd_label(t, "when"), next = dd_label(t, "next");
		for (bool more = true; more && !t->failed; ) {
			const item low = dd_constant(t), high = dd_take(t, SIGN_TO) ? dd_constant(t) : low;
			const type *any = is->form == FORM_INTEGER ? t->longint : is;
			const int64_t from = dd_number_of(t, &low, any), to = dd_number_of(t, &high, any);
			more = dd_take(t, SIGN_COMMA);
			dd_put_number(t, CARD_LOAD_VALUE, slot);
			if (from == to) { dd_put_number(t, CARD_LOAD_LITERAL, from); dd_put(t, CARD_EQUALS_INTEGER); }
			else dd_put_range(t, CARD_IN_INTEGER, from, to);
			dd_go(t, more ? CARD_BRANCH_IF_TRUE : CARD_BRANCH_IF_FALSE, more ? when : next);
		}
		dd_place_label(t, when);
		dd_put(t, CARD_POP_STACK);
		dd_expect(t, SIGN_COLON, " after the value");
		statement(t);
		dd_go(t, CARD_BRANCH, done);
		dd_place_label(t, next);
		t->at = t->word.at;
		if (!dd_take(t, SIGN_SEMICOLON)) break;
	}
	dd_put(t, CARD_POP_STACK);
	if (dd_take(t, WORD_else)) dd_statements(t, WORD_end);
	else dd_expect(t, WORD_end, " at the end of CASE");
	dd_place_label(t, done);
}

static void with_statement(translator *t)
{
	const int levels = t->level_count;
	do {
		item record = read_place(t, "WITH");
		if (t->failed) return;
		if (record.type->form != FORM_RECORD) { complain_types(t, record.at, "WITH is for a record, and not for %s.", record.type, NULL); return; }
		if (record.base == AT_ADDRESS) {
			if (record.offset) dd_load_address(t, &record);
			const int at = dd_room_in_frame(t, 4);
			dd_put_number(t, CARD_LOCAL_ADDRESS, at);
			dd_put(t, CARD_SWAP);
			dd_put(t, CARD_STORE_LONG);
			record.base = AT_KEPT;
			record.number = at;
		}
		scope *fields = dd_keep(t, sizeof *fields);
		fields->first = record.type->fields;
		if (t->level_count == MOST_SCOPES) { dd_complain(t, record.at, "Too many things are in one another here."); return; }
		t->levels[t->level_count++] = (level){ .scope = fields, .is_with = true, .record = record };
	} while (dd_take(t, SIGN_COMMA));
	dd_expect(t, WORD_do, " after the record");
	statement(t);
	t->level_count = levels;
}

static void statement(translator *t)
{
	char room[64];
	const int frame = t->frame;
	if (t->failed) return;
	if (++t->deep > DEEPEST) { dd_complain(t, t->word.at, "Too many statements are in one another here."); return; }
	t->at = t->word.at;
	switch (t->word.kind) {
	case WORD_begin: dd_next(t); dd_statements(t, WORD_end); break;
	case WORD_if: dd_next(t); if_statement(t); break;
	case WORD_case: dd_next(t); case_statement(t); break;
	case WORD_while: dd_next(t); while_statement(t); break;
	case WORD_repeat: dd_next(t); repeat_statement(t); break;
	case WORD_for: dd_next(t); for_statement(t); break;
	case WORD_with: dd_next(t); with_statement(t); break;
	case WORD_asm: dd_next(t); dd_assemble(t); break;
	case WORD_inline: dd_next(t); dd_inline(t); break;
	case WORD_NAME: name_statement(t); break;
	case WORD_goto: dd_complain(t, t->word.at, "LABEL and GOTO are not in Demandada."); break;
	case SIGN_SEMICOLON: case WORD_end: case WORD_until: case WORD_else: break;                 /* a statement that does nothing */
	default: dd_complain(t, t->word.at, "There has to be a statement here, and not %s.", dd_shown(&t->word, room));
	}
	t->deep--;
	t->frame = frame;                                                      /* What was kept for it is free again. */
}

void dd_statement(translator *t) { statement(t); }

void dd_statements(translator *t, word_kind end)
{
	char room[64];
	for (;;) {
		statement(t);
		if (t->failed) return;
		if (dd_take(t, SIGN_SEMICOLON)) continue;
		if (dd_take(t, end)) return;
		dd_complain(t, t->word.at, "There has to be a \";\" or \"%s\" here, and not %s.", dd_word_name(end), dd_shown(&t->word, room));
		return;
	}
}
