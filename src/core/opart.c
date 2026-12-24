#include "opart_parts.h"

/* A strict figure in ink on a ground, bent in places so that it swells, sinks and turns. The figure is laid out flat and
 * each of its outlines carried to where the bends put it, as curves that start and end just as the bent sheet does. */

#define MOST_SWELL 1.7         /* the most a warp swells, as a power of e */
#define MOST_TURN (TAU * 0.75) /* how far a twirl turns */
#define MOST_SWING 0.34        /* how far a wave swings, as a share of its length */
/* However many warps lie over each other, together they do no more than this. */
#define SWELL_LIMIT 2.3
#define TURN_LIMIT 7
#define SWING_LIMIT 1.6
#define LARGEST_IN_BULGE 0.8 /* how large a square may grow in a bulge, as a share of its reach */
#define TWIST_SIZE 2         /* how wide a tunnel's twist is when it's alone, as a share of the shorter side */
#define ACCENT_REACH 0.78    /* how far out the colour in a warp's middle reaches */
enum { ACCENT_STEPS = 14, MOST_BENDS = MOST_WARPS + MOST_TUNNELS };

/* The warps, and round each tunnel the twirl that winds it, but for those that would show nothing. */
typedef struct {
	Bend bends[MOST_BENDS];
	double rims[MOST_BENDS], accents[MOST_BENDS]; /* how strong a colour gathers in each */
	Rgba colors[MOST_BENDS];
	int count;
} Bends;

static double lerp(double a, double b, double t) { return a + (b - a) * t; }
static double held(double value, double limit) { return limit * tanh(value / limit); }
static double smooth(double t) { return t * t * (3 - 2 * t); }
static bool swells(const Bend *b) { return b->kind == WARP_BULGE || b->kind == WARP_ROLL; }

static void add_bend(const Maker *m, Bends *all, const OpWarp *warp, bool always) {
	double strength = warp->strength * m->p->op_art.overall_strength;
	/* A tunnel is there without a twist too, and so is the colour round it. */
	if (!always && fabs(strength) < 1e-4) return;
	Bend *b = &all->bends[all->count];
	b->kind = warp->kind;
	b->at = (Vec){m->w * warp->x, m->h * warp->y};
	b->reach = warp->size * fmin(m->w, m->h) / 2;
	b->strength = strength * (swells(b) ? MOST_SWELL : b->kind == WARP_TWIRL ? MOST_TURN : 1);
	/* Pressed together at its rim a ball ends well; pulled apart there it would tear the eye. */
	b->fall = swells(b) && strength > 0 ? lerp(2.6, 1, warp->rim) : lerp(3, 1.6, warp->rim);
	b->along = bend_way(warp->angle);
	b->waves = warp->wave_count;
	b->run = warp->wave_shift;
	all->rims[all->count] = warp->rim;
	all->accents[all->count] = mark_count(m->p) > 1 ? warp->accent_strength : 0;
	all->colors[all->count++] = mark_ramp(m->p, warp->tone);
}

static Bends bends_of(const Maker *m) {
	const Pattern *p = m->p;
	const OpArt *o = &p->op_art;
	Bends all = {.count = 0};
	for (int i = 0; i < o->warp_count; i++) add_bend(m, &all, &o->warps[i], false);
	for (int i = 0; p->variant == OP_TUNNEL && i < o->tunnel_count; i++) {
		const OpTunnel *t = &o->tunnels[i];
		/* Several share the picture out between them. */
		add_bend(m, &all, &(OpWarp){.kind = WARP_TWIRL, .x = t->x, .y = t->y, .strength = t->twist, .rim = 0.2, .wave_count = 3,
			.size = TWIST_SIZE / pow(o->tunnel_count, 0.6), .accent_strength = t->accent_strength, .tone = t->tone}, true);
	}
	double kept[MOST_BENDS];
	for (int i = 0; i < all.count; i++) {
		const Bend *b = &all.bends[i];
		/* What those like it do where it is, itself among them: it gives way so that all of them together stay within
		 * the limit, or a few on one spot would swallow the figure. */
		double there = 0;
		for (int k = 0; k < all.count; k++) {
			const Bend *other = &all.bends[k];
			if (swells(b) ? swells(other) : other->kind == b->kind) there += other->strength * bend_hold(other, b->at);
		}
		double total = fmax(fmax(fabs(there), fabs(b->strength)), 1e-9), limit = b->kind == WARP_TWIRL ? TURN_LIMIT : SWING_LIMIT;
		if (swells(b)) {
			/* The finer the figure, the less it's pressed together: thinner than a px it would only flicker. And no
			 * square grows as large as the bulge it's in, which would hide the bend. */
			bool sinks = b->strength < 0;
			limit = fmin(fmax(sinks ? log(p->size / 2.5) : log(p->size) / 2, 0.4),
				sinks ? SWELL_LIMIT : fmax(log(b->reach * LARGEST_IN_BULGE / p->size), 0.3));
			limit = fmin(limit, SWELL_LIMIT);
		}
		kept[i] = b->strength * held(total, limit) / total;
		if (b->kind == WARP_WAVE) kept[i] *= MOST_SWING * b->reach * 2 / b->waves;
	}
	for (int i = 0; i < all.count; i++) all.bends[i].strength = kept[i];
	return all;
}

/* To a thousandth of a px, as Linjal keeps them. */
static Vec rounded(Vec at) { return (Vec){js_round(at.x * 1000) / 1000, js_round(at.y * 1000) / 1000}; }

static void take(Box *box, Vec at) {
	*box = (Box){{fmin(box->low.x, at.x), fmin(box->low.y, at.y)}, {fmax(box->high.x, at.x), fmax(box->high.y, at.y)}};
}

/* An outline in ink. `corners` and `curves`, if they're asked for, grow round its corners and round its curves, which is
 * what Linjal lays a paint across. */
static void add_loop(Maker *m, Item *item, const Loop *loop, Box *corners, Box *curves) {
	Path path = {0};
	Vec from = rounded(loop->start), first = from;
	for (int i = 0; i < loop->n; i++) {
		const Piece *piece = &loop->pieces[i];
		Vec to = i == loop->n - 1 ? first : rounded(piece->to), out = rounded(piece->out), into = rounded(piece->into);
		if (corners) {
			take(corners, from);
			take(curves, from);
			take(curves, (Vec){from.x + out.x / 1.5, from.y + out.y / 1.5});
			take(curves, (Vec){to.x + into.x / 1.5, to.y + into.y / 1.5});
		}
		if (piece->curved) path_curve(m, &path, from, (Vec){from.x + out.x, from.y + out.y}, (Vec){to.x + into.x, to.y + into.y}, to);
		else path_add(m, &path, from);
		from = to;
	}
	add_outline(m, item, &path);
}

static Rgba faded(Rgba color, double share) {
	color.a = (uint8_t)js_round(fmin(fmax(share, 0), 1) * 255);
	return color;
}

/* The figure's bands again, in a colour that's all there in a warp's middle and gone at its rim. */
static void add_accent(Maker *m, const Sheet *s, const Bend *b, Rgba color, double strength) {
	const double reach = b->reach * ACCENT_REACH;
	const Box near = {{b->at.x - reach, b->at.y - reach}, {b->at.x + reach, b->at.y + reach}};
	const Box none = {{INFINITY, INFINITY}, {-INFINITY, -INFINITY}};
	Box corners = none, curves = none;
	Item *item = NULL;
	for (int i = 0; i < s->count; i++) {
		if (!loop_shows(&s->inked[i].loop, near)) continue;
		if (!item) item = add_item(m, I_FILL, color);
		add_loop(m, item, &s->inked[i].loop, &corners, &curves);
	}
	if (!item) return;
	/* Linjal says where it is as shares of its corners' box, and lays it across that of its curves. */
	Vec was = {corners.high.x - corners.low.x, corners.high.y - corners.low.y}, is = {curves.high.x - curves.low.x, curves.high.y - curves.low.y};
	if (was.x == 0) was.x = 1;
	if (was.y == 0) was.y = 1;
	const bool roll = b->kind == WARP_ROLL;
	Vec ends[2];
	for (int i = 0; i < 2; i++) {
		double off = roll ? (i ? reach : -reach) : 0;
		ends[i] = (Vec){curves.low.x + is.x * (b->at.x + b->along.x * off - corners.low.x) / was.x,
			curves.low.y + is.y * (b->at.y + b->along.y * off - corners.low.y) / was.y};
	}
	Stop *stops = arena_alloc(m->arena, 11 * sizeof *stops);
	Paint *paint = arena_alloc(m->arena, sizeof *paint);
	*paint = (Paint){!roll, ends[0], ends[1], fmax(fmax(is.x, is.y) * fmin(fmax(reach / fmax(was.x, was.y), 0.01), 4), 0.01), stops, roll ? 11 : 6};
	for (int i = 0; i < paint->count; i++) {
		/* A roll's from one rim to the other, and others' from the middle out. */
		double out = roll ? fabs(i / 5.0 - 1) : i / 5.0;
		stops[i] = (Stop){roll ? i / 10.0 : out, faded(color, pow(smooth(1 - out), 0.8) * strength)};
	}
	item->paint = paint;
}

static const Paint *shade_paint(Maker *m, bool radial, Vec from, Vec to, double radius, Rgba dark, double depth, const double *shades, int count) {
	Stop *stops = arena_alloc(m->arena, (size_t)count * sizeof *stops);
	for (int i = 0; i < count; i++) stops[i] = (Stop){(double)i / (count - 1), faded(dark, shades[i] * depth)};
	Paint *paint = arena_alloc(m->arena, sizeof *paint);
	*paint = (Paint){radial, from, to, radius, stops, count};
	return paint;
}

/* The shade a light leaves on a bulge or a roll: a disk or a strip that darkens away from it. */
static void add_shade(Maker *m, const Bend *b, double rim, const OpLight *light, Rgba dark) {
	static const double away[] = {0, 0.03, 0.12, 0.3, 0.55, 0.85}, fold[] = {0, 0.06, 0.25, 0.6, 0.9, 0.7, 0.3, 0.08, 0},
		pinch[] = {1, 0.72, 0.42, 0.2, 0.06, 0};
	const bool hollow = b->strength < 0;
	const double reach = b->reach, depth = light->strength * fmin(fabs(b->strength) / 1.1, 1) * lerp(0.35, 1, rim);
	/* Towards the light; a hollow is dark on that side, and dark down in its middle. */
	const Vec way = bend_way(light->angle - 90 + (hollow ? 180 : 0)), at = b->at, along = b->along;
	Item *item = add_item(m, I_FILL, dark);
	if (b->kind == WARP_BULGE) {
		const double off = hollow ? -0.1 : 0.42, radius = hollow ? 0.9 : 1.42;
		add_ellipse(m, item, at, reach, reach);
		item->paint = shade_paint(m, true, (Vec){at.x + way.x * off * reach, at.y + way.y * off * reach}, at, radius * reach, dark, depth,
			hollow ? pinch : away, 6);
		return;
	}
	/* Across the whole picture. */
	const double far = hypot(m->w, m->h) * 2, side = way.x * along.x + way.y * along.y < 0 ? 1 : -1;
	Path strip = {0};
	for (int i = 0; i < 4; i++) {
		double a = i == 1 || i == 2 ? reach : -reach, c = i > 1 ? far : -far;
		path_add(m, &strip, (Vec){at.x + along.x * a - along.y * c, at.y + along.y * a + along.x * c});
	}
	add_outline(m, item, &strip);
	item->paint = shade_paint(m, false, (Vec){at.x - along.x * side * reach, at.y - along.y * side * reach},
		(Vec){at.x + along.x * side * reach, at.y + along.y * side * reach}, 0, dark, depth, hollow ? fold : away, hollow ? 9 : 6);
}

/* Which warp's colour a part leans to, and how far in steps, as one number: 0 is its ink. */
static int accent_of(const Bends *all, Vec middle) {
	int best = 0, most = 0;
	for (int i = 0; i < all->count; i++) {
		if (all->accents[i] <= 0) continue;
		double near = fmin(fmax(1 - (1 - bend_nearness(&all->bends[i], middle)) / ACCENT_REACH, 0), 1);
		int steps = (int)js_round(pow(smooth(near), 0.8) * all->accents[i] * ACCENT_STEPS);
		if (steps > most) best = i, most = steps;
	}
	return most ? best * ACCENT_STEPS + most : 0;
}

/* Each part in a colour of its own, those of one colour as one shape. */
static void add_cells(Maker *m, const Sheet *s, const Bends *all) {
	enum { KEYS = MOST_BENDS * ACCENT_STEPS + 1 };
	const Pattern *p = m->p;
	/* The parts of each ink and accent, strung together in their order. */
	const size_t lists = (size_t)s->turns * KEYS;
	int *first = arena_alloc(m->arena, lists * sizeof(int)), *last = arena_alloc(m->arena, lists * sizeof(int));
	int *next = arena_alloc(m->arena, ((size_t)s->count + 1) * sizeof(int));
	for (int i = 1; i <= s->count; i++) {
		int list = s->inked[i - 1].turn * KEYS + accent_of(all, s->inked[i - 1].middle);
		*(last[list] ? &next[last[list]] : &first[list]) = i;
		last[list] = i;
	}
	/* A cube's lighter side or a tunnel's hole is over them all, so each covers where it meets the next. */
	for (int over = 0; over < 2; over++) {
		for (size_t list = 0; list < lists; list++) {
			int key = (int)(list % KEYS);
			Rgba color = mark_colors(p)[list / KEYS];
			if (key) color = color_mix(color, all->colors[(key - 1) / ACCENT_STEPS], ((key - 1) % ACCENT_STEPS + 1) / (double)ACCENT_STEPS);
			if (over && p->variant == OP_CUBES) color = color_mix(p->colors[0], color, p->op_art.ink_share);
			Item *item = NULL;
			for (int i = first[list]; i; i = next[i]) {
				const Loop *loop = over ? &s->inked[i - 1].over : &s->inked[i - 1].loop;
				if (!loop->n) continue;
				if (!item) item = add_item(m, I_FILL, color);
				add_loop(m, item, loop, NULL, NULL);
			}
		}
	}
}

static void add_stripes(Maker *m, const Sheet *s, const Bends *all) {
	for (int turn = 0; turn < s->turns; turn++) {
		Item *item = NULL;
		for (int i = 0; i < s->count; i++) {
			if (s->inked[i].turn != turn) continue;
			if (!item) item = add_item(m, I_FILL, mark_colors(m->p)[turn]);
			add_loop(m, item, &s->inked[i].loop, NULL, NULL);
		}
	}
	for (int i = 0; i < all->count; i++)
		if (all->accents[i] > 0) add_accent(m, s, &all->bends[i], all->colors[i], all->accents[i]);
}

void add_op_art(Maker *m) {
	static void (*const figures[])(Sheet *) = {ink_checks, ink_stripes, ink_dots, ink_cubes, ink_tunnels};
	const Pattern *p = m->p;
	add_backdrop(m);
	Bends all = bends_of(m);
	Sheet sheet = sheet_make(m, all.bends, all.count, p->op_art.inks_in_turn ? mark_count(p) : 1);
	figures[p->variant](&sheet);
	if (p->variant == OP_STRIPES) add_stripes(m, &sheet, &all);
	else add_cells(m, &sheet, &all);
	Rgba darkest = p->colors[0];
	for (int i = 1; i < p->color_count; i++)
		if (color_lightness(p->colors[i]) < color_lightness(darkest)) darkest = p->colors[i];
	darkest = color_mix(darkest, (Rgba){0, 0, 0, 255}, 0.6);
	for (int i = 0; i < p->op_art.light_count; i++)
		for (int k = 0; k < all.count; k++)
			if (p->op_art.lights[i].strength != 0 && swells(&all.bends[k]))
				add_shade(m, &all.bends[k], all.rims[k], &p->op_art.lights[i], darkest);
}
