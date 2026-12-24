#include <stdlib.h>
#include <string.h>

#include "own.h"
#include "weave_parts.h"

/* Weave, Linjal's patternWeave.ts: strands going over and under each other, as they lie (weave_lays.c) by the
 * structure they're woven in (weave_drafts.c).
 *
 * Nothing is cut out of anything: every strand is drawn whole, one lay over the next, and then the floats of
 * the lay that went first are drawn once more, over what was drawn on them. A float is a thick line, and a
 * strand's floats come again at even steps, so they're one dashed line. */

#define WIDEST_LINE 200   /* and the longest dash, in a drawing of Linjal's */
#define LONGEST_DASH 1000
#define ROUNDEST_UNSEEN 1.25 /* a corner no rounder than this on a desktop looks square */
#define UNDER_TONE -0.7   /* of a strand where it's under others, seen between them */
#define FIBER_STRENGTH 0.42
#define SHEEN_STEPS 6     /* from nothing to a light's strongest */
#define SHEEN_TURNS (3 * (SHEEN_STEPS * 2 + 1))
#define SILK 0.3          /* how far apart the light on the two ways strands run is, as a share of its width */
#define LIT_BY 0.3        /* how much brighter a colour is full in the light, of all it could be */

#define MOST_TURNS 200000 /* places where a lay's strands change colour, all together: no seed has a tenth of them */

typedef struct {
	Vec a, b;
	double width, dash, gap; /* a dash of 0 is a solid line */
	Rgba color;
	bool round;
} Line;

/* What's drawn alike: a look, whose children are its styles, or a style (a colour and a width), whose
 * children are lines. */
typedef struct {
	double a, b;
	uint32_t color;
	int kind; /* a look's ends, or the look that a style is of */
} Key;
typedef struct {
	Key key;
	int first, last, next, count;
} Group;

typedef struct {
	uint32_t color;
	int amount; /* 0 is an empty place */
	Rgba made;
} Shade;
#define SHADES_KEPT 4096

typedef struct {
	Maker *m;
	Pattern p; /* its colours as they are away from a light */
	const Weave *weave;
	double w, h, desktop_px;
	Vec middle;
	Arena *own; /* only what's drawn in the end is kept longer */
	Line *lines;
	int *next; /* after each line of its style */
	int line_count, line_room;
	Group *groups;
	int group_count, group_room;
	int *table;
	size_t table_room;
	double *turns; /* places along a strand where its colour changes */
	int turn_count, turn_room;
	Shade *shades, *lit; /* the last worked out: the same come again at every tone */
} Loom;

/* A light across the whole, which passes over as the pattern flows. */
typedef struct {
	Vec along;
	double reach; /* how far from the middle the picture goes that way */
	double turns[SHEEN_TURNS]; /* shares of the way at which it changes */
	double middle, round, width, strength;
} Sheen;

/* How a strand is coloured along itself. */
typedef struct {
	double offset; /* as a share of its lay's way from end to end */
	Rgba color;
	double light; /* that falls on it */
} ColorStop;
typedef struct {
	ColorStop *v;
	int n; /* 0 for a strand of one colour */
} ColorStops;

/* A lay's strands that are spun alike, with what they're coloured along themselves and the lights on them. */
typedef struct {
	const Lay *lay;
	const Strand *strands;
	const ColorStops *colors;
	int count;
	int index; /* of the lay, by when it's first drawn */
	const Sheen *sheens;
	int sheen_count;
	WeaveSpun spun;
	int darks, lights; /* how many shades a float has */
} Part;

/* A stretch of a strand to draw, once or as often as it comes again. */
typedef struct {
	Run run;
	double offset, width, radius; /* how far across it lies, and its corners' */
	Rgba color;
} Piece;

/* One shade of a float: how far in from its ends it starts, and how much of the width it has. */
typedef struct {
	double start, end, width_share;
	double aside;  /* to the side of the middle, as a share of the width */
	double corner; /* how round, as a share of the most it can be */
	double tone;   /* 0 as deep as where it goes under, 1 its own colour, above that lighter */
} FloatShade;

static double kept(double x) { return js_round(x * 1000) / 1000 + 0.0; }
static double lerp(double a, double b, double t) { return a + (b - a) * t; }
static uint32_t number_of_color(Rgba c) { return (uint32_t)c.r << 24 | (uint32_t)c.g << 16 | (uint32_t)c.b << 8 | c.a; }
static bool same_color(Rgba a, Rgba b) { return number_of_color(a) == number_of_color(b); }

/* A buffer with room for one more than `count`. */
static void *grown(void *old, int count, int *room, size_t size) {
	if (count < *room) return old;
	*room = *room ? *room * 2 : 256;
	void *new = realloc(old, (size_t)*room * size);
	if (!new) exit(3);
	return new;
}

/* --- Colours --- */

static Shade *shade_kept(Shade *all, Rgba color, int amount) {
	uint32_t number = number_of_color(color);
	return &all[(number * 2654435761u ^ (uint32_t)amount * 40503u) >> 7 & (SHADES_KEPT - 1)];
}

static Rgba shade_of(const Loom *loom, Rgba color, double amount) {
	int whole = (int)js_round(amount * 1e4);
	if (!whole) return color_shade(color, amount);
	Shade *shade = shade_kept(loom->shades, color, whole);
	if (shade->amount != whole || shade->color != number_of_color(color))
		*shade = (Shade){number_of_color(color), whole, color_shade(color, amount)};
	return shade->made;
}

/* As deep as it is where it goes under: darker, and as full a colour as it was. */
static Rgba deepened(const Loom *loom, Rgba color, double amount) {
	return amount <= 0 ? color : shade_of(loom, color, -amount * (0.1 + 0.36 * color_lightness(color)));
}

static Rgba color_at_tone(const Loom *loom, Rgba color, double tone) {
	return tone > 1 ? shade_of(loom, color, (tone - 1) * 0.3) : deepened(loom, color, loom->weave->depth * (1 - tone));
}

static Rgba with_alpha(Rgba color, double alpha) {
	color.a = alpha < 0.999 ? (uint8_t)js_round(held(alpha, 0, 1) * 255) : 255;
	return color;
}

/* A colour full in the light: brighter first, so a deep one stays as rich, and then paler. */
static Rgba lit_of(Rgba color) {
	double r = color.r / 255.0, g = color.g / 255.0, b = color.b / 255.0;
	double most = fmax(r, fmax(g, b)), apart = most - fmin(r, fmin(g, b)), hue = 0;
	if (apart > 0) hue = most == r ? fmod((g - b) / apart, 6) : most == g ? (b - r) / apart + 2 : (r - g) / apart + 4;
	double bright = fmin(most + LIT_BY, 1), paler = 0.12 + 0.4 * ((most + LIT_BY - bright) / LIT_BY);
	Rgba lit = color_hsv(hue * 60, (most > 0 ? apart / most : 0) * (1 - paler), bright);
	lit.a = color.a;
	return lit;
}

/* With so much light on it, to the nearest hundredth. */
static Rgba lit_by(const Loom *loom, Rgba color, double strength) {
	int share = (int)js_round(strength * 100);
	if (share == 0) return color;
	Shade *shade = shade_kept(loom->lit, color, share);
	if (shade->amount != share || shade->color != number_of_color(color))
		*shade = (Shade){number_of_color(color), share, color_mix(color, lit_of(color), share / 100.0)};
	return shade->made;
}

/* The share of its strength a light has where so many of its goes lie over one another. */
static double strength_of_levels(double strength, int levels, int all) {
	return 1 - pow(1 - fmin(strength, 0.999), (double)levels / all);
}

/* Which of a float's shades a go of a light is laid over: it falls on a strand in several, each higher up it,
 * so the ends stay darker than the top. */
static int sheen_goes(int darks) { return darks < 6 ? darks : 6; }
static int sheen_shade(int go, int darks) { return go * darks / sheen_goes(darks); }

/* --- Lines --- */

/* Only those of which something can be seen: strands on the slant run on well past the corners. */
static void add_line(Loom *loom, Line line) {
	double out = line.width / 2;
	if (fmax(line.a.x, line.b.x) + out <= 0 || fmin(line.a.x, line.b.x) - out >= loom->w ||
		fmax(line.a.y, line.b.y) + out <= 0 || fmin(line.a.y, line.b.y) - out >= loom->h)
		return;
	if (loom->line_count == loom->line_room) {
		int room = loom->line_room;
		loom->lines = grown(loom->lines, loom->line_count, &loom->line_room, sizeof(Line));
		loom->next = grown(loom->next, loom->line_count, &room, sizeof(int));
	}
	loom->lines[loom->line_count++] = line;
}

static Vec place_on(const Loom *loom, const Lay *lay, double along, double across) {
	return (Vec){kept(loom->middle.x + (lay->along.x * along + lay->across.x * across)),
		kept(loom->middle.y + (lay->along.y * along + lay->across.y * across))};
}

static void add_stretch(Loom *loom, const Lay *lay, double from, double to, double across, Line line) {
	line.a = place_on(loom, lay, from, across);
	line.b = place_on(loom, lay, to, across);
	add_line(loom, line);
}

/* A stretch that comes again every so often, so many times or all the way along: one dashed line, or a
 * line each where they're few or long. */
static void add_repeated(Loom *loom, const Lay *lay, Run run, double across, Line line) {
	const double gap = run.period - run.length, lo = lay->from, hi = lay->to;
	const bool is_short = run.length <= LONGEST_DASH && gap <= LONGEST_DASH;
	Line dashed = line;
	dashed.dash = run.length;
	dashed.gap = gap;
	if (isfinite(run.count)) {
		if (run.count > 2 && is_short) {
			add_stretch(loom, lay, run.from, run.from + (run.count - 1) * run.period + run.length, across, dashed);
			return;
		}
		for (int n = 0; n < run.count; n++) {
			double at = n == 0 ? run.from : run.from + n * run.period;
			add_stretch(loom, lay, at, at + run.length, across, line);
		}
		return;
	}
	const bool has_dashes = (hi - lo) / run.period > 2.5 && is_short;
	const double least = fmin(0.01, run.length / 2);
	for (double n = floor((lo - run.from) / run.period); run.from + n * run.period < hi - least; n++) {
		double at = run.from + n * run.period;
		if (at >= lo && has_dashes) {
			add_stretch(loom, lay, at, hi, across, dashed);
			break;
		}
		if (at + run.length > lo + least) add_stretch(loom, lay, fmax(at, lo), fmin(at + run.length, hi), across, line);
	}
}

static bool looks_square(const Lay *lay, const Piece *piece) { return piece->radius < ROUNDEST_UNSEEN * lay->desktop_px; }

/* Part of a piece, so far in from its ends. */
static void add_lane(Loom *loom, const Lay *lay, const Piece *piece, double aside, double inset, double wide, bool round) {
	Run run = piece->run;
	run.from += inset;
	run.length = fmax(run.length - inset * 2, 0.01); /* a dash of no length still shows its round ends */
	add_repeated(loom, lay, run, piece->offset + aside, (Line){.width = kept(wide), .color = piece->color, .round = round});
}

/* Lines that together draw a piece: one, or several side by side where it's very wide or its corners are round. */
static void add_piece(Loom *loom, const Lay *lay, const Piece *piece) {
	double radius = looks_square(lay, piece) ? 0 : fmin(piece->radius, WIDEST_LINE / 2.0), body = piece->width - radius * 2;
	if (radius > 0 && body < 0.05) {
		add_lane(loom, lay, piece, 0, radius, piece->width, true);
		return;
	}
	int lanes = (int)ceil(body / WIDEST_LINE);
	double wide = lanes == 1 ? body : body / lanes + 1;
	for (int lane = 0; lane < lanes; lane++)
		add_lane(loom, lay, piece, lanes == 1 ? 0 : ((double)lane / (lanes - 1) - 0.5) * (body - wide), 0, wide, false);
	/* Round corners are the round ends of a line along either side. */
	for (int side = -1; side <= 1 && radius > 0; side += 2) add_lane(loom, lay, piece, side * body / 2, radius, radius * 2, true);
}

/* --- Lines as items --- */

/* What the lines are painted with, if it's not each one's own colour. */
typedef struct {
	Vec from, to;
	const Stop *stops;
	int count;
	const Sheen *sheen; /* its stops go by the colour of what it falls on, and by how many goes it's laid in */
	int goes;
} Painted;

static int find_group(Loom *loom, Key key) {
	uint64_t parts[3] = {0, 0, (uint64_t)key.color << 32 | (uint32_t)key.kind}, hash = 0;
	memcpy(&parts[0], &key.a, sizeof key.a);
	memcpy(&parts[1], &key.b, sizeof key.b);
	for (int i = 0; i < 3; i++) hash = (hash ^ parts[i]) * 0x9e3779b97f4a7c15u, hash ^= hash >> 32;
	for (size_t at = hash & (loom->table_room - 1);; at = (at + 1) & (loom->table_room - 1)) {
		int found = loom->table[at] - 1;
		if (found >= 0) {
			const Key *other = &loom->groups[found].key;
			if (other->a == key.a && other->b == key.b && other->color == key.color && other->kind == key.kind) return found;
			continue;
		}
		loom->groups = grown(loom->groups, loom->group_count, &loom->group_room, sizeof(Group));
		loom->groups[loom->group_count] = (Group){.key = key, .first = -1, .last = -1, .next = -1};
		loom->table[at] = ++loom->group_count;
		return loom->group_count - 1;
	}
}

/* Where a gradient starts and ends for lines that take up a box. Lines all along one another take up no
 * room one way, so it's laid along them. */
static void lay_gradient(Paint *paint, Vec from, Vec to, Vec low, Vec high) {
	Vec way = {to.x - from.x, to.y - from.y};
	double wide = high.x - low.x, tall = high.y - low.y;
	Vec ends[2];
	for (int t = 0; t < 2; t++) {
		if (wide < 1e-3) {
			double y = fabs(way.y) < 1e-6 ? 0 : (t * dot(way, way) - (low.x - from.x) * way.x) / way.y;
			ends[t] = (Vec){low.x, low.y + (from.y + y - low.y) / fmax(tall, 1e-3) * tall};
		} else if (tall < 1e-3) {
			double x = fabs(way.x) < 1e-6 ? 0 : (t * dot(way, way) - (low.y - from.y) * way.y) / way.x;
			ends[t] = (Vec){from.x + x, low.y};
		} else {
			ends[t] = (Vec){from.x + way.x * t, from.y + way.y * t};
		}
	}
	paint->from = ends[0];
	paint->to = ends[1];
}

static double sheen_at(const Sheen *sheen, double share) {
	double away = fabs(remainder_of(share - sheen->middle + sheen->round / 2, sheen->round) - sheen->round / 2) / (sheen->width / 2);
	return away < 1 ? sheen->strength * (0.5 + 0.5 * cos(away * M_PI)) : 0;
}

static int by_size(const void *a, const void *b) {
	double x = *(const double *)a, y = *(const double *)b;
	return (x > y) - (x < y);
}

static const Paint *paint_for(Loom *loom, const Painted *painted, Rgba color, Vec low, Vec high) {
	Arena *arena = loom->m->arena;
	Paint *paint = arena_alloc(arena, sizeof *paint);
	*paint = (Paint){.stops = painted->stops, .count = painted->count};
	lay_gradient(paint, painted->from, painted->to, low, high);
	if (!painted->sheen) return paint;
	double offsets[SHEEN_TURNS + 2];
	int count = 1;
	offsets[0] = 0;
	for (int i = 0; i < SHEEN_TURNS; i++)
		if (painted->sheen->turns[i] > 0 && painted->sheen->turns[i] < 1) offsets[count++] = painted->sheen->turns[i];
	qsort(offsets, (size_t)count, sizeof *offsets, by_size);
	offsets[count++] = 1;
	Stop *stops = arena_alloc(arena, (size_t)count * sizeof *stops);
	Rgba lit = lit_of(color);
	for (int i = 0; i < count; i++)
		stops[i] = (Stop){offsets[i], with_alpha(lit, strength_of_levels(sheen_at(painted->sheen, offsets[i]), 1, painted->goes))};
	paint->stops = stops;
	paint->count = count;
	return paint;
}

static void add_to_group(Loom *loom, int *next, int group, int one) {
	Group *in = &loom->groups[group];
	if (in->last < 0) in->first = one;
	else next[in->last] = one;
	in->last = one;
	in->count++;
}

/* The lines gathered so far as items, one for all that are dashed, coloured and as wide alike, and forgets them. */
static void draw_lines(Loom *loom, const Painted *painted) {
	const int count = loom->line_count;
	if (!count) return;
	size_t room = 16;
	while (room < (size_t)count * 4) room *= 2;
	if (room > loom->table_room) {
		free(loom->table);
		loom->table = malloc(room * sizeof(int));
		if (!loom->table) exit(3);
	}
	loom->table_room = room;
	memset(loom->table, 0, room * sizeof(int));
	loom->group_count = 0;
	int first_look = -1, last_look = -1;
	for (int i = 0; i < count; i++) {
		const Line *line = &loom->lines[i];
		/* Dashes a hundredth of a pixel longer look alike, but how far apart they come adds up along a strand. */
		Key look = {-1, -1, painted ? number_of_color(line->color) : 0, line->round ? -2 : -1};
		if (line->dash > 0) {
			double dash = line->dash / loom->desktop_px, gap = line->gap / loom->desktop_px;
			look.a = js_round(dash * 100);
			look.b = js_round((dash + gap) * 1e4);
		}
		int before = loom->group_count, of = find_group(loom, look);
		if (of == before) {
			if (first_look < 0) first_look = of;
			else loom->groups[last_look].next = of;
			last_look = of;
		}
		before = loom->group_count;
		int style = find_group(loom, (Key){line->width, 0, number_of_color(line->color), of});
		if (style == before) {
			Group *in = &loom->groups[of];
			if (in->last < 0) in->first = style;
			else loom->groups[in->last].next = style;
			in->last = style;
		}
		loom->next[i] = -1;
		add_to_group(loom, loom->next, style, i);
	}
	Arena *arena = loom->m->arena;
	for (int look = first_look; look >= 0; look = loom->groups[look].next) {
		const Line *first = &loom->lines[loom->groups[loom->groups[look].first].first];
		const Paint *paint = NULL;
		if (painted) {
			Vec low = {INFINITY, INFINITY}, high = {-INFINITY, -INFINITY};
			for (int style = loom->groups[look].first; style >= 0; style = loom->groups[style].next)
				for (int i = loom->groups[style].first; i >= 0; i = loom->next[i]) {
					const Line *line = &loom->lines[i];
					low = (Vec){fmin(low.x, fmin(line->a.x, line->b.x)), fmin(low.y, fmin(line->a.y, line->b.y))};
					high = (Vec){fmax(high.x, fmax(line->a.x, line->b.x)), fmax(high.y, fmax(line->a.y, line->b.y))};
				}
			paint = paint_for(loom, painted, first->color, low, high);
		}
		for (int style = loom->groups[look].first; style >= 0; style = loom->groups[style].next) {
			const Group *group = &loom->groups[style];
			Item *item = add_item(loom->m, I_LINE, loom->lines[group->first].color);
			item->width = loom->lines[group->first].width;
			item->cap = first->round ? CAP_ROUND : CAP_BUTT;
			item->dash = first->dash;
			item->gap = first->gap;
			item->cuts_dashes = true;
			item->paint = paint;
			Chain *chains = arena_alloc(arena, (size_t)group->count * sizeof *chains);
			Vec *ends = arena_alloc(arena, (size_t)group->count * 2 * sizeof *ends);
			for (int i = group->first, n = 0; i >= 0; i = loom->next[i], n++) {
				ends[n * 2] = loom->lines[i].a;
				ends[n * 2 + 1] = loom->lines[i].b;
				chains[n] = (Chain){&ends[n * 2], 2, false};
			}
			item->chains = chains;
			item->chain_count = group->count;
		}
	}
	loom->line_count = 0;
}

/* --- Pieces of strands --- */

/* A strand from end to end of its lay. */
static Piece whole_of(const Lay *lay, const Strand *strand) {
	return (Piece){{lay->from, lay->to - lay->from, INFINITY, 1}, strand->offset, strand->width, 0, strand->color};
}

/* Shade `k` of a float as long as given: they round it off towards its ends and sides, darker further in at
 * the end away from the light, and lit nearer the other. */
static FloatShade float_shade(const Loom *loom, const Part *part, double length, int k) {
	const Vec light = {0.6, 0.8}; /* where it falls towards: from over the left shoulder */
	const Weave *weave = loom->weave;
	const Lay *lay = part->lay;
	const double reach = weave->depth_reach * fmin(length / 2, lay->step * 1.25);
	const double roundness = weave->depth > 0 || part->spun.gloss > 0 ? part->spun.roundness : 0, ends = part->spun.end_roundness;
	const double far = dot(lay->along, light) * 0.4, side = dot(lay->across, light) * 0.4;
	double inset;
	FloatShade shade;
	if (k < part->darks) {
		double middle = (double)k / part->darks;
		inset = reach * (1 - sqrt(1 - middle));
		shade.width_share = lerp(1, sqrt(1 - middle * middle), weave->depth > 0 ? roundness : 0);
		shade.corner = lerp(ends, 1, roundness * fmin(middle * 2.5, 1));
		shade.tone = (k + 1.0) / part->darks;
	} else {
		/* A ribbon is lit right across where it lies highest, a cord in a line along its middle. */
		int level = k - part->darks + 1;
		double share = level / (part->lights + 0.5);
		inset = lerp(reach * 0.9, length / 2, 1 - sqrt(1 - share * 0.92));
		shade.width_share = lerp(1, 0.62 * (1 - share) + 0.1, roundness);
		shade.corner = lerp(ends, 1, roundness);
		shade.tone = 1 + (double)level / part->lights * part->spun.gloss;
	}
	shade.start = inset * (1 - far);
	shade.end = inset * (1 + far);
	shade.aside = (1 - shade.width_share) / 2 * -side;
	return shade;
}

/* Whether a strand never goes under. */
static bool runs_on(const Run *run) { return run->length >= run->period - 1e-6; }

enum { WHOLE = -1 };
static int piece_count(const Strand *strand, int k) { return k == WHOLE ? 1 : strand->float_count; }

/* Shade `k` of a strand's float `i`, or all of the strand. */
static Piece piece_of(const Loom *loom, const Part *part, const Strand *strand, int k, int i) {
	Piece piece = whole_of(part->lay, strand);
	if (k == WHOLE) return piece;
	const Run *run = &strand->floats[i];
	FloatShade shade = float_shade(loom, part, run->length, k);
	piece.width = strand->width * shade.width_share;
	piece.offset = strand->offset + shade.aside * strand->width;
	if (runs_on(run)) return piece; /* it never goes under, so it never dips */
	double length = fmax(run->length - shade.start - shade.end, 0.01);
	piece.run = (Run){run->from + shade.start, length, run->period, run->count};
	piece.radius = shade.corner * fmin(piece.width, length) / 2;
	return piece;
}

/* A piece that a single line can draw, near enough: one with corners a little round takes three that overlap,
 * and light laid over it would be twice as strong where they do. */
static Piece in_one_line(const Lay *lay, Piece piece) {
	double most = fmin(piece.width, piece.run.length) / 2;
	if (looks_square(lay, &piece)) return piece;
	if (piece.radius >= most / 2) {
		piece.radius = most;
		return piece;
	}
	double by = piece.radius * 0.6;
	piece.radius = 0;
	piece.run.from += by;
	piece.run.length -= by * 2;
	return piece;
}

/* --- What draws a part, level by level --- */

/* The strands' pieces at one tone, with so many of all the goes of the light on those coloured along. */
static void draw_level(Loom *loom, const Part *part, double tone, int lit, int goes, int k) {
	const Lay *lay = part->lay;
	for (int s = 0; s < part->count; s++) {
		const Strand *strand = &part->strands[s];
		if (part->colors[s].n) continue;
		Rgba color = color_at_tone(loom, strand->color, tone);
		for (int i = 0; i < piece_count(strand, k); i++) {
			Piece piece = piece_of(loom, part, strand, k, i);
			piece.color = color;
			add_piece(loom, lay, &piece);
		}
	}
	draw_lines(loom, NULL);
	for (int s = 0; s < part->count; s++) {
		const Strand *strand = &part->strands[s];
		const ColorStops *colors = &part->colors[s];
		if (!colors->n) continue;
		for (int i = 0; i < piece_count(strand, k); i++) {
			Piece piece = piece_of(loom, part, strand, k, i);
			add_piece(loom, lay, &piece);
		}
		if (!loom->line_count) continue;
		Stop *stops = arena_alloc(loom->m->arena, (size_t)colors->n * sizeof *stops);
		for (int i = 0; i < colors->n; i++)
			stops[i] = (Stop){colors->v[i].offset, lit_by(loom, color_at_tone(loom, colors->v[i].color, tone),
				strength_of_levels(colors->v[i].light, lit, goes))};
		draw_lines(loom, &(Painted){.from = place_on(loom, lay, lay->from, strand->offset),
			.to = place_on(loom, lay, lay->to, strand->offset), .stops = stops, .count = colors->n});
	}
}

/* Each light over the strands' pieces, `goes` times as strongly as it is in all. */
static void draw_light(Loom *loom, const Part *part, int goes, int k) {
	for (int n = 0; n < part->sheen_count; n++) {
		const Sheen *sheen = &part->sheens[n];
		for (int s = 0; s < part->count; s++) {
			const Strand *strand = &part->strands[s];
			for (int i = 0; !part->colors[s].n && i < strand->float_count; i++) {
				Piece piece = in_one_line(part->lay, piece_of(loom, part, strand, k, i));
				add_piece(loom, part->lay, &piece);
			}
		}
		Vec out = {sheen->along.x * sheen->reach, sheen->along.y * sheen->reach}, middle = loom->middle;
		draw_lines(loom, &(Painted){.from = {middle.x - out.x, middle.y - out.y}, .to = {middle.x + out.x, middle.y + out.y},
			.sheen = sheen, .goes = goes});
	}
}

/* How much of a fiber's end a round corner takes, `aside` from the middle of the strand. */
static double corner_cut(double width, double radius, double aside) {
	double into = fabs(aside) - (width / 2 - radius);
	return into <= 0 ? 0 : radius - sqrt(fmax(radius * radius - into * into, 0));
}

/* Fine lines along the strands, darker and lighter than them by turns, each where its own throw puts it. */
static void draw_fibers(Loom *loom, const Part *part, int k) {
	const uint32_t seed = loom->p.seed;
	const Lay *lay = part->lay;
	for (int s = 0; s < part->count; s++) {
		const Strand *strand = &part->strands[s];
		/* No finer than can be told apart. */
		int count = (int)fmin(part->spun.fiber_count, floor(strand->width / (2.2 * lay->desktop_px)));
		for (int i = 0; count > 0 && i < piece_count(strand, k); i++) {
			const Piece piece = piece_of(loom, part, strand, k, i);
			for (int n = 0; n < count; n++) {
				double thrown[3];
				for (int what = 0; what < 3; what++)
					thrown[what] = of_strand(seed, SALT_FIBER + part->index * 8 + what, strand->index * 64 + n);
				Piece fiber = piece;
				fiber.width = fmin(strand->width / count * (0.22 + 0.36 * thrown[0]), WIDEST_LINE);
				double aside = ((n + 0.5 + (thrown[1] - 0.5) * 0.7) / count - 0.5) * strand->width;
				aside = held(aside, (fiber.width - strand->width) / 2, (strand->width - fiber.width) / 2);
				double cut = corner_cut(strand->width, piece.radius, fabs(aside) + fiber.width / 2);
				fiber.offset = strand->offset + aside;
				fiber.run.from += cut;
				fiber.run.length -= cut * 2;
				fiber.radius = 0;
				if (!(fiber.run.length > 0.5 * lay->desktop_px)) continue;
				Rgba color = n % 2 == 0 ? deepened(loom, strand->color, 0.9) : shade_of(loom, strand->color, 0.12);
				fiber.color = with_alpha(color, FIBER_STRENGTH * (0.45 + 0.55 * thrown[2]));
				add_piece(loom, lay, &fiber);
			}
		}
	}
	draw_lines(loom, NULL);
}

/* --- Lines round the strands --- */

/* What they're drawn with: the pattern's own line, no wider than leaves some of a strand. */
static Item edge_stroke(const Loom *loom, const Part *part, int k) {
	const Pattern *p = &loom->p;
	double width = p->line_width;
	for (int s = 0; s < part->count; s++)
		for (int i = 0; i < piece_count(&part->strands[s], k); i++)
			width = fmin(width, piece_of(loom, part, &part->strands[s], k, i).width * 0.45);
	Item stroke = {.type = I_LINE, .cuts_dashes = true, .color = own_line(p, color_mix(p->colors[0], (Rgba){0, 0, 0, 255}, 0.55)), .opacity = 1};
	set_stroke(&stroke, p, width);
	/* In its colour, so that all that's drawn with it is as faint. */
	stroke.color = with_alpha(stroke.color, stroke.opacity);
	stroke.opacity = 1;
	return stroke;
}

/* Chains gathered for one item. */
typedef struct {
	Chain *v;
	int n, room;
} Chains;

static void add_chain(Loom *loom, Chains *chains, Vec *p, int n) {
	if (chains->n == chains->room) {
		Chain *old = chains->v;
		chains->room = chains->room ? chains->room * 2 : 256;
		chains->v = arena_alloc(loom->m->arena, (size_t)chains->room * sizeof *old);
		if (chains->n) memcpy(chains->v, old, (size_t)chains->n * sizeof *old);
	}
	chains->v[chains->n++] = (Chain){p, n, false};
}

static void draw_chains(Loom *loom, const Item *stroke, const Chains *chains) {
	Item *item = add_item(loom->m, I_LINE, stroke->color);
	*item = *stroke;
	item->chains = chains->v;
	item->chain_count = chains->n;
}

/* A line all round a stretch, with round corners. It starts midway along a side. */
static void add_loop(Loom *loom, const Lay *lay, const Piece *piece, Chains *chains) {
	const double side = piece->width / 2, end = piece->run.length / 2, radius = piece->radius, bend = radius * QUARTER;
	const double middle = piece->run.from + end;
	static const int corners[4][2] = {{1, -1}, {1, 1}, {-1, 1}, {-1, -1}};
	Path path = {0};
#define AT(along, across) place_on(loom, lay, middle + (along), piece->offset + (across))
	path_add(loom->m, &path, AT(0, -side));
	for (int i = 0; i < 4; i++) {
		/* Along a side into the first and third corners, across an end into the others. */
		const int s = corners[i][0], t = corners[i][1];
		const bool along = s == -t;
		Vec by_side = AT(s * (end - radius), t * side), by_end = AT(s * end, t * (side - radius));
		Vec a = along ? by_side : by_end, b = along ? by_end : by_side;
		if (radius <= 0) {
			path_add(loom->m, &path, a);
			continue;
		}
		Vec out = {kept(lay->along.x * s * bend), kept(lay->along.y * s * bend)};
		Vec back = {kept(lay->across.x * t * bend), kept(lay->across.y * t * bend)};
		Vec first = along ? out : back, second = along ? back : out;
		path_curve(loom->m, &path, a, (Vec){a.x + first.x, a.y + first.y}, (Vec){b.x + second.x, b.y + second.y}, b);
		path_add(loom->m, &path, b);
	}
	path_add(loom->m, &path, AT(0, -side));
#undef AT
	add_chain(loom, chains, path.p, path.n);
}

/* How often a piece comes again along its strand, and the first of those. */
static int times_of(const Lay *lay, const Run *run, double *first) {
	*first = 0;
	if (isfinite(run->count)) return (int)run->count;
	*first = floor((lay->from - run->from) / run->period);
	return (int)ceil((lay->to - lay->from) / run->period) + 1;
}

/* Lines just inside the edges of stretches of strands: down either side where they go under, all round where
 * they end. */
static void draw_edges(Loom *loom, const Part *part, int k, bool closed) {
	const Pattern *p = &loom->p;
	const Lay *lay = part->lay;
	const Item stroke = edge_stroke(loom, part, k);
	const double width = stroke.width;
	const bool solid = !closed && p->line == L_SOLID;
	Chains chains = {0};
	for (int s = 0; s < part->count; s++)
		for (int i = 0; i < piece_count(&part->strands[s], k); i++) {
			Piece piece = piece_of(loom, part, &part->strands[s], k, i);
			piece.width -= width;
			double first;
			const int times = times_of(lay, &piece.run, &first);
			if (closed) {
				Piece loop = piece;
				loop.run.length -= width;
				loop.radius = fmax(piece.radius - width / 2, 0);
				for (int n = 0; n < times && loop.run.length > 0; n++) {
					loop.run.from = (first + n == 0 ? piece.run.from : piece.run.from + (first + n) * piece.run.period) + width / 2;
					add_loop(loom, lay, &loop, &chains);
				}
				continue;
			}
			for (int side = -1; side <= 1; side += 2) {
				double offset = piece.offset + side * piece.width / 2;
				if (solid) {
					add_repeated(loom, lay, piece.run, offset,
						(Line){.width = kept(width), .color = stroke.color, .round = p->finish.ends == E_ROUND});
					continue;
				}
				/* Dashes of its own: each stretch is a line by itself, since a line has one lot of them. */
				for (int n = 0; n < times; n++) {
					double from = first + n == 0 ? piece.run.from : piece.run.from + (first + n) * piece.run.period;
					Vec *ends = arena_alloc(loom->m->arena, 2 * sizeof *ends);
					ends[0] = place_on(loom, lay, from, offset);
					ends[1] = place_on(loom, lay, from + piece.run.length, offset);
					add_chain(loom, &chains, ends, 2);
				}
			}
		}
	if (solid) draw_lines(loom, NULL);
	else if (chains.n) draw_chains(loom, &stroke, &chains);
}

/* A part's strands `line` smaller all round, for lines that go all the way round each float: the float is
 * drawn whole in the line's colour first, and then the strand inside it. */
static const Strand *strands_inside(Loom *loom, const Part *part, double line) {
	Strand *inside = arena_alloc(loom->own, ((size_t)part->count + 1) * sizeof *inside);
	for (int s = 0; s < part->count; s++) {
		const Strand *strand = &part->strands[s];
		Run *runs = arena_alloc(loom->own, ((size_t)strand->float_count + 1) * sizeof *runs);
		for (int i = 0; i < strand->float_count; i++) {
			runs[i] = strand->floats[i];
			if (runs_on(&runs[i])) continue;
			runs[i].from += line;
			runs[i].length = fmax(runs[i].length - line * 2, 0.01);
		}
		inside[s] = *strand;
		inside[s].width -= line * 2;
		inside[s].floats = runs;
	}
	return inside;
}

/* --- All of a part --- */

/* A lay's floats, over all that crossed them: its shades from the lowest up, then what lies on them. */
static void draw_floats(Loom *loom, const Part *part) {
	const Pattern *p = &loom->p;
	const int goes = sheen_goes(part->darks);
	const bool closed = !loom->weave->tucks_under || part->spun.end_roundness > 0;
	/* Lines all round each float are the float in their colour, and the strand inside it. */
	const bool lined = p->has_lines && closed && p->line == L_SOLID;
	Part inside = *part;
	if (lined) {
		const Item stroke = edge_stroke(loom, part, 0);
		inside.strands = strands_inside(loom, part, stroke.width);
		Rgba solid = stroke.color;
		solid.a = 255;
		for (int s = 0; s < part->count; s++) {
			const Strand *strand = &part->strands[s];
			Rgba color = stroke.color.a < 255 ? color_mix(strand->color, solid, stroke.color.a / 255.0) : solid;
			for (int i = 0; i < strand->float_count; i++) {
				Piece piece = piece_of(loom, part, strand, 0, i);
				piece.color = color;
				add_piece(loom, part->lay, &piece);
			}
		}
		draw_lines(loom, NULL);
	}
	for (int k = 0; k < part->darks + part->lights; k++) {
		int lit = 0;
		for (int go = 0; go < goes; go++) lit += sheen_shade(go, part->darks) <= k;
		draw_level(loom, &inside, float_shade(loom, part, part->lay->step, k).tone, lit, goes, k);
	}
	draw_fibers(loom, &inside, 0);
	for (int go = 0; go < goes; go++) draw_light(loom, &inside, goes, sheen_shade(go, part->darks));
	if (p->has_lines && !lined) draw_edges(loom, part, 0, closed);
}

/* A lay's strands from end to end, as deep as where they go under. */
static void draw_strands(Loom *loom, const Part *part) {
	draw_level(loom, part, UNDER_TONE, 0, 1, WHOLE);
	draw_fibers(loom, part, WHOLE);
	if (loom->p.has_lines) draw_edges(loom, part, WHOLE, false);
}

static bool spun_alike(const Strand *a, const Strand *b) {
	const WeaveSpun *x = &a->finish, *y = &b->finish;
	return a->has_finish == b->has_finish && (!a->has_finish || (x->roundness == y->roundness && x->gloss == y->gloss &&
		x->fiber_count == y->fiber_count && x->end_roundness == y->end_roundness));
}

/* Draws those of a lay's strands that are spun alike together: mostly all of it. */
static void draw_lay(Loom *loom, const Part *whole, bool floats) {
	const Lay *lay = whole->lay;
	bool *drawn = arena_alloc(loom->own, (size_t)lay->count + 1);
	for (int first = 0; first < lay->count; first++) {
		if (drawn[first]) continue;
		Strand *strands = arena_alloc(loom->own, (size_t)lay->count * sizeof *strands);
		ColorStops *colors = arena_alloc(loom->own, (size_t)lay->count * sizeof *colors);
		Part part = *whole;
		part.count = 0;
		for (int s = first; s < lay->count; s++) {
			if (drawn[s] || !spun_alike(&lay->strands[first], &lay->strands[s])) continue;
			drawn[s] = true;
			strands[part.count] = lay->strands[s];
			colors[part.count++] = whole->colors[s];
		}
		part.strands = strands;
		part.colors = colors;
		if (lay->strands[first].has_finish) part.spun = lay->strands[first].finish;
		/* As many shades as show at its size. */
		const double step = lay->step / lay->desktop_px, depth = loom->weave->depth;
		part.darks = depth <= 0 ? 1 : (int)js_round(held(fmin(loom->weave->depth_reach * step / 2, depth * 26), 2, 16));
		part.lights = part.spun.gloss <= 0 ? 0 : (int)js_round(held(fmin(step / 6, part.spun.gloss * 20), 1, 8));
		if (floats) draw_floats(loom, &part);
		else draw_strands(loom, &part);
	}
}

/* --- Colours along a strand --- */

/* A place along a strand, moved off the end of a float when it's all but there, so no sliver of another
 * colour is left at it. */
static double off_ends(const Lay *lay, const Strand *strand, double at) {
	for (int i = 0; i < strand->float_count; i++) {
		const Run *run = &strand->floats[i];
		/* Into the last of them that starts before it, where they aren't without end. */
		double last = run->count > 1 && isfinite(run->count) ? held(floor((at - run->from) / run->period), 0, run->count - 1) * run->period : 0;
		double into = isfinite(run->count) ? at - run->from - last : remainder_of(at - run->from, run->period);
		if (into < 0) continue;
		if (into < lay->lap + 0.1) return at - into;
		if (into <= run->length && into > run->length - lay->lap - 0.1) return at + run->length - into;
	}
	return at;
}

/* The colour of a streak on a strand. One that would come out the strand's own is a little lighter, or darker
 * on a pale one. */
static Rgba streak_color(const Pattern *p, Rgba color, enum WeaveStreakColor choice) {
	const Rgba *marks = mark_colors(p);
	const int count = mark_count(p);
	int at = 0;
	while (at < count && !same_color(marks[at], color)) at++;
	Rgba next = marks[at == count ? 0 : (at + 1) % count], last = marks[count - 1];
	Rgba other = choice == STREAK_LIGHT ? color : choice == STREAK_LAST && !same_color(last, color) ? last : next;
	return same_color(other, color) ? color_shade(color, color_lightness(color) > 0.86 ? -0.14 : 0.16) : other;
}

/* A strand's streaks of one lot. */
typedef struct {
	enum WeaveStreakColor color_from;
	double middle, half, period, fade;
} Streak;

static double streak_cover(const Streak *streak, double along) {
	double away = fabs(remainder_of(along - streak->middle + streak->period / 2, streak->period) - streak->period / 2);
	if (away >= streak->half) return 0;
	if (streak->fade <= 0) return 1;
	double t = held((streak->half - away) / streak->fade, 0, 1);
	return t * t * (3 - 2 * t);
}

static void add_turn(Loom *loom, const Lay *lay, double at) {
	if (!(at >= lay->from && at <= lay->to)) return;
	loom->turns = grown(loom->turns, loom->turn_count, &loom->turn_room, sizeof(double));
	loom->turns[loom->turn_count++] = at;
}

typedef struct {
	const Loom *loom;
	const Part *part;
	const Strand *strand;
	Streak streaks[MOST_LOTS];
	int streak_count;
} Dyed;

static ColorStop color_stop(const Dyed *dyed, double at, double just_by) {
	const Lay *lay = dyed->part->lay;
	const Strand *strand = dyed->strand;
	const double along = at + just_by;
	Rgba own = strand->turns && along > strand->next_from && along < strand->next_to ? strand->next : strand->color, color = own;
	for (int i = 0; i < dyed->streak_count; i++) {
		double cover = streak_cover(&dyed->streaks[i], along);
		if (cover > 0) color = color_mix(color, streak_color(&dyed->loom->p, own, dyed->streaks[i].color_from), cover);
	}
	double dark = 1;
	for (int i = 0; i < dyed->part->sheen_count; i++) {
		const Sheen *sheen = &dyed->part->sheens[i];
		double share = (at * dot(lay->along, sheen->along) + dot(lay->across, sheen->along) * strand->offset) / sheen->reach / 2 + 0.5;
		dark *= 1 - sheen_at(sheen, share);
	}
	return (ColorStop){held((off_ends(lay, strand, at) - lay->from) / (lay->to - lay->from), 0, 1), color, 1 - dark};
}

/* How a strand is coloured along itself as the pattern flows and its colours turn, if it isn't one colour all
 * along. Whether it has streaks, and where, is its own throw, whatever the other strands do. */
static ColorStops colors_along(Loom *loom, const Part *part, const Strand *strand) {
	const Weave *weave = loom->weave;
	const Lay *lay = part->lay;
	Dyed dyed = {.loom = loom, .part = part, .strand = strand};
	loom->turn_count = 0;
	add_turn(loom, lay, lay->from);
	add_turn(loom, lay, lay->to);
	if (strand->turns) add_turn(loom, lay, strand->next_from), add_turn(loom, lay, strand->next_to);
	for (int i = 0; i < weave->streaks_count; i++) {
		const WeaveStreaks *one = &weave->streaks[i];
		const int salt = (own_place(one->id) * 16 + part->index) * 100;
		if (one->strands != STRANDS_BOTH && (one->strands == STRANDS_WARP) != (lay->sort == 0)) continue;
		if (of_strand(loom->p.seed, SALT_STREAK + salt, strand->index) >= one->share) continue;
		const double places = one->length + one->spacing, period = places * lay->unit, half = one->length * lay->unit / 2;
		/* At rest it starts as a strand it crosses does, and a whole turn takes it a whole number of places
		 * on, so it's back where it was. */
		const double thrown = floor(of_strand(loom->p.seed, SALT_STREAK_AT + salt, strand->index) * places);
		const double gone = remainder_of(loom->p.finish.flow_shift * one->speed, 1) * period;
		const double middle = (thrown - 0.5) * lay->unit + half + gone, fade = one->softness * half;
		for (double at = middle - ceil((middle + half - lay->from) / period) * period; at - half < lay->to; at += period)
			for (int step = 0; step <= (fade > 0 ? 4 : 0); step++) {
				add_turn(loom, lay, at - half + step * 0.25 * fade);
				add_turn(loom, lay, at + half - step * 0.25 * fade);
			}
		dyed.streaks[dyed.streak_count++] = (Streak){one->color_from, middle, half, period, fade};
	}
	if (!strand->turns && !dyed.streak_count) return (ColorStops){0};
	for (int i = 0; i < part->sheen_count; i++) {
		const Sheen *sheen = &part->sheens[i];
		double slant = dot(lay->along, sheen->along), aside = dot(lay->across, sheen->along) * strand->offset;
		for (int n = 0; n < SHEEN_TURNS && fabs(slant) > 1e-3; n++)
			add_turn(loom, lay, ((sheen->turns[n] - 0.5) * 2 * sheen->reach - aside) / slant);
	}
	double *ends = loom->turns;
	qsort(ends, (size_t)loom->turn_count, sizeof *ends, by_size);
	/* Places all but the same are one, and where a link asks for far too many, so are those near each other. */
	const double most = (double)MOST_TURNS / lay->count;
	const bool thins = loom->turn_count > most;
	int count = 0;
	double before = 0;
	for (int i = 0; i < loom->turn_count; i++) {
		double at = ends[i];
		bool keeps = i == 0 || at - before > (thins ? (lay->to - lay->from) / most : 1e-3);
		if (keeps) ends[count++] = at;
		if (keeps || !thins) before = at;
	}
	/* Both sides of each place it changes at, so a hard end is hard. */
	ColorStops stops = {arena_alloc(loom->own, (size_t)count * 2 * sizeof(ColorStop)), 0};
	ColorStop last = {0};
	for (int i = 0; i < (count - 1) * 2; i++) {
		const double from = ends[i / 2], to = ends[i / 2 + 1], inside = fmin((to - from) / 2, 0.01);
		ColorStop stop = i % 2 ? color_stop(&dyed, to, -inside) : color_stop(&dyed, from, inside);
		if (i == 0 || stop.offset != last.offset || !same_color(stop.color, last.color)) stops.v[stops.n++] = stop;
		last = stop;
	}
	/* One moved off the end of a float can pass the next: in the order they lie then, as a browser takes them. */
	for (int i = 1; i < stops.n; i++) {
		const ColorStop stop = stops.v[i];
		int at = i;
		for (; at > 0 && stops.v[at - 1].offset > stop.offset; at--) stops.v[at] = stops.v[at - 1];
		stops.v[at] = stop;
	}
	return stops;
}

/* --- Light across the whole --- */

static Sheen sheen_of(const Loom *loom, const WeaveShine *shine, int sort) {
	const Way way = weave_way(loom->w, loom->h, shine->angle);
	/* As it leaves at one edge the next comes in at the other, so there's always one on its way. */
	Sheen sheen = {.along = way.along, .reach = way.along_reach, .round = fmax(1, shine->width), .width = shine->width,
		.strength = shine->strength};
	/* To a billionth: whole turns away it's the very same place, whatever the sum left over. */
	double at = shine->place + sort * SILK * shine->width + remainder_of(loom->p.finish.flow_shift, 1) * sheen.round;
	sheen.middle = remainder_of(js_round(at * 1e9) / 1e9, sheen.round);
	for (int i = 0; i < SHEEN_TURNS; i++) {
		int lap = i / (SHEEN_STEPS * 2 + 1) - 1, k = i % (SHEEN_STEPS * 2 + 1);
		sheen.turns[i] = sheen.middle + lap * sheen.round + ((double)k / SHEEN_STEPS / 2 - 0.5) * shine->width;
	}
	return sheen;
}

/* Whether anything shows between a cloth's strands: a gap, a narrower strand, or a round end. */
static bool shows_under(const Pattern *p) {
	const Weave *weave = &p->weave;
	if (p->gap > 0 || p->stray > 0 || weave->spun.end_roundness > 0) return true;
	for (int i = 0; i < weave->finish_count; i++) {
		const WeaveFinish *one = &weave->finishes[i];
		if (one->share > 0 && (one->spun.end_roundness > 0 || one->width_share < 1 || one->stray > 0)) return true;
	}
	return false;
}

void add_weave(Maker *m) {
	add_backdrop(m);
	Loom loom = {.m = m, .p = *m->p, .w = m->w, .h = m->h, .middle = {m->w / 2, m->h / 2}, .own = arena_new(),
		.desktop_px = sqrt(m->w * m->h / (1920 * 1080))};
	const Weave *weave = loom.weave = &loom.p.weave;
	loom.shades = arena_alloc(loom.own, SHADES_KEPT * sizeof(Shade));
	loom.lit = arena_alloc(loom.own, SHADES_KEPT * sizeof(Shade));
	/* Away from a light the colours are a little deeper the stronger it is, as silk is, so even a white strand
	 * has something to be lit from. What's between the strands stays as it is. */
	double strongest = 0;
	for (int i = 0; i < weave->shine_count; i++) strongest = fmax(strongest, weave->shines[i].strength);
	for (int i = loom.p.color_count > 1; i < loom.p.color_count; i++)
		loom.p.colors[i] = deepened(&loom, loom.p.colors[i], strongest * 0.18);

	const Cloth cloth = weave_cloth(loom.own, &loom.p, m->w, m->h);
	Part parts[MOST_LAYS] = {0};
	Sheen sheens[MOST_LAYS][MOST_LOTS];
	int seen = 0;
	/* Where nothing shows between the strands they're laid whole all the same, or the ground would show as
	 * hairlines where one ends on the next. */
	const bool has_draft = loom.p.variant != WEAVE_CANE && loom.p.variant != WEAVE_HEXAGONAL;
	const bool laid_whole = weave->tucks_under || (has_draft && !shows_under(&loom.p));
	for (int i = 0; i < cloth.pass_count; i++) {
		const int at = cloth.passes[i].lay;
		Part *part = &parts[at];
		if (!part->lay) {
			const Lay *lay = &cloth.lays[at];
			*part = (Part){.lay = lay, .index = seen++, .sheens = sheens[at], .spun = weave->spun};
			for (int k = 0; k < weave->shine_count; k++)
				if (weave->shines[k].strength > 0)
					sheens[at][part->sheen_count++] = sheen_of(&loom, &weave->shines[k], lay->sort < 1 ? lay->sort : 1);
			ColorStops *colors = arena_alloc(loom.own, (size_t)lay->count * sizeof *colors);
			for (int s = 0; s < lay->count; s++) colors[s] = colors_along(&loom, part, &lay->strands[s]);
			part->colors = colors;
		}
		if (cloth.passes[i].floats || laid_whole) draw_lay(&loom, part, cloth.passes[i].floats);
	}
	free(loom.lines);
	free(loom.next);
	free(loom.groups);
	free(loom.table);
	free(loom.turns);
	arena_free(loom.own);
}
