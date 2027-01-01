#include <string.h>

#include "metro_parts.h"

/* What lies under the lines of a Metro: rivers, and the zones round its middle, as plates or as bands. Linjal's metroGround.ts,
 * metroZones.ts and metroBands.ts. */

#define LEAST_SHARE 0.36 /* of the picture that the innermost zone takes up each way, at least */

static double dot_of(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }

Vec rails_middle(const Rails *o) {
	Vec sum = {0, 0};
	for (int i = 0; i < o->hub_count; i++) {
		const Vec at = rail_at(o, o->hubs[i].at.c, o->hubs[i].at.r);
		sum = (Vec){sum.x + at.x, sum.y + at.y};
	}
	return (Vec){sum.x / o->hub_count, sum.y / o->hub_count};
}

/* --- Rivers --- */

static double off_row(Vec at, const int8_t *step) {
	const double across = fabs(at.x * step[1] - at.y * step[0]), share = fmod(across, 1);
	return fmin(share, 1 - share);
}

void rails_river(const Rails *o, int index, Path *out) {
	enum { MOST_BENDS = 60, MOST_SPOTS = MOST_BENDS * 2 + 2 };
	static const Vec BETWEEN[] = {{0, 0.5}, {0.5, 0}, {0.5, 0.5}};
	const MetroRiver *river = &o->own->rivers[index];
	const double w = o->m->w, h = o->m->h, shorter = fmin(w, h), angle = river->angle / 360 * TAU, thick = river->width * shorter;
	int way = 0;
	double most = -INFINITY, alike[8], longs[8];
	const Vec corner = rail_at(o, 0, 0);
	for (int i = 0; i < o->ways; i++) {
		const Vec to = rail_at(o, o->lattice->steps[i][0], o->lattice->steps[i][1]);
		longs[i] = sqrt((to.x - corner.x) * (to.x - corner.x) + (to.y - corner.y) * (to.y - corner.y));
		most = fmax(most, alike[i] = o->headings[i].x * cos(angle) + o->headings[i].y * sin(angle));
	}
	while (!(alike[way] > most - 1e-9)) way++;
	/* By the spot that's the most between the rows running its way, and those it bends to. */
	const Node near = rail_near(o, (Vec){river->x * w, river->y * h});
	double score = -1;
	Vec middle = {0, 0};
	for (int i = 0; i < 3; i++) {
		const double one = off_row(BETWEEN[i], o->lattice->steps[way]) * 4 + off_row(BETWEEN[i], o->lattice->steps[(way + 1) % o->ways]) +
			off_row(BETWEEN[i], o->lattice->steps[(way + o->ways - 1) % o->ways]);
		if (one > score) score = one, middle = rail_at(o, near.c + BETWEEN[i].x, near.r + BETWEEN[i].y);
	}
	/* Each stretch is long enough for both banks to get round its bends. */
	const double least = fmax(fmax(thick * 1.7, shorter * 0.14), fmax(w, h) / MOST_BENDS), far = (w + h) * 1.2 + thick * 2;
	Rng random = rng_make(o->seed * 83 + index * 31 + 11);
	Vec arms[2][MOST_SPOTS];
	int counts[2] = {0};
	for (int arm = 0; arm < 2; arm++) {
		const int sense = arm ? -1 : 1;
		Vec at = middle;
		double gone = 0;
		int side = rng_next(&random) < 0.5 ? 1 : -1;
		while (river->bend > 0 && gone < far && counts[arm] < MOST_BENDS * 2) {
			const double straight = least * (1 + rng_next(&random) * 1.6), across = least * (0.6 + river->bend * (0.4 + rng_next(&random) * 0.9));
			for (int i = 0; i < 2; i++) {
				const int on = i ? around(way + side * sense, o->ways) : way;
				arms[arm][counts[arm]++] = at = moved_by(at, o->headings[on], ceil((i ? fmax(across, least) : straight) / longs[on] - HAIR) * longs[on] * sense);
			}
			side = rng_next(&random) < 0.75 ? -side : side;
			gone += straight;
		}
		arms[arm][counts[arm]++] = moved_by(at, o->headings[way], ceil(far / longs[way] - HAIR) * longs[way] * sense);
	}
	Vec course[MOST_SPOTS * 2], ways[MOST_SPOTS * 2];
	int n = 0;
	for (int i = counts[1] - 1; i >= 0; i--) course[n++] = arms[1][i];
	for (int i = 0; i < counts[0]; i++) course[n++] = arms[0][i];
	for (int i = 0; i < n - 1; i++) {
		const double x = course[i + 1].x - course[i].x, y = course[i + 1].y - course[i].y, length = sqrt(x * x + y * y), by = length ? length : 1;
		ways[i] = (Vec){x / by, y / by};
	}
	for (int bank = 0; bank < 2; bank++) {
		const double off = bank ? -thick / 2 : thick / 2;
		Path line = {0}, rounded = {0};
		for (int i = 0; i < n; i++) {
			const Vec a = ways[i ? i - 1 : 0], b = ways[i < n - 1 ? i : n - 2];
			const double both = 1 + a.x * b.x + a.y * b.y;
			path_add(o->m, &line, (Vec){course[i].x - (a.y + b.y) * off / both, course[i].y + (a.x + b.x) * off / both});
		}
		line_rounded(o->m, &line, thick * 0.75, 12, &rounded);
		for (int i = 0; i < rounded.n; i++) path_add(o->m, out, rounded.p[bank ? rounded.n - 1 - i : i]);
	}
}

/* --- Plates, whose straight sides run the lattice's ways --- */

typedef struct {
	int out; /* which way is out of it */
	double far;
} Side;

static void corners_between(const Side *sides, int count, const Vec *outs, Vec *corners) {
	for (int i = 0; i < count; i++) {
		const Side next = sides[(i + 1) % count];
		const Vec a = outs[sides[i].out], b = outs[next.out];
		const double both = a.x * b.y - a.y * b.x;
		corners[i] = (Vec){(sides[i].far * b.y - next.far * a.y) / both, (next.far * a.x - sides[i].far * b.x) / both};
	}
}

static void lay_plates(const Rails *o, Path *zones) {
	const Metro *own = o->own;
	Vec outs[8], ways[8];
	double rows[8];
	const Vec corner = rail_at(o, 0, 0);
	for (int i = 0; i < o->ways; i++) {
		const Vec to = rail_at(o, o->lattice->steps[i][0], o->lattice->steps[i][1]);
		ways[i] = (Vec){to.x - corner.x, to.y - corner.y}, outs[i] = (Vec){o->headings[i].y, -o->headings[i].x}, rows[i] = INFINITY;
	}
	for (int i = 0; i < o->ways * o->ways; i++) {
		const double apart = fabs(dot_of(ways[i % o->ways], outs[i / o->ways]));
		if (apart > 1e-6) rows[i / o->ways] = fmin(rows[i / o->ways], apart);
	}
	const Node near = rail_near(o, rails_middle(o));
	const Vec start = rail_at(o, near.c, near.r);
	Path inner = {0};
	for (int i = 0; i < o->hub_count + o->line_count; i++) {
		const Running *line = i < o->hub_count ? NULL : &o->lines[i - o->hub_count];
		for (int k = 0; k < (line ? line->plan.is_loop ? line->places.n : 0 : 1); k++) {
			const Node place = line ? line->places.v[k] : o->hubs[i].at;
			const Vec at = rail_at(o, place.c, place.r);
			path_add(o->m, &inner, (Vec){at.x - start.x, at.y - start.y});
		}
	}
	for (int zone = 0; zone < (int)own->zone_count; zone++) {
		Rng random = rng_make(o->seed * 101 + zone * 37 + 23);
		const double ring = own->zone_stops * o->step * (zone ? 1 : 0.5);
		Side sides[8];
		Vec corners[8];
		int count = o->ways;
		for (int i = 0; i < count; i++) {
			const double least = zone ? 0 : (fabs(outs[i].x) * o->m->w + fabs(outs[i].y) * o->m->h) * LEAST_SHARE * 0.5, rolled = rng_next(&random);
			double reach = least - ring;
			for (int k = 0; k < inner.n; k++) reach = fmax(reach, dot_of(inner.p[k], outs[i]));
			const double far = reach + fmax(ring * (1 + (rolled * rolled * 3.2 - 0.6) * own->zone_variety), rows[i] * 0.9);
			/* Halfway between two rows of places, so it lies along no line. */
			sides[i] = (Side){i, (floor(far / rows[i] + HAIR) + 0.5) * rows[i]};
		}
		for (;;) {
			int shortest = -1;
			double least = 0;
			corners_between(sides, count, outs, corners);
			for (int i = 0; i < count; i++) {
				const int before = (i + count - 1) % count;
				const Vec out = outs[sides[i].out];
				const double length = (corners[before].x - corners[i].x) * out.y - (corners[before].y - corners[i].y) * out.x;
				/* A side can only go where those beside it still meet. */
				if (around(sides[(i + 1) % count].out - sides[before].out, o->ways) >= o->half) continue;
				if (shortest < 0 || length <= least - HAIR) shortest = i, least = length;
			}
			if (shortest < 0 || least >= 2.5 * o->step - HAIR) break;
			memmove(sides + shortest, sides + shortest + 1, (size_t)(--count - shortest) * sizeof *sides);
		}
		inner.n = 0;
		for (int i = 0; i < count; i++) path_add(o->m, &inner, corners[i]), path_add(o->m, &zones[zone], (Vec){corners[i].x + start.x, corners[i].y + start.y});
	}
}

/* --- Bands, whose edges step between the places lines stop --- */

/* The longest outline round the places that are in, told in halves of a place. */
static Nodes outline_of(const Rails *o, const uint8_t *is_in, int columns, int rows) {
	Arena *scratch = arena_new();
	const int across = columns * 2, all = across * rows * 2;
	/* By where an edge comes in to a patch of the lattice: where it goes out, and by way of which place. */
	int *next = arena_alloc(scratch, (size_t)all * sizeof *next), *by = arena_alloc(scratch, (size_t)all * sizeof *by), *starts = arena_alloc(scratch, (size_t)all * sizeof *starts), count = 0;
	const int sides = o->ways == 6 ? 3 : 4, patches = o->ways == 6 ? 2 : 1;
	for (int i = 0; i < (rows - 1) * (columns - 1) * patches; i++) {
		static const int8_t CORNERS[3][4][2] = {{{0, 0}, {1, 0}, {1, 1}, {0, 1}}, {{0, 0}, {1, 0}, {0, 1}}, {{1, 0}, {1, 1}, {0, 1}}};
		const int8_t(*corners)[2] = CORNERS[patches > 1 ? 1 + i % 2 : 0];
		const int c = i / patches % (columns - 1), r = i / patches / (columns - 1);
		bool has[4];
		for (int k = 0; k < sides; k++) has[k] = is_in[(r + corners[k][1]) * columns + c + corners[k][0]];
		for (int k = 0; k < sides; k++) {
			if (!has[k] || has[(k + 1) % sides]) continue;
			int out = k, ends[2];
			do out = (out + sides - 1) % sides;
			while (has[out] || !has[(out + 1) % sides]);
			for (int e = 0; e < 2; e++) {
				const int from = e ? out : k, to = (from + 1) % sides;
				ends[e] = (r * 2 + corners[from][1] + corners[to][1]) * across + c * 2 + corners[from][0] + corners[to][0];
			}
			next[ends[0]] = ends[1];
			/* On a square lattice edges turn whole corners, so they go by the middle of the patch. */
			by[ends[0]] = o->ways == 4 ? (r * 2 + 1) * across + c * 2 + 1 : 0;
			starts[count++] = ends[0];
		}
	}
	int *outline = arena_alloc(scratch, (size_t)(count * 2 + 1) * sizeof *outline), *longest = arena_alloc(scratch, (size_t)(count * 2 + 1) * sizeof *longest), most = 0;
	for (int i = 0; i < count; i++) {
		int n = 0;
		for (int at = starts[i]; next[at];) {
			const int on = next[at];
			next[at] = 0;
			if (by[at]) outline[n++] = by[at];
			outline[n++] = on, at = on;
		}
		if (n <= most) continue;
		int *const kept = longest;
		longest = outline, outline = kept, most = n;
	}
	Nodes left = {arena_alloc(o->m->arena, (size_t)(most + 1) * sizeof(Node)), 0};
	for (int i = 0; i < most; i++) {
		const int at = longest[i], a = longest[(i + most - 1) % most], b = longest[(i + 1) % most], x = at % across, y = at / across;
		if ((x - a % across) * (b / across - y) != (y - a / across) * (b % across - x)) left.v[left.n++] = (Node){x, y};
	}
	arena_free(scratch);
	return left;
}

static void lay_bands(const Rails *o, Path *zones) {
	enum { MOST_ZONES = 8, WAVES = 3 };
	const Metro *own = o->own;
	const int count = (int)own->zone_count;
	const Vec down = o->lattice->down;
	const Node middle = rail_near(o, rails_middle(o));
	const double wide = o->m->w / o->step, tall = o->m->h / o->step, c = fabs(o->turn.x), s = fabs(o->turn.y), share = 1 + fmin(c, s);
	double reach[2] = {(wide * c + tall * s) / share * LEAST_SHARE * 0.5, (wide * s + tall * c) / share * LEAST_SHARE * 0.5};
	for (int i = 0; i < o->hub_count; i++) {
		const int x = o->hubs[i].at.c - middle.c, y = o->hubs[i].at.r - middle.r;
		reach[0] = fmax(reach[0], fabs(x + y * down.x) + 1), reach[1] = fmax(reach[1], fabs(y * down.y) + 1);
	}
	Rng random = rng_make(o->seed * 103 + 41);
	struct {
		double lies, starts, often;
	} waves[WAVES], uneven[MOST_ZONES];
	/* Gentle waves over the map, which make an edge step in and out. */
	for (int i = 0; i < WAVES; i++) waves[i].lies = rng_next(&random) * TAU, waves[i].starts = rng_next(&random) * TAU, waves[i].often = 0.7 + rng_next(&random) * 0.5;
	for (int i = 0; i < count; i++) uneven[i].lies = rng_next(&random) * TAU, uneven[i].often = 0.45 + rng_next(&random) * 0.4;
	/* Room for every band and a place round it, past the picture too, so that each closes. */
	const double past = count * own->zone_stops * 1.9 + 4;
	const int half_rows = (int)ceil((reach[1] + past) / down.y - HAIR), half_columns = (int)ceil(reach[0] + past + half_rows * down.x - HAIR);
	const int columns = half_columns * 2 + 1, rows = half_rows * 2 + 1, all = columns * rows;
	Arena *scratch = arena_new();
	uint8_t *within[MOST_ZONES], *inner = NULL, *is_hub = arena_alloc(scratch, (size_t)all);
	for (int i = 0; i < count; i++) within[i] = arena_alloc(scratch, (size_t)all);
	for (int i = 0; i < o->hub_count * (o->ways + 1); i++) {
		const Node hub = o->hubs[i / (o->ways + 1)].at;
		const int8_t *step = i % (o->ways + 1) ? o->lattice->steps[i % (o->ways + 1) - 1] : (const int8_t[]){0, 0};
		const int at = (hub.r - middle.r + half_rows + step[1]) * columns + hub.c - middle.c + half_columns + step[0];
		if (at >= 0 && at < all) is_hub[at] = 1;
	}
	for (int at = 0; at < all; at++) {
		const int column = at % columns, row = at / columns;
		if (!column || !row || column == columns - 1 || row == rows - 1) continue;
		const double x = column - half_columns + (row - half_rows) * down.x, y = (row - half_rows) * down.y, angle = atan2(y, x);
		double along[WAVES], out = 0;
		for (int i = 0; i < WAVES; i++) along[i] = (x * cos(waves[i].lies) + y * sin(waves[i].lies)) * waves[i].often + waves[i].starts;
		for (int zone = 0; zone < count; zone++) {
			if (zone) out += own->zone_stops * fmax(1 + cos(angle - uneven[zone].lies) * uneven[zone].often * own->zone_variety, 0.4);
			/* How square a band is: 2 would be an ellipse, and more is nearer to a box. */
			const double rx = reach[0] + out, ry = reach[1] + out, far = pow(pow(fabs(x) / rx, 2.8) + pow(fabs(y) / ry, 2.8), 1 / 2.8);
			double wave = 0;
			for (int i = 0; i < WAVES; i++) wave += sin(along[i] + zone * 1.7);
			within[zone][at] = (far - 1) * fmin(rx, ry) + wave * 0.32 * own->zone_variety < -HAIR;
		}
	}
	for (int zone = 0; zone < count; zone++) {
		const uint8_t *is_in = within[zone];
		uint8_t *even = arena_alloc(scratch, (size_t)all);
		for (int at = 0; at < all; at++) {
			const int column = at % columns, row = at / columns;
			even[at] = is_in[at];
			if (column && row && column < columns - 1 && row < rows - 1) {
				/* Bumps and dents of one place would be notches. */
				const int beside = is_in[at - 1] + is_in[at + 1] + is_in[at - columns] + is_in[at + columns];
				even[at] = beside >= 3 ? 1 : beside <= 1 ? 0 : is_in[at];
			}
			/* It goes at least a place round the zone inside it, and the first round every hub. */
			if (!inner) even[at] |= is_hub[at];
			for (int i = 0; inner && i < 9 && !even[at]; i++) {
				const int by = at + (i / 3 - 1) * columns + i % 3 - 1;
				even[at] = by >= 0 && by < all && inner[by];
			}
		}
		inner = even;
		const Nodes outline = outline_of(o, even, columns, rows);
		Path edge = {0}, rounded = {0};
		for (int i = -1; i <= outline.n && outline.n; i++) {
			const Node at = outline.v[(i + outline.n) % outline.n];
			path_add(o->m, &edge, rail_at(o, middle.c + at.c / 2.0 - half_columns, middle.r + at.r / 2.0 - half_rows));
		}
		line_rounded(o->m, &edge, o->step * 0.55, 6, &rounded);
		for (int i = 1; i < rounded.n - 1; i++) path_add(o->m, &zones[zone], rounded.p[i]);
	}
	arena_free(scratch);
}

Path *rails_zones(const Rails *o) {
	Path *zones = arena_alloc(o->m->arena, (size_t)o->own->zone_count * sizeof *zones);
	(o->own->zone_shape ? lay_bands : lay_plates)(o, zones);
	return zones;
}
