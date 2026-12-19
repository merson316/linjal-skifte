#ifndef GEOM_H
#define GEOM_H
#include <stddef.h>

typedef struct {
	double x, y;
} Vec;

typedef struct {
	Vec *p;
	int n;
} Poly;

typedef struct {
	Poly *v;
	int n, cap;
} Polys;

/* Everything made for one pattern is allocated here and freed at once. Memory starts as
 * zeroes. Running out of memory ends the process with code 3. */
typedef struct Arena Arena;
Arena *arena_new(void);
void *arena_alloc(Arena *arena, size_t size);
void arena_free(Arena *arena);

void polys_add(Arena *arena, Polys *polys, const Vec *points, int count); /* copies the points */

/* What's left of an outline on the side of a line that `normal` points away from. */
Poly poly_clip(Arena *arena, Poly poly, Vec on, Vec normal);
Poly poly_in_box(Arena *arena, Poly poly, double w, double h);
double poly_area(Poly poly);

#endif
