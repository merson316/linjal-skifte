#include "mesh_parts.h"
#include "v8sort.h"

/* Splinters are large angular pieces with many corners, some of them bent inward: shards
 * joined a few at a time into one outline each, so hardly any is a triangle. */

#define FEWEST 2
#define MOST 7

typedef struct {
	int from, to;
} Side;

/* The neighbour of each shard across each of its sides, or -1 at the edge of the box. */
static int (*neighbours_of(Mesh *m, const Shards *s))[3] {
	int(*beside)[3] = arena_alloc(m->arena, (size_t)(s->n + 1) * sizeof *beside);
	/* Sides are looked up by their lower corner, in lists. */
	int corners = 0;
	for (int i = 0; i < s->n; i++)
		for (int k = 0; k < 3; k++)
			if (s->corner[i][k] >= corners) corners = s->corner[i][k] + 1;
	int *first = arena_alloc(m->arena, (size_t)(corners + 1) * sizeof(int));
	int *next = arena_alloc(m->arena, (size_t)(s->n + 1) * 3 * sizeof(int));
	for (int i = 0; i < s->n; i++) {
		for (int k = 0; k < 3; k++) {
			int a = s->corner[i][k], b = s->corner[i][(k + 1) % 3];
			int low = a < b ? a : b, high = a < b ? b : a;
			beside[i][k] = -1;
			/* Places in the lists are counted from 1, so 0 ends one. */
			for (int at = first[low]; at; at = next[at - 1]) {
				int other = (at - 1) / 3, side = (at - 1) % 3;
				int oa = s->corner[other][side], ob = s->corner[other][(side + 1) % 3];
				if ((oa < ob ? ob : oa) == high) {
					beside[i][k] = other;
					beside[other][side] = i;
				}
			}
			next[i * 3 + k] = first[low];
			first[low] = i * 3 + k + 1;
		}
	}
	return beside;
}

static bool has(const int *list, int n, int item) {
	for (int i = 0; i < n; i++)
		if (list[i] == item) return true;
	return false;
}

static int leaving(const Side *sides, int n, int corner) {
	for (int i = 0; i < n; i++)
		if (sides[i].from == corner) return i;
	return -1;
}

/* The corners round some shards as one loop, or 0 when they don't make one. */
static int outline_of(const Shards *s, int (*beside)[3], const int *members, int n, int *loop) {
	Side outer[MOST * 3];
	int count = 0;
	for (int i = 0; i < n; i++) {
		for (int k = 0; k < 3; k++) {
			int shard = members[i], from = s->corner[shard][k];
			if (beside[shard][k] >= 0 && has(members, n, beside[shard][k])) continue;
			/* A corner the outline passes twice means it pinches or has a hole. */
			if (leaving(outer, count, from) >= 0) return 0;
			outer[count++] = (Side){from, s->corner[shard][(k + 1) % 3]};
		}
	}
	int at = -1, length = 0;
	for (int k = 0; k < 3 && at < 0; k++) at = leaving(outer, count, s->corner[members[0]][k]);
	if (at < 0) return 0;
	int start = outer[at].from;
	do {
		loop[length++] = outer[at].from;
		at = leaving(outer, count, outer[at].to);
	} while (at >= 0 && outer[at].from != start && length < count);
	return length == count ? length : 0;
}

/* How the shards were shuffled up to Skifte 1.4: by a sort that's told anything. */
static double at_random(void *rng, int a, int b) {
	(void)a, (void)b;
	return rng_next(rng) - 0.5;
}

Polys splinters(Mesh *m) {
	/* A splinter is several shards, so the shards under it are that much smaller. */
	Shards s = shards_make(m, m->p->size * 0.5);
	Rng rng = rng_make((double)m->p->seed * 31 + 7);
	int(*beside)[3] = neighbours_of(m, &s);
	bool *taken = arena_alloc(m->arena, (size_t)s.n + 1);
	int *order = arena_alloc(m->arena, (size_t)(s.n + 1) * sizeof(int));
	for (int i = 0; i < s.n; i++) order[i] = i;
	if (m->p->sorts_shards) v8_sort(order, s.n, at_random, &rng);
	for (int i = m->p->sorts_shards ? 0 : s.n - 1; i > 0; i--) {
		int j = (int)(rng_next(&rng) * (i + 1)), kept = order[i];
		order[i] = order[j];
		order[j] = kept;
	}
	Polys made = {0};
	for (int i = 0; i < s.n; i++) {
		if (taken[order[i]]) continue;
		int members[MOST] = {order[i]}, n = 1;
		int loop[MOST * 3] = {s.corner[order[i]][0], s.corner[order[i]][1], s.corner[order[i]][2]};
		int length = 3, wanted = FEWEST + (int)(rng_next(&rng) * (MOST - FEWEST + 1));
		taken[order[i]] = true;
		while (n < wanted) {
			int near[MOST * 3], near_count = 0;
			for (int k = 0; k < n * 3; k++) {
				int other = beside[members[k / 3]][k % 3];
				if (other >= 0 && !taken[other] && !has(near, near_count, other))
					near[near_count++] = other;
			}
			if (near_count == 0) break;
			int added = near[(int)(rng_next(&rng) * near_count)], grown[MOST * 3];
			members[n] = added;
			int grown_length = outline_of(&s, beside, members, n + 1, grown);
			if (grown_length == 0) break;
			n++;
			taken[added] = true;
			length = grown_length;
			for (int k = 0; k < length; k++) loop[k] = grown[k];
		}
		Vec corners[MOST * 3];
		for (int k = 0; k < length; k++) corners[k] = s.spots[loop[k]];
		polys_add(m->arena, &made, corners, length);
	}
	return made;
}
