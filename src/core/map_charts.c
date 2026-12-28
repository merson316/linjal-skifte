#include <stdio.h>
#include <string.h>

#include "map_parts.h"

/* Charts of the air, of heights and of the moon, as Linjal's patternMapStyles.ts has them. */

static double drifting_at(void *of, double x, double y) { return noise_at(of, x, y); }

/* Marks at the corners of a square round a place. */
static void draw_corners(Sheet *s, Vec at, double x, double y, double length, Rgba color, double width) {
	static const int8_t CORNERS[][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
	for (int i = 0; i < 4; i++) {
		const double a = CORNERS[i][0], b = CORNERS[i][1];
		LINE(s, ((Vec[]){{at.x + a * x, at.y + b * (y - length)}, {at.x + a * x, at.y + b * y}, {at.x + a * (x - length), at.y + b * y}}), 3, color, width);
	}
}

/* --- Weather --- */

/* The air's own hills and hollows, that drift about and come back. */
typedef struct {
	Noise air, rain;
	double reach;
} Air;
static double wet_at(void *of, double x, double y) {
	const Air *a = of;
	return noise_at(&a->rain, x, y) * 0.55 + (0.62 - noise_at(&a->air, x, y)) * 0.9;
}

static int pressure_of(double level) { return (int)js_round(980 + (level - 0.12) / 0.76 * 54); }
static void write_pressure(Sheet *s, Vec at, double level, const Words *as) {
	char number[16];
	snprintf(number, sizeof number, "%d", pressure_of(level));
	lay_words(s, number, at, as);
}

static void draw_isobars(Sheet *s, Air *air, const Field *field) {
	const Pattern *p = s->p;
	const int count = (int)between(js_round(p->count), 3, 60), every = p->finish.heavy_every;
	if (!p->has_lines) return;
	for (int i = 1; i < count; i++)
		lay_level(s, field, 0.12 + (double)i / count * 0.76, 4, 0.5, &(Ink){own_line(p, s->inks.relief), p->line_width * (every > 0 && i % every == 0 ? 1.8 : 1)});
	/* What each heavy one says, wherever it crosses one of a few upright lines. */
	if (every <= 0) return;
	const Words as = {s->inks.relief, s->inks.paper, .size = 8.5, .align = TO_MIDDLE, .face = LETTERING_PLAIN};
	double levels[60];
	int level_count = 0;
	for (; level_count * every < count; level_count++) levels[level_count] = 0.12 + (double)(level_count * every) / count * 0.76;
	ready_words(s, &as, NULL);
	draw_crossings(s, (const double[]){-0.31, 0.04, 0.37}, 3, drifting_at, &air->air, levels, level_count, write_pressure, &as);
}

/* A shaft from where it blows, a barb for every ten knots. */
static void draw_winds(Sheet *s, const Noise *air) {
	const Rgba ink = s->inks.ink;
	Vec *winds;
	const int found = strewn(s, 98, 52, 160, &winds);
	for (int i = 0; i < found && i < js_round(found * share_of(s, MAP_SYMBOLS)); i++) {
		const Vec at = winds[i];
		const double by = 14;
		if (!has_room(s, at, 9, 9)) continue;
		keep_off(s, at, 9, 9);
		const double dx = noise_at(air, at.x + by, at.y) - noise_at(air, at.x - by, at.y), dy = noise_at(air, at.x, at.y + by) - noise_at(air, at.x, at.y - by);
		const double all = sqrt(dx * dx + dy * dy), l = all ? all : 1, ux = dy / l, uy = -dx / l, speed = between(l * 60, 0.7, 4);
		STROKE(s, at.x, at.y, at.x + ux * 19, at.y + uy * 19, ink, 1.1);
		for (int k = 0; k < speed; k++) {
			const double length = fmin(speed - k, 1), x = at.x + ux * (19 - k * 3.6), y = at.y + uy * (19 - k * 3.6);
			STROKE(s, x, y, x + (ux * 3 - uy * 7) * length, y + (uy * 3 + ux * 7) * length, ink, 1.1);
		}
		SHAPE(s, ring_of(s, at, 2.6, 16).p, 16, s->inks.paper, ink, 1.1);
	}
}

/* Fronts sweep between: cold with teeth, warm with half moons. */
static void draw_front(Sheet *s, const Air *air, int i) {
	Rng rng = rng_named(s, 950 + i);
	const double sx = rng_next(&rng), sy = rng_next(&rng);
	const Vec start = {(sx - 0.5) * s->width * 0.8, (sy - 0.5) * s->height * 0.7};
	const double turn = rng_next(&rng), bend = (rng_next(&rng) - 0.5) * 0.5, length = 190 + rng_next(&rng) * 160;
	const double sway = noise_at(&air->air, start.x, start.y) - 0.5;
	/* Each goes round a small circle of its own, and the air's own height pushes at it. */
	const Vec round = coral_turn(s->flow + turn);
	Vec line[25] = {{start.x + sway * 90 + round.x * air->reach * 90, start.y + sway * 60 + round.y * air->reach * 50}};
	for (int k = 0; k < 24; k++) line[k + 1] = out_from(line[k], turn + bend * (k / 24.0), length / 24);
	const Rgba color = i % 2 ? s->inks.accent : s->inks.field;
	Polys teeth = {0};
	LINE(s, line, 25, color, 3, .how = PEN_ROUND | PEN_SMOOTH);
	for (Spaced on = {0}; spaced_along(&on, line, 25, 22);) {
		const Vec at = on.spot, way = on.way, normal = {way.y, -way.x};
		if (i % 2 == 0) {
			polys_add(s->arena, &teeth, (Vec[]){{at.x - way.x * 6, at.y - way.y * 6}, {at.x + normal.x * 9.5, at.y + normal.y * 9.5}, {at.x + way.x * 6, at.y + way.y * 6}}, 3);
			continue;
		}
		Vec moon[11];
		for (int k = 0; k < 11; k++) {
			const Vec to = coral_turn(k / 20.0);
			moon[k] = (Vec){at.x + way.x * 6.4 * to.x + normal.x * 6.4 * to.y, at.y + way.y * 6.4 * to.x + normal.y * 6.4 * to.y};
		}
		polys_add(s->arena, &teeth, moon, 11);
	}
	AREA(s, &teeth, color);
}

/* Where the air's highest and lowest, in as many sizes as this: they grow in and shrink away. */
enum { SIZES_OF_CENTERS = 8, REACH_OF_CENTERS = 9 };
static void draw_centers(Sheet *s, const Field *field) {
	const double names = share_of(s, MAP_NAMES), largest = 40 * fmin(names, 1);
	Words as[2];
	if (names <= 0) return;
	for (int low = 0; low < 2; low++) {
		as[low] = (Words){low ? s->inks.accent : s->inks.field, s->inks.paper, .align = TO_MIDDLE, .face = LETTERING_PLAIN};
		for (int step = 1; step <= SIZES_OF_CENTERS; step++) {
			as[low].size = largest * step / SIZES_OF_CENTERS;
			ready_words(s, &as[low], low ? "L" : "H");
		}
		as[low].size = 10;
		ready_words(s, &as[low], NULL);
	}
	const int columns = field->columns, rows = field->rows, wide = columns + 1;
	for (int r = 3; r < rows - 3; r++)
		for (int c = 3; c < columns - 3; c++) {
			const double here = field->values[r * wide + c];
			bool is_high = true, is_low = true;
			double sum = 0;
			int asked = 0;
			for (int y = -REACH_OF_CENTERS; y <= REACH_OF_CENTERS && (is_high || is_low); y++)
				for (int x = -REACH_OF_CENTERS; x <= REACH_OF_CENTERS; x++) {
					if (r + y < 0 || r + y > rows || c + x < 0 || c + x > columns || (!x && !y)) continue;
					const double other = field->values[(r + y) * wide + c + x];
					is_high &= here > other, is_low &= here < other;
					sum += other, asked++;
				}
			const Vec at = field_place(field, c, r);
			if ((!is_high && !is_low) || fabs(at.x) > s->width / 2 - 24 || fabs(at.y) > s->height / 2 - 34) continue;
			/* One that's hardly higher than what's round it is small. */
			const double step = js_round(between((fabs(here - sum / asked) - 0.006) * 26, 0, 1) * SIZES_OF_CENTERS);
			if (step == 0) continue;
			Words large = as[!is_high];
			large.size = largest * step / SIZES_OF_CENTERS;
			lay_words(s, is_high ? "H" : "L", at, &large);
			if (step > SIZES_OF_CENTERS / 2) write_pressure(s, (Vec){at.x, at.y + large.size * 0.65}, here, &as[!is_high]);
		}
}

void draw_weather(Sheet *s) {
	const MapInks *inks = &s->inks;
	const Rgba paper = inks->paper, ink = inks->ink, sea = color_mix(paper, inks->water, 0.8);
	for (int i = 0; i < 3; i++) tint_land(s, (const double[]){0.2, 0.45, 0.7}[i], color_mix(paper, inks->green, 0.25 + i * 0.15));
	lay_woods(s, see_through(inks->green, 0.4));
	shade_land(s, rgb(0x26343c), rgb(0xffffff), 0.7, 5);
	lay_rivers(s, sea, 1);
	flood_land(s, &sea, 1, see_through(ink, 0.55), 1.1);
	draw_grid(s, see_through(ink, 0.5), 170, 0.6, SIGN_LINES, false);
	draw_the_rest(s, 0);

	Air air = {noise_make(s->arena, s->seed + 95, 620, 0.16), noise_make(s->arena, s->seed + 96, 150, 0.7), fmax(s->own->shares[MAP_TRAVELERS], 0.15) * 0.5};
	noise_drift(&air.air, s->flow, air.reach), noise_drift(&air.rain, s->flow, air.reach);
	const Field field = field_of(s, drifting_at, &air.air, 13), wet = field_of(s, wet_at, &air, 9);
	const double print = share_of(s, MAP_OVERPRINT);
	const Rgba deep = color_mix(inks->water, inks->field, 0.5);
	for (int i = 0; i < 4 && print > 0; i++) {
		const Rgba color = i == 3 ? inks->accent : i == 2 ? color_mix(inks->accent, rgb(0xffd23c), 0.65) : deep;
		fill_where(s, &wet, (const double[]){0.36, 0.45, 0.53, 0.6}[i] + (1 - print) * 0.3, see_through(color, (const double[]){0.28, 0.4, 0.55, 0.6}[i]));
	}
	draw_isobars(s, &air, &field);
	draw_winds(s, &air.air);
	for (int i = 0; i < js_round(4 * print); i++) draw_front(s, &air, i);
	draw_centers(s, &field);
}

/* --- Heights --- */

void draw_survey(Sheet *s) {
	const MapInks *inks = &s->inks;
	const Rgba paper = inks->paper;
	for (int i = 0; i < 3; i++) tint_land(s, 0.25 + i * 0.25, color_mix(paper, inks->relief, 0.05 + i * 0.05));
	lay_woods(s, color_mix(paper, inks->green, 0.7));
	shade_land(s, inks->relief, rgb(0xffffff), 0.9, 5);
	Heavy *heavy;
	const int heavy_count = lay_contours(s, inks->relief, false, 1, &heavy);
	lay_rivers(s, inks->water, 1);
	flood_land(s, (const Rgba[]){color_mix(paper, inks->water, 0.28)}, 1, inks->relief, 1.6);
	draw_grid(s, inks->ink, 120, 0.7, SIGN_CROSSES, false);
	draw_the_rest(s, 0);
	draw_contour_numbers(s, heavy, heavy_count, inks->relief, paper);
	/* Points sighted from one another. */
	Vec points[12];
	const int found = tops_on(s, 12, points);
	for (int i = 0; i < found && i < js_round(found * share_of(s, MAP_OVERPRINT)); i++)
		for (int k = 0; k < i; k++) {
			const double x = points[k].x - points[i].x, y = points[k].y - points[i].y;
			if (x * x + y * y < 90000) LINE(s, ((Vec[]){points[i], points[k]}), 2, see_through(inks->accent, 0.75), 0.9);
		}
	draw_tops(s, inks->accent, TOP_RING, 8.5, 12, false);
	Poly lines[14];
	int line_count = 0;
	for (int i = 0; i < heavy_count && line_count < 14; i++)
		if (heavy[i].spots.n > 40) lines[line_count++] = heavy[i].spots;
	draw_travelers(s, lines, line_count, GOES_DOT, inks->accent, 3, 1, paper);
}

static void lay_town_dots(Sheet *s, Rgba color, double size) {
	Town towns[MOST_TOWNS];
	const int count = towns_shown(s, towns);
	lay_dots(s, NULL, 0, color, size);
	for (int i = 0; i < count; i++) lay_dots(s, &towns[i].at, 1, color, size);
}

/* The land in tints from low to high, each edge a shadow over the last. */
static Rgba height_color(const Sheet *s, double share) {
	return color_mix(s->inks.paper, color_ramp(s->inks.all, s->inks.count, pow(between(share, 0, 1), 0.85)), fmin(share_of(s, MAP_HEIGHT_COLORS), 1));
}
void draw_relief(Sheet *s) {
	enum { STEPS = 16 };
	const MapInks *inks = &s->inks;
	const Rgba paper = inks->paper, white = rgb(0xffffff), black = rgb(0), first = inks->all[0], last = inks->all[inks->count - 1];
	const double low = fmax(s->sea, 0) + 0.001, risen = left_of(s->flow * s->own->climb, 1);
	fill_above(s, low, height_color(s, 0));
	for (int i = 0; i < STEPS; i++) fill_above(s, low + (i + risen) / STEPS * (1 - low) * 0.94, height_color(s, (i + risen) / (STEPS - 1)));
	lay_woods(s, see_through(color_mix(first, black, 0.35), 0.45));
	shade_land(s, rgb(0x0a1420), rgb(0xfff6df), 1.05, 11);
	lay_contours(s, paper, false, 0.35, NULL);
	lay_rivers(s, color_mix(paper, white, 0.15), 1);
	const Rgba shore = color_mix(paper, first, 0.3), ink = color_mix(paper, black, 0.4), cream = color_mix(last, white, 0.5);
	flood_land(s, (const Rgba[]){shore, color_mix(shore, paper, 0.5), paper, color_mix(paper, black, 0.18)}, 4, ink, 0);
	draw_grid(s, white, 150, 0.6, SIGN_LINES, false);
	draw_railways(s, ink, (Rgba){0}, 1.4);
	draw_roads(s, &(RoadInks){.casing = ink, .fill = last, .minor = ink, .width = 1.8}, NULL);
	lay_town_dots(s, ink, 6);
	lay_town_dots(s, white, 3);
	NAMES(s, cream, ink, .gap = 6);
	draw_tops(s, cream, TOP_TRIANGLE, 8.5, 14, false);
	Poly lines[10];
	const int found = trails_over(s, 3, true, lines);
	for (int i = 0; i < found && i < js_round(3 * share_of(s, MAP_OVERPRINT)); i++) LINE(s, lines[i].p, lines[i].n, cream, 2, 4, 3);
	int count = 0;
	for (; count < 10 && count < s->land.river_count; count++) lines[count] = s->land.rivers[count].spots;
	draw_travelers(s, lines, count, GOES_DOT, cream, 2.2, 1, (Rgba){0});
}

/* Sheets of paper cut to the land's outlines and stacked, each throwing a shadow on the last. */
void draw_cut_paper(Sheet *s) {
	const MapInks *inks = &s->inks;
	const Pattern *p = s->p;
	const Rgba paper = inks->paper, white = rgb(0xffffff), ink = color_mix(paper, rgb(0), 0.35);
	const int sheets = (int)between(js_round(p->count), 2, 24);
	const double climb = left_of(s->flow * s->own->climb, 1), shadow = share_of(s, MAP_SHADING), amount = fmin(share_of(s, MAP_HEIGHT_COLORS), 1), low = -0.32;
	for (int i = 0; i <= sheets; i++) {
		const double share = (i + climb) / sheets, level = low + share * (1.02 - low) + s->sea, on = fmax(level, 0);
		/* The lowest comes up out of the ground, with nothing round it yet. */
		const double up = between(share * sheets, 0, 1);
		const Rgba color = color_mix(paper, color_ramp(inks->ramp, inks->count + 1, share), amount);
		const Regions land = land_above(s, level);
		for (int k = 0; k < 3 && shadow > 0; k++) {
			const double by = (const double[]){9, 5.5, 2.5}[k], strength = (const double[]){0.1, 0.14, 0.2}[k];
			Polys fallen = {0};
			for (int j = 0; j < land.outlines.n; j++) {
				const Poly outline = land.outlines.v[j];
				polys_add(s->arena, &fallen, outline.p, outline.n);
				for (int n = 0; n < outline.n; n++) fallen.v[j].p[n].x -= s->sun.x * by, fallen.v[j].p[n].y -= s->sun.y * by;
			}
			AREA(s, &fallen, see_through(rgb(0x050a14), js_round(strength * shadow * up * 1000) / 1000), .holes = land.holes, .is_smooth = true, .level = &on);
		}
		AREA(s, &land.outlines, color, own_line(p, color_mix(color, white, 0.32 * up)), p->has_lines ? p->line_width : 0, land.holes, true, &on);
	}
	lay_rivers(s, paper, 1);
	draw_trees(s, ink, 4.4, 13);
	draw_grid(s, white, 110, 0.7, SIGN_LINES, false);
	draw_railways(s, ink, (Rgba){0}, 1.4);
	draw_roads(s, &(RoadInks){.casing = ink, .fill = white, .minor = ink, .width = 1.8}, NULL);
	lay_town_dots(s, white, 5.5);
	NAMES(s, white, ink, .gap = 7);
	draw_tops(s, white, TOP_TRIANGLE, 9, 8, false);
	Poly trails[3];
	const int count = (int)fmin(trails_over(s, 3, true, trails), js_round(3 * share_of(s, MAP_OVERPRINT)));
	for (int i = 0; i < count; i++) LINE(s, trails[i].p, trails[i].n, white, 2.2, 0.01, 2.4, PEN_ROUND);
	draw_travelers(s, trails, count, GOES_DOT, white, 3.4, 1, (Rgba){0});
}

/* The land as a cloud of points, each as bright as the ground there is lit and high. */
void draw_laser_scan(Sheet *s) {
	enum { STEPS = 11 };
	const MapInks *inks = &s->inks;
	const Rgba *ramp = inks->ramp, bright = ramp[inks->count], water = color_mix(inks->water, rgb(0x7fe8ff), 0.45);
	const double amount = fmax(share_of(s, MAP_SHADING), 0.05), apart = fmax(sqrt(s->width * s->height / 60000), 2.2), colored = share_of(s, MAP_HEIGHT_COLORS);
	const int columns = (int)ceil(s->width / apart), rows = (int)ceil(s->height / apart), all = (columns + 1) * (rows + 1);
	Rng rng = rng_named(s, 960);
	Vec *spots = spots_for(s, all);
	uint8_t *steps = arena_alloc(s->arena, (size_t)all);
	int count = 0;
	for (int i = 0; i < all; i++) {
		const double jx = rng_next(&rng), jy = rng_next(&rng), thrown = rng_next(&rng);
		const Vec at = {(i % (columns + 1) + jx - columns / 2.0) * apart, (i / (columns + 1) + jy - rows / 2.0) * apart};
		const double high = height_at(s, at);
		if (high < s->sea && thrown > 0.16) continue;
		const double light = between(0.5 + light_at(s, at) * 0.62 * amount, 0, 1);
		/* A bar of light goes over once a loop. */
		const double past = left_of(s->flow - (at.x / s->width + 0.5), 1);
		const double lit = s->flow == 0 ? 0 : fmax(1 - past * 9, 0) * fmin(fmin(s->flow * 8, (1 - s->flow) * 8), 1);
		const double value = part_way(light * 0.55, light * (0.24 + fmax(high - s->sea, 0) * 1.05), colored) + lit * 0.35;
		const double step = floor(between(value, 0, 0.999) * STEPS + (thrown - 0.5) * 0.7);
		if (step >= 1) spots[count] = at, steps[count++] = (uint8_t)fmin(step, STEPS - 1);
	}
	for (int step = 1; step < STEPS; step++) {
		const Rgba color = color_ramp(ramp, inks->count + 1, (double)step / (STEPS - 1));
		const double size = apart * (0.52 + step * 0.055);
		lay_dots(s, NULL, 0, color, size);
		for (int i = 0; i < count; i++)
			if (steps[i] == step) lay_dots(s, &spots[i], 1, color, size);
	}
	lay_woods(s, see_through(inks->green, 0.25));
	Heavy *heavy;
	const int heavy_count = lay_contours(s, inks->all[inks->count / 2], false, 0.7, &heavy);
	lay_rivers(s, water, 0.6);
	if (share_of(s, MAP_RIVERS) > 0) lay_level(s, &s->land.grid, s->sea, 9, 0.5, &(Ink){water, 1.2});
	draw_grid(s, bright, 120, 0.7, SIGN_CROSSES, false);
	draw_railways(s, bright, (Rgba){0}, 1.4);
	draw_roads(s, &(RoadInks){.casing = bright, .fill = inks->paper, .minor = bright, .width = 1.4}, NULL);
	lay_town_dots(s, bright, 5);
	NAMES(s, bright, .gap = 6, .sizes = {8, 9.5, 12});
	/* Squares picked out to be looked at closer. */
	Vec tops[10];
	const int found = tops_on(s, 10, tops);
	for (int i = 0; i < found && i < js_round(10 * share_of(s, MAP_OVERPRINT)); i++) {
		char height[20], number[16];
		draw_corners(s, tops[i], 20, 20, 8, bright, 1.4);
		keep_off(s, tops[i], 20, 20);
		snprintf(height, sizeof height, "Z %d.%d", metres_at(s, tops[i]), i * 37 % 10), snprintf(number, sizeof number, "P %02d", i + 1);
		lay_label(s, tops[i], (const char *[]){height, number}, 2, &(Words){bright, .box = inks->paper, .size = 7.5, .gap = 24});
	}
	draw_tops(s, bright, TOP_DOT, 7.5, 14, false);
	Poly lines[12];
	int line_count = 0;
	for (; line_count < 12 && line_count < heavy_count; line_count++) lines[line_count] = heavy[line_count].spots;
	draw_travelers(s, lines, line_count, GOES_DOT, bright, 2.4, 1, (Rgba){0});
}

/* --- Seen from above --- */

/* A sweep that turns once as the map flows. */
static void draw_sweep(Sheet *s) {
	const Rgba bright = s->inks.ink;
	const Vec middle = {s->width * 0.06, s->height * 0.04};
	const double reach = fmin(s->width, s->height) * 0.46, at = s->flow + 0.09;
	for (int i = 0; i < 3; i++) {
		Vec fan[14] = {middle};
		for (int k = 0; k < 13; k++) fan[k + 1] = out_from(middle, at - (const double[]){0.16, 0.1, 0.05}[i] * (12 - k) / 12, reach);
		SHAPE(s, fan, 14, see_through(bright, 0.1));
	}
	LINE(s, ((Vec[]){middle, out_from(middle, at, reach)}), 2, bright, 1.8);
	for (int i = 0; i < 3; i++) LINE(s, ring_of(s, middle, reach * (const double[]){1, 0.66, 0.33}[i], 90).p, 90, see_through(bright, 0.45), 0.9, 3, 4, PEN_CLOSED);
}

static void draw_course(Sheet *s, const Poly course) {
	const Rgba bright = s->inks.ink, accent = s->inks.accent, paper = s->inks.paper;
	char words[3][24];
	LINE(s, course.p, course.n, accent, 1.4, 3, 3);
	for (int i = 0; i < course.n; i++) {
		const Vec at = course.p[i];
		SHAPE(s, ((Vec[]){out_from(at, 0, 5), out_from(at, 0.25, 5), out_from(at, 0.5, 5), out_from(at, 0.75, 5)}), 4, paper, accent, 1.4);
		snprintf(words[0], sizeof words[0], "W%d", i + 1);
		LABEL(s, at, words[0], accent, .size = 7.2, .gap = 8);
	}
	const double inset = 14 + (s->own->has_frame ? 40 : 0), x = s->width / 2 - inset, y = s->height / 2 - inset;
	draw_corners(s, (Vec){0, 0}, x, y, 18, bright, 2);
	snprintf(words[0], sizeof words[0], "SECTOR 12-C");
	snprintf(words[1], sizeof words[1], "ALT %d M", 1000 + metres_at(s, (Vec){0, 0}));
	snprintf(words[2], sizeof words[2], "SCAN %02d%%", (int)js_round(s->flow * 100));
	for (int i = 0; i < 3; i++) {
		const Words as = {bright, paper, .size = 8};
		if (i == 2) ready_words(s, &as, NULL);
		lay_words(s, words[i], (Vec){-x + 10, -y + 14 + i * 11}, &as);
	}
	draw_travelers(s, &course, 1, GOES_PLANE, accent, 13, 1, paper);
}

void draw_recon(Sheet *s) {
	const MapInks *inks = &s->inks;
	const Rgba paper = inks->paper, bright = inks->ink;
	for (int i = 0; i < 4; i++) tint_land(s, (const double[]){0.08, 0.22, 0.4, 0.6}[i], color_mix(paper, inks->relief, 0.1 + i * 0.09));
	lay_woods(s, see_through(inks->green, 0.6));
	shade_land(s, rgb(0), inks->relief, 1, 5);
	Heavy *heavy;
	const int heavy_count = lay_contours(s, color_mix(inks->relief, bright, 0.35), false, 0.85, &heavy);
	lay_rivers(s, inks->water, 0.7);
	flood_land(s, (const Rgba[]){color_mix(paper, inks->water, 0.16)}, 1, bright, 1.5);
	draw_grid(s, inks->relief, 60, 0.8, SIGN_CROSSES, false);
	draw_the_rest(s, 0);
	const double print = share_of(s, MAP_OVERPRINT);
	if (print > 0) draw_sweep(s);
	/* What it has found. */
	Vec *targets;
	const int found = strewn(s, 70, 115, 16, &targets);
	for (int i = 0; i < found && i < js_round(16 * share_of(s, MAP_SYMBOLS)); i++) {
		const Vec at = targets[i];
		if (!has_room(s, at, 14, 14)) continue;
		keep_off(s, at, 14, 14);
		const Rgba color = i % 4 == 1 ? inks->accent : bright;
		draw_corners(s, at, 11, 11, 5, color, 1.5);
		lay_dots(s, &at, 1, color, 3.4);
		Rng rng = rng_named(s, 970 + i);
		char words[3][20];
		snprintf(words[0], sizeof words[0], "T-%02d", i + 1);
		snprintf(words[1], sizeof words[1], "61.%dN", 1000 + (int)(rng_next(&rng) * 8999));
		snprintf(words[2], sizeof words[2], "ALT %d", metres_at(s, at));
		lay_label(s, at, (const char *[]){words[0], words[1], words[2]}, 3, &(Words){color, paper, .size = 7.2, .gap = 15});
	}
	const Poly course = chain_of(s, targets, found, 9, INFINITY);
	for (int i = 0; i < course.n; i++) course.p[i].x += 26, course.p[i].y += 30;
	if (print > 0 && course.n > 2) draw_course(s, course);
	draw_tops(s, bright, TOP_DOT, 7, 14, false);
	draw_contour_numbers(s, heavy, (int)fmin(heavy_count, 5), bright, paper);
}

void draw_moon(Sheet *s) {
	static const char *const NAMED[] = {"HALLORAN", "ALDMERE", "ILEX", "TARN", "VESPER", "ORRIN", "CALDER", "SABLE", "WREN", "MARROW", "FENN", "LOWE"};
	const MapInks *inks = &s->inks;
	const Rgba paper = inks->paper, dark = inks->ink, pale = color_mix(paper, rgb(0xffffff), 0.35);
	Noise maria = noise_make(s->arena, s->seed + 73, 380, 0.35);
	const Field field = field_of(s, drifting_at, &maria, 12);
	fill_where(s, &field, 0.52, see_through(inks->water, 0.55 * fmin(share_of(s, MAP_HEIGHT_COLORS), 1)));
	for (int i = 0; i < 2; i++) tint_land(s, i ? 0.75 : 0.55, color_mix(paper, inks->green, 0.4 + i * 0.4));
	shade_land(s, dark, rgb(0xfffaf0), 1.5, 11);
	lay_woods(s, see_through(inks->green, 0.4));
	Heavy *heavy;
	const int heavy_count = lay_contours(s, inks->relief, false, 0.6, &heavy);
	lay_rivers(s, inks->water, 1);
	flood_land(s, (const Rgba[]){color_mix(paper, inks->water, 0.7)}, 1, inks->relief, 1.2);
	draw_grid(s, inks->relief, 150, 0.6, SIGN_LINES, false);
	draw_the_rest(s, 0);
	Vec *spots, tops[8];
	int found = strewn(s, 75, 135, 12, &spots);
	for (int i = 0; i < found; i++)
		LABEL(s, spots[i], NAMED[i], dark, pale, .size = 8.5 + i % 3 * 2, .spacing = 0.16, .is_centered = true, .face = LETTERING_PLAIN);
	found = strewn(s, 76, 190, 8, &spots);
	const int top_count = tops_on(s, 8, tops);
	Poly drives[8];
	int drive_count = 0;
	for (int i = 0; i < found && i < js_round(8 * share_of(s, MAP_OVERPRINT)); i++) {
		const Vec at = spots[i];
		char site[] = "SITE A";
		site[5] = (char)('A' + i);
		s->pen.areas++;
		LINE(s, ring_of(s, at, 9, 34).p, 34, inks->accent, 2, .how = PEN_CLOSED);
		for (int k = 0; k < 4; k++) LINE(s, ((Vec[]){out_from(at, k / 4.0, 5), out_from(at, k / 4.0, 13)}), 2, inks->accent, 2);
		keep_off(s, at, 13, 13);
		LABEL(s, at, site, inks->accent, pale, .size = 9, .gap = 15, .face = LETTERING_PLAIN, .is_bold = true);
		if (i >= top_count) continue;
		const Poly way = way_to(places_of(s), at, tops[i], 20), drive = thinned(s, way.p, way.n, false, 0.8);
		if (drive.n <= 3) continue;
		drives[drive_count++] = (Poly){drive.p + 1, drive.n - 1};
		LINE(s, drive.p + 1, drive.n - 1, inks->accent, 1.8, 4, 2.6);
	}
	draw_tops(s, dark, TOP_TRIANGLE, 7.5, 10, false);
	draw_contour_numbers(s, heavy, heavy_count, dark, pale);
	draw_travelers(s, drives, drive_count, GOES_DOT, inks->accent, 4, 1, rgb(0xffffff));
}
