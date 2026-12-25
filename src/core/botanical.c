#include <string.h>

#include "botanical_parts.h"
#include "own.h"
#include "v8sort.h"

/* Botanical, Linjal's patternBotanical.ts: plants drawn from what grew (botanical_garden.c), as a textile's are, flat and sure.
 * What lies in front has a thin rim of the ground round it. Things that don't lie on each other share a layer, and in a layer
 * all of one colour is one shape, so hundreds of leaves come to a few dozen shapes. */

/* Room for every layer of a band and every level of a layer, with a place between any two levels for the line round it. */
enum { EACH_LEVEL = 2, EACH_LAYER = 800, EACH_BAND = 80000, EACH_SHADOW = EACH_BAND * BAND_COUNT };
/* How many things grow to a square of its size, counted for against the most cells there can be. */
enum { PLANTS_PER_SQUARE = 10, MOST_CELLS = 4000 };
/* How many things are drawn before what was only needed for them is let go. */
enum { THINGS_AT_ONCE = 64 };
/* How large a leaf is drawn as a rule, and the smallest at which it shows all it has, in px. */
#define USUAL_SIZE 170
#define SMALLEST_WHOLE 110
/* How many times half its width a line may reach past a sharp corner, as a leaf's tip is. */
#define MITER 10
#define FLARE 1.5        /* how much wider a side stem is where it grows out of another */
#define BREEZE_REACH 2   /* the furthest a breeze takes anything, as a share of a leaf */
#define BARELY 0.02      /* how much of a thing there has to be for any of it to show, as a share of its size */

/* What's drawn at one level with one pen. */
typedef struct {
	int level, set, next; /* the next with the same key's place, counted from 1 */
	Pen pen;              /* as it was asked for, its widths each one of a few */
	bool is_round;        /* the line round something, as the pattern's own lines are */
	Polys drawn;
} PlantSheet;

typedef struct {
	Drawing d;
	Maker *m;
	double size;
	PlantSheet *sheets;
	int sheet_count, sheet_room, heads[1024];
	bool has_round, goes_round, is_shadow;
	Rgba shadow;
	double line_width; /* of what's round things */
	Path path;
	/* Of the thing being drawn. */
	int level, set;
	Copies copies;
	Vec at;
	double share; /* how large it is */
	bool draws_itself; /* as it's grown: a tendril */
	bool only_opens;   /* the sheets it would be on, for a picture that isn't grown yet */
} Garland;

/* In hundredths, a hair up, so a place midway between two goes the same way everywhere. */
static double rounded(double value) { return js_round(value * 100 + 1e-6) / 100 + 0.0; }

/* A width as one of a few, each a quarter more than the last, so what's drawn with them gathers. */
static double one_of_few(double width, double size) { return width > 0 ? size * exp(js_round(log(width / size) / 0.24) * 0.24) : 0; }

/* --- Inks --- */

Rgba ink_of(const Drawing *d, double number) {
	const Pattern *p = d->p;
	const int count = p->color_count;
	if (number <= count || count < 2) return p->colors[(int)fmin(number, count) - 1];
	/* What's inside a flower (the sixth) is pale on them all; what's before it is as the last. */
	return number < 6 ? p->colors[count - 1] : color_mix(p->colors[count - 1], d->is_dark ? d->lightest : d->ground, 0.72);
}

Rgba ink_glow(Rgba color) {
	const Lab lab = color_lab(color);
	/* A pale one grows stronger; one that's strong already only grows deeper: past this, a red or an orange glares. */
	const double by = fmin(1.4, fmax(0.165 / fmax(hypot(lab.a, lab.b), 1e-4), 1.02));
	return color_shown((Lab){lab.l * 0.85, lab.a * by, lab.b * by});
}

Rgba ink_back(const Drawing *d, Rgba color) { return color_mix(color, d->is_dark ? d->lightest : d->ground, d->is_dark ? 0.34 : 0.45); }

/* --- Sheets --- */

static bool same_color(Rgba a, Rgba b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

static PlantSheet *sheet_at(Garland *g, int level, const Pen *pen, bool is_round) {
	const int set = g->set, slot = (int)(((unsigned)level * 31u + (unsigned)set * 7u + pen->color.r * 3u + pen->color.g * 5u + pen->color.b) % 1024);
	for (int i = g->heads[slot]; i; i = g->sheets[i - 1].next) {
		const PlantSheet *s = &g->sheets[i - 1];
		const Pen *o = &s->pen;
		if (s->level == level && s->set == set && s->is_round == is_round && same_color(o->color, pen->color) && o->line_width == pen->line_width &&
			o->rim == pen->rim && o->taper == pen->taper && o->is_flared == pen->is_flared && o->has_rim_color == pen->has_rim_color &&
			(!pen->has_rim_color || same_color(o->rim_color, pen->rim_color)))
			return &g->sheets[i - 1];
	}
	g->sheets = room_for(g->m->arena, g->sheets, g->sheet_count, &g->sheet_room, sizeof *g->sheets);
	g->sheets[g->sheet_count] = (PlantSheet){.level = level, .set = set, .next = g->heads[slot], .pen = *pen, .is_round = is_round};
	g->heads[slot] = ++g->sheet_count;
	return &g->sheets[g->sheet_count - 1];
}

static void reach_to(Box *box, double x, double y) {
	*box = (Box){fmin(box->min_x, x), fmin(box->min_y, y), fmax(box->max_x, x), fmax(box->max_y, y)};
}

/* The box lines stay in, handles and all. */
static Box reach_of(const Loop *loops, int count) {
	Box box = {INFINITY, INFINITY, -INFINITY, -INFINITY};
	for (int i = 0; i < count; i++) {
		for (int k = 0; k < loops[i].n; k++) {
			const Knot *knot = &loops[i].v[k];
			reach_to(&box, knot->at.x, knot->at.y);
			if (knot->has_into) reach_to(&box, knot->at.x + knot->into.x, knot->at.y + knot->into.y);
			if (knot->has_out) reach_to(&box, knot->at.x + knot->out.x, knot->at.y + knot->out.y);
		}
	}
	return box;
}

static Vec placed(Vec at, double x, double y) { return (Vec){rounded(at.x + x), rounded(at.y + y)}; }

static Vec handled(Vec at, Vec handle) { return (Vec){at.x + rounded(handle.x), at.y + rounded(handle.y)}; }

static void draw_loop(Garland *g, Polys *drawn, const Loop *loop, bool is_closed, double x, double y) {
	g->path.n = 0;
	const int sides = loop->n - !is_closed;
	for (int i = 0; i < sides; i++) {
		const Knot *from = &loop->v[i], *to = &loop->v[(i + 1) % loop->n];
		const Vec a = placed(from->at, x, y), d = placed(to->at, x, y);
		const bool has_out = from->has_out, has_into = to->has_into;
		if (!has_out && !has_into) path_add(g->m, &g->path, a);
		else path_curve(g->m, &g->path, a, has_out ? handled(a, from->out) : a, has_into ? handled(d, to->into) : d, d);
	}
	if (!is_closed) path_add(g->m, &g->path, placed(loop->v[loop->n - 1].at, x, y));
	polys_add(g->m->arena, drawn, g->path.p, g->path.n);
}

/* Draws on the sheet of a pen at a level, if any of it reaches the picture. */
static void gather(Garland *g, int level, const Pen *asked, const Loop *loops, int count, bool is_round) {
	Pen pen = *asked;
	const double rim = pen.rim;
	const int parts = g->only_opens && rim > 0 ? 3 : 1;
	PlantSheet *sheet = NULL;
	pen.line_width = one_of_few(pen.line_width, g->size);
	/* How much of its rim something has as it grows: a step at a time, each a sheet. */
	for (int i = 0; i < parts; i++) {
		pen.rim = one_of_few(rim * (const double[]){1, 0.5, 0}[i], g->size);
		sheet = sheet_at(g, level, &pen, is_round);
	}
	if (g->only_opens) return;
	/* A line by itself, areas all together, since petals meet at their foot and what they enclose there goes by every one. */
	const bool is_line = pen.line_width > 0;
	const double pad = fmax((is_round ? g->line_width : pen.line_width) / 2, pen.rim) * MITER, w = g->m->w, h = g->m->h;
	for (int from = 0; from < count; from += is_line ? 1 : count) {
		const int together = is_line ? 1 : count;
		const Box box = reach_of(&loops[from], together);
		for (int j = g->copies.from_j; j <= g->copies.to_j; j++) {
			for (int i = g->copies.from_i; i <= g->copies.to_i; i++) {
				const double x = w * i, y = h * j;
				if (!(box.max_x + x > -pad && box.min_x + x < w + pad && box.max_y + y > -pad && box.min_y + y < h + pad)) continue;
				for (int k = 0; k < together; k++) draw_loop(g, &sheet->drawn, &loops[from + k], !is_line, x, y);
			}
		}
	}
}

/* What a thing draws at one of its levels, as large as it has grown. */
static void put(Garland *g, int level, const Pen *asked, const Loops *loops, bool is_round) {
	if (!loops->n) return;
	Pen pen = *asked;
	level = g->level + level * EACH_LEVEL - is_round;
	if (g->share >= 1 || g->draws_itself) {
		gather(g, level, &pen, loops->v, loops->n, is_round);
		return;
	}
	/* Fine lines run out from where they start once there's room for them, and rims come with them. */
	const double fine = clamp((g->share - 0.3) / 0.5, 0, 1);
	const bool is_line = pen.line_width > 0, is_bare = g->share < BARELY || ((is_line || is_round) && fine == 0);
	pen.rim *= g->share < 0.35 ? 0 : g->share < 0.7 ? 0.5 : 1;
	Loop *drawn = arena_alloc(g->d.arena, (size_t)loops->n * sizeof *drawn);
	for (int i = 0; i < loops->n && !is_bare; i++) {
		const Loop loop = is_line ? drawn_in(g->d.arena, loops->v[i], loops->v[i].v[0].at, fine) : loops->v[i];
		drawn[i] = drawn_in(g->d.arena, loop, g->at, g->share);
	}
	gather(g, level, &pen, drawn, is_bare ? 0 : loops->n, is_round);
}

void put_at(Drawing *d, int level, const Pen *pen, const Loops *loops) {
	Garland *g = (Garland *)d;
	Pen plain;
	if (g->is_shadow) {
		/* In one colour, it's only what it covers. */
		if (level % 6 != PUT_BODY && level != PUT_TOP) return;
		plain = (Pen){.color = g->shadow, .line_width = pen->line_width, .taper = pen->taper};
		pen = &plain;
	}
	put(g, level, pen, loops, false);
}

void put_body(Drawing *d, int level, const Pen *asked, const Loops *loops) {
	Garland *g = (Garland *)d;
	Pen pen = *asked;
	const Rgba color = pen.color;
	if (d->is_line) {
		pen.color = d->ground;
		pen.has_rim_color = false;
	}
	put_at(d, level, &pen, loops);
	if (g->is_shadow || !g->has_round) return;
	const Rgba dark = d->is_dark ? (Rgba){0, 0, 0, 255} : (Rgba){0x14, 0x10, 0x0c, 255};
	put(g, level + PUT_TOP - PUT_BODY, &(Pen){.color = own_line(d->p, d->is_line ? color : color_mix(color, dark, 0.55))}, loops, true);
}

void put_one(Drawing *d, int level, const Pen *pen, Loop loop) { put_at(d, level, pen, &(Loops){&loop, 1, 1}); }
void body_one(Drawing *d, int level, const Pen *pen, Loop loop) { put_body(d, level, pen, &(Loops){&loop, 1, 1}); }

/* The stems of a garden are all at one level, in one set. */
static void put_stem(Garland *g, const Pen *asked, const Loops *loops) {
	const int set = g->set;
	Pen pen = *asked;
	if (g->is_shadow) pen.color = g->shadow;
	g->set = 0;
	gather(g, g->level / EACH_SHADOW * EACH_SHADOW + STEM_BAND * EACH_BAND, &pen, loops->v, loops->n, false);
	g->set = set;
}

void put_stalk(Drawing *d, const Pen *pen, const Loops *loops) {
	Garland *g = (Garland *)d;
	Loop near[1];
	if (g->share < 1) near[0] = drawn_in(d->arena, loops->v[0], g->at, g->share);
	put_stem(g, pen, &(Loops){g->share < 1 ? near : loops->v, g->share < BARELY ? 0 : 1, 1});
}

/* --- Gardens --- */

/* Whether a side stem has room to widen at its foot: never past what it grows from there. */
static bool flares(const Stem *stem) {
	const Stem *parent = stem->parent;
	return parent && stem->width * FLARE <= parent->width * lerp(1, parent->taper, (double)stem->parent_spot / (parent->spots.n - 1)) * 1.05;
}

/* Which of its copies show, of what's in a box: `to` is below `from` if none does. */
static Copies copies_in(const Garland *g, Box box, double pad) {
	const double w = g->m->w, h = g->m->h;
	if (g->goes_round) return copies_shown(w, h, box, pad);
	return box.max_x > -pad && box.min_x < w + pad && box.max_y > -pad && box.min_y < h + pad ? (Copies){0} : (Copies){0, -1, 0, -1};
}

/* Draws all that grew in one garden, from a level up. For a stage it only opens the sheets that flowers so far open need. */
static void draw_garden(Garland *g, const Garden *garden, int from, double stage) {
	Drawing *d = &g->d;
	const Pattern *p = d->p;
	const double growth = g->only_opens ? 1 : d->own[GARDEN_GROWTH], whole = garden_whole(garden), size = g->size;
	Arena *standing = arena_new();
	const Blown blown = garden_blown(standing, garden, p, g->m->w, g->m->h, size);
	const double sway = blown.is_still ? 0 : size * BREEZE_REACH * blown.breeze;
	/* How far a rim or an outline reaches past what it goes round, at a sharp tip. */
	const double around = fmax(d->rim, g->has_round ? fmax(p->line_width, g->line_width) / 2 : 0) * MITER;
	g->level = from;
	g->share = 1;
	d->arena = arena_new();
	for (int i = 0; i < garden->stem_count && stage >= 1; i++) {
		const Stem *stem = garden->stems[i];
		double stretches[2][2];
		const int count = stem_grown(stem, growth, whole, stretches);
		Loops lines = {0};
		for (int k = 0; k < count; k++) {
			const Places run = up_to(d->arena, (Places){blown.posed[i].spots, stem->spots.n}, stretches[k][1], stretches[k][0]);
			/* Every third spot, and the last: enough for a line as smooth as they are. */
			Vec *few = arena_alloc(d->arena, (size_t)run.n * sizeof(Vec));
			int n = 0;
			for (int j = 0; j < run.n; j++)
				if (j % 3 == 0 || j == run.n - 1) few[n++] = run.v[j];
			if (n > 1) keep_loop(d->arena, &lines, line_through(d->arena, few, n));
		}
		Box box = {INFINITY, INFINITY, -INFINITY, -INFINITY};
		for (int k = 0; k < stem->spots.n; k++) reach_to(&box, stem->spots.v[k].x, stem->spots.v[k].y);
		g->copies = copies_in(g, box, stem->width + sway);
		put_stem(g, &(Pen){.color = ink_of(d, stem->species->own[SPECIES_COLOR]), .line_width = stem->width, .taper = stem->taper, .is_flared = flares(stem)}, &lines);
	}
	for (int i = 0; i < garden->thing_count; i++) {
		if (i % THINGS_AT_ONCE == 0) {
			arena_free(d->arena);
			d->arena = arena_new();
		}
		Thing thing = garden->things[i];
		if (stage < 1 && thing.sort != ON_FLOWERS) continue;
		const Vec rest = thing.stem->spots.v[thing.spot];
		const double reach = (thing.sort == ON_LEAVES ? thing.stalk + thing.length * 1.4 : thing.length * (thing.sort == ON_TENDRILS ? 4 : 2.8)) + around + sway;
		g->copies = copies_in(g, (Box){rest.x - reach, rest.y - reach, rest.x + reach, rest.y + reach}, 0);
		if (g->copies.to_i < g->copies.from_i || g->copies.to_j < g->copies.from_j) continue;
		const Vec *spots = blown.posed[thing.stem->number].spots;
		Seat seat = {.at = spots[thing.spot], .turn = blown_turn(&blown, &thing), .grew = thing.heading,
			.way = way_along((Places){(Vec *)spots, thing.stem->spots.n}, thing.spot), .tail = spots};
		double leaf[LEAF_OWN];
		seat.grown = thing_grown(&thing, growth, whole, leaf);
		if (g->only_opens && thing.sort == ON_FLOWERS) thing.look = flower_opening(thing.look, stage);
		g->share = seat.grown;
		g->draws_itself = thing.sort == ON_TENDRILS;
		g->at = seat.at;
		g->set = garden->sets[i];
		g->level = from + band_of(&thing) * EACH_BAND + thing.layer * EACH_LAYER;
		draw_plant_thing(d, &thing, &seat);
	}
	arena_free(d->arena);
	arena_free(standing);
}

/* --- What it all comes to --- */

static double by_level(void *sheets, int a, int b) { return ((const PlantSheet *)sheets)[a].level - ((const PlantSheet *)sheets)[b].level; }

static Item *add_chains(Garland *g, const PlantSheet *sheet, Rgba color, bool is_closed) {
	Item *line = add_item(g->m, I_LINE, color);
	Chain *chains = arena_alloc(g->m->arena, (size_t)sheet->drawn.n * sizeof *chains);
	for (int i = 0; i < sheet->drawn.n; i++) chains[i] = (Chain){sheet->drawn.v[i].p, sheet->drawn.v[i].n, is_closed};
	line->chains = chains;
	line->chain_count = sheet->drawn.n;
	line->cap = CAP_ROUND;
	return line;
}

static void add_sheet(Garland *g, const PlantSheet *sheet) {
	const Pen *pen = &sheet->pen;
	if (!sheet->drawn.n) return;
	if (sheet->is_round) {
		Item *line = add_chains(g, sheet, pen->color, true);
		line->width = g->line_width;
		if (!g->d.p->has_lines) return;
		/* How much of it shows is in its colour, as Linjal has it. */
		const double shows = g->d.p->finish.line_opacity;
		set_stroke(line, g->d.p, g->line_width);
		line->color.a = (uint8_t)js_round(line->color.a * shows);
		if (shows > 0) line->opacity /= shows;
	} else if (pen->line_width > 0) {
		Item *line = add_chains(g, sheet, pen->color, false);
		const double taper = pen->taper > 0 ? pen->taper : 1;
		/* A line any thinner wouldn't show. */
		line->width = rounded(rounded(fmax(pen->line_width, 0.6)) * (pen->is_flared ? FLARE : 1));
		if (!pen->is_flared && taper >= 1) return;
		/* A side stem widens where it grows out of another, and that's soon gone. */
		const Vec flared[] = {{0, 1}, {0.06, 1.1 / FLARE}, {0.16, 1 / FLARE}, {1, taper / FLARE}}, even[] = {{0, 1}, {1, taper}};
		line->width_count = pen->is_flared ? 4 : 2;
		Vec *widths = arena_alloc(g->m->arena, sizeof flared);
		memcpy(widths, pen->is_flared ? flared : even, (size_t)line->width_count * sizeof(Vec));
		line->widths = widths;
	} else {
		add_item(g->m, I_FILL, pen->color)->shape = sheet->drawn;
		const double rim = rounded(rounded(pen->rim) * 2);
		if (rim > 0) add_chains(g, sheet, pen->has_rim_color ? pen->rim_color : g->d.ground, true)->width = rim;
	}
}

void add_botanical(Maker *m) {
	const Pattern *p = m->p;
	const Botanical *b = &p->botanical;
	const double *own = b->own, size = fmax(fmax(p->size, sqrt(m->w * m->h * PLANTS_PER_SQUARE / MOST_CELLS)), 2);
	const bool is_whole = own[GARDEN_GROWTH] >= 1, is_blown = own[GARDEN_BREEZE] > 0 && fmod(p->finish.flow_shift, 1) != 0;
	Garland *g = arena_alloc(m->arena, sizeof *g);
	Drawing *d = &g->d;
	*d = (Drawing){.p = p, .own = own, .ground = p->colors[0], .lightest = p->colors[0], .fine = fmax(size * 0.011, 0.6), .rim = size * p->gap * 0.25,
		.scale = fmax(size, SMALLEST_WHOLE) / USUAL_SIZE, .is_dark = color_lightness(p->colors[0]) < 0.55, .is_line = own[GARDEN_DRAWING] == DRAWN_LINE};
	for (int i = 1; i < p->color_count; i++)
		if (color_lightness(p->colors[i]) > color_lightness(d->lightest)) d->lightest = p->colors[i];
	g->m = m;
	g->size = size;
	g->goes_round = PLANT_STYLES[p->variant].goes_round;
	g->has_round = d->is_line || p->has_lines;
	g->line_width = p->has_lines ? p->line_width : rounded(d->fine * 1.5);
	add_backdrop(m);

	/* What moves can come to lie on what it only lay beside: in one shape they'd be one. */
	Arena *growing = arena_new();
	Garden gardens[MOST_SHADOWS + 1];
	for (int i = 0; i <= b->shadow_count; i++) {
		Planting what = {p, m->w, m->h, size, p->seed, own[GARDEN_FULLNESS], own[GARDEN_OVERLAP], false};
		if (i < b->shadow_count) {
			const PlantShadow *shadow = &b->shadows[i];
			if (!(shadow->own[SHADOW_STRENGTH] > 0)) continue;
			what = (Planting){p, m->w, m->h, size * shadow->own[SHADOW_SCALE], (double)p->seed + 1 + own_place(shadow->id), shadow->own[SHADOW_FULLNESS], 0.1, true};
		}
		gardens[i] = garden_grow(growing, &what, is_blown || !is_whole);
	}
	/* While it grows, its sheets lie as those of all it takes from bare ground to full bloom do, from the last back. */
	for (int stage = is_whole ? 21 : 0; stage <= 21; stage++) {
		g->only_opens = stage < 21;
		for (int i = 0; i <= b->shadow_count; i++) {
			g->is_shadow = i < b->shadow_count;
			if (g->is_shadow) {
				const double strength = b->shadows[i].own[SHADOW_STRENGTH];
				if (!(strength > 0)) continue;
				g->shadow = color_mix(d->ground, ink_of(d, 2), strength);
			}
			draw_garden(g, &gardens[i], (i + MOST_SHADOWS - b->shadow_count) * EACH_SHADOW, stage < 21 ? 1 - stage / 20.0 : 1);
		}
	}
	arena_free(growing);
	int *order = arena_alloc(m->arena, (size_t)g->sheet_count * sizeof(int) + 1);
	for (int i = 0; i < g->sheet_count; i++) order[i] = i;
	v8_sort(order, g->sheet_count, by_level, g->sheets);
	for (int i = 0; i < g->sheet_count; i++) add_sheet(g, &g->sheets[order[i]]);
}
