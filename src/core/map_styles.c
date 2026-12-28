#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "map_parts.h"

/* The first trades, and what they all share, as Linjal's patternMapStyles.ts has them: what each draws its map with, and what it prints on top. */

/* Larger for larger ones, and out past the last of its houses. */
void name_towns(Sheet *s, const Names *as) {
	Town towns[MOST_TOWNS];
	const int count = towns_shown(s, towns);
	for (int i = 0; i < count; i++) {
		const int rank = towns[i].rank;
		for (char *one = towns[i].name; as->is_upper && *one; one++) *one = (char)toupper(*one);
		LABEL(s, towns[i].at, towns[i].name, as->color, as->halo, .size = as->sizes[0] > 0 ? as->sizes[rank] : (const double[]){9, 11.5, 16}[rank],
			.gap = (as->gap > 0 ? as->gap : 9) + rank * 4, .steps = 5, .face = as->face);
	}
}

void draw_the_rest(Sheet *s, int drawn) {
	const Rgba ink = s->inks.ink;
	if (!(drawn & HAS_RAILWAYS)) draw_railways(s, ink, (Rgba){0}, 1.1);
	if (!(drawn & HAS_ROADS)) draw_roads(s, &(RoadInks){.casing = ink, .fill = s->inks.paper, .minor = ink, .width = 1.8}, NULL);
	if (drawn & HAS_TOWNS) return;
	Town towns[MOST_TOWNS];
	const int count = towns_shown(s, towns);
	lay_dots(s, NULL, 0, ink, 5);
	for (int i = 0; i < count; i++) lay_dots(s, &towns[i].at, 1, ink, 5);
	for (int i = 0; i < count; i++) keep_off(s, towns[i].at, 4, 4);
	NAMES(s, ink, .sizes = {8.5, 10, 13}, .gap = 6);
}

/* What the water has come over is left out: the longest dry part is the trail. */
int trails_over(Sheet *s, int count, bool is_dry, Poly *trails) {
	const Places *places = places_of(s);
	const int towns = places->town_count;
	Vec tops[12];
	const int top_count = tops_on(s, 12, tops);
	int found = 0;
	for (int i = 0; i < count; i++) {
		const Vec from = towns ? places->towns[i % towns].at : (Vec){0, 0}, to = top_count ? tops[i * 2 % top_count] : (Vec){100, 0},
			last = towns ? places->towns[(i * 3 + 2) % towns].at : (Vec){-100, 60};
		const Poly out = way_to(places, from, to, 60), on = way_to(places, to, last, 60);
		Poly trail = {spots_for(s, out.n + on.n), out.n};
		memcpy(trail.p, out.p, (size_t)out.n * sizeof(Vec));
		for (int k = 1; k < on.n; k++) trail.p[trail.n++] = on.p[k];
		if (!is_dry) {
			trails[found++] = trail;
			continue;
		}
		Poly *runs = arena_alloc(s->arena, (size_t)(trail.n / 3 + 1) * sizeof *runs), most = {0};
		const int run_count = dry_runs(s, trail, runs);
		for (int k = 0; k < run_count; k++)
			if (runs[k].n > most.n) most = runs[k];
		if (most.n > 3) trails[found++] = most;
	}
	return found;
}

/* Small signs for walkers: tents, views, springs and caves, each in a square of its own. */
static void draw_signs(Sheet *s, Rgba ink, Rgba paper) {
	static const Vec TENT[] = {{-4.4, 3.6}, {0, -4}, {4.4, 3.6}}, DOOR[] = {{-1.4, 3.6}, {0, 0.6}, {1.4, 3.6}},
		SPRING[] = {{0, -4}, {2.6, 0.6}, {1.6, 3.4}, {-1.6, 3.4}, {-2.6, 0.6}, {0, -4}}, CAVE[] = {{-4, 3.6}, {-4, -0.6}, {0, -3.8}, {4, -0.6}, {4, 3.6}};
	static const struct {
		const Vec *at;
		int count;
	} SIGNS[] = {{TENT, 3}, {DOOR, 3}, {SPRING, 6}, {CAVE, 5}};
	Vec *all;
	const int found = strewn(s, 9, 120, 18, &all);
	for (int i = 0; i < found && i < ceil(found * share_of(s, MAP_SYMBOLS) * 0.8); i++) {
		const Vec at = all[i];
		if (!is_dry(s, at) || !has_room(s, at, 9, 9)) continue;
		keep_off(s, at, 9, 9);
		s->pen.areas++;
		SHAPE(s, ((Vec[]){{at.x - 7, at.y - 7}, {at.x + 7, at.y - 7}, {at.x + 7, at.y + 7}, {at.x - 7, at.y + 7}}), 4, ink, paper, 1);
		if (i % 4 == 1) {
			static const double WAYS[] = {-0.18, -0.06, 0.06, 0.18};
			for (int k = 0; k < 4; k++) {
				const Vec from = out_from((Vec){0, 3}, WAYS[k], 3), to = out_from((Vec){0, 3}, WAYS[k], 7.5);
				STROKE(s, at.x + from.x, at.y + from.y, at.x + to.x, at.y + to.y, paper, 1.3, .how = PEN_ROUND);
			}
			continue;
		}
		const int first = i % 4, last = first ? first : 1;
		for (int k = first; k <= last; k++) LINE(s, placed(s, SIGNS[k].at, SIGNS[k].count, at, 1, (Vec){1, 0}).p, SIGNS[k].count, paper, 1.3, .how = PEN_ROUND);
	}
}

static void draw_hiking(Sheet *s) {
	const MapInks *inks = &s->inks;
	const Rgba paper = inks->paper, ink = inks->ink;
	for (int i = 0; i < 4; i++) tint_land(s, (const double[]){0.3, 0.45, 0.6, 0.75}[i], color_mix(paper, inks->relief, 0.06 + i * 0.07));
	lay_woods(s, color_mix(paper, inks->green, 0.75));
	shade_land(s, rgb(0x4a2f1c), rgb(0xffffff), 0.9, 5);
	Heavy *heavy;
	const int heavy_count = lay_contours(s, inks->relief, false, 0.85, &heavy);
	lay_rivers(s, inks->water, 1);
	flood_land(s, (const Rgba[]){color_mix(paper, inks->water, 0.4), color_mix(paper, inks->water, 0.52)}, 2, inks->water, 1.2);
	draw_grid(s, inks->water, 110, 0.6, SIGN_LINES, false);
	draw_railways(s, ink, (Rgba){0}, 1.4);
	draw_roads(s, &(RoadInks){.casing = color_mix(inks->accent, ink, 0.45), .fill = color_mix(inks->accent, rgb(0xffc85a), 0.62), .minor = ink,
		.width = 2.8, .dashes_minor = true}, NULL);
	draw_houses(s, ink, 26);

	Poly trails[6];
	const int all = trails_over(s, 6, true, trails), many = (int)fmin(js_round(6 * share_of(s, MAP_OVERPRINT)), all);
	for (int i = 0; i < many; i++) {
		const Poly line = thinned(s, trails[i].p, trails[i].n, false, 0.8);
		LINE(s, line.p, line.n, see_through(paper, 0.8), 4.4, .how = PEN_ROUND);
		LINE(s, line.p, line.n, inks->accent, 2.3, 3.4, 1.6);
		for (int k = 0; k < 2; k++) {
			const Vec at = along_line(line.p, line.n, k ? 0.7 : 0.24, NULL);
			s->pen.areas++;
			SHAPE(s, ring_of(s, at, 6.2, 26).p, 26, inks->accent, paper, 1);
			WORDS(s, ((char[]){(char)('1' + i), 0}), at, paper, .size = 8, .align = TO_MIDDLE, .face = LETTERING_PLAIN);
			keep_off(s, at, 7, 7);
		}
	}
	draw_signs(s, ink, paper);
	draw_tops(s, color_mix(inks->relief, ink, 0.6), TOP_TRIANGLE, 8.5, 40, false);
	NAMES(s, ink, .gap = 12);
	draw_contour_numbers(s, heavy, heavy_count, inks->relief, paper);
	draw_travelers(s, trails, many, GOES_DOT, ink, 3.6, 1, paper);
}

/* Where a unit's bound: a broad arrow that bends as it goes. False if that's too near. */
static bool draw_bound(Sheet *s, Vec at, Vec goal, double bend, Rgba color, Poly *line) {
	const double dx = goal.x - at.x, dy = goal.y - at.y, far = sqrt(dx * dx + dy * dy), length = far ? far : 1, reach = fmin(length - 40, 150);
	if (!(reach > 50)) return false;
	const double ux = dx / length, uy = dy / length;
	Vec *spine = spots_for(s, 13), arrow[25];
	for (int k = 0; k < 13; k++) {
		const double t = k / 12.0, by = (0.12 + t * 0.88) * reach + 14, off = 4 * t * (1 - t) * reach * bend;
		spine[k] = (Vec){at.x + ux * by - uy * off, at.y + uy * by + ux * off};
	}
	*line = (Poly){spine, 13};
	const Vec tip = spine[12], neck = spine[10];
	for (int k = 0; k < 11; k++) {
		const double nx = -(spine[k + 1].y - spine[k].y), ny = spine[k + 1].x - spine[k].x, l = sqrt(nx * nx + ny * ny);
		for (int way = 1; way >= -1; way -= 2) {
			const double wide = (4 + k * 0.32) * way;
			arrow[way > 0 ? k : 24 - k] = (Vec){spine[k].x + nx / (l ? l : 1) * wide, spine[k].y + ny / (l ? l : 1) * wide};
		}
	}
	const double nx = -(tip.y - neck.y), ny = tip.x - neck.x, reached = sqrt(nx * nx + ny * ny), l = reached ? reached : 1;
	arrow[11] = (Vec){neck.x + nx / l * 14, neck.y + ny / l * 14};
	arrow[12] = (Vec){tip.x + (tip.x - neck.x) * 0.5, tip.y + (tip.y - neck.y) * 0.5};
	arrow[13] = (Vec){neck.x + nx / l * 14 * -1, neck.y + ny / l * 14 * -1};
	SHAPE(s, arrow, 25, see_through(color, 0.3), color, 1.6);
	return true;
}

static void draw_military(Sheet *s) {
	const MapInks *inks = &s->inks;
	const Rgba paper = inks->paper, ink = inks->ink, hostile = inks->accent, friendly = color_mix(inks->water, ink, 0.1);
	const double amount = share_of(s, MAP_OVERPRINT);
	lay_woods(s, color_mix(paper, inks->green, 0.85));
	shade_land(s, rgb(0x3a2f1c), rgb(0xfff8d8), 0.85, 5);
	Heavy *heavy;
	const int heavy_count = lay_contours(s, inks->relief, false, 0.9, &heavy);
	lay_rivers(s, inks->water, 1);
	flood_land(s, (const Rgba[]){color_mix(paper, inks->water, 0.42), color_mix(paper, inks->water, 0.55)}, 2, inks->water, 1.2);
	draw_railways(s, ink, (Rgba){0}, 1.4);
	draw_roads(s, &(RoadInks){.casing = ink, .fill = color_mix(inks->accent, paper, 0.25), .minor = ink, .width = 2.2, .dashes_minor = true}, NULL);
	draw_houses(s, ink, 26);
	draw_grid(s, ink, 95, 0.8, SIGN_LINES, true);

	const Places *places = places_of(s);
	const int towns = places->town_count;
	/* Ground that's held, combed on the side it looks to. */
	for (int i = 0; i < js_round(3 * amount); i++) {
		const Vec at = towns ? places->towns[i * 2 % towns].at : (Vec){0, 0};
		Rng rng = rng_named(s, 700 + i);
		Poly outline = blob_of(s, at, 74 - i * 12, &rng, 1, 0.22, 13);
		SHAPE(s, outline.p, outline.n, see_through(hostile, 0.12), hostile, 2);
		outline.p[outline.n] = outline.p[0];
		for (Spaced on = {0}; spaced_along(&on, outline.p, outline.n + 1, 9);)
			STROKE(s, on.spot.x, on.spot.y, on.spot.x + on.way.y * 5, on.spot.y - on.way.x * 5, hostile, 1.3);
		if (i == 0) LABEL(s, ((Vec){at.x, at.y - 46}), "NO ENTRY", hostile, .size = 14, .is_centered = true, .face = LETTERING_PLAIN, .spacing = 0.08);
	}
	/* Units: a box for one's own, a diamond for the others, with what they are and how many. */
	Vec *units;
	Poly lines[14];
	int line_count = 0;
	const int unit_count = strewn(s, 11, 120, 14, &units);
	for (int i = 0; i < unit_count && i < js_round(unit_count * amount); i++) {
		const Vec at = units[i];
		const bool is_hostile = i % 3 == 2;
		const Rgba color = is_hostile ? hostile : friendly;
		const double w = 12.5, h = 8.2;
		if (!is_dry(s, at) || !has_room(s, at, 17, 15)) continue;
		keep_off(s, at, 17, 15);
		if (!is_hostile && towns) line_count += draw_bound(s, at, places->towns[i * 2 % towns].at, i % 2 ? -0.2 : 0.2, color, &lines[line_count]);
		const Vec box[2][4] = {{{at.x - w, at.y - h}, {at.x + w, at.y - h}, {at.x + w, at.y + h}, {at.x - w, at.y + h}},
			{{at.x, at.y - 12.5}, {at.x + 12.5, at.y}, {at.x, at.y + 12.5}, {at.x - 12.5, at.y}}};
		s->pen.areas++;
		SHAPE(s, (Vec *)box[is_hostile], 4, color_mix(color, rgb(0xffffff), 0.55), ink, 1.3);
		if (i % 4 == 3) {
			Poly oval = ring_of(s, at, 5, 22);
			for (int k = 0; k < oval.n; k++) oval.p[k].x = at.x + (oval.p[k].x - at.x) * 1.4;
			LINE(s, oval.p, oval.n, ink, 1.1, .how = PEN_CLOSED);
		} else {
			const double x = is_hostile ? 6.2 : w, y = is_hostile ? 6.2 : h;
			STROKE(s, at.x - x, at.y - y, at.x + x, at.y + y, ink, 1.1);
			if (i % 4 != 1) STROKE(s, at.x - x, at.y + y, at.x + x, at.y - y, ink, 1.1);
		}
		WORDS(s, "III" + 2 - i % 3, ((Vec){at.x, at.y - (is_hostile ? 17 : 13)}), ink, .size = 6.5, .align = TO_MIDDLE, .face = LETTERING_PLAIN);
		char number[16];
		snprintf(number, sizeof number, "%d-%d", i + 1, 10 + i * 7 % 40);
		LABEL(s, at, number, ink, .size = 7.5, .gap = 17, .face = LETTERING_PLAIN);
	}
	/* Lines everyone knows by a name. */
	for (int i = 0; i < 3 && i < js_round(3 * amount); i++) {
		const double x = (-0.22 + i * 0.27) * s->width;
		Vec spots[8];
		for (int k = 0; k < 8; k++) {
			Rng rng = rng_named(s, 740 + i * 9 + k);
			spots[k] = (Vec){x + floor((rng_next(&rng) - 0.5) * 60), (k / 7.0 - 0.5) * s->height * 1.04};
		}
		const Poly line = rounder(s, (Poly){spots, 8}, false, 2);
		LINE(s, line.p, line.n, ink, 1.6, 8, 4);
		LABEL(s, along_line(line.p, line.n, 0.28 + i * 0.2, NULL), ((const char *[]){"LINE OAK", "LINE ELM", "LINE ASH"}[i]), ink, .size = 8.5, .face = LETTERING_PLAIN);
	}
	draw_tops(s, ink, TOP_RING, 8, 40, false);
	NAMES(s, ink, .is_upper = true, .sizes = {8, 9.5, 12}, .gap = 13);
	draw_contour_numbers(s, heavy, heavy_count, inks->relief, paper);
	draw_travelers(s, lines, line_count, GOES_ARROW, friendly, 6, 1, (Rgba){0});
}

/* By the water at rest, so the rose and the lanes stand still when the tide comes in. */
static bool is_wet(const Sheet *s, Vec at) { return height_at(s, at) < fmin(s->sea, 0) - 0.03; }
static bool is_open(const Sheet *s, Vec a, Vec b) {
	static const double SHARES[] = {0.1, 0.3, 0.5, 0.7, 0.9};
	for (int i = 0; i < 5; i++)
		if (!is_wet(s, (Vec){part_way(a.x, b.x, SHARES[i]), part_way(a.y, b.y, SHARES[i])})) return false;
	return true;
}

/* Lanes for ships. */
static int lanes_on(Sheet *s, Poly *lanes) {
	Vec *left;
	int count = 0, found = strewn(s, 21, 150, 40, &left), n = 0;
	for (int i = 0; i < found; i++)
		if (is_wet(s, left[i])) left[n++] = left[i];
	while (n > 2 && count < 4) {
		const Poly chain = chain_of(s, left, n, 5, INFINITY);
		Poly lane = {spots_for(s, chain.n), 0};
		for (int k = 0; k < chain.n; k++)
			if (k == 0 || is_open(s, chain.p[k - 1], chain.p[k])) lane.p[lane.n++] = chain.p[k];
		int kept = 0;
		for (int i = 0; i < n; i++) {
			bool is_in = false;
			for (int k = 0; k < lane.n && !is_in; k++) is_in = lane.p[k].x == left[i].x && lane.p[k].y == left[i].y;
			if (!is_in) left[kept++] = left[i];
		}
		n = kept;
		bool is_clear = lane.n > 2;
		for (int k = 1; k < lane.n && is_clear; k++) is_clear = is_open(s, lane.p[k - 1], lane.p[k]);
		if (is_clear) lanes[count++] = lane;
	}
	return count;
}

static void draw_sea(Sheet *s) {
	const MapInks *inks = &s->inks;
	const Rgba ink = inks->ink, water = inks->water, shallow = color_mix(water, rgb(0xffffff), inks->is_dark ? 0.06 : 0.42);
	for (int i = 0; i < 3; i++) tint_land(s, (const double[]){0.18, 0.36, 0.56}[i], color_mix(inks->paper, inks->relief, 0.1 + i * 0.09));
	lay_woods(s, see_through(inks->green, 0.6));
	shade_land(s, rgb(0x4a3a1c), rgb(0xffffff), 0.7, 5);
	lay_contours(s, inks->relief, false, 0.8, NULL);
	lay_rivers(s, color_mix(water, ink, 0.25), 1);
	flood_land(s, (const Rgba[]){shallow, color_mix(shallow, water, 0.5), water, color_mix(water, ink, 0.07)}, 4, ink, 1.5);
	lay_contours(s, color_mix(water, ink, 0.35), true, 0.6, NULL);
	draw_grid(s, ink, 190, 0.6, SIGN_LINES, false);
	draw_the_rest(s, 0);

	const double amount = share_of(s, MAP_OVERPRINT);
	Vec *spots;
	int found = strewn(s, 20, 100, 60, &spots);
	for (int i = 0, k = 0; i < found && k < js_round(2 * amount); i++) {
		bool is_in = fabs(spots[i].x) < s->width / 2 - 90 && fabs(spots[i].y) < s->height / 2 - 90;
		for (int way = 0; way < 4 && is_in; way++) is_in = is_wet(s, out_from(spots[i], way / 4.0, 40));
		if (!is_in) continue;
		if (k == 0 || has_room(s, spots[i], 70, 70)) draw_compass_rose(s, spots[i], k ? 48 : 66, inks->accent);
		k++;
	}
	Poly lanes[4];
	char words[32];
	const int lane_count = lanes_on(s, lanes);
	for (int i = 0; i < lane_count && i < ceil(lane_count * amount); i++) {
		const Poly lane = lanes[i];
		Vec way;
		LINE(s, lane.p, lane.n, inks->accent, 1.3, 7, 4);
		const Vec at = along_line(lane.p, lane.n, 0.3, &way);
		snprintf(words, sizeof words, "%03d~", (int)left_of(js_round(atan2(way.x, -way.y) * 180 / M_PI), 360));
		LABEL(s, at, words, inks->accent, water, .size = 8, .face = LETTERING_TYPED);
		keep_off(s, lane.p[0], 5, 5);
		if (i % 2 == 0) SHAPE(s, ring_of(s, lane.p[0], 4.4, 22).p, 22, inks->paper, inks->accent, 1.4);
	}
	/* Lights, with how far they're seen: where the shore is at rest, so they stand still while the tide goes in and out round them. */
	Vec lights[12];
	int light_count = 0, line_count;
	Arena *scratch = arena_new();
	const Field *g = &s->land.grid;
	const Contour *shore = field_contours(scratch, g->values, g->columns, g->rows, g->wide, g->tall, false, 0.015, &line_count);
	for (int i = 0; i < line_count; i++)
		for (Spaced on = {0}; light_count < 12 && spaced_along(&on, shore[i].spots, shore[i].n, 170);)
			if (has_room(s, on.spot, 12, 12)) lights[light_count++] = on.spot;
	arena_free(scratch);
	for (int i = 0; i < light_count && i < ceil(light_count * share_of(s, MAP_SYMBOLS)); i++) {
		const Vec at = lights[i];
		keep_off(s, at, 5, 5);
		s->pen.areas++;
		SHAPE(s, ((Vec[]){at, out_from(at, 0.33, 15), out_from(at, 0.39, 15)}), 3, inks->accent);
		lay_dots(s, &at, 1, ink, 4.4);
		lay_dots(s, &at, 1, inks->accent, 1.8);
		snprintf(words, sizeof words, "Fl %d %ds %dm", 2 + i % 3, 5 + i * 2, 12 + i * 3);
		LABEL(s, at, words, ink, .size = 7.5, .gap = 9, .face = LETTERING_ITALIC, .bare = true);
	}
	/* How deep it is, all over the water. */
	const Words depth = {color_mix(water, ink, 0.62), .size = 7.6, .align = TO_MIDDLE, .face = LETTERING_ITALIC};
	found = strewn(s, 22, 25, (int)fmin(js_round(s->width * s->height / 900), 900), &spots);
	ready_words(s, &depth, NULL);
	for (int i = 0; i < found && i < js_round(found * share_of(s, MAP_SYMBOLS)); i++) {
		const double deep = s->sea - height_at(s, spots[i]);
		if (!(deep > 0.012) || !has_room(s, spots[i], 8, 6)) continue;
		keep_off(s, spots[i], 8, 6);
		snprintf(words, sizeof words, "%d", (int)fmax(js_round(deep * 190), 1));
		lay_words(s, words, spots[i], &depth);
	}
	draw_tops(s, ink, TOP_DOT, 8.5, 12, false);
	draw_travelers(s, lanes, lane_count, GOES_SHIP, ink, 9, 0.8, inks->paper);
}

typedef struct {
	const Sheet *s;
	Noise open;
} Fields;
static double open_at(void *of, double x, double y) {
	const Fields *f = of;
	return is_dry(f->s, (Vec){x, y}) ? noise_at(&f->open, x, y) - fmax(wood_at(f->s->known, x, y), 0) * 0.2 : 0;
}
static double thicket_at(void *of, double x, double y) { return is_dry(of, (Vec){x, y}) ? wood_at(((const Sheet *)of)->known, x, y) : -1; }

/* Boulders, knolls, pits, crags and marshes: the things a runner reads. */
static void draw_runners_signs(Sheet *s) {
	const MapInks *inks = &s->inks;
	Vec *signs;
	const int found = strewn(s, 30, 26, 420, &signs), shown = (int)fmin(js_round(found * share_of(s, MAP_SYMBOLS)), found);
	Vec *boulders = spots_for(s, shown), *pits = spots_for(s, shown), *crosses = spots_for(s, shown);
	int boulder_count = 0, pit_count = 0, cross_count = 0;
	for (int i = 0; i < shown; i++) {
		const Vec at = signs[i];
		if (!is_dry(s, at)) continue;
		const Vec slope = slope_at(s, at);
		const double steep = sqrt(slope.x * slope.x + slope.y * slope.y);
		if (steep > 0.75) {
			/* A crag, with teeth on its low side. */
			const double ux = -slope.y / steep, uy = slope.x / steep;
			Vec line[4];
			for (int k = 0; k < 4; k++) {
				const double by = (const double[]){-9, -4, 4, 9}[k], off = k == 0 || k == 3 ? 0 : -1.6;
				line[k] = (Vec){at.x + ux * by - uy * off, at.y + uy * by + ux * off};
			}
			LINE(s, line, 4, inks->ink, 1.7, .how = PEN_ROUND);
			for (int by = -6; by <= 6; by += 4)
				STROKE(s, at.x + ux * by, at.y + uy * by, at.x + ux * by - slope.x / steep * 4.4, at.y + uy * by - slope.y / steep * 4.4, inks->ink, 1);
		} else if (i % 5 == 0) crosses[cross_count++] = at;
		else if (i % 5 == 1) pits[pit_count++] = at;
		else if (i % 5 == 2 && height_at(s, at) < s->sea + 0.16) {
			for (int k = -1; k <= 1; k++) STROKE(s, at.x - (k ? 5 : 8), at.y + k * 3.4, at.x + (k ? 5 : 8), at.y + k * 3.4, inks->water, 1.1);
		} else boulders[boulder_count++] = at;
	}
	lay_dots(s, boulders, boulder_count, inks->ink, 3.2);
	for (int i = 0; i < pit_count; i++) {
		const double x = pits[i].x, y = pits[i].y;
		LINE(s, ((Vec[]){{x - 3, y - 3}, {x, y + 2.6}, {x + 3, y - 3}}), 3, inks->relief, 1.4);
	}
	for (int i = 0; i < cross_count * 2; i++) {
		const double x = crosses[i / 2].x, y = crosses[i / 2].y, way = i % 2 ? -1 : 1;
		STROKE(s, x - 2.6, y - 2.6 * way, x + 2.6, y + 2.6 * way, color_mix(inks->green, inks->ink, 0.25), 1.2);
	}
}

static void draw_orienteering(Sheet *s) {
	const MapInks *inks = &s->inks;
	const Rgba paper = inks->paper, ink = inks->ink;
	const double amount = share_of(s, MAP_WOODS);
	places_of(s);
	Fields of = {s, noise_make(s->arena, s->seed + 81, 150, 0.6)};
	const Field fields = field_of(s, open_at, &of, 8);
	fill_where(s, &fields, 0.53, color_mix(paper, inks->field, 0.55));
	fill_where(s, &fields, 0.63, inks->field);
	if (amount > 0) {
		const Field wood = field_of(s, thicket_at, s, 7);
		for (int i = 0; i < 3; i++) fill_where(s, &wood, (const double[]){0.3, 0.55, 0.85}[i] + (0.75 - amount) * 0.7, color_mix(paper, inks->green, 0.35 + i * 0.32));
	}
	shade_land(s, ink, rgb(0xffffff), 0.6, 5);
	Heavy *heavy;
	const int heavy_count = lay_contours(s, inks->relief, false, 1, &heavy);
	lay_rivers(s, inks->water, 0.8);
	flood_land(s, (const Rgba[]){color_mix(paper, inks->water, 0.5), inks->water}, 2, ink, 1.4);
	draw_grid(s, inks->water, 150, 0.8, SIGN_LINES, false);
	draw_railways(s, ink, (Rgba){0}, 1.4);
	draw_roads(s, &(RoadInks){.casing = ink, .fill = color_mix(inks->relief, paper, 0.4), .minor = ink, .width = 2, .dashes_minor = true}, NULL);
	draw_houses(s, ink, 18);
	draw_runners_signs(s);

	/* The course: from the triangle, by every control in turn, to the double ring. */
	Vec *controls;
	const int found = strewn(s, 31, 120, 26, &controls), most = (int)js_round(14 * share_of(s, MAP_OVERPRINT));
	int count = 0;
	for (int i = 0; i < found; i++)
		if (is_dry(s, controls[i]) && fabs(controls[i].x) < s->width / 2 - 30 && fabs(controls[i].y) < s->height / 2 - 30) controls[count++] = controls[i];
	const Poly run = chain_of(s, controls, count, most, 330);
	for (int i = 0; i < run.n; i++) {
		const Vec at = run.p[i];
		keep_off(s, at, 13, 13);
		if (i == 0) {
			LINE(s, ((Vec[]){out_from(at, 0, 13), out_from(at, 1 / 3.0, 13), out_from(at, 2 / 3.0, 13)}), 3, inks->accent, 2, .how = PEN_CLOSED);
			continue;
		}
		const Vec last = run.p[i - 1];
		const double dx = at.x - last.x, dy = at.y - last.y, length = sqrt(dx * dx + dy * dy), ux = dx / length, uy = dy / length;
		if (length > 30) STROKE(s, last.x + ux * 13, last.y + uy * 13, at.x - ux * 13, at.y - uy * 13, inks->accent, 2);
		LINE(s, ring_of(s, at, 11, 40).p, 40, inks->accent, 2, .how = PEN_CLOSED);
		if (i == run.n - 1) LINE(s, ring_of(s, at, 7, 34).p, 34, inks->accent, 2, .how = PEN_CLOSED);
	}
	for (int i = 1; i < run.n - 1; i++) {
		char number[16];
		snprintf(number, sizeof number, "%d", i);
		LABEL(s, run.p[i], number, inks->accent, .size = 14, .gap = 15, .face = LETTERING_PLAIN);
	}
	draw_contour_numbers(s, heavy, share_of(s, MAP_NAMES) > 0.9 ? heavy_count : 0, inks->relief, paper);
	NAMES(s, ink, .sizes = {8, 9, 11}, .gap = 10);
	draw_travelers(s, (const Poly[]){run, run, run}, run.n > 1 ? 3 : 0, GOES_DOT, inks->accent, 4.4, 1, paper);
}

/* --- The whole map --- */

static void (*const STYLES[MAP_STYLES])(Sheet *) = {
	[MAP_HIKING] = draw_hiking, [MAP_MILITARY] = draw_military, [MAP_FLIGHT] = draw_flight, [MAP_SEA] = draw_sea, [MAP_ORIENTEERING] = draw_orienteering,
	[MAP_ATLAS] = draw_atlas, [MAP_GEOLOGY] = draw_geology, [MAP_SKI] = draw_ski, [MAP_OLD_WORLD] = draw_old_world, [MAP_WEATHER] = draw_weather,
	[MAP_SURVEY] = draw_survey, [MAP_RELIEF] = draw_relief, [MAP_CUT_PAPER] = draw_cut_paper, [MAP_LASER_SCAN] = draw_laser_scan, [MAP_RECON] = draw_recon,
	[MAP_MOON] = draw_moon,
};
/* Drawn finer than this, a map would have more on it than anyone can read, and take minutes. */
enum { MOST_MAPS = 460 };

void add_map(Maker *m) {
	const Pattern *p = m->p;
	const int style = p->variant;
	Arena *arena = arena_new();
	add_backdrop(m);
	Sheet *s = map_sheet_make(m, arena, &MAP_LOOKS[style], fmax(p->size, sqrt(fmax(m->w, 1) * fmax(m->h, 1) / MOST_MAPS)));
	STYLES[style](s);
	draw_pieces(s);
	draw_clouds(s);
	if (s->own->has_frame) {
		const bool is_light = style == MAP_RELIEF || style == MAP_CUT_PAPER || style == MAP_LASER_SCAN;
		draw_map_frame(s, s->inks.paper, is_light ? s->inks.all[s->inks.count - 1] : s->inks.ink);
	}
	draw_folds(s);
	pen_end(&s->pen, 0, 0);
	arena_free(arena);
}
