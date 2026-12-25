#include "geom.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define CHUNK (256 * 1024)

typedef struct Chunk {
	struct Chunk *next;
	size_t used, size;
	_Alignas(16) char data[];
} Chunk;

struct Arena {
	Chunk *first;
};

/* The tests see a write past the end of anything in a chunk: what isn't given out may not be touched, and
 * there's some of that after each. */
#ifdef __SANITIZE_ADDRESS__
#include <sanitizer/asan_interface.h>
enum { ROOM_BETWEEN = 32 };
#else
#define ASAN_POISON_MEMORY_REGION(from, size)
#define ASAN_UNPOISON_MEMORY_REGION(from, size)
enum { ROOM_BETWEEN = 0 };
#endif

static void *must(void *memory) {
	if (!memory) exit(3);
	return memory;
}

Arena *arena_new(void) { return must(calloc(1, sizeof(Arena))); }

void *arena_alloc(Arena *arena, size_t size) {
	const size_t asked = size;
	size = ((size + 15) & ~(size_t)15) + ROOM_BETWEEN;
	Chunk *chunk = arena->first;
	if (!chunk || chunk->size - chunk->used < size) {
		size_t room = size > CHUNK ? size : CHUNK;
		chunk = must(calloc(1, sizeof(Chunk) + room));
		chunk->size = room;
		chunk->next = arena->first;
		arena->first = chunk;
		ASAN_POISON_MEMORY_REGION(chunk->data, room);
	}
	void *memory = chunk->data + chunk->used;
	chunk->used += size;
	ASAN_UNPOISON_MEMORY_REGION(memory, asked);
	(void)asked;
	return memory;
}

void arena_free(Arena *arena) {
	while (arena->first) {
		Chunk *next = arena->first->next;
		free(arena->first);
		arena->first = next;
	}
	free(arena);
}

void polys_add(Arena *arena, Polys *polys, const Vec *points, int count) {
	if (polys->n == polys->cap) {
		int cap = polys->cap ? polys->cap * 2 : 64;
		Poly *grown = arena_alloc(arena, (size_t)cap * sizeof *grown);
		if (polys->n) memcpy(grown, polys->v, (size_t)polys->n * sizeof *grown);
		polys->v = grown;
		polys->cap = cap;
	}
	Poly poly = {arena_alloc(arena, (size_t)count * sizeof(Vec)), count};
	if (count) memcpy(poly.p, points, (size_t)count * sizeof(Vec));
	polys->v[polys->n++] = poly;
}

static double side_of(Vec at, Vec on, Vec normal) {
	return (at.x - on.x) * normal.x + (at.y - on.y) * normal.y;
}

static int clip_into(Vec *kept, const Vec *p, int count, Vec on, Vec normal) {
	int n = 0;
	for (int i = 0; i < count; i++) {
		Vec a = p[i], b = p[(i + 1) % count];
		double side_a = side_of(a, on, normal), side_b = side_of(b, on, normal);
		if (side_a <= 0) kept[n++] = a;
		if ((side_a < 0) != (side_b < 0) && side_a != 0 && side_b != 0) {
			double t = side_a / (side_a - side_b);
			kept[n++] = (Vec){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
		}
	}
	return n;
}

int corners_tidy(Vec *p, int count) {
	const double closest = 0.01;
	int n = 0;
	for (int i = 0; i < count; i++)
		if (!n || hypot(p[i].x - p[n - 1].x, p[i].y - p[n - 1].y) > closest) p[n++] = p[i];
	if (n > 1 && hypot(p[0].x - p[n - 1].x, p[0].y - p[n - 1].y) <= closest) n--;
	return n;
}

int corners_clip(Vec *corners, int count, Vec on, Vec normal) {
	Vec few[64], *before = count <= 64 ? few : malloc((size_t)count * sizeof(Vec));
	must(before);
	memcpy(before, corners, (size_t)count * sizeof(Vec));
	int n = clip_into(corners, before, count, on, normal);
	if (before != few) free(before);
	return n;
}

int corners_in_box(Vec *corners, int count, double w, double h) {
	count = corners_clip(corners, count, (Vec){0, 0}, (Vec){-1, 0});
	count = corners_clip(corners, count, (Vec){w, 0}, (Vec){1, 0});
	count = corners_clip(corners, count, (Vec){0, 0}, (Vec){0, -1});
	count = corners_clip(corners, count, (Vec){0, h}, (Vec){0, 1});
	return corners_tidy(corners, count);
}

Poly poly_clip(Arena *arena, Poly poly, Vec on, Vec normal) {
	Poly kept = {arena_alloc(arena, (size_t)poly.n * 2 * sizeof(Vec)), 0};
	kept.n = clip_into(kept.p, poly.p, poly.n, on, normal);
	return kept;
}

Poly poly_in_box(Arena *arena, Poly poly, double w, double h) {
	poly = poly_clip(arena, poly, (Vec){0, 0}, (Vec){-1, 0});
	poly = poly_clip(arena, poly, (Vec){w, 0}, (Vec){1, 0});
	poly = poly_clip(arena, poly, (Vec){0, 0}, (Vec){0, -1});
	poly = poly_clip(arena, poly, (Vec){0, h}, (Vec){0, 1});
	poly.n = corners_tidy(poly.p, poly.n);
	return poly;
}

double poly_signed_area(Poly poly) {
	double twice = 0;
	for (int i = 0; i < poly.n; i++) {
		Vec a = poly.p[i], b = poly.p[(i + 1) % poly.n];
		twice += a.x * b.y - b.x * a.y;
	}
	return twice / 2;
}

double poly_area(Poly poly) { return fabs(poly_signed_area(poly)); }
