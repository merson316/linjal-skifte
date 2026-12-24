#include <string.h>

#include "weave_parts.h"

/* What a weaver calls a draft, Linjal's patternWeaveDrafts.ts: every woven structure is one of these, so
 * what draws them knows nothing of twills or satins. */

static int turn_of(int x, int by) { return (x % by + by) % by; }

static bool *room_for(Arena *arena, Draft *draft, int columns, int rows) {
	bool *over = arena_alloc(arena, (size_t)columns * (size_t)rows * sizeof(bool));
	*draft = (Draft){columns, rows, over};
	return over;
}

static Draft plain(Arena *arena) {
	Draft draft;
	bool *over = room_for(arena, &draft, 2, 2);
	over[0] = over[3] = true;
	return draft;
}

/* Whether every strand goes under somewhere and over somewhere, or it isn't cloth. */
static bool holds_together(const Draft *draft) {
	for (int way = 0; way < 2; way++) {
		int strands = way ? draft->rows : draft->columns, crossed = way ? draft->columns : draft->rows;
		for (int i = 0; i < strands; i++) {
			int overs = 0;
			for (int k = 0; k < crossed; k++)
				overs += way ? draft->warp_over[i * draft->columns + k] : draft->warp_over[k * draft->columns + i];
			if (overs == 0 || overs == crossed) return false;
		}
	}
	return true;
}

static int common_divisor(int a, int b) { return b == 0 ? a : common_divisor(b, a % b); }

/* How far each warp of a satin moves on from the one before, so that the places it's tied down lie as
 * far apart as they can. */
static int satin_move(int repeat) {
	int best = 1;
	double widest = 0;
	for (int move = 2; move < repeat - 1; move++) {
		if (common_divisor(move, repeat) != 1) continue;
		double nearest = INFINITY;
		for (int i = 1; i < repeat; i++) {
			int down = i * move % repeat;
			nearest = fmin(nearest, hypot(i, down < repeat - down ? down : repeat - down));
		}
		if (nearest > widest + 1e-9) {
			widest = nearest;
			best = move;
		}
	}
	return best;
}

/* Which weft of the repeat a warp of a satin is tied down by. For 4 and 6 no move does. */
static int satin_tie(int i, int repeat, int move) {
	static const int four[4] = {0, 1, 3, 2}, six[6] = {0, 2, 4, 1, 5, 3};
	return repeat == 4 ? four[i] : repeat == 6 ? six[i] : i * move % repeat;
}

/* Back and forth between 0 and `reach`, turning on a point. */
static int pointed(int n, int reach) {
	int away = n % (reach * 2) - reach;
	return reach - (away < 0 ? -away : away);
}

/* A twill, or a herringbone, whose diagonal turns back every so many strands. */
static Draft twill_like(Arena *arena, bool turns, const WeaveDraft *s) {
	const int over = (int)s->over_count, repeat = over + (int)s->under_count, lean = s->leans_left ? -1 : 1;
	int start = (int)(turns ? s->turn_every : s->twill_step);
	/* A step that would leave a strand always over, or always under, goes on to the next. */
	for (int n = start; n < start + repeat; n++) {
		Draft draft;
		bool *warp_over = room_for(arena, &draft, turns ? n * 2 : repeat, repeat);
		for (int i = 0; i < draft.columns; i++) {
			/* At each turn the twill breaks: the next warp does the opposite of the last. */
			int shift = lean * (!turns ? i * n : i < n ? i : n * 2 - 1 + repeat / 2 - i);
			for (int j = 0; j < repeat; j++) warp_over[j * draft.columns + i] = turn_of(j + shift, repeat) < over;
		}
		if (holds_together(&draft)) return draft;
	}
	return plain(arena);
}

Draft weave_draft(Arena *arena, enum WeaveStyle style, const WeaveDraft *s) {
	const int over = (int)s->over_count, under = (int)s->under_count, repeat = over + under;
	Draft draft;
	switch (style) {
	case WEAVE_TWILL: return twill_like(arena, false, s);
	case WEAVE_HERRINGBONE: return twill_like(arena, true, s);
	case WEAVE_DIAMOND: {
		/* Far enough from point to point that every strand goes both over and under. */
		int reach = (int)fmax(s->turn_every, over > under ? over : under), side = reach * 2;
		bool *warp_over = room_for(arena, &draft, side, side);
		for (int k = 0; k < side * side; k++)
			warp_over[k] = (pointed(k % side, reach) + pointed(k / side, reach)) % repeat < over;
		return draft;
	}
	case WEAVE_SATIN: {
		bool *warp_over = room_for(arena, &draft, repeat, repeat);
		int move = satin_move(repeat);
		for (int k = 0; k < repeat * repeat; k++) {
			int j = s->leans_left ? -(k / repeat) : k / repeat;
			warp_over[k] = turn_of(j - satin_tie(k % repeat, repeat, move), repeat) >= under;
		}
		return draft;
	}
	case WEAVE_BASKET: {
		bool *warp_over = room_for(arena, &draft, over * 2, under * 2);
		for (int j = 0; j < under * 2; j++)
			for (int i = 0; i < over * 2; i++) warp_over[j * over * 2 + i] = (i / over + j / under) % 2 == 0;
		return draft;
	}
	case WEAVE_OWN: {
		int columns = 0;
		for (int j = 0; j < s->own_rows; j++) columns = (int)fmax(columns, (double)strlen(s->own_draft[j]));
		if (!columns) return plain(arena);
		/* Rows that are shorter than the longest go under for the rest. */
		bool *warp_over = room_for(arena, &draft, columns, s->own_rows);
		for (int j = 0; j < s->own_rows; j++)
			for (int i = 0; s->own_draft[j][i]; i++) warp_over[j * columns + i] = s->own_draft[j][i] == '1';
		return draft;
	}
	default: return plain(arena);
	}
}

/* So many repeats that there are 8 strands, if a draft holds that many. */
static int strands_of(int repeat) {
	int times = (8 + repeat - 1) / repeat, most = MOST_OWN_STRANDS / repeat;
	if (most < 1) most = 1;
	int count = repeat * (times < most ? times : most);
	return count < MOST_OWN_STRANDS ? count : MOST_OWN_STRANDS;
}

void weave_rows_of(const Draft *draft, WeaveDraft *settings) {
	int columns = strands_of(draft->columns);
	settings->own_rows = strands_of(draft->rows);
	for (int j = 0; j < settings->own_rows; j++) {
		for (int i = 0; i < columns; i++)
			settings->own_draft[j][i] = draft->warp_over[j % draft->rows * draft->columns + i % draft->columns] ? '1' : '0';
		settings->own_draft[j][columns] = 0;
	}
}

int weave_floats(const bool *over, int step, int repeat, bool wanted, Float *out) {
	/* Begun just after a place it's under, so no float is cut in two. */
	int start = 0, count = 0;
	while (start < repeat && over[start * step] == wanted) start++;
	if (start == repeat) {
		out[0] = (Float){0, repeat};
		return 1;
	}
	start++;
	for (int n = 0; n < repeat; n++) {
		if (over[(start + n) % repeat * step] != wanted) continue;
		if (count && out[count - 1].from + out[count - 1].length == start + n) out[count - 1].length++;
		else out[count++] = (Float){start + n, 1};
	}
	return count;
}

/* Whether a hooked cross can be seen anywhere in a draft, either way round or in either strand: a mark no
 * cloth thrown here may show. */
static bool shows_hooked_cross(const Draft *draft) {
	static const char *const HOOKED[5] = {"10111", "10100", "11111", "00101", "11101"};
	for (int n = 0; n < draft->columns * draft->rows; n++)
		for (int kind = 0; kind < 4; kind++) {
			bool mirrored = kind & 1, inverse = kind & 2, is_at = true;
			for (int k = 0; is_at && k < 25; k++) {
				int column = (n % draft->columns + (mirrored ? 4 - k % 5 : k % 5)) % draft->columns;
				int row = (n / draft->columns + k / 5) % draft->rows;
				is_at = draft->warp_over[row * draft->columns + column] == ((HOOKED[k / 5][k % 5] == '1') != inverse);
			}
			if (is_at) return true;
		}
	return false;
}

/* As long as a strand can float and still be held down, and not one length alone: that's plain cloth, or a
 * basket, with no figure in it. */
static bool is_figured(const Draft *draft) {
	enum { MOST = 16 };
	Float floats[MOST];
	int shortest = MOST, longest = 0;
	for (int i = 0; i < draft->columns + draft->rows; i++)
		for (int wanted = 0; wanted < 2; wanted++) {
			bool is_warp = i < draft->columns;
			const bool *over = &draft->warp_over[is_warp ? i : (i - draft->columns) * draft->columns];
			int count = weave_floats(over, is_warp ? draft->columns : 1, is_warp ? draft->rows : draft->columns, wanted, floats);
			for (int k = 0; k < count; k++) {
				if (floats[k].length < shortest) shortest = floats[k].length;
				if (floats[k].length > longest) longest = floats[k].length;
			}
		}
	return shortest < longest && longest <= 5;
}

/* Each warp goes through one of a few shafts, straight up through them or up and back down; the weft
 * follows the same way; and the tie-up says which shafts are up for each step of it. So even one thrown at
 * random comes out with an order to it. */
Draft weave_random_draft(Arena *arena, Rng *rng) {
	for (int tries = 0; tries < 60; tries++) {
		bool turns = rng_next(rng) < 0.85;
		int shafts = turns ? 5 + (int)(rng_next(rng) * 4) : 8;
		bool is_twill = rng_next(rng) < 0.5, tied[64];
		int repeat = turns ? shafts * 2 - 2 : shafts;
		for (int i = 0; i < shafts * shafts; i++) tied[i] = rng_next(rng) < 0.5;
		Draft draft;
		bool *over = room_for(arena, &draft, repeat, repeat);
		for (int k = 0; k < repeat * repeat; k++) {
			int a = k % repeat, b = k / repeat;
			if (turns) a = pointed(a, shafts - 1), b = pointed(b, shafts - 1);
			over[k] = is_twill ? tied[(a + b) % shafts] : tied[(a < b ? a : b) * shafts + (a < b ? b : a)];
		}
		if (is_figured(&draft) && holds_together(&draft) && !shows_hooked_cross(&draft)) return draft;
	}
	return plain(arena);
}
