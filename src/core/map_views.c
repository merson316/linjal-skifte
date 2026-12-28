#include <stdio.h>
#include <string.h>

#include "map_parts.h"

/* The atlas, the rocks under the land, the pistes and the old world, as Linjal's patternMapStyles.ts has them. */

void draw_atlas(Sheet *s) {
	const MapInks *inks = &s->inks;
	const Rgba paper = inks->paper, ink = inks->ink, white = rgb(0xffffff);
	for (int i = 0; i < 2; i++) tint_land(s, i ? 0.6 : 0.35, color_mix(paper, inks->relief, 0.08 + i * 0.1));
	lay_woods(s, color_mix(paper, inks->green, 0.8));
	shade_land(s, color_mix(inks->relief, rgb(0), 0.5), white, 0.75, 5);
	lay_contours(s, inks->relief, false, 0.5, NULL);
	lay_rivers(s, inks->water, 1.4);
	flood_land(s, (const Rgba[]){color_mix(paper, inks->water, 0.62), color_mix(paper, inks->water, 0.78)}, 2, inks->water, 1.4);
	draw_grid(s, inks->water, 160, 0.8, SIGN_LINES, true);
	draw_railways(s, color_mix(ink, paper, 0.25), paper, 1.2);
	Town towns[MOST_TOWNS];
	const int count = towns_shown(s, towns);
	Polys built = {0}, rings = {0};
	for (int i = 0; i < count; i++) {
		Rng rng = rng_named(s, 800 + i);
		const Poly blob = blob_of(s, towns[i].at, (const double[]){5, 13, 25}[towns[i].rank], &rng, 1, 0.38, 11),
			ring = ring_of(s, towns[i].at, (const double[]){3, 4, 5.4}[towns[i].rank], 22);
		polys_add(s->arena, &built, blob.p, blob.n), polys_add(s->arena, &rings, ring.p, ring.n);
	}
	AREA(s, &built, color_mix(paper, inks->accent, 0.3), color_mix(paper, inks->accent, 0.5), 0.8);
	Road *roads;
	const int road_count = draw_roads(s, &(RoadInks){color_mix(inks->accent, ink, 0.35), inks->accent, color_mix(inks->field, ink, 0.45), inks->field, 4.2, false}, &roads);
	Poly *main = arena_alloc(s->arena, (size_t)(road_count + 1) * sizeof *main);
	int main_count = 0;
	for (int i = 0; i < road_count; i++)
		if (roads[i].is_main) {
			main[main_count++] = roads[i].spots;
			LINE(s, roads[i].spots.p, roads[i].spots.n, color_mix(inks->accent, white, 0.75), 0.9);
		}
	s->pen.areas++;
	AREA(s, &rings, white, ink, 1.3);
	for (int i = 0; i < count; i++) keep_off(s, towns[i].at, 5 + towns[i].rank * 2, 5 + towns[i].rank * 2);
	NAMES(s, ink, .sizes = {9.5, 13, 21}, .gap = 7, .face = LETTERING_PLAIN);
	const int numbers = (int)js_round(26 * share_of(s, MAP_SYMBOLS));
	for (int k = 0, i = 0; k < road_count && i < numbers; k++) {
		if (roads[k].spots.n <= 5) continue;
		const Vec at = along_line(roads[k].spots.p, roads[k].spots.n, 0.45, NULL);
		const bool is_far = i % 4 == 0, is_main = is_far || roads[k].is_main;
		char number[16];
		snprintf(number, sizeof number, is_far ? "E%d" : "%d", is_far ? 4 + i * 3 : 6 + i * 13 % 90);
		i++;
		if (!has_room(s, at, 12, 8)) continue;
		LABEL(s, at, number, is_main ? white : ink, .size = 8.5, .is_centered = true, .face = LETTERING_PLAIN,
			.box = is_far ? color_mix(inks->green, rgb(0x04331f), 0.6) : is_main ? color_mix(inks->water, rgb(0x0b2c66), 0.6) : inks->field);
	}
	Poly trips[3];
	const int trip_count = trails_over(s, 3, true, trips);
	for (int i = 0; i < trip_count && i < js_round(3 * share_of(s, MAP_OVERPRINT)); i++)
		LINE(s, trips[i].p, trips[i].n, see_through(inks->water, 0.45), 7, .how = PEN_ROUND);
	draw_tops(s, color_mix(inks->relief, ink, 0.5), TOP_TRIANGLE, 7.5, 40, false);
	draw_travelers(s, main, main_count, GOES_TRAIN, ink, 5, 1.4, white);
}

/* Beds that lie tilted, so where each shows goes by the height and by how far along it is. */
typedef struct {
	const Sheet *s;
	Noise bend;
	Vec way;
	bool is_broken;
} Beds;
static double bed_height(void *of, double x, double y) {
	const Beds *b = of;
	const double bend = noise_at(&b->bend, x, y) - 0.5;
	const bool is_past = x * -b->way.y + y * b->way.x + bend * 60 > 0.06 * b->s->height;
	return height_at(b->s, (Vec){x, y}) * 0.62 + (x * b->way.x + y * b->way.y) / b->s->width * 0.5 + bend * 0.55 + (is_past && b->is_broken ? 0.17 : 0);
}

void draw_geology(Sheet *s) {
	static const char ERAS[][3] = {"Qa", "Tv", "Tk", "Kg", "Km", "Jm", "Jr", "Ps", "Pv", "Cs", "Dv", "Og"};
	const MapInks *inks = &s->inks;
	const int units = inks->count;
	const Rgba ink = inks->all[units - 1];
	Rng rng = rng_named(s, 850);
	Beds of = {s, noise_make(s->arena, s->seed + 85, 330, 0.3), coral_turn(rng_next(&rng)), share_of(s, MAP_OVERPRINT) > 0.2};
	const double cos = of.way.x, sin = of.way.y, amount = fmin(fmax(share_of(s, MAP_HEIGHT_COLORS), 0.02), 1);
	const int beds = (int)js_round(5 + units * 1.6);
	const Field field = field_of(s, bed_height, &of, 5.5);
	/* The beds rise through the land by a whole round of their colors a loop. */
	const double risen = s->flow * s->own->climb * units, whole = floor(risen), part = risen - whole;
	for (int i = -3; i < beds; i++) {
		const double level = -0.42 + (i + part) / beds * 1.35;
		const int unit = (int)left_of(i - whole + 1, units);
		const Ink line = {ink, 0.9};
		fill_where(s, &field, level, color_mix(inks->paper, unit ? inks->all[unit - 1] : inks->paper, amount));
		lay_line(s, NULL, 0, &line);
		lay_level(s, &field, level, 6, 0.6, &line);
	}
	lay_woods(s, see_through(inks->paper, 0.3));
	shade_land(s, rgb(0x1a1020), rgb(0xffffff), 0.75, 5);
	lay_contours(s, ink, false, 0.4, NULL);
	lay_rivers(s, color_mix(rgb(0x2f7fc4), ink, 0.15), 1);
	flood_land(s, (const Rgba[]){color_mix(inks->paper, rgb(0x6db4e0), 0.6)}, 1, ink, 1.1);
	draw_grid(s, ink, 160, 0.6, SIGN_LINES, false);
	draw_the_rest(s, 0);
	/* Faults cut across everything, with a tooth on the side that went down. */
	for (int i = 0; i < js_round(2 * share_of(s, MAP_OVERPRINT)); i++) {
		const double off = i ? s->height * 0.36 : 0;
		Vec fault[60];
		for (int k = 0; k < 60; k++) {
			const double by = (k / 59.0 - 0.5) * (s->width + s->height) * 1.1, x = by * cos - off * sin, y = by * sin + off * cos;
			const double wave = (noise_at(&of.bend, x + i * 400, y) - 0.5) * 60;
			fault[k] = (Vec){x - sin * wave, y + cos * wave};
		}
		LINE(s, fault, 60, ink, i ? 2 : 3.2, i ? 6 : 0, i ? 3 : 0, PEN_ROUND);
		for (Spaced on = {0}; spaced_along(&on, fault, 60, 70);)
			STROKE(s, on.spot.x, on.spot.y, on.spot.x - on.way.y * 9, on.spot.y + on.way.x * 9, ink, 2);
	}
	/* How the beds lie, and what they are. */
	const Words era = {ink, .size = 10, .is_centered = true, .bare = true};
	for (int i = 0; i < 12 && s->own->climb > 0; i++) ready_words(s, &era, ERAS[i]);
	Vec *spots;
	const int found = strewn(s, 86, 44, 150, &spots);
	for (int i = 0; i < found; i++) {
		const Vec at = spots[i];
		if (!has_room(s, at, 13, 9)) continue;
		if (i % 2 == 0) {
			if (i / 150.0 > share_of(s, MAP_NAMES)) continue;
			const double bed = floor((bed_height(&of, at.x, at.y) + 0.42) / 1.35 * beds - part) - whole;
			lay_label(s, at, (const char *[]){ERAS[(int)left_of(bed, units)]}, 1, &era);
		} else if (i / 150.0 < share_of(s, MAP_SYMBOLS)) {
			const double share = js_round((noise_at(&of.bend, at.x, at.y) * 2 + rng_next(&rng) * 0.05) * 24) / 24;
			const Vec to = out_from(at, share + 0.25, 4.6);
			keep_off(s, at, 11, 8);
			LINE(s, ((Vec[]){out_from(at, share, 7), out_from(at, share + 0.5, 7)}), 2, ink, 1.3);
			STROKE(s, at.x, at.y, to.x, to.y, ink, 1.3);
			char number[16];
			snprintf(number, sizeof number, "%d", 8 + (int)(rng_next(&rng) * 70));
			WORDS(s, number, out_from(at, share + 0.25, 11), ink, .size = 6.8, .align = TO_MIDDLE, .face = LETTERING_PLAIN);
		}
	}
	draw_tops(s, ink, TOP_TRIANGLE, 7.5, 8, false);
	Poly rivers[6];
	int river_count = 0;
	for (; river_count < 6 && river_count < s->land.river_count; river_count++) rivers[river_count] = s->land.rivers[river_count].spots;
	draw_travelers(s, rivers, river_count, GOES_DOT, rgb(0xffffff), 2.6, 1, (Rgba){0});
}

/* The nearest town to a top, or the next nearest. */
static const Town *near_town(const Places *places, Vec top, bool is_next) {
	const Town *best = NULL, *next = NULL;
	double best_far = 0, next_far = 0;
	for (int i = 0; i < places->town_count; i++) {
		const Town *town = &places->towns[i];
		const double x = town->at.x - top.x, y = town->at.y - top.y, off = x * x + y * y;
		if (!best || off < best_far) next = best, next_far = best_far, best = town, best_far = off;
		else if (!next || off < next_far) next = town, next_far = off;
	}
	return is_next && next ? next : best;
}

void draw_ski(Sheet *s) {
	const MapInks *inks = &s->inks;
	const Rgba paper = inks->paper, ink = inks->ink, white = rgb(0xffffff);
	for (int i = 0; i < 3; i++) tint_land(s, (const double[]){0.12, 0.3, 0.5}[i], color_mix(paper, i == 2 ? white : inks->relief, i == 2 ? 0.8 : 0.1 - i * 0.05));
	shade_land(s, inks->relief, white, 1.35, 8);
	lay_contours(s, inks->relief, false, 0.55, NULL);
	lay_rivers(s, color_mix(paper, inks->water, 0.55), 1);
	flood_land(s, (const Rgba[]){color_mix(paper, inks->water, 0.35), color_mix(paper, inks->water, 0.5)}, 2, ink, 0);
	draw_grid(s, inks->relief, 130, 0.6, SIGN_LINES, false);
	draw_railways(s, ink, (Rgba){0}, 1.4);
	draw_roads(s, &(RoadInks){.casing = ink, .fill = white, .minor = ink, .width = 2.2}, NULL);
	draw_trees(s, color_mix(inks->green, ink, 0.15), 4.4, 10.5);
	draw_houses(s, color_mix(inks->accent, ink, 0.25), 24);

	/* Runs down from the tops, graded by color and by sign, and the lifts back up. */
	const Places *places = places_of(s);
	const Rgba grades[] = {inks->water, inks->accent, ink, color_mix(inks->green, rgb(0x0a8f4c), 0.6)};
	Vec tops[12], ends[6][2];
	Poly runs[12], lifts[6];
	int run_count = 0, lift_count = 0;
	const int top_count = tops_on(s, 12, tops);
	for (int i = 0; i < top_count && i < js_round(12 * share_of(s, MAP_OVERPRINT)); i++) {
		const Town *town = near_town(places, tops[i], i % 2);
		if (!town) break;
		Poly way = way_to(places, tops[i], town->at, 14 + i % 3 * 30);
		Vec *spots = spots_for(s, way.n);
		const Noise sway = noise_make(s->arena, s->seed + 90 + i, 40, 0.3);
		for (int k = 0; k < way.n; k++) {
			const double x = way.p[k].x, y = way.p[k].y, by = fmin(fmin(k, way.n - 1 - k), 8) / 8;
			spots[k] = (Vec){x + (noise_at(&sway, x, y) - 0.5) * 26 * by, y + (noise_at(&sway, y, x) - 0.5) * 26 * by};
		}
		const Poly run = runs[run_count++] = thinned(s, spots, way.n, false, 0.9);
		const Rgba color = grades[i % 4];
		LINE(s, run.p, run.n, see_through(white, 0.9), 6, .how = PEN_ROUND | PEN_SMOOTH);
		LINE(s, run.p, run.n, color, 3.4, .how = PEN_ROUND | PEN_SMOOTH);
		if (i % 2 == 0) {
			ends[lift_count][0] = town->at, ends[lift_count][1] = tops[i];
			lifts[lift_count] = (Poly){ends[lift_count], 2}, lift_count++;
		}
		const Vec at = along_line(run.p, run.n, 0.42, NULL);
		char number[16];
		snprintf(number, sizeof number, "%d", i + 1);
		s->pen.areas++;
		SHAPE(s, ring_of(s, at, 7, 26).p, 26, color, white, 1.2);
		WORDS(s, number, at, white, .size = 8.5, .align = TO_MIDDLE, .face = LETTERING_PLAIN);
		keep_off(s, at, 8, 8);
	}
	s->pen.areas++;
	for (int i = 0; i < lift_count; i++) {
		LINE(s, ends[i], 2, ink, 1.6);
		for (Spaced on = {0}; spaced_along(&on, ends[i], 2, 17);)
			STROKE(s, on.spot.x - on.way.y * 3, on.spot.y + on.way.x * 3, on.spot.x + on.way.y * 3, on.spot.y - on.way.x * 3, ink, 1.4);
		for (int k = 0; k < 2; k++) {
			SHAPE(s, ring_of(s, ends[i][k], 4.4, 20).p, 20, white, ink, 1.8);
			keep_off(s, ends[i][k], 6, 6);
		}
		char height[16];
		snprintf(height, sizeof height, "%d m", metres_at(s, ends[i][1]));
		LABEL(s, ends[i][1], height, ink, .size = 9.5, .face = LETTERING_PLAIN);
	}
	draw_tops(s, ink, TOP_TRIANGLE, 8, 14, false);
	NAMES(s, ink, .sizes = {10, 13, 18}, .gap = 13, .face = LETTERING_PLAIN);
	draw_travelers(s, lifts, lift_count, GOES_TRAIN, inks->accent, 4.4, 2, white);
	draw_travelers(s, runs, run_count, GOES_DOT, ink, 2.8, 1, white);
}

/* --- The old world --- */

/* Hills are drawn in strokes that run down them, thick at the top. */
static void draw_hachures(Sheet *s) {
	const double amount = share_of(s, MAP_SHADING), apart = fmax(7.4, sqrt(s->width * s->height / 16000));
	Rng rng = rng_named(s, 900);
	const int columns = (int)ceil(s->width / apart), rows = (int)ceil(s->height / apart);
	for (int i = 0; i < (rows + 1) * (columns + 1); i++) {
		const double jx = rng_next(&rng), jy = rng_next(&rng), by = 2.6 + rng_next(&rng) * 2.4;
		Vec spots[4] = {{(i % (columns + 1) + jx - columns / 2.0) * apart, (i / (columns + 1) + jy - rows / 2.0) * apart}};
		if (!is_dry(s, spots[0])) continue;
		Vec slope = slope_at(s, spots[0]);
		const double steep = sqrt(slope.x * slope.x + slope.y * slope.y), dark = steep * (1 - light_at(s, spots[0]) * 0.55);
		if (dark * amount < 0.24 + jx * 0.16) continue;
		for (int k = 0; k < 3; k++) {
			slope = slope_at(s, spots[k]);
			const double all = sqrt(slope.x * slope.x + slope.y * slope.y), length = all ? all : 1;
			spots[k + 1] = (Vec){spots[k].x - slope.x / length * by, spots[k].y - slope.y / length * by};
		}
		LINE(s, spots, 4, s->inks.ink, dark > 1.1 ? 1.5 : dark > 0.65 ? 1.15 : 0.8, .how = PEN_SMOOTH | PEN_ROUND, .shares = (const double[]){1, 0.8, 0.5, 0.15});
	}
}

static void draw_stroke(Sheet *s, Vec at, const Vec *spots, int count, double width) {
	LINE(s, placed(s, spots, count, at, 1, (Vec){1, 0}).p, count, s->inks.ink, width, .how = PEN_SMOOTH | PEN_ROUND);
}
#define DRAWN(width, ...) draw_stroke(s, at, (const Vec[]){__VA_ARGS__}, (int)(sizeof((const Vec[]){__VA_ARGS__}) / sizeof(Vec)), width)

/* A serpent, its back out of the water in three humps. */
static void draw_serpent(Sheet *s, Vec at) {
	static const double HUMPS[][3] = {{-4, 5, 13}, {8, 4.4, 10}, {18, 3.4, 6.5}};
	Vec line[9];
	for (int i = 0; i < 3; i++) {
		for (int k = 0; k < 9; k++) {
			const Vec way = coral_turn(0.5 + k / 16.0);
			line[k] = (Vec){HUMPS[i][0] + way.x * HUMPS[i][1], 6 + way.y * HUMPS[i][2]};
		}
		draw_stroke(s, at, line, 9, 2.6);
	}
	DRAWN(3, {-15, 6}, {-16.5, -3}, {-15.5, -11}, {-19, -14.5}, {-25, -11.5});
	DRAWN(1.2, {-19, -11}, {-24, -8.5});
	for (int y = 8; y <= 11; y += 3) {
		for (int k = 0; k < 9; k++) line[k] = (Vec){-24 + k * 6, y + k % 2 * 1.6};
		draw_stroke(s, at, line, 9, 0.9);
	}
}

static void draw_old_ship(Sheet *s, Vec at) {
	DRAWN(1.8, {-13, 3}, {-9, 9}, {8, 9}, {14, 2});
	DRAWN(1.6, {-13, 3}, {14, 2});
	for (int i = 0; i < 2; i++) {
		const double x = i ? 3 : -6, tall = i ? 18 : 14;
		DRAWN(1.2, {x, 3}, {x, -tall});
		DRAWN(1.4, {x + 1, -tall + 1}, {x + 9, -tall * 0.45}, {x + 1, 0});
	}
	DRAWN(0.9, {-20, 11}, {-10, 12.5}, {0, 11}, {10, 12.5}, {20, 11});
}

void draw_old_world(Sheet *s) {
	static const Vec CASTLE[] = {{-1, 0.8}, {-1, -0.5}, {-0.6, -1.1}, {-0.2, -0.5}, {-0.2, -0.9}, {0.2, -1.7}, {0.6, -0.9}, {0.6, -0.3}, {1, -0.3}, {1, 0.8}};
	const MapInks *inks = &s->inks;
	const Rgba paper = inks->paper, ink = inks->ink;
	for (int i = 0; i < 2; i++) tint_land(s, i ? 0.45 : 0.2, color_mix(paper, inks->green, 0.12 + i * 0.12));
	/* The sea is lined along its shores, fainter and further apart as it goes out. */
	flood_land(s, (const Rgba[]){color_mix(paper, inks->water, 0.5)}, 1, ink, 2.4);
	for (int i = 0; i < 6; i++)
		lay_level(s, &s->land.grid, s->sea - (const double[]){0.022, 0.05, 0.085, 0.13, 0.19, 0.27}[i], 9, 0.5, &(Ink){see_through(ink, 0.6 - i * 0.085), 0.9});
	lay_contours(s, inks->relief, false, 0.6, NULL);
	lay_rivers(s, ink, 0.7);
	draw_hachures(s);
	draw_trees(s, color_mix(inks->green, ink, 0.35), 4, 12);
	draw_grid(s, ink, 180, 0.6, SIGN_LINES, false);
	draw_railways(s, ink, (Rgba){0}, 1.4);
	draw_roads(s, &(RoadInks){.casing = ink, .fill = paper, .minor = ink, .width = 1.6, .dashes_minor = true}, NULL);
	Town towns[MOST_TOWNS];
	const int count = towns_shown(s, towns);
	Polys castles = {0};
	for (int i = 0; i < count; i++) {
		const double size = (const double[]){4, 5, 7}[towns[i].rank];
		polys_add(s->arena, &castles, placed(s, CASTLE, 10, towns[i].at, size, (Vec){1, 0}).p, 10);
		keep_off(s, towns[i].at, size + 1, size * 1.6);
	}
	AREA(s, &castles, inks->accent, ink, 0.8);

	/* Lines from the compass over the sea, a voyage, and an X. */
	const double print = share_of(s, MAP_OVERPRINT);
	Vec *wet;
	Poly voyages[2];
	int wet_count = 0, voyage_count = 0;
	const int found = strewn(s, 92, 60, 60, &wet);
	for (int i = 0; i < found; i++) {
		bool is_in = fabs(wet[i].x) < s->width / 2 - 80 && fabs(wet[i].y) < s->height / 2 - 80;
		for (int k = 0; k < 5 && is_in; k++) is_in = height_at(s, out_from(wet[i], (const double[]){0, 0.2, 0.4, 0.6, 0.8}[k], 42)) < s->sea;
		if (is_in) wet[wet_count++] = wet[i];
	}
	const Vec star = wet_count ? wet[0] : (Vec){s->width / 2 - 90, 90 - s->height / 2};
	if (print > 0) {
		for (int i = 0; i < 16; i++) LINE(s, ((Vec[]){out_from(star, i / 16.0, 56), out_from(star, i / 16.0, 2400)}), 2, see_through(ink, 0.16), 0.8);
		draw_compass_star(s, star, 48, inks->accent);
		voyage_count = (int)fmin(js_round(2 * print), trails_over(s, 2, false, voyages));
		for (int i = 0; i < voyage_count; i++) {
			const Poly line = thinned(s, voyages[i].p, voyages[i].n, false, 0.9);
			LINE(s, line.p, line.n, inks->accent, 2, 4, 3);
			const Vec end = voyages[i].p[voyages[i].n - 1];
			for (int way = 1; way >= -1; way -= 2) STROKE(s, end.x - 8, end.y - 8 * way, end.x + 9, end.y + 7 * way, inks->accent, 3.4, .how = PEN_ROUND);
		}
	}
	/* Beasts and ships, where the sea is empty. */
	for (int i = 0; i + 1 < wet_count && i < js_round(5 * share_of(s, MAP_SYMBOLS)); i++) {
		const Vec at = wet[i + 1];
		if (!has_room(s, at, 24, 16)) continue;
		keep_off(s, at, 24, 16);
		if (i % 2) draw_old_ship(s, at);
		else draw_serpent(s, at);
	}
	NAMES(s, ink, .sizes = {10.5, 13, 18}, .gap = 9);
	const Places *places = places_of(s);
	if (places->town_count && share_of(s, MAP_NAMES) > 0.3 && wet_count > 7) {
		char sea[24];
		snprintf(sea, sizeof sea, "The %s Sea", places->towns[0].name);
		LABEL(s, wet[7], sea, ink, .size = 20, .bare = true, .is_centered = true);
	}
	draw_tops(s, ink, TOP_TRIANGLE, 9, 5, false);
	draw_travelers(s, voyages, voyage_count, GOES_DOT, ink, 3.4, 1, paper);
}
