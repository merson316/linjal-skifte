#include <stdlib.h>
#include <string.h>

#include "wireframe_parts.h"

/* Things as corners, lines and faces, and which part of a line faces hide, as Linjal's wireframe/mesh.ts and hiddenLines.ts. */

double place_long(Place a) {
	const double most = fmax(fmax(fabs(a.v[0]), fabs(a.v[1])), fabs(a.v[2]));
	double sum = 0, left = 0;
	for (int i = 0; most > 0 && i < 3; i++) {
		const double n = a.v[i] / most, add = n * n - left, next = sum + add;
		left = (next - sum) - add, sum = next;
	}
	return most > 0 ? sqrt(sum) * most : 1;
}
Place place_unit(Place a) {
	const double length = place_long(a);
	return (Place){{a.v[0] / length, a.v[1] / length, a.v[2] / length}};
}
Place place_between(Place a, Place b, double t) { return (Place){{LERP(a.v[0], b.v[0], t), LERP(a.v[1], b.v[1], t), LERP(a.v[2], b.v[2], t)}}; }
double place_dot(Place a, Place b) { return a.v[0] * b.v[0] + a.v[1] * b.v[1] + a.v[2] * b.v[2]; }

Place face_normal(const int *face, int count, const Place *spots) {
	Place made = {{0, 0, 0}};
	for (int i = 0; i < count; i++) {
		const double *a = spots[face[i]].v, *b = spots[face[(i + 1) % count]].v;
		made.v[0] += (a[1] - b[1]) * (a[2] + b[2]), made.v[1] += (a[2] - b[2]) * (a[0] + b[0]), made.v[2] += (a[0] - b[0]) * (a[1] + b[1]);
	}
	return place_unit(made);
}

static void *grown(Arena *arena, const void *old, int used, int *room, size_t size) {
	void *made = arena_alloc(arena, (size_t)(*room = *room ? *room * 2 : 64) * size);
	if (used) memcpy(made, old, (size_t)used * size);
	return made;
}

void corners_add(Arena *arena, Corners *to, int corner) {
	if (to->used == to->room) to->at = grown(arena, to->at, to->used, &to->room, sizeof *to->at);
	to->at[to->used++] = corner;
}

void corners_end(Arena *arena, Corners *to) {
	if (to->count == to->ends_room) to->ends = grown(arena, to->ends, to->count, &to->ends_room, sizeof *to->ends);
	to->ends[to->count++] = to->used;
}

Mesh mesh_grid(Arena *arena, int rows, int across, PlaceAt *at, const void *of, int wraps) {
	const int down = rows + !(wraps & WRAPS_ROWS), wide = across + !(wraps & WRAPS_ACROSS);
	Mesh mesh = {.spots = arena_alloc(arena, (size_t)down * (size_t)wide * sizeof(Place)), .spot_count = down * wide, .is_closed = wraps == (WRAPS_ROWS | WRAPS_ACROSS)};
	for (int i = 0; i < down * wide; i++) mesh.spots[i] = at(of, i / wide, i % wide);
	for (int row = 0; row < down; row++, corners_end(arena, &mesh.ways))
		for (int i = 0; i <= across; i++) corners_add(arena, &mesh.ways, row * wide + i % wide);
	for (int place = 0; place < wide; place++, corners_end(arena, &mesh.ways))
		for (int i = 0; i <= rows; i++) corners_add(arena, &mesh.ways, i % down * wide + place);
	for (int i = 0; i < rows * across; i++, corners_end(arena, &mesh.faces)) {
		const int row = i / across * wide, below = (i / across + 1) % down * wide, place = i % across, next = (place + 1) % wide;
		corners_add(arena, &mesh.faces, row + place), corners_add(arena, &mesh.faces, row + next);
		corners_add(arena, &mesh.faces, below + next), corners_add(arena, &mesh.faces, below + place);
	}
	return mesh;
}

void mesh_join(Arena *arena, Mesh *to, const Mesh *more) {
	const int first = to->spot_count;
	if (to->spot_room < first + more->spot_count) {
		to->spot_room = first + more->spot_count; /* and as much again */
		to->spots = grown(arena, to->spots, first, &to->spot_room, sizeof *to->spots);
	}
	memcpy(&to->spots[first], more->spots, (size_t)more->spot_count * sizeof *to->spots);
	to->spot_count += more->spot_count;
	for (int k = 0; k < 2; k++) {
		const Corners *from = k ? &more->faces : &more->ways;
		Corners *into = k ? &to->faces : &to->ways;
		for (int i = 0; i < from->count; i++, corners_end(arena, into))
			for (int at = corners_from(from, i); at < from->ends[i]; at++) corners_add(arena, into, from->at[at] + first);
	}
	to->is_closed &= more->is_closed;
}

int known_as(Known *known, int64_t a, int64_t b, int64_t c, int next) {
	if (known->used * 2 >= known->room) {
		const Known old = *known;
		known->room = old.room ? old.room * 2 : 256, known->used = 0;
		known->v = arena_alloc(known->arena, known->room * sizeof *known->v);
		for (size_t i = 0; i < known->room; i++) known->v[i].value = -1;
		for (size_t i = 0; i < old.room; i++)
			if (old.v[i].value >= 0) known_as(known, old.v[i].key[0], old.v[i].key[1], old.v[i].key[2], old.v[i].value);
	}
	uint64_t hash = ((uint64_t)a * 0x9e3779b97f4a7c15u ^ (uint64_t)b) * 0xc2b2ae3d27d4eb4fu ^ (uint64_t)c;
	hash = (hash ^ hash >> 29) * 0x9e3779b97f4a7c15u;
	for (size_t i = (hash >> 32) & (known->room - 1);; i = (i + 1) & (known->room - 1)) {
		if (known->v[i].value < 0) {
			if (next < 0) return -1;
			known->v[i].key[0] = a, known->v[i].key[1] = b, known->v[i].key[2] = c, known->v[i].value = next;
			known->used++;
			return next;
		}
		if (known->v[i].key[0] == a && known->v[i].key[1] == b && known->v[i].key[2] == c) return known->v[i].value;
	}
}

/* The same with corners in one place made one, and lines drawn twice drawn once. */
Mesh mesh_weld(Arena *arena, const Mesh *mesh) {
	Mesh made = {.spots = arena_alloc(arena, (size_t)mesh->spot_count * sizeof(Place)), .is_closed = mesh->is_closed};
	Known spots = {.arena = arena}, drawn = {.arena = arena};
	int *to = arena_alloc(arena, (size_t)mesh->spot_count * sizeof *to), lines = 0;
	for (int i = 0; i < mesh->spot_count; i++) {
		int64_t key[3];
		for (int k = 0; k < 3; k++) key[k] = (int64_t)js_round(mesh->spots[i].v[k] * 1e5);
		to[i] = known_as(&spots, key[0], key[1], key[2], made.spot_count);
		if (to[i] == made.spot_count) made.spots[made.spot_count++] = mesh->spots[i];
	}
	for (int i = 0; i < mesh->ways.count; i++) {
		int last = -1, run = 0;
		for (int at = corners_from(&mesh->ways, i); at < mesh->ways.ends[i]; at++) {
			const int here = to[mesh->ways.at[at]];
			if (here == last) continue;
			if (last >= 0) {
				if (known_as(&drawn, last < here ? last : here, last < here ? here : last, 0, lines) == lines) lines++;
				else {
					if (run > 1) corners_end(arena, &made.ways);
					else made.ways.used -= run;
					run = 0;
				}
			}
			corners_add(arena, &made.ways, last = here), run++;
		}
		if (run > 1) corners_end(arena, &made.ways);
		else made.ways.used -= run;
	}
	for (int i = 0; i < mesh->faces.count; i++) {
		int last = -1, count = 0;
		for (int at = corners_from(&mesh->faces, i); at < mesh->faces.ends[i]; at++) {
			const int here = to[mesh->faces.at[at]];
			if (here != last) corners_add(arena, &made.faces, last = here), count++;
		}
		if (count > 1 && made.faces.at[made.faces.used - count] == last) made.faces.used--, count--;
		if (count > 2) corners_end(arena, &made.faces);
		else made.faces.used -= count;
	}
	return made;
}

/* --- What hides a line --- */

enum { CELLS = 48 }; /* across the picture and down, each with a list of the faces in it */

static double lifted(const Hiding *h, double w) { return w + h->clearly * w * w; }
static int cell_of(double value, double least, double most) { return (int)fmin(fmax(floor((value - least) / ((most - least) / CELLS)), 0), CELLS - 1); }

/* Each as three sides (a x + b y + c is over 0 inside) and what w is on it (d x + e y + f). */
void hiding_add(Hiding *h, Place a, Place b, Place c) {
	if (!h->first) {
		h->first = arena_alloc(h->arena, CELLS * CELLS * sizeof *h->first);
		for (int i = 0; i < CELLS * CELLS; i++) h->first[i] = -1;
	}
	const double area = (b.v[0] - a.v[0]) * (c.v[1] - a.v[1]) - (b.v[1] - a.v[1]) * (c.v[0] - a.v[0]), size = fabs(area);
	if (size < 1e-9) return;
	const Place corners[] = {a, area > 0 ? b : c, area > 0 ? c : b};
	const double left = fmin(a.v[0], fmin(b.v[0], c.v[0])), top = fmin(a.v[1], fmin(b.v[1], c.v[1]));
	const double right = fmax(a.v[0], fmax(b.v[0], c.v[0])), bottom = fmax(a.v[1], fmax(b.v[1], c.v[1]));
	if (right < h->least_x || left > h->most_x || bottom < h->least_y || top > h->most_y) return;
	if (h->count == h->room) {
		int room = h->room;
		h->flat = grown(h->arena, h->flat, h->count, &room, 12 * sizeof(double));
		h->room = room;
	}
	double *flat = &h->flat[h->count * 12];
	for (int k = 0; k < 3; k++) {
		const double *p = corners[k].v, *q = corners[(k + 1) % 3].v;
		flat[k * 3] = -(q[1] - p[1]), flat[k * 3 + 1] = q[0] - p[0], flat[k * 3 + 2] = (q[1] - p[1]) * p[0] - (q[0] - p[0]) * p[1];
	}
	/* The side across from a corner says how much of that corner a place has. */
	for (int k = 0; k < 3; k++)
		flat[9 + k] = (flat[3 + k] * corners[0].v[2] + flat[6 + k] * corners[1].v[2] + flat[k] * corners[2].v[2]) / size;
	const int from = cell_of(left, h->least_x, h->most_x), to = cell_of(right, h->least_x, h->most_x);
	const int last = cell_of(bottom, h->least_y, h->most_y);
	for (int row = cell_of(top, h->least_y, h->most_y); row <= last; row++)
		for (int place = from; place <= to; place++) {
			if (h->cells_used == h->cells_room) {
				int room = h->cells_room;
				h->next = grown(h->arena, h->next, h->cells_used, &room, sizeof *h->next);
				h->faces = grown(h->arena, h->faces, h->cells_used, &h->cells_room, sizeof *h->faces);
			}
			h->faces[h->cells_used] = h->count, h->next[h->cells_used] = h->first[row * CELLS + place];
			h->first[row * CELLS + place] = h->cells_used++;
		}
	h->count++;
}

#define MOST_WORK 2e8

void hiding_ready(Hiding *h) {
	h->asked = arena_alloc(h->arena, ((size_t)h->count + 1) * sizeof *h->asked);
	for (int i = 0; i < h->count; i++) h->asked[i] = -1;
}

static void cover(Hiding *h, const double *flat, Place from, Place to) {
	double start = 0, end = 1;
	for (int k = 0; k < 4; k++) {
		const double *side = &flat[k * 3];
		double first = side[0] * from.v[0] + side[1] * from.v[1] + side[2], last = side[0] * to.v[0] + side[1] * to.v[1] + side[2];
		if (k == 3) first -= lifted(h, from.v[2]), last -= lifted(h, to.v[2]);
		if (first <= 0 && last <= 0) return;
		if (first < 0) start = fmax(start, first / (first - last));
		else if (last < 0) end = fmin(end, first / (first - last));
	}
	if (end - start <= 1e-6) return;
	if (h->found_count == h->found_room) h->found = grown(h->arena, h->found, h->found_count, &h->found_room, sizeof *h->found);
	h->found[h->found_count++] = (Vec){start, end};
}

static int by_start(const void *a, const void *b) {
	const Vec *one = a, *other = b;
	return one->x != other->x ? (one->x < other->x ? -1 : 1) : one->y != other->y ? (one->y < other->y ? -1 : 1) : 0;
}

int hidden_in(Hiding *h, Place from, Place to) {
	h->found_count = 0;
	if (!h->first || h->work > MOST_WORK) return 0;
	const int mine = h->question++;
	const int left = cell_of(fmin(from.v[0], to.v[0]), h->least_x, h->most_x), right = cell_of(fmax(from.v[0], to.v[0]), h->least_x, h->most_x);
	const int bottom = cell_of(fmax(from.v[1], to.v[1]), h->least_y, h->most_y);
	for (int row = cell_of(fmin(from.v[1], to.v[1]), h->least_y, h->most_y); row <= bottom; row++)
		for (int place = left; place <= right; place++)
			for (int at = h->first[row * CELLS + place]; at >= 0; at = h->next[at]) {
				const int i = h->faces[at];
				h->work++;
				if (h->asked[i] == mine) continue;
				h->asked[i] = mine;
				cover(h, &h->flat[i * 12], from, to);
			}
	if (h->found_count > 1) qsort(h->found, (size_t)h->found_count, sizeof *h->found, by_start);
	int joined = 0;
	for (int i = 0; i < h->found_count; i++) {
		Vec *last = &h->found[joined - (joined > 0)];
		if (joined && h->found[i].x <= last->y + 1e-4) last->y = fmax(last->y, h->found[i].y);
		else h->found[joined++] = h->found[i];
	}
	return joined;
}

bool is_hidden(Hiding *h, Place spot) {
	const double x = spot.v[0], y = spot.v[1];
	if (!h->first || h->work > MOST_WORK) return false;
	for (int at = h->first[cell_of(y, h->least_y, h->most_y) * CELLS + cell_of(x, h->least_x, h->most_x)]; at >= 0; at = h->next[at]) {
		const double *flat = &h->flat[h->faces[at] * 12];
		bool over = true;
		h->work++;
		for (int k = 0; k < 12 && over; k += 3) over = flat[k] * x + flat[k + 1] * y + flat[k + 2] > (k == 9 ? lifted(h, spot.v[2]) : 0);
		if (over) return true;
	}
	return false;
}
