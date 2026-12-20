#include "v8sort.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

/* TimSort, following V8's third_party/v8/builtins/array-sort.tq step for step.
 * Copyright (c) 2001-2026 Python Software Foundation; All Rights Reserved.
 * Its licence is in THIRD-PARTY-NOTICES.md. */

#define GALLOP_WINS 7
#define MOST_RUNS 85

typedef struct {
	int *a, *temp;
	double (*compare)(void *ctx, int a, int b);
	void *ctx;
	int min_gallop, run_count;
	struct {
		int base, length;
	} runs[MOST_RUNS];
} Sort;

static bool less(Sort *s, int a, int b) { return s->compare(s->ctx, a, b) < 0; }

static void move(int *to, const int *from, int count) {
	memmove(to, from, (size_t)count * sizeof(int));
}

static int count_run(Sort *s, int low, int high) {
	if (low + 1 == high) return 1;
	int *a = s->a, length = 2;
	bool down = less(s, a[low + 1], a[low]);
	for (int i = low + 2; i < high; i++, length++)
		if (less(s, a[i], a[i - 1]) != down) break;
	if (down) {
		for (int i = low, k = low + length - 1; i < k; i++, k--) {
			int swap = a[i];
			a[i] = a[k];
			a[k] = swap;
		}
	}
	return length;
}

static void insert_sort(Sort *s, int low, int start, int high) {
	int *a = s->a;
	for (; start < high; start++) {
		int left = low, right = start, pivot = a[start];
		while (left < right) {
			int middle = left + ((right - left) >> 1);
			if (less(s, pivot, a[middle])) right = middle;
			else left = middle + 1;
		}
		move(&a[left + 1], &a[left], start - left);
		a[left] = pivot;
	}
}

static int clamp_step(int offset, int most) { return offset > most ? most : offset; }

/* Where `key` goes in a sorted stretch, before what equals it. */
static int gallop_left(Sort *s, const int *a, int key, int length, int hint) {
	int last = 0, offset = 1;
	if (less(s, a[hint], key)) {
		int most = length - hint;
		while (offset < most && less(s, a[hint + offset], key)) {
			last = offset;
			offset = offset * 2 + 1;
		}
		offset = clamp_step(offset, most) + hint;
		last += hint;
	} else {
		int most = hint + 1;
		while (offset < most && !less(s, a[hint - offset], key)) {
			last = offset;
			offset = offset * 2 + 1;
		}
		int near = last;
		last = hint - clamp_step(offset, most);
		offset = hint - near;
	}
	for (last++; last < offset;) {
		int middle = last + ((offset - last) >> 1);
		if (less(s, a[middle], key)) last = middle + 1;
		else offset = middle;
	}
	return offset;
}

/* The same, after what equals it. */
static int gallop_right(Sort *s, const int *a, int key, int length, int hint) {
	int last = 0, offset = 1;
	if (less(s, key, a[hint])) {
		int most = hint + 1;
		while (offset < most && less(s, key, a[hint - offset])) {
			last = offset;
			offset = offset * 2 + 1;
		}
		int near = last;
		last = hint - clamp_step(offset, most);
		offset = hint - near;
	} else {
		int most = length - hint;
		while (offset < most && !less(s, key, a[hint + offset])) {
			last = offset;
			offset = offset * 2 + 1;
		}
		offset = clamp_step(offset, most) + hint;
		last += hint;
	}
	for (last++; last < offset;) {
		int middle = last + ((offset - last) >> 1);
		if (less(s, key, a[middle])) offset = middle;
		else last = middle + 1;
	}
	return offset;
}

static int eased(Sort *s, int min_gallop) {
	return s->min_gallop = min_gallop > 2 ? min_gallop - 1 : 1;
}

static void merge_low(Sort *s, int base_a, int na, int base_b, int nb) {
	int *a = s->a, *t = s->temp;
	move(t, &a[base_a], na);
	int to = base_a, b = base_b, min_gallop = s->min_gallop;
	a[to++] = a[b++];
	if (--nb == 0) goto succeed;
	if (na == 1) goto copy_b;
	for (;;) {
		int wins_a = 0, wins_b = 0;
		while (wins_a < min_gallop && wins_b < min_gallop) {
			if (less(s, a[b], *t)) {
				a[to++] = a[b++];
				wins_b++;
				wins_a = 0;
				if (--nb == 0) goto succeed;
			} else {
				a[to++] = *t++;
				wins_a++;
				wins_b = 0;
				if (--na == 1) goto copy_b;
			}
		}
		min_gallop++;
		do {
			min_gallop = eased(s, min_gallop);
			wins_a = gallop_right(s, t, a[b], na, 0);
			move(&a[to], t, wins_a);
			to += wins_a;
			t += wins_a;
			na -= wins_a;
			if (wins_a > 0 && na == 1) goto copy_b;
			if (wins_a > 0 && na == 0) goto succeed;
			a[to++] = a[b++];
			if (--nb == 0) goto succeed;
			wins_b = gallop_left(s, &a[b], *t, nb, 0);
			move(&a[to], &a[b], wins_b);
			to += wins_b;
			b += wins_b;
			nb -= wins_b;
			if (wins_b > 0 && nb == 0) goto succeed;
			a[to++] = *t++;
			if (--na == 1) goto copy_b;
		} while (wins_a >= GALLOP_WINS || wins_b >= GALLOP_WINS);
		s->min_gallop = ++min_gallop;
	}
succeed:
	move(&a[to], t, na);
	return;
copy_b:
	move(&a[to], &a[b], nb);
	a[to + nb] = *t;
}

static void merge_high(Sort *s, int base_a, int na, int base_b, int nb) {
	int *a = s->a, *t = s->temp;
	move(t, &a[base_b], nb);
	int to = base_b + nb - 1, last_t = nb - 1, last_a = base_a + na - 1;
	int min_gallop = s->min_gallop;
	a[to--] = a[last_a--];
	if (--na == 0) goto succeed;
	if (nb == 1) goto copy_a;
	for (;;) {
		int wins_a = 0, wins_b = 0;
		while (wins_a < min_gallop && wins_b < min_gallop) {
			if (less(s, t[last_t], a[last_a])) {
				a[to--] = a[last_a--];
				wins_a++;
				wins_b = 0;
				if (--na == 0) goto succeed;
			} else {
				a[to--] = t[last_t--];
				wins_b++;
				wins_a = 0;
				if (--nb == 1) goto copy_a;
			}
		}
		min_gallop++;
		do {
			min_gallop = eased(s, min_gallop);
			wins_a = na - gallop_right(s, &a[base_a], t[last_t], na, na - 1);
			to -= wins_a;
			last_a -= wins_a;
			na -= wins_a;
			move(&a[to + 1], &a[last_a + 1], wins_a);
			if (wins_a > 0 && na == 0) goto succeed;
			a[to--] = t[last_t--];
			if (--nb == 1) goto copy_a;
			wins_b = nb - gallop_left(s, t, a[last_a], nb, nb - 1);
			to -= wins_b;
			last_t -= wins_b;
			nb -= wins_b;
			move(&a[to + 1], &t[last_t + 1], wins_b);
			if (wins_b > 0 && nb == 1) goto copy_a;
			if (wins_b > 0 && nb == 0) goto succeed;
			a[to--] = a[last_a--];
			if (--na == 0) goto succeed;
		} while (wins_a >= GALLOP_WINS || wins_b >= GALLOP_WINS);
		s->min_gallop = ++min_gallop;
	}
succeed:
	if (nb > 0) move(&a[to - (nb - 1)], t, nb);
	return;
copy_a:
	to -= na;
	last_a -= na;
	move(&a[to + 1], &a[last_a + 1], na);
	a[to] = t[last_t];
}

static void merge_at(Sort *s, int i) {
	int base_a = s->runs[i].base, na = s->runs[i].length;
	int base_b = s->runs[i + 1].base, nb = s->runs[i + 1].length;
	s->runs[i].length = na + nb;
	if (i == s->run_count - 3) s->runs[i + 1] = s->runs[i + 2];
	s->run_count--;
	/* What's already in its place at either end needn't be merged. */
	int skip = gallop_right(s, &s->a[base_a], s->a[base_b], na, 0);
	base_a += skip;
	na -= skip;
	if (na == 0) return;
	nb = gallop_left(s, &s->a[base_b], s->a[base_a + na - 1], nb, nb - 1);
	if (nb == 0) return;
	if (na <= nb) merge_low(s, base_a, na, base_b, nb);
	else merge_high(s, base_a, na, base_b, nb);
}

static bool in_order(const Sort *s, int n) {
	return n < 2 || s->runs[n - 2].length > s->runs[n - 1].length + s->runs[n].length;
}

static void collapse(Sort *s, bool all) {
	while (s->run_count > 1) {
		int n = s->run_count - 2;
		bool uneven = !in_order(s, n + 1) || !in_order(s, n);
		if (!all && !uneven && s->runs[n].length > s->runs[n + 1].length) return;
		if ((all || uneven) && n > 0 && s->runs[n - 1].length < s->runs[n + 1].length) n--;
		merge_at(s, n);
	}
}

void v8_sort(int *items, int n, double (*compare)(void *ctx, int a, int b), void *ctx) {
	if (n < 2) return;
	Sort s = {.a = items, .compare = compare, .ctx = ctx, .min_gallop = GALLOP_WINS};
	s.temp = malloc((size_t)n * sizeof(int));
	if (!s.temp) exit(3);
	int rest = 0, min_run = n;
	for (; min_run >= 64; min_run >>= 1) rest |= min_run & 1;
	min_run += rest;
	for (int low = 0; low < n;) {
		int length = count_run(&s, low, n);
		if (length < min_run) {
			int forced = min_run < n - low ? min_run : n - low;
			insert_sort(&s, low, low + length, low + forced);
			length = forced;
		}
		s.runs[s.run_count].base = low;
		s.runs[s.run_count++].length = length;
		collapse(&s, false);
		low += length;
	}
	collapse(&s, true);
	free(s.temp);
}
