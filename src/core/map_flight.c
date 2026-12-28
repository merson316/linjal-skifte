#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "map_parts.h"

/* A chart to fly by, as Linjal's patternMapFlight.ts has it, and the busiest map there is: airspace stacked in shelves with its floor and top
 * written in every one, radio beacons with a compass each and the ways between them, airfields with their data, masts, warnings, and the
 * highest thing in every square of the grid. */

#define SPOT "\2"
#define STAR "\17"
enum { MOST_SPOTS = 60, MOST_CORNERS = 7 };

/* Charts to fly by are in feet. */
static int feet_at(const Sheet *s, Vec at) { return (int)js_round(metres_at(s, at) * 3.28); }
static Vec more(Vec at, double x, double y) { return (Vec){at.x + x, at.y + y}; }

typedef struct {
	Sheet *s;
	Rgba cream;
	double amount, signs;
	const Vec *fields, *beacons, *zones;
	int field_count, beacon_count, zone_count;
	char (*names)[NAME_ROOM];
	Poly *ways;
	int way_count;
} Flight;
static bool is_printed(const Flight *f, int i, int count) { return i < ceil(count * f->amount); }
static Rgba field_color(const Flight *f, int i) { return i % 3 == 1 ? f->s->inks.accent : f->s->inks.water; }
static void name_up(char *to, const char *name) {
	do *to++ = (char)toupper(*name);
	while (*name++);
}

/* Areas to keep out of, combed along their edge. */
static void draw_zone(const Flight *f, int i) {
	Sheet *s = f->s;
	const Vec at = f->zones[i];
	const Rgba color = i % 2 ? s->inks.accent : s->inks.water;
	const int sides = 5 + i % 2;
	Rng rng = rng_named(s, 360 + i);
	Vec corners[MOST_CORNERS];
	for (int k = 0; k < sides; k++) {
		const Vec way = coral_turn((double)k / sides + 0.05);
		const double reach = 52 + rng_next(&rng) * 34;
		corners[k] = more(at, way.x * reach * 1.15, way.y * reach * 0.86);
	}
	LINE(s, corners, sides, color, 1.8, .how = PEN_CLOSED);
	corners[sides] = corners[0];
	for (Spaced on = {0}; spaced_along(&on, corners, sides + 1, 4);)
		STROKE(s, on.spot.x, on.spot.y, on.spot.x - on.way.y * 7.5, on.spot.y + on.way.x * 7.5, color, 1);
	char name[32], up[NAME_ROOM];
	name_up(up, f->names[i + 60]);
	if (i % 2) snprintf(name, sizeof name, "%.4s %d MOA", up, 1 + i % 3);
	else snprintf(name, sizeof name, "R-%d", 200 + (int)(rng_next(&rng) * 500));
	lay_label(s, at, (const char *[]){name, i % 2 ? "8000 TO 12 500" : "SFC TO 18 000"}, 2,
		&(Words){color, f->cream, .size = 9, .face = LETTERING_PLAIN, .is_centered = true});
}

/* The ways between beacons, each with its name in a box. */
static void find_ways(Flight *f) {
	Sheet *s = f->s;
	const int count = f->beacon_count;
	f->ways = arena_alloc(s->arena, (size_t)(count * 2 + 4) * sizeof *f->ways);
	Vec(*ends)[2] = arena_alloc(s->arena, (size_t)(count * 2 + 4) * sizeof *ends);
	for (int i = 0; i < count; i++)
		for (int take = 0, last = -1; take < 2 && i + 1 + take < count; take++) {
			int best = -1;
			double nearest = INFINITY;
			for (int k = i + 1; k < count; k++) {
				const double x = f->beacons[k].x - f->beacons[i].x, y = f->beacons[k].y - f->beacons[i].y;
				if (k != last && x * x + y * y < nearest) nearest = x * x + y * y, best = k;
			}
			ends[f->way_count][0] = f->beacons[i], ends[f->way_count++][1] = f->beacons[last = best];
		}
	for (int i = 0; i < 4 && count; i++) {
		ends[f->way_count][0] = f->beacons[i % count];
		ends[f->way_count++][1] = out_from((Vec){0, 0}, (const double[]){0.08, 0.41, 0.63, 0.87}[i], fmax(s->width, s->height));
	}
	for (int i = 0; i < f->way_count; i++) f->ways[i] = (Poly){ends[i], 2};
}
static void draw_way(const Flight *f, int i) {
	Sheet *s = f->s;
	const Rgba blue = s->inks.water;
	const Vec *way = f->ways[i].p;
	LINE(s, way, 2, see_through(blue, 0.24), 5);
	LINE(s, way, 2, blue, 0.9);
	for (int k = 0; k < 3; k++) {
		const Vec at = along_line(way, 2, (const double[]){0.5, 0.36, 0.64}[k], NULL);
		if (!has_room(s, at, 20, 9)) continue;
		char name[16];
		snprintf(name, sizeof name, "V %d", 5 + i * 47 % 290);
		LABEL(s, at, name, blue, .size = 8.5, .box = f->cream, .is_centered = true, .face = LETTERING_PLAIN);
		return;
	}
}

/* One part of the air, with its floor and its top. */
static void draw_shelf(const Flight *f, Vec at, const char *top, const char *low, Rgba color) {
	Sheet *s = f->s;
	const Words as = {color, f->cream, .size = 10.5, .align = TO_MIDDLE, .face = LETTERING_PLAIN};
	if (!has_room(s, at, 11, 13)) return;
	keep_off(s, at, 11, 13);
	lay_words(s, top, more(at, 0, -7), &as);
	lay_words(s, low, more(at, 0, 7), &as);
	STROKE(s, at.x - 9, at.y, at.x + 9, at.y, color, 1.3);
}

/* Airspace in shelves round the large fields. */
static void draw_airspace(const Flight *f, int i) {
	static const double RINGS[2][3] = {{40, 84}, {42, 88, 138}}, CUTS[2][4] = {{0.12, 0.6}, {0.05, 0.31, 0.55, 0.8}};
	Sheet *s = f->s;
	const Vec at = f->fields[i];
	const bool is_large = i == 0;
	const Rgba color = field_color(f, i);
	keep_off(s, at, 17, 17);
	if (!is_large && i % 3 == 2) {
		LINE(s, ring_of(s, at, 40, 60).p, 60, color, 1.6, 4, 2.4, PEN_CLOSED);
		LABEL(s, out_from(at, 0.62, 27), "32", color, .size = 9, .is_centered = true, .box = f->cream);
		return;
	}
	const double *rings = RINGS[is_large], *cuts = CUTS[is_large];
	const int ring_count = is_large ? 3 : 2, cut_count = is_large ? 4 : 2;
	const char *top = is_large ? "100" : "53";
	for (int k = 0; k < ring_count; k++) LINE(s, ring_of(s, at, rings[k], 90).p, 90, color, 2, .how = PEN_CLOSED);
	for (int k = 0; k < cut_count; k++)
		LINE(s, ((Vec[]){out_from(at, cuts[k], rings[is_large && k % 2 == 0]), out_from(at, cuts[k], rings[ring_count - 1])}), 2, color, 2);
	draw_shelf(f, out_from(at, 0.68, 27), top, "SFC", color);
	for (int k = 0; k < ring_count - 1; k++)
		for (int c = 0; c < cut_count; c++) {
			const double next = cuts[(c + 1) % cut_count] + (c == cut_count - 1);
			char low[16];
			snprintf(low, sizeof low, "%d", 15 + k * 20 + c * 5);
			draw_shelf(f, out_from(at, (cuts[c] + next) / 2, (rings[k + 1] + rings[k]) / 2), top, low, color);
		}
}

static const char *morse_of(char letter) {
	switch (letter) {
	case 'B': return "-" SPOT SPOT SPOT;
	case 'F': return SPOT SPOT "-" SPOT;
	case 'H': return SPOT SPOT SPOT SPOT;
	case 'K': return "-" SPOT "-";
	case 'L': return SPOT "-" SPOT SPOT;
	case 'M': return "--";
	case 'R': return SPOT "-" SPOT;
	case 'T': return "-";
	case 'V': return SPOT SPOT SPOT "-";
	default: return "-" SPOT;
	}
}

/* Beacons, each in a ring of degrees a little off north. */
static void draw_beacon(const Flight *f, int i) {
	Sheet *s = f->s;
	const Rgba blue = s->inks.water;
	const Vec at = f->beacons[i];
	const double radius = 50, off = 0.017;
	LINE(s, ring_of(s, at, radius, 72).p, 72, blue, 1.1, .how = PEN_CLOSED);
	for (int k = 0; k < 72; k++) {
		const double length = k % 6 == 0 ? 9 : k % 2 == 0 ? 6 : 3.5, share = k / 72.0 - off;
		LINE(s, ((Vec[]){out_from(at, share, radius), out_from(at, share, radius - length)}), 2, blue, 0.8);
	}
	for (int k = 0; k < 12; k++) {
		char number[16];
		snprintf(number, sizeof number, "%d", k * 3);
		WORDS(s, number, out_from(at, k / 12.0 - off, radius - 15), blue, f->cream, .size = 7, .align = TO_MIDDLE, .face = LETTERING_PLAIN);
	}
	LINE(s, ((Vec[]){at, out_from(at, -off, radius + 10)}), 2, blue, 1);
	s->pen.areas++;
	Vec hexagon[6];
	for (int k = 0; k < 6; k++) hexagon[k] = out_from(at, k / 6.0 + 1 / 12.0, 7);
	SHAPE(s, hexagon, 6, f->cream, blue, 1.5);
	lay_dots(s, &at, 1, blue, 3);
	keep_off(s, at, 9, 9);
	char name[NAME_ROOM], id[4] = "", words[40], morse[24] = "";
	int count = 0;
	name_up(name, f->names[i + 30]);
	for (const char *one = name; *one && count < 3; one++)
		if (!strchr("AEIOU", *one)) id[count++] = *one;
	if (!count) strcpy(id, "MRK");
	for (int k = 0; id[k]; k++) strcat(strcat(morse, k ? " " : ""), morse_of(id[k]));
	Rng rng = rng_named(s, 390 + i);
	const int first = 108 + (int)(rng_next(&rng) * 9), second = (int)(rng_next(&rng) * 10);
	snprintf(words, sizeof words, "%d.%d CH %d %s", first, second, 20 + (int)(rng_next(&rng) * 99), id);
	lay_label(s, at, (const char *[]){name, words, morse}, 3, &(Words){blue, .size = 7.8, .box = f->cream, .gap = radius + 7});
}

/* An airfield, with what's needed to call and to land there. */
static void draw_strip(const Flight *f, int i, Vec at, Rgba color, bool is_large, const char *name) {
	Sheet *s = f->s;
	Rng rng = rng_named(s, 420 + i);
	const double first = rng_next(&rng), second = rng_next(&rng), call = rng_next(&rng), length = rng_next(&rng), radius = is_large ? 11 : 6.2;
	s->pen.areas++;
	if (is_large) SHAPE(s, ring_of(s, at, 14, 40).p, 40, f->cream, color, 1.4);
	else {
		for (int k = 0; k < 4 && call < 0.6; k++) LINE(s, ((Vec[]){out_from(at, k / 4.0, 5), out_from(at, k / 4.0, 9.4)}), 2, color, 2.3);
		SHAPE(s, ring_of(s, at, radius, 26).p, 26, color);
	}
	for (int k = 0; k <= is_large; k++) {
		const double run = k ? first + 0.13 + second * 0.2 : first;
		LINE(s, ((Vec[]){out_from(at, run, radius), out_from(at, run + 0.5, radius)}), 2, is_large ? color : f->cream, is_large ? 4.4 : 1.8);
	}
	if (!is_large && length < 0.3) LABEL(s, more(at, 0.01, -13), STAR, color, .size = 10, .is_centered = true, .bare = true, .face = LETTERING_TYPED);
	keep_off(s, at, radius + 2, radius + 2);
	const double mhz = 118 + floor(call * 18) + floor(first * 10) / 10;
	const int up = feet_at(s, at);
	char title[NAME_ROOM], words[2][48];
	Words as = {color, f->cream, .size = 7.4, .gap = 11, .face = LETTERING_PLAIN};
	if (is_large) {
		as.size = 8.6, as.gap = 44;
		name_up(title, name);
		snprintf(words[0], sizeof words[0], "CT %.1f " STAR " ATIS %.1f", mhz, 121 + second * 9);
		snprintf(words[1], sizeof words[1], "%d L %d 122.95", up, 40 + (int)(length * 70));
	} else snprintf(words[0], sizeof words[0], "%d %s %d %.1f", up, second < 0.6 ? "L" : "-", 18 + (int)(length * 50), mhz);
	lay_label(s, at, (const char *[]){is_large ? title : name, words[0], words[1]}, is_large ? 3 : 2, &as);
}

static void draw_strips(const Flight *f) {
	Sheet *s = f->s;
	Vec *small;
	const int found = strewn(s, 2, 62, (int)js_round(s->width * s->height / 15000), &small);
	int *kept = arena_alloc(s->arena, (size_t)(found + 1) * sizeof *kept), count = f->field_count;
	for (int i = 0; i < found; i++)
		if (is_dry(s, small[i]) && has_room(s, small[i], 10, 10)) kept[count++ - f->field_count] = i;
	for (int i = 0; i < count && i < ceil(count * f->signs); i++) {
		const int k = i < f->field_count ? i : kept[i - f->field_count];
		if (i < f->field_count) draw_strip(f, i, f->fields[i], field_color(f, i), i % 3 != 2, f->names[i]);
		else draw_strip(f, i, small[k], k % 4 ? s->inks.accent : s->inks.water, false, f->names[k % 100]);
	}
}

/* Masts, with how high they stand and how high that is over the ground. */
static void draw_masts(const Flight *f) {
	Sheet *s = f->s;
	const Rgba blue = s->inks.water;
	Vec *masts;
	const int found = strewn(s, 3, 34, (int)js_round(s->width * s->height / 9000), &masts);
	for (int i = 0; i < found && i < ceil(found * f->signs); i++) {
		const Vec at = masts[i], middle = more(at, 0, -5);
		Rng rng = rng_named(s, 480 + i);
		const bool is_tall = rng_next(&rng) < 0.28;
		const double high = rng_next(&rng);
		const bool is_lit = rng_next(&rng) < 0.35;
		if (!is_dry(s, at) || !has_room(s, middle, 6, 9)) continue;
		keep_off(s, middle, 6, 9);
		const double up = is_tall ? 15 : 9;
		LINE(s, ((Vec[]){{at.x - 4, at.y}, {at.x, at.y - up}, {at.x + 4, at.y}}), 3, blue, 1.3);
		lay_dots(s, &at, 1, blue, 2.2);
		for (int k = -1; k <= 1 && is_lit; k++) {
			const Vec top = {at.x, at.y - up - 1};
			LINE(s, ((Vec[]){out_from(top, k * 0.12, 1.5), out_from(top, k * 0.12, 5)}), 2, blue, 0.9);
		}
		const int rises = (int)(is_tall ? 340 + high * 200 : 70 + high * 160);
		char words[2][16];
		snprintf(words[0], sizeof words[0], "%d", feet_at(s, at) + rises), snprintf(words[1], sizeof words[1], "(%d)", rises);
		lay_label(s, at, (const char *[]){words[0], words[1]}, 2, &(Words){blue, f->cream, .size = 7, .face = LETTERING_PLAIN});
	}
}

/* Flags where pilots call from, and warnings wherever there's room. */
static void draw_notes(const Flight *f) {
	static const char *const CALLED[] = {"OLD MILL", "DAM", "QUARRY", "TWO BRIDGES", "STADIUM", "RAIL YARD", "NARROWS", "WATER TANK", "LIGHTHOUSE", "RACE TRACK"},
		*const WARNED[][3] = {{"CAUTION", "GLIDERS ON THE RIDGE", "BELOW 7000"}, {"UNMARKED CABLES", "ACROSS THE VALLEY"}, {"LOW FLYING JETS", "WEEKDAYS 0700-2200"},
			{"BIRDS IN SPRING", "KEEP 2000 ABOVE"}, {"LASER TESTS", "SEE NOTES"}, {"WEATHER RADIO", "ON 121.2"}};
	Sheet *s = f->s;
	const Rgba accent = s->inks.accent;
	Vec *spots;
	int found = strewn(s, 4, 170, 10, &spots);
	for (int i = 0; i < found && i < ceil(10 * f->signs); i++) {
		const Vec at = spots[i], middle = more(at, 4, -6);
		if (!has_room(s, middle, 8, 9)) continue;
		keep_off(s, middle, 8, 9);
		STROKE(s, at.x, at.y, at.x, at.y - 13, accent, 1.2);
		SHAPE(s, ((Vec[]){{at.x, at.y - 13}, {at.x + 10, at.y - 9.5}, {at.x, at.y - 6}}), 3, accent);
		LABEL(s, at, CALLED[i], accent, f->cream, .size = 7.5, .face = LETTERING_PLAIN);
	}
	found = strewn(s, 5, 210, 12, &spots);
	for (int i = 0; i < found && i < 12 * f->amount; i++)
		lay_label(s, spots[i], WARNED[i % 6], i % 6 ? 2 : 3,
			&(Words){(const Rgba[]){accent, s->inks.ink, s->inks.water}[i % 3], .size = 7.6, .box = f->cream, .gap = 3});
}

/* The highest thing in each square, in hundreds of feet, large enough to read at a glance. */
static void draw_highest(const Flight *f, Grid grid) {
	Sheet *s = f->s;
	const double step = grid.step;
	if (step <= 90 || share_of(s, MAP_GRID) <= 0 || !grid.columns || !grid.rows) return;
	const Rgba color = see_through(s->inks.water, between(share_of(s, MAP_NAMES), 0, 1) * 0.55);
	for (int c = -1; c < grid.columns * 2; c++)
		for (int r = -1; r < grid.rows * 2; r++) {
			const double x = (c - grid.columns + 0.5) * step, y = (r - grid.rows + 0.5) * step;
			const Vec at = {x + step / 2, y + step / 2};
			int most = 0;
			for (int k = 0; k < 64; k++) {
				const Vec spot = {x + (k % 8 + 0.5) * (step / 8), y + (k / 8 + 0.5) * (step / 8)};
				if (fabs(spot.x) < s->width / 2 && fabs(spot.y) < s->height / 2) most = (int)fmax(most, feet_at(s, spot));
			}
			if (fabs(at.x) > s->width / 2 - 34 || fabs(at.y) > s->height / 2 - 30 || most == 0) continue;
			const int feet = (int)ceil((most + 700) / 100.0);
			char tens[16], ones[2] = {(char)('0' + feet % 10), 0};
			snprintf(tens, sizeof tens, "%d", feet / 10);
			WORDS(s, tens, more(at, -6, 0), color, .size = 36, .align = TO_MIDDLE, .face = LETTERING_PLAIN);
			WORDS(s, ones, more(at, 24, -9), color, .size = 21, .align = TO_MIDDLE, .face = LETTERING_PLAIN);
		}
}

void draw_flight(Sheet *s) {
	const MapInks *inks = &s->inks;
	const Rgba paper = inks->paper, ink = inks->ink, blue = inks->water, white = rgb(0xffffff);
	const Rgba cream = color_mix(paper, inks->is_dark ? rgb(0) : white, 0.45), warm = color_mix(inks->relief, inks->field, 0.35), low = color_mix(inks->field, paper, 0.25);
	Flight f = {s, cream, share_of(s, MAP_OVERPRINT), share_of(s, MAP_SYMBOLS), .names = arena_alloc(s->arena, MOST_NAMES * NAME_ROOM)};
	for (int i = 0; i < 7; i++) tint_land(s, (const double[]){0.1, 0.17, 0.26, 0.37, 0.5, 0.64, 0.8}[i], color_mix(paper, i < 3 ? low : warm, 0.2 + i * 0.1));
	shade_land(s, rgb(0x3a2a1a), white, 0.8, 5);
	lay_contours(s, inks->relief, false, 0.6, NULL);
	lay_woods(s, see_through(inks->green, 0.35));
	lay_rivers(s, color_mix(paper, blue, 0.6), 1);
	flood_land(s, (const Rgba[]){color_mix(paper, blue, 0.34), color_mix(paper, blue, 0.44)}, 2, blue, 1);
	draw_railways(s, ink, (Rgba){0}, 1.1);
	draw_roads(s, &(RoadInks){.casing = rgb(0x7d3b35), .fill = cream, .minor = rgb(0x7d3b35), .width = 1.7}, NULL);
	/* Towns are the shape they have from above. */
	Town towns[MOST_TOWNS];
	const int town_count = towns_shown(s, towns);
	Polys seen = {0};
	for (int i = 0; i < town_count; i++) {
		const int rank = towns[i].rank;
		Rng rng = rng_named(s, 300 + i);
		const Poly town = blob_of(s, towns[i].at, (const double[]){4, 9, 17}[rank], &rng, 1, 0.4, 11);
		polys_add(s->arena, &seen, town.p, town.n);
		keep_off(s, towns[i].at, (const double[]){4, 8, 14}[rank], (const double[]){4, 8, 14}[rank]);
	}
	AREA(s, &seen, inks->field, ink, 0.9);
	const Grid grid = draw_grid(s, ink, 210, 0.7, SIGN_TICKS, false);

	/* Places for the large things, over the whole sheet whatever its shape. */
	Vec *near;
	const int found = strewn(s, 1, fmin(230, sqrt(s->width * s->height / 9)), MOST_SPOTS, &near);
	int count = 0;
	for (int i = 0; i < found; i++)
		if (fabs(near[i].x) < s->width / 2 - 50 && fabs(near[i].y) < s->height / 2 - 50) near[count++] = near[i];
	f.field_count = (int)fmin(fmax(js_round(count * 0.34), 2), count);
	f.beacon_count = (int)fmin(fmax(js_round(count * 0.36), 2), count - f.field_count);
	f.zone_count = count - f.field_count - f.beacon_count;
	f.fields = near, f.beacons = near + f.field_count, f.zones = f.beacons + f.beacon_count;
	map_names(f.names, s->seed + 500, 100);

	/* Soft edges: where controlled air starts lower. */
	for (int i = 0; i < f.field_count && is_printed(&f, i, f.field_count); i++) {
		Rng rng = rng_named(s, 330 + i);
		const Poly outline = rounder(s, blob_of(s, f.fields[i], 140, &rng, 0.74, 0.24, 11), true, 1);
		for (int k = 0; k < 3; k++) LINE(s, outline.p, outline.n, see_through(inks->accent, 0.13), (const double[]){13, 8, 4}[k], .how = PEN_CLOSED);
	}
	for (int i = 0; i < f.zone_count && is_printed(&f, i, f.zone_count); i++) draw_zone(&f, i);
	find_ways(&f);
	for (int i = 0; i < f.way_count && is_printed(&f, i, f.way_count); i++) draw_way(&f, i);
	for (int i = 0; i < f.field_count && is_printed(&f, i, f.field_count); i++) draw_airspace(&f, i);
	for (int i = 0; i < f.beacon_count && is_printed(&f, i, f.beacon_count); i++) draw_beacon(&f, i);
	draw_strips(&f);
	draw_masts(&f);
	draw_notes(&f);
	draw_tops(s, ink, TOP_DOT, 8, 26, true);
	for (int i = 0; i < town_count; i++) {
		const int rank = towns[i].rank;
		if (rank) name_up(towns[i].name, towns[i].name);
		LABEL(s, towns[i].at, towns[i].name, ink, cream, .size = (const double[]){8, 9.5, 12}[rank], .gap = (const double[]){6, 11, 18}[rank], .face = LETTERING_PLAIN);
	}
	draw_highest(&f, grid);
	draw_travelers(s, f.ways, f.way_count, GOES_PLANE, ink, 15, 0.5, cream);
}
