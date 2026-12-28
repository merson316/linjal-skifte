#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "map_parts.h"

/* The signs maps share: grids, borders, compasses, towns, railways, and what goes by, as Linjal's patternMapSigns.ts has them. */

enum { MOST_TREES = 14000 }; /* far more than any sheet of an ordinary size has room for: only the largest are thinned by it */
static const double FLAT = 0;

/* --- Grids --- */

/* Over land that's lifted off the paper, a line of the grid follows it. */
static void grid_line(Sheet *s, Vec from, Vec to, Rgba color, double width) {
	const int pieces = s->own->lift > 0 ? (int)ceil((fabs(to.x - from.x) + fabs(to.y - from.y)) / 14) : 1;
	Vec *spots = spots_for(s, pieces);
	for (int i = 0; i <= pieces; i++) spots[i] = (Vec){from.x + (to.x - from.x) * i / pieces, from.y + (to.y - from.y) * i / pieces};
	LINE(s, spots, pieces + 1, color, width);
}

static double grid_at(int lines, int i, double step) { return (i - lines + 0.5) * step; }

Grid draw_grid(Sheet *s, Rgba color, double apart, double width, int sort, bool has_numbers) {
	const double amount = share_of(s, MAP_GRID), half_x = s->width / 2, half_y = s->height / 2, step = fmax(apart * s->own->grid_spacing, 24);
	const Grid grid = {(int)floor(half_x / step + 0.5), (int)floor(half_y / step + 0.5), step};
	const int columns = grid.columns, rows = grid.rows;
	if (amount <= 0) return grid;
	const Rgba ink = see_through(color, between(amount, 0.12, 1));
	if (sort == SIGN_CROSSES)
		for (int i = 0; i < columns * 2 * rows * 2; i++) {
			const double x = grid_at(columns, i / (rows * 2), step), y = grid_at(rows, i % (rows * 2), step);
			grid_line(s, (Vec){x - 5, y}, (Vec){x + 5, y}, ink, width);
			grid_line(s, (Vec){x, y - 5}, (Vec){x, y + 5}, ink, width);
		}
	else {
		for (int i = 0; i < columns * 2; i++) grid_line(s, (Vec){grid_at(columns, i, step), -half_y}, (Vec){grid_at(columns, i, step), half_y}, ink, width);
		for (int i = 0; i < rows * 2; i++) grid_line(s, (Vec){-half_x, grid_at(rows, i, step)}, (Vec){half_x, grid_at(rows, i, step)}, ink, width);
	}
	for (int way = 0; way < 2 && sort == SIGN_TICKS; way++)
		for (int k = 0; k < (way ? rows : columns) * 2; k++)
			for (int i = 0; i * (step / 30) < (way ? s->width + step : s->height); i++) {
				const int across = way ? columns : rows;
				const double on = grid_at(way ? rows : columns, k, step), along = (across ? grid_at(across, 0, step) : 0) - step + i * (step / 30), by = i % 5 ? 2 : 4;
				if (way) grid_line(s, (Vec){along, on - by}, (Vec){along, on + by}, ink, width);
				else grid_line(s, (Vec){on - by, along}, (Vec){on + by, along}, ink, width);
			}
	if (!has_numbers) return grid;
	Rng rng = rng_named(s, 40);
	const int first = 12 + (int)(rng_next(&rng) * 50);
	const double inset = s->own->has_frame ? 48 : 12;
	char number[16];
	for (int i = 0; i < columns * 2; i++) {
		snprintf(number, sizeof number, "%d", first + i);
		WORDS(s, number, ((Vec){grid_at(columns, i, step) + 4, -half_y + inset}), color, .size = 11, .is_bold = true);
	}
	for (int i = 0; i < rows * 2; i++) {
		snprintf(number, sizeof number, "%d", first + 30 + rows * 2 - i);
		WORDS(s, number, ((Vec){-half_x + inset - 6, grid_at(rows, i, step) - 7}), color, .size = 11, .is_bold = true);
	}
	return grid;
}

/* --- The border --- */

static void add_box(Sheet *s, Polys *to, double x0, double y0, double x1, double y1) {
	polys_add(s->arena, to, (Vec[]){{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, 4);
}
static void line_box(Sheet *s, double x0, double y0, double x1, double y1, Rgba color, double width) {
	LINE(s, ((Vec[]){{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}), 4, color, width, .how = PEN_CLOSED, .level = &FLAT);
}
static void frame_words(Sheet *s, const char *words, double x, double y, Rgba color, double size, int align, int face, double turn) {
	pen_type(&s->pen, words, lifted_at(s, (Vec){x, y}, &FLAT), &(PenType){.color = color, .size = size * s->unit, .align = align, .face = face, .turn = turn});
}

/* With degrees along it, a plate with the map's name, and a scale. It lies flat on the paper, over land that's lifted off it. */
void draw_map_frame(Sheet *s, Rgba paper, Rgba ink) {
	const double half_x = s->width / 2, half_y = s->height / 2, x = half_x - 34, y = half_y - 34, inner = 28, w = 210, h = 74;
	Polys border = {0}, bars = {0}, plate = {0}, scale = {0};
	s->never_slips = true;
	add_box(s, &border, -half_x - 2, -half_y - 2, half_x + 2, half_y + 2), add_box(s, &border, -x, -y, x, y);
	AREA(s, &border, paper, .holes = (const bool[]){false, true}, .level = &FLAT);
	line_box(s, -x, -y, x, y, ink, 1.2);
	line_box(s, -x - 7, -y - 7, x + 7, y + 7, ink, 0.8);
	line_box(s, -x - inner + 8, -y - inner + 8, x + inner - 8, y + inner - 8, ink, 1.8);
	/* Every other degree is inked. */
	const int across = (int)floor(x * 2 / 46), down = (int)floor(y * 2 / 46);
	for (int i = 0; i < across; i += 2) {
		const double a = -x + i * x * 2 / across, b = -x + (i + 1) * x * 2 / across;
		add_box(s, &bars, a, -y - 6, b, -y - 1.4), add_box(s, &bars, a, y + 1.4, b, y + 6);
	}
	for (int i = 1; i < down; i += 2) {
		const double a = -y + i * y * 2 / down, b = -y + (i + 1) * y * 2 / down;
		add_box(s, &bars, -x - 6, a, -x - 1.4, b), add_box(s, &bars, x + 1.4, a, x + 6, b);
	}
	AREA(s, &bars, ink, .level = &FLAT);
	Rng rng = rng_named(s, 41), other = rng_named(s, 42);
	const int lat = 40 + (int)(rng_next(&rng) * 25), lon = (int)(rng_next(&other) * 30);
	char words[32];
	for (int i = 2; i < across; i += 4) {
		snprintf(words, sizeof words, "%d~%02d'E", lon + i / 6, i * 10 % 60);
		for (int side = -1; side <= 1; side += 2) frame_words(s, words, -x + i * x * 2 / across, side * (y + 14), ink, 8.5, TO_MIDDLE, FACE_TYPED, 0);
	}
	for (int i = 2; i < down; i += 4) {
		snprintf(words, sizeof words, "%d~%02d'N", lat + i / 6, i * 10 % 60);
		for (int side = -1; side <= 1; side += 2) frame_words(s, words, side * (x + 14), y - i * y * 2 / down, ink, 8.5, TO_MIDDLE, FACE_TYPED, side * 90);
	}
	/* The plate, in the corner where the least is lost under it. */
	const Places *places = places_of(s);
	const double x0 = -x, y0 = y - h;
	add_box(s, &plate, x0, y0, x0 + w, y);
	AREA(s, &plate, paper, ink, 1.2, .level = &FLAT);
	const int face = s->own->lettering == LETTERING_AUTO ? FACE_SERIF : s->own->lettering == LETTERING_TYPED ? FACE_TYPED : s->own->lettering;
	frame_words(s, places->town_count ? places->towns[0].name : "Eldmark", x0 + 12, y0 + 19, ink, 21, TO_LEFT, face, 0);
	snprintf(words, sizeof words, "SHEET %d   1:25 000", 4 + (int)(s->p->seed % 90));
	frame_words(s, words, x0 + 12, y0 + 40, ink, 8.5, TO_LEFT, FACE_TYPED, 0);
	for (int i = 0; i < 4; i++) add_box(s, &scale, x0 + 12 + i * 44, y0 + 52, x0 + 34 + i * 44, y0 + 56);
	AREA(s, &scale, ink, .level = &FLAT);
	line_box(s, x0 + 12, y0 + 52, x0 + 188, y0 + 56, ink, 0.8);
	for (int i = 0; i < 3; i++) frame_words(s, (const char *[]){"0", "1", "2 km"}[i], x0 + 12 + i * 88, y0 + 65, ink, 7.5, i, FACE_TYPED, 0);
	s->never_slips = false;
}

/* --- Compasses --- */

/* A star of eight points in two halves, light and dark, with a ring round it. */
void draw_compass_star(Sheet *s, Vec at, double radius, Rgba accent) {
	const Rgba ink = s->inks.ink;
	for (int k = 0; k < 2; k++)
		for (int half = 1; half >= -1; half -= 2) {
			Polys points = {0};
			for (int i = 0; i < 4; i++) {
				const double share = (k ? 0 : 1.0 / 8) + i / 4.0;
				polys_add(s->arena, &points, (Vec[]){at, out_from(at, share, radius * (k ? 1 : 0.62)), out_from(at, share + half / 8.0, radius * 0.2)}, 3);
			}
			AREA(s, &points, half > 0 ? s->inks.paper : k ? accent : ink, ink, 0.8);
		}
	for (int i = 0; i < 2; i++) LINE(s, ring_of(s, at, radius * (i ? 0.8 : 0.74), 64).p, 64, ink, i ? 0.6 : 1, .how = PEN_CLOSED);
	for (int i = 0; i < 4; i++)
		WORDS(s, ((const char *[]){"N", "E", "S", "W"}[i]), out_from(at, i / 4.0, radius * 1.18), ink, .size = radius * 0.24, .align = TO_MIDDLE, .face = LETTERING_SERIF);
	keep_off(s, at, radius * 1.3, radius * 1.3);
}

/* Two rings of degrees, the inner a few degrees off, as on a sea chart. */
void draw_compass_rose(Sheet *s, Vec at, double radius, Rgba color) {
	for (int k = 0; k < 2; k++) {
		const double off = k ? 0.012 : 0, own = radius * (k ? 0.66 : 1);
		LINE(s, ring_of(s, at, own, 72).p, 72, color, 0.8, .how = PEN_CLOSED);
		for (int i = 0; i < 72; i++) {
			const double length = i % 6 == 0 ? 0.13 : i % 2 == 0 ? 0.08 : 0.045;
			LINE(s, ((Vec[]){out_from(at, i / 72.0 + off, own), out_from(at, i / 72.0 + off, own - radius * length)}), 2, color, 0.7);
		}
		for (int i = 0; i < 12; i++) {
			char number[16];
			snprintf(number, sizeof number, k ? "%02d" : "%03d", k ? i * 3 : i * 30);
			WORDS(s, number, out_from(at, i / 12.0 + off, own - radius * 0.19), color, .size = radius * 0.085, .align = TO_MIDDLE);
		}
	}
	LINE(s, ((Vec[]){out_from(at, 0, radius * 1.16), out_from(at, 0.5, radius * 0.4)}), 2, color, 0.9);
	SHAPE(s, ((Vec[]){out_from(at, 0, radius * 1.2), out_from(at, 0.014, radius * 1.05), out_from(at, -0.014, radius * 1.05)}), 3, color);
	keep_off(s, at, radius * 1.1, radius * 1.1);
}

/* --- Towns, and what leads to them --- */

/* Houses in a cluster along a town's streets. */
void draw_houses(Sheet *s, Rgba color, double largest) {
	static const uint8_t MANY[] = {13, 26, 48};
	Town towns[MOST_TOWNS];
	Polys all = {0};
	const int count = towns_shown(s, towns);
	for (int i = 0; i < count; i++) {
		Rng rng = rng_named(s, 100 + i);
		const Vec at = towns[i].at, way = coral_turn(rng_next(&rng));
		const double reach = largest * (const double[]){0.62, 0.85, 1.15}[towns[i].rank];
		for (int k = 0; k < MANY[towns[i].rank]; k++) {
			double r[5];
			for (int j = 0; j < 5; j++) r[j] = rng_next(&rng);
			const bool is_cross = r[4] < 0.35;
			const double u = (r[0] - 0.5) * 2 * reach * (is_cross ? 0.5 : 1), v = (r[1] < 0.5 ? -1 : 1) * (3.4 + floor(r[1] * 3.9) * 2.6);
			const double x = is_cross ? v : u, y = is_cross ? u : v, w = 1.5 + r[2] * 2.4, h = 1.3 + r[3] * 1.3;
			const Vec spot = {at.x + x * way.x - y * way.y, at.y + x * way.y + y * way.x};
			if (!is_dry(s, spot)) continue;
			/* Each by itself, so the town's name can stand close without lying on any. */
			keep_off(s, spot, w * 0.8, w * 0.8);
			const Poly house = placed(s, (Vec[]){{-w, -h}, {w, -h}, {w, h}, {-w, h}}, 4, spot, 1, is_cross ? (Vec){-way.y, way.x} : way);
			polys_add(s->arena, &all, house.p, 4);
		}
		keep_off(s, at, reach * 0.55, reach * 0.55);
	}
	AREA(s, &all, color);
}

/* A line crossed by its sleepers, or in black and white. */
void draw_railways(Sheet *s, Rgba color, Rgba light, double width) {
	Poly *lines;
	const int count = railways_shown(s, &lines);
	for (int i = 0; i < count; i++) {
		const Poly line = lines[i];
		LINE(s, line.p, line.n, color, light.a ? width * 2 : width);
		if (light.a) LINE(s, line.p, line.n, light, width * 1.1, 5, 5);
		else
			for (Spaced on = {0}; spaced_along(&on, line.p, line.n, 8);)
				STROKE(s, on.spot.x - on.way.y * 3, on.spot.y + on.way.x * 3, on.spot.x + on.way.y * 3, on.spot.y - on.way.x * 3, color, 1);
	}
}

/* Main ones cased in a darker colour, and the rest as plain or dashed lines. */
int draw_roads(Sheet *s, const RoadInks *as, Road **roads) {
	Road *all;
	const int count = roads_shown(s, &all);
	const double width = as->width;
	for (int i = 0; i < count; i++) {
		const Poly line = all[i].spots;
		if (all[i].is_main) LINE(s, line.p, line.n, as->casing, width + 1.6, .how = PEN_ROUND);
		else if (as->minor_fill.a) LINE(s, line.p, line.n, as->minor, width * 0.62 + 1.2, .how = PEN_ROUND);
		else LINE(s, line.p, line.n, as->minor, fmax(width * 0.36, 0.9), as->dashes_minor ? 4 : 0, as->dashes_minor ? 2.6 : 0);
	}
	s->pen.areas++;
	for (int i = 0; i < count; i++) {
		const Poly line = all[i].spots;
		if (all[i].is_main) LINE(s, line.p, line.n, as->fill, width, .how = PEN_ROUND);
		else if (as->minor_fill.a) LINE(s, line.p, line.n, as->minor_fill, width * 0.62, .how = PEN_ROUND);
	}
	if (roads) *roads = all;
	return count;
}

/* --- Heights --- */

/* Tops worth a mark, the highest first, no two close together. */
int tops_on(const Sheet *s, int most, Vec *tops) {
	int count = 0;
	for (int i = 0; i < s->land.top_count && count < most; i++) {
		const Vec at = s->land.tops[i].at;
		bool is_apart = s->land.tops[i].height > s->sea + 0.03;
		for (int k = 0; k < count && is_apart; k++) is_apart = (tops[k].x - at.x) * (tops[k].x - at.x) + (tops[k].y - at.y) * (tops[k].y - at.y) > 3600;
		if (is_apart) tops[count++] = at;
	}
	return count;
}

void draw_tops(Sheet *s, Rgba color, int sort, double size, int most, bool in_feet) {
	const double amount = share_of(s, MAP_SYMBOLS);
	Vec tops[40], dots[40];
	Polys signs = {0};
	if (sort == TOP_DOT) lay_dots(s, NULL, 0, color, 3.4);
	if (amount > 0 && share_of(s, MAP_NAMES) > 0) ready_words(s, &(Words){color, s->inks.paper, .size = size, .face = LETTERING_PLAIN}, NULL);
	const int count = (int)ceil(tops_on(s, most, tops) * amount);
	for (int i = 0; i < count; i++) {
		const Vec at = tops[i];
		if (!has_room(s, at, 5, 5)) continue;
		keep_off(s, at, 5, 5);
		if (sort == TOP_DOT) lay_dots(s, &at, 1, color, 3.4);
		else {
			const Poly sign = placed(s, (Vec[]){{0, -4.6}, {4.4, 3.2}, {-4.4, 3.2}}, 3, at, 1, (Vec){1, 0});
			polys_add(s->arena, &signs, sign.p, 3);
		}
		char height[16];
		snprintf(height, sizeof height, "%d", in_feet ? (int)js_round(metres_at(s, at) * 3.28) : metres_at(s, at));
		LABEL(s, at, height, color, .size = size, .face = LETTERING_PLAIN);
	}
	if (sort == TOP_TRIANGLE) {
		AREA(s, &signs, color);
		return;
	}
	for (int i = 0; i < signs.n; i++) {
		LINE(s, signs.v[i].p, 3, color, 1.1, .how = PEN_CLOSED);
		dots[i] = (Vec){signs.v[i].p[0].x, signs.v[i].p[0].y + 5};
	}
	lay_dots(s, dots, signs.n, color, 1.4);
}

/* Where a field comes past each of some levels, down a few upright lines across the map. */
void draw_crossings(Sheet *s, const double *uprights, int count, ValueAt value_at, void *of, const double *levels, int level_count,
	void (*write)(Sheet *s, Vec at, double level, const Words *as), const Words *as) {
	const double step = 14, height = s->height;
	for (int i = 0; i < count; i++) {
		const double x = uprights[i] * s->width;
		double last = value_at(of, x, -height / 2);
		for (double y = step - height / 2; y < height / 2 - 8; y += step) {
			const double next = value_at(of, x, y);
			for (int k = 0; k < level_count; k++)
				if ((last < levels[k]) != (next < levels[k])) write(s, (Vec){x, y - step + step * (levels[k] - last) / (next - last)}, levels[k], as);
			last = next;
		}
	}
}

static void write_metres(Sheet *s, Vec at, double level, const Words *as) {
	char number[16];
	snprintf(number, sizeof number, "%d", metres_of(s, level));
	lay_words(s, number, at, as);
}
static double height_of(void *of, double x, double y) { return land_height(&((const Sheet *)of)->land, x, y); }

static int longest_first(const void *a, const void *b) {
	const Heavy *one = *(const Heavy *const *)a, *other = *(const Heavy *const *)b;
	return one->spots.n != other->spots.n ? other->spots.n - one->spots.n : one < other ? -1 : 1;
}

/* Numbers along the heavy contour lines, each turned as its line runs. */
void draw_contour_numbers(Sheet *s, const Heavy *heavy, int count, Rgba color, Rgba halo) {
	Words as = {color, halo, .size = 7.5, .align = TO_MIDDLE, .face = LETTERING_PLAIN};
	if (s->own->climb > 0) {
		/* Lines that climb take their numbers with them, along a few upright lines. */
		static const double UPRIGHTS[] = {-0.33, 0.02, 0.36};
		double levels[64];
		int found = 0;
		ready_words(s, &as, NULL);
		for (int i = 0; i < count; i++)
			if (!found || levels[found - 1] != heavy[i].level) levels[found++] = heavy[i].level;
		draw_crossings(s, UPRIGHTS, (int)fmin(js_round(share_of(s, MAP_NAMES) * 3), 3), height_of, s, levels, found, write_metres, &as);
		return;
	}
	const Heavy **wanted = arena_alloc(s->arena, (size_t)(count + 1) * sizeof *wanted);
	int found = 0;
	for (int i = 0; i < count; i++)
		if (heavy[i].spots.n > 30) wanted[found++] = &heavy[i];
	qsort(wanted, (size_t)found, sizeof *wanted, longest_first);
	const int shown = (int)js_round(14 * fmin(share_of(s, MAP_NAMES) * 1.2, 1));
	for (int i = 0; i < found && i < shown; i++)
		for (int k = 0; k < 4; k++) {
			Vec way;
			const Vec at = along_line(wanted[i]->spots.p, wanted[i]->spots.n, (const double[]){0.31, 0.62, 0.12, 0.8}[k], &way);
			if (!has_room(s, at, 13, 8)) continue;
			/* In steps of 15 degrees, so a turned digit is seldom a shape of its own. */
			as.turn = js_round(atan2(way.y, way.x) * 180 / M_PI / 15) * 15;
			as.turn = as.turn > 90 ? as.turn - 180 : as.turn < -90 ? as.turn + 180 : as.turn;
			keep_off(s, at, 13, 8);
			write_metres(s, at, wanted[i]->level, &as);
			break;
		}
}

/* --- What goes by --- */

/* In hundredths. */
static const int8_t PLANE[][2] = {{100, 0}, {62, 13}, {22, 14}, {-20, 95}, {-42, 95}, {-20, 14}, {-62, 10}, {-82, 38}, {-98, 38}, {-86, 0}, {-98, -38}, {-82, -38},
	{-62, -10}, {-20, -14}, {-42, -95}, {-20, -95}, {22, -14}, {62, -13}},
	SHIP[][2] = {{100, 0}, {55, 30}, {-80, 30}, {-95, 0}, {-80, -30}, {55, -30}}, ARROW[][2] = {{100, 0}, {-70, 70}, {-30, 0}, {-70, -70}},
	CARS[][2] = {{100, 24}, {-100, 24}, {-100, -24}, {100, -24}};
static const struct {
	const int8_t (*at)[2];
	int count;
} TRAVELERS[] = {{PLANE, 18}, {SHIP, 6}, {ARROW, 4}, {CARS, 4}};

void draw_travelers(Sheet *s, const Poly *lines, int count, int kind, Rgba color, double size, double each, Rgba rim) {
	Traveler going[MOST_TRAVELERS];
	Poly *through = arena_alloc(s->arena, (size_t)(count + 1) * sizeof *through);
	Polys dots = {0};
	int found = 0;
	for (int i = 0; i < count; i++)
		if (lines[i].n > 1) through[found++] = lines[i];
	const int many = travelers_on(s, through, found, each, going);
	const double width = rim.a ? 1.2 : 0;
	for (int i = 0; i < many; i++) {
		const double own = fmax(size * going[i].size, 0.01);
		if (kind == GOES_DOT) {
			polys_add(s->arena, &dots, ring_of(s, going[i].at, own, 14).p, 14);
			continue;
		}
		Vec sign[18];
		for (int k = 0; k < TRAVELERS[kind].count; k++) sign[k] = (Vec){TRAVELERS[kind].at[k][0] / 100.0, TRAVELERS[kind].at[k][1] / 100.0};
		const Poly on = placed(s, sign, TRAVELERS[kind].count, going[i].at, own, going[i].way);
		SHAPE(s, on.p, on.n, color, rim, width);
	}
	if (kind == GOES_DOT) AREA(s, &dots, color, rim, width);
}

/* Small ones all over the woods. */
void draw_trees(Sheet *s, Rgba color, double size, double apart) {
	const double amount = share_of(s, MAP_WOODS);
	if (amount <= 0) return;
	const Places *places = places_of(s);
	Rng rng = rng_named(s, 60);
	Polys trees = {0};
	const int columns = (int)ceil(s->width / apart), rows = (int)ceil(s->height / (apart * 0.72));
	for (int r = 0; r <= rows; r++)
		for (int c = 0; c <= columns; c++) {
			const double jx = rng_next(&rng), jy = rng_next(&rng), large = rng_next(&rng), chance = rng_next(&rng);
			const Vec at = {(c + jx * 0.9 - columns / 2.0) * apart, (r + jy * 0.9 - rows / 2.0) * apart * 0.72};
			if (trees.n >= MOST_TREES || !is_dry(s, at) || !(wood_at(places, at.x, at.y) > 0.5 - amount * 1.1 + chance * 0.4) || !(height_at(s, at) < 0.72)) continue;
			const Poly tree = placed(s, (Vec[]){{0, -1.35}, {0.62, 0.35}, {-0.62, 0.35}}, 3, at, size * (0.75 + large * 0.5), (Vec){1, 0});
			polys_add(s->arena, &trees, tree.p, 3);
		}
	AREA(s, &trees, color);
}

/* --- What was put on it by hand --- */

void draw_pieces(Sheet *s) {
	const Rgba ink = s->inks.ink, paper = s->inks.paper, accent = s->inks.accent;
	for (int i = 0; i < s->own->piece_count; i++) {
		const MapPiece *piece = &s->own->pieces[i];
		const Vec at = {(piece->x - 0.5) * s->width, (piece->y - 0.5) * s->height};
		const double radius = fmax(piece->size * fmin(s->width, s->height) / 2, 4), thin = between(radius * 0.035, 1, 5);
		switch (piece->kind) {
		case MAP_AIRFIELD: {
			const double r = between(radius * 0.35, 9, 60);
			SHAPE(s, ring_of(s, at, r, 40).p, 40, accent, paper, 2);
			for (int k = 0; k < 2; k++)
				LINE(s, ((Vec[]){out_from(at, k ? 0.3 : 0.09, r * 0.72), out_from(at, (k ? 0.3 : 0.09) + 0.5, r * 0.72)}), 2, paper, r * 0.26);
			break;
		}
		case MAP_FLAG: {
			const double r = between(radius * 0.4, 12, 90);
			STROKE(s, at.x, at.y, at.x, at.y - r * 1.6, ink, r * 0.1, .how = PEN_ROUND);
			SHAPE(s, ((Vec[]){{at.x, at.y - r * 1.6}, {at.x + r, at.y - r * 1.25}, {at.x, at.y - r * 0.9}}), 3, accent);
			break;
		}
		case MAP_CROSS: {
			const double r = between(radius * 0.4, 9, 120);
			for (int b = -1; b <= 1; b += 2) STROKE(s, at.x - r, at.y + b * r, at.x + r * 1.06, at.y - b * r * 0.94, accent, r * 0.3, .how = PEN_ROUND);
			break;
		}
		case MAP_TARGET:
			for (int k = 0; k < 3; k++) LINE(s, ring_of(s, at, radius * (const double[]){1, 0.62, 0.24}[k], 64).p, 64, accent, thin, .how = PEN_CLOSED);
			for (int k = 0; k < 4; k++) LINE(s, ((Vec[]){out_from(at, k / 4.0, radius * 0.8), out_from(at, k / 4.0, radius * 1.2)}), 2, accent, thin);
			break;
		case MAP_ZONE: {
			Rng rng = rng_named(s, 200 + (int)strlen(piece->id));
			const Poly zone = blob_of(s, at, radius, &rng, 1, 0.16, 14);
			SHAPE(s, zone.p, zone.n, see_through(accent, 0.16), accent, 2.2);
			break;
		}
		case MAP_COMPASS: draw_compass_star(s, at, radius, accent); break;
		default: break;
		}
	}
}

/* --- What's over all of it --- */

static double cloud_at(void *of, double x, double y) { return noise_at(of, x, y); }
static double cloud_shadow_at(void *of, double x, double y) { return noise_at(of, x - 26, y - 30); }

/* Clouds that drift over, each with its shadow on the land. */
void draw_clouds(Sheet *s) {
	const double clouds = s->own->clouds, level = 0.86 - clouds * 0.42;
	if (clouds <= 0) return;
	Noise noise = noise_make(s->arena, s->seed + 88, 210, 0.55);
	noise_drift(&noise, s->flow, 0.35);
	const Field shadow = field_of(s, cloud_shadow_at, &noise, 14), field = field_of(s, cloud_at, &noise, 11);
	const Rgba white = s->inks.is_dark ? color_mix(s->inks.paper, rgb(0xffffff), 0.45) : rgb(0xffffff);
	fill_where(s, &shadow, level, (Rgba){0, 0, 0, 0x2b});
	for (int i = 0; i < 3; i++) fill_where(s, &field, level + i * 0.05, see_through(white, (const double[]){0.55, 0.6, 0.7}[i]));
}

/* Where the paper has been folded: a crease, light on one side of it and dark on the other. */
void draw_folds(Sheet *s) {
	static const double BYS[] = {34, 20, 9, 3}, SHARES[] = {0.05, 0.06, 0.08, 0.12};
	const double half_x = s->width / 2, half_y = s->height / 2;
	const int columns = (int)fmax(js_round(s->width / 230), 2), rows = (int)fmax(js_round(s->height / 330), 2);
	if (s->own->folds <= 0) return;
	s->never_slips = true;
	for (int i = 0; i < columns + rows - 2; i++) {
		const bool is_up = i < columns - 1;
		const int own = is_up ? i : i - columns + 1;
		const double at = ((own + 1.0) / (is_up ? columns : rows) - 0.5) * (is_up ? s->width : s->height);
		for (int k = 0; k < 8; k++) {
			const bool is_dark = (own % 2 == !is_up) == !(k & 1);
			const double from = k & 1 ? at : at - BYS[k / 2], to = k & 1 ? at + BYS[k / 2] : at;
			Polys band = {0};
			if (is_up) add_box(s, &band, from, -half_y - 4, to, half_y + 4);
			else add_box(s, &band, -half_x - 4, from, half_x + 4, to);
			AREA(s, &band, see_through(rgb(is_dark ? 0 : 0xffffff), js_round(s->own->folds * SHARES[k / 2] * 1000) / 1000), .level = &FLAT);
		}
	}
	s->never_slips = false;
}
