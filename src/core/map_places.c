#include <stdlib.h>
#include <string.h>

#include "map_parts.h"

/* Where people have settled on a land, and how they get from one place to the next, as Linjal's patternMapPlaces.ts has it. */

#define STEEP 26

void map_names(char (*names)[NAME_ROOM], double seed, int count) {
	static const char FIRST[][4] = {"Ald", "Bru", "Hol", "Kes", "Mar", "Osk", "Tor", "Vin", "Eld", "Fen", "Ras", "Lun"};
	static const char LAST[][6] = {"by", "ness", "holt", "wick", "vik", "mark", "ford", "stead", "dal", "mere"};
	uint8_t all[MOST_NAMES];
	Rng rng = rng_make(seed * 97 + 13);
	for (int i = 0; i < MOST_NAMES; i++) all[i] = (uint8_t)i;
	for (int i = MOST_NAMES - 1; i > 0; i--) {
		const int j = (int)(rng_next(&rng) * (i + 1));
		const uint8_t one = all[i];
		all[i] = all[j], all[j] = one;
	}
	for (int i = 0; i < count; i++) strcpy(names[i], FIRST[all[i] / 10]), strcpy(names[i] + 3, LAST[all[i] % 10]);
}

typedef struct {
	int node;
	double key;
} Waiting;

typedef struct {
	int at;
	double bad;
} Site;

static int best_first(const void *a, const void *b) {
	const Site *one = a, *other = b;
	return one->bad != other->bad ? (one->bad > other->bad ? 1 : -1) : one->at - other->at;
}

static int node_at(const Net *net, Vec at) {
	return (int)fmin(fmax(js_round((at.y - net->top) / net->step), 2), net->rows - 3) * net->columns +
		(int)fmin(fmax(js_round((at.x - net->left) / net->step), 2), net->columns - 3);
}

/* The cheapest way over the net. With `used`, it's cheaper along what others have come by, and is added to that. */
static Poly find(const Places *places, int from, int to, double steep, uint8_t *used) {
	static const int8_t STEPS[8][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}, {2, 1}, {2, -1}, {1, 2}, {1, -2}};
	const Land *land = places->land;
	const Net *net = &land->net;
	const int columns = net->columns, count = columns * net->rows;
	Arena *scratch = arena_new();
	double *cost = arena_alloc(scratch, (size_t)count * sizeof *cost);
	int *before = arena_alloc(scratch, (size_t)count * sizeof *before), size = 0, room = count;
	uint8_t *is_done = arena_alloc(scratch, (size_t)count);
	Waiting *heap = arena_alloc(scratch, (size_t)room * sizeof *heap);
	for (int i = 0; i < count; i++) cost[i] = 1e12, before[i] = -1;
	cost[from] = 0;
	heap[size++] = (Waiting){from, 0};
	while (size > 0) {
		const int i = heap[0].node;
		const Waiting last = heap[--size];
		int at = 0;
		for (int next; (next = 2 * at + 1) < size; at = next) {
			if (next + 1 < size && heap[next + 1].key < heap[next].key) next++;
			if (last.key <= heap[next].key) break;
			heap[at] = heap[next];
		}
		heap[at] = last;
		if (i == to) break;
		if (is_done[i]) continue;
		is_done[i] = 1;
		for (int k = 0; k < 16; k++) {
			const int way = k & 1 ? -1 : 1, dx = STEPS[k / 2][0] * way, dy = STEPS[k / 2][1] * way, nx = i % columns + dx, ny = i / columns + dy;
			if (nx < 1 || ny < 1 || nx >= columns - 1 || ny >= net->rows - 1) continue;
			const int j = ny * columns + nx;
			const double length = sqrt(dx * dx + dy * dy), rise = (land->heights[j] - land->heights[i]) / (length * net->step) * 100;
			const double each = length * (1 + rise * rise * steep + (land->heights[j] <= 0.004 ? 40 : 0) + (land->flows[j] > 6 ? 2.5 : 0)) *
				(used && used[j] ? 0.35 : 1);
			if (!(cost[i] + each < cost[j])) continue;
			cost[j] = cost[i] + each, before[j] = i;
			const double gx = to % columns - nx, gy = to / columns - ny, key = cost[j] + sqrt(gx * gx + gy * gy) * 0.35;
			if (size == room) {
				Waiting *grown = arena_alloc(scratch, (size_t)(room *= 2) * sizeof *grown);
				memcpy(grown, heap, (size_t)size * sizeof *heap);
				heap = grown;
			}
			int on = size++;
			for (; on > 0 && heap[(on - 1) >> 1].key > key; on = (on - 1) >> 1) heap[on] = heap[(on - 1) >> 1];
			heap[on] = (Waiting){j, key};
		}
	}
	Poly line = {0};
	for (int at = to; at >= 0; at = before[at]) line.n++;
	line.p = arena_alloc(places->arena, (size_t)line.n * sizeof(Vec));
	for (int at = to, i = line.n - 1; at >= 0; at = before[at], i--) {
		line.p[i] = net_place(net, at);
		if (used) used[at] = 1;
	}
	arena_free(scratch);
	for (int pass = 0; pass < 6; pass++) {
		Vec last = line.p[0];
		for (int i = 1; i < line.n - 1; i++) {
			const Vec here = line.p[i], next = line.p[i + 1];
			line.p[i] = (Vec){(last.x + 2 * here.x + next.x) / 4, (last.y + 2 * here.y + next.y) / 4};
			last = here;
		}
	}
	return line;
}

Poly way_to(const Places *places, Vec from, Vec to, double steep) {
	return find(places, node_at(&places->land->net, from), node_at(&places->land->net, to), steep, NULL);
}

static double far_squared(Vec a, Vec b) { return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y); }

/* Near water, but not in it, on ground that's as good as level. */
static void settle(Places *places, double width, double height, Rng *rng, double seed, const Vec *own, int own_count) {
	const Land *land = places->land;
	const Net *net = &land->net;
	const int columns = net->columns, count = columns * net->rows;
	const double *heights = land->heights;
	Arena *scratch = arena_new();
	int *near = arena_alloc(scratch, (size_t)count * sizeof *near), *queue = arena_alloc(scratch, (size_t)count * sizeof *queue), waiting = 0, good = 0;
	for (int i = 0; i < count; i++) {
		near[i] = 99;
		if (land->flows[i] > 5 || heights[i] <= 0) near[i] = 0, queue[waiting++] = i;
	}
	for (int k = 0; k < waiting; k++)
		for (int way = 0; way < 4; way++) {
			const int i = queue[k], j = i + (way < 2 ? 1 : columns) * (way & 1 ? -1 : 1);
			if (j >= 0 && j < count && near[j] > near[i] + 1) near[j] = near[i] + 1, queue[waiting++] = j;
		}
	Site *sites = arena_alloc(scratch, (size_t)count * sizeof *sites);
	for (int r = 2; r < net->rows - 2; r++)
		for (int c = 2; c < columns - 2; c++) {
			const int i = r * columns + c;
			const Vec at = net_place(net, i);
			const double thrown = rng_next(rng);
			if (!(fabs(at.x) < width / 2 - 34 && fabs(at.y) < height / 2 - 26 && heights[i] > 0.012 && near[i] >= 2)) continue;
			const double dx = heights[i + 1] - heights[i - 1], dy = heights[i + columns] - heights[i - columns];
			sites[good++] = (Site){i, sqrt(dx * dx + dy * dy) / net->step * 50 * 2.4 + fmin(fabs(near[i] * net->step - 26) / 300, 0.3) + thrown * 0.2};
		}
	qsort(sites, (size_t)good, sizeof *sites, best_first);
	int n = 0;
	for (; n < own_count; n++) places->towns[n].at = own[n];
	const double apart = fmin(150, sqrt(width * height / 14));
	for (int k = 0; k < good && n < MOST_TOWNS - MOST_MAP_PIECES + own_count; k++) {
		const Vec at = net_place(net, sites[k].at);
		/* The first few keep well apart; those after settle between them. */
		const double least = n < 7 ? apart : apart * 0.62;
		bool is_apart = true;
		for (int i = 0; i < n && is_apart; i++) is_apart = far_squared(at, places->towns[i].at) > least * least;
		if (is_apart) places->towns[n++].at = at;
	}
	arena_free(scratch);
	char names[MOST_TOWNS][NAME_ROOM];
	map_names(names, seed, n);
	for (int i = 0; i < n; i++) strcpy(places->towns[i].name, names[i]), places->towns[i].rank = i == 0 ? 2 : i < 4;
	places->town_count = n;
}

void places_make(Places *places, Arena *arena, const Land *land, double width, double height, double seed, const Vec *own, int own_count) {
	*places = (Places){.arena = arena, .land = land};
	const Net *net = &land->net;
	Rng rng = rng_make(seed * 31 + 77);
	settle(places, width, height, &rng, seed, own, own_count);
	const Town *towns = places->towns;
	uint8_t *used = arena_alloc(arena, (size_t)net->columns * (size_t)net->rows);
	int nodes[MOST_TOWNS];
	for (int i = 0; i < places->town_count; i++) nodes[i] = node_at(net, towns[i].at);
	/* Out over the map's sides from the largest town, then each town to the nearest before it. */
	Vec sides[4] = {{-width * 0.6, 0}, {width * 0.6, 0}, {0, height * 0.6}, {0, -height * 0.6}};
	for (int i = 0; i < 4; i++) {
		const double off = (rng_next(&rng) - 0.5) * (i < 2 ? height : width) * 0.7;
		if (i < 2) sides[i].y = off;
		else sides[i].x = off;
	}
	for (int i = 0; i < 2 && places->town_count; i++) {
		if (!(land_height(land, sides[i].x, sides[i].y) > 0)) continue;
		const Poly line = find(places, nodes[0], node_at(net, sides[i]), STEEP, used);
		line.p[0] = towns[0].at;
		places->roads[places->road_count++] = (Road){line, true};
	}
	for (int i = 1; i < places->town_count; i++) {
		int nearest = 0;
		for (int j = 1; j < i; j++)
			if (far_squared(towns[i].at, towns[j].at) < far_squared(towns[i].at, towns[nearest].at)) nearest = j;
		Poly line = find(places, nodes[i], nodes[nearest], STEEP, used);
		if (line.n < 2) line = (Poly){arena_alloc(arena, 2 * sizeof(Vec)), 1};
		line.p[0] = towns[i].at;
		line.p[line.n - 1] = towns[nearest].at;
		places->roads[places->road_count++] = (Road){line, i < 5 + own_count};
	}
	if (places->town_count > 1) {
		const int ends[] = {node_at(net, sides[0]), nodes[0], nodes[1], node_at(net, sides[2])};
		Poly parts[3], *whole = &places->railways[0];
		for (int i = 0; i < 3; i++) parts[i] = find(places, ends[i], ends[i + 1], STEEP * 2.4, NULL), whole->n += parts[i].n - (i > 0);
		Vec *to = whole->p = arena_alloc(arena, (size_t)whole->n * sizeof(Vec));
		for (int i = 0; i < 3; i++) {
			memcpy(to, parts[i].p + (i > 0), (size_t)(parts[i].n - (i > 0)) * sizeof(Vec));
			to += parts[i].n - (i > 0);
		}
		places->railways[1] = find(places, node_at(net, sides[3]), node_at(net, sides[1]), STEEP * 2.4, NULL);
		places->railway_count = 2;
	}
	places->patches = noise_make(arena, seed + 71, 200, 0.55), places->bushes = noise_make(arena, seed + 72, 46, 0.5);
}

double wood_at(const Places *places, double x, double y) {
	return (noise_at(&places->patches, x, y) - 0.5) * 2.4 + (noise_at(&places->bushes, x, y) - 0.5) * 0.8 -
		fmax(0, land_height(places->land, x, y) - 0.5) * 2.2;
}
