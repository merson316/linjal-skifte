#ifndef TABLE_H
#define TABLE_H
#include <math.h>
#include <stdint.h>

#include "geom.h"
#include "num.h"

/* Whole numbers found by a pair of others. */
typedef struct {
	struct Slot {
		int64_t a, b;
		int value; /* counted from 1; 0 is an empty slot */
	} *slots;
	size_t mask;
} Table;

static inline Table table_new(Arena *arena, int most) {
	size_t size = 16;
	while (size < (size_t)most * 2) size *= 2;
	return (Table){arena_alloc(arena, size * sizeof(struct Slot)), size - 1};
}

static inline struct Slot *table_slot(const Table *table, int64_t a, int64_t b) {
	uint64_t hash = ((uint64_t)a * 0x9e3779b97f4a7c15u ^ (uint64_t)b) * 0xbf58476d1ce4e5b9u;
	for (size_t at = (hash ^ (hash >> 32)) & table->mask;; at = (at + 1) & table->mask) {
		struct Slot *slot = &table->slots[at];
		if (!slot->value || (slot->a == a && slot->b == b)) return slot;
	}
}

/* The value kept under a pair, or -1. */
static inline int table_find(const Table *table, int64_t a, int64_t b) {
	return table_slot(table, a, b)->value - 1;
}

/* The value kept under a pair, or `fresh`, now kept there, if there was none. */
static inline int table_get(Table *table, int64_t a, int64_t b, int fresh) {
	struct Slot *slot = table_slot(table, a, b);
	if (!slot->value) *slot = (struct Slot){a, b, fresh + 1};
	return slot->value - 1;
}

/* The same for a place, in steps of 1 / `per`: one kept a step away from it will do. */
static inline int table_near(Table *table, Vec at, double per, int fresh) {
	int64_t x = (int64_t)js_round(at.x * per), y = (int64_t)js_round(at.y * per);
	for (int dx = -1; dx <= 1; dx++) {
		for (int dy = -1; dy <= 1; dy++) {
			int known = table_find(table, x + dx, y + dy);
			if (known >= 0) return known;
		}
	}
	return table_get(table, x, y, fresh);
}

#endif
