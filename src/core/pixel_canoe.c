#include "pixel_parts.h"

/* A canoe seen a little from above, with people in it, one of them or more with a paddle. They're paddling along, or out for the
 * day: those at the ends paddle, and whoever sits between them turns round to talk, waves to somebody on land, or points at the
 * mountains. Now and then there's a dog in the bow. */

#define CANOE_LONG 4.3 /* how long it is for how high the people in it sit */
#define PULL 0.55      /* how much of a stroke the paddle is in the water, pulled astern, before it's lifted ahead again */
#define STROKES 5      /* that the paddles make on its way ahead */

enum CanoeInk { HULL, INSIDE, RIM, SKIN, HAIR, WOOD, COAT };

typedef struct {
	const Land *l;
	Brush brush;
	int x, foot, side, ahead, ride, reach; /* `reach` is how far up or down a pen can be from the foot */
	int hull;                              /* the ramp of its own colour, or -1 */
	double tilt, tall, stroke;
	uint32_t seed;
	Pen *pens;
	int blades[2], blade_count; /* where the paddles are in the water */
} Canoe;

/* A pixel of it, with its bow to the right and `up` from the water. A paddle that's in the water already isn't shown by it. */
static void put(Canoe *c, int dx, int up, enum CanoeInk ink, int tone, int who) {
	static const uint8_t coats[] = {PAINT_GROUND, PAINT_ROCK, PAINT_WATER, PAINT_TREE};
	bool is_dry = who < 0, is_own = ink == HULL || (ink == COAT && who % 4 == 0);
	/* It heads a little away, so the far end lies higher up in the picture. */
	int higher = whole(dx * (0.17 + c->tilt) + c->ahead * 0.17), paint = ink == COAT ? coats[who % 4] : PAINT_GROUND;
	Tone own = is_own && c->hull >= 0 ? (Tone){c->hull, tone} :
		tone_of(&c->brush, paint, tone + (is_own || ink == RIM) - (ink == HAIR));
	Pen *pen = &c->pens[within(higher + c->reach, 0, 2 * c->reach)];
	if (!pen->l) *pen = mirrored(c->l, c->foot - higher, NULL, 0.85);
	pen_at(is_dry ? &c->brush.pen : pen, c->x + (dx + c->ahead) * c->side, c->foot - higher - up - c->ride, own);
}

/* A line from one place to another, so many rows thick; the flat of a paddle is two pixels wide. */
enum { FLAT = 5, DRY = -1 };
static void line_to(Canoe *c, Vec a, Vec b, int thick, enum CanoeInk ink, int tone, int who) {
	int steps = bigger(raised(most(fabs(b.x - a.x), fabs(b.y - a.y))), 1);
	for (int i = 0; i <= steps; i++) {
		double t = (double)i / steps;
		int x = whole(a.x + (b.x - a.x) * t), y = whole(a.y + (b.y - a.y) * t);
		for (int k = 0; k < thick; k++) {
			put(c, x, y - k, ink, tone, who);
			if (tone == FLAT) put(c, x + 1, y - k, ink, 3, who);
		}
	}
}

/* How far a paddle has come astern, or ahead again out of the water, and how high it's lifted then. */
static double along_of(Canoe *c, double *lift) {
	bool pulls = c->stroke < PULL;
	double along = pulls ? c->stroke / PULL : 1 - (c->stroke - PULL) / (1 - PULL);
	*lift = pulls ? 0 : sin(TAU / 2 * along);
	return along;
}

static void add_blade(Canoe *c, double x) {
	if (c->stroke < PULL && c->blade_count < 2) c->blades[c->blade_count++] = whole(x);
}

typedef struct {
	int x, foot; /* the column they sit at and the row the seat is */
	double high;
	int who;
	bool paddles;
} Seat;

typedef struct {
	Canoe *c;
	Vec from;
	int thick, who;
} Arm;

static void reach_to(const Arm *arm, double x, double y) {
	Vec to = {whole(x), whole(y)};
	line_to(arm->c, arm->from, to, arm->thick, COAT, 4, arm->who);
	line_to(arm->c, to, to, arm->thick, SKIN, 4, arm->who);
}

static Arm arm_of(Canoe *c, const Seat *s) {
	double shoulder = s->foot + s->high * 0.5;
	return (Arm){c, {s->x + (s->paddles ? whole(s->high * 0.12) : 0), whole(shoulder - s->high * 0.06)}, bigger(whole(s->high * 0.09), 1), s->who};
}

/* A paddle goes in on the near side, so it's drawn once the hull is before whoever holds it. */
static void draw_paddle(Canoe *c, const Seat *s) {
	Arm arm = arm_of(c, s);
	double high = s->high, lift, along = along_of(c, &lift);
	lift = lift * high * 0.22;
	Vec grip = {arm.from.x + high * 0.2, s->foot + high * 0.5 + high * 0.24 + lift * 0.5};
	Vec blade = {arm.from.x + high * (0.95 - along * 0.5), -high * 0.06 + lift};
	add_blade(c, blade.x);
	line_to(c, grip, blade, 1, WOOD, 4, DRY);
	line_to(c, (Vec){blade.x + (grip.x - blade.x) * 0.24, blade.y + (grip.y - blade.y) * 0.24}, blade, 1, WOOD, FLAT, DRY);
	reach_to(&arm, grip.x, grip.y);
	reach_to(&arm, grip.x + (blade.x - grip.x) * 0.4, grip.y + (blade.y - grip.y) * 0.4);
}

/* Somebody out for the day, in their seat. */
static void draw_lively(Canoe *c, const Seat *s, int rim) {
	enum { TALK, WAVE_AT, POINT, REST };
#define LUCK_OF(who, n) chance(c->seed + 71, who, n)
	/* No two of them do the same. */
	int pose = s->paddles ? REST : (floored(LUCK_OF(0, 1) * 4) + s->who) % 4;
	/* Whoever talks has turned round to those behind. */
	int way = pose == TALK && !s->paddles ? -1 : 1, foot = s->foot, who = s->who;
	Arm arm = arm_of(c, s);
	double high = s->high, shoulder = foot + high * 0.5, half = most(high * 0.17, 1), lean = arm.from.x - s->x, r = most(high * 0.145, 1);
	for (int up = foot; up <= whole(shoulder); up++) {
		double t = (up - foot) / most(shoulder - foot, 1);
		int wide = whole(half * (0.8 + sin(least(t * 1.2, 1) * 1.57) * 0.35)), at = s->x + whole(lean * t);
		/* The light comes from over them, and their fronts are in their own shade. */
		for (int dx = -wide; dx <= wide; dx++) put(c, at + dx, up, COAT, dx * way > wide * 0.3 ? 2 : t > 0.72 || dx == -wide * way ? 4 : 3, who);
	}
	int neck = (int)arm.from.x, hx = neck + whole(high * 0.05) * way, hy = whole(shoulder + r * 1.25), round = whole(r);
	for (int dy = -round; dy <= round; dy++)
		for (int dx = -round; dx <= round; dx++) {
			bool is_hair = dy > r * 0.3 || dx * way < -r * 0.25;
			if (hypot(dx, dy) <= r + 0.35) put(c, hx + dx, hy + dy, is_hair ? HAIR : SKIN, is_hair ? 1 : 4, 0);
		}
	double hat = LUCK_OF(who, 2);
	if (hat < 0.6) {
		/* A straw hat, or a cap of the coat's colour, down over the brow. */
		bool is_straw = hat < 0.35;
		int brim = round + (is_straw && r > 1.2), brow = hy + bigger(whole(r * 0.45), 1), crown = whole(r * 0.7);
		for (int dx = -brim; dx <= brim; dx++) put(c, hx + dx + (is_straw ? 0 : way), brow, is_straw ? RIM : COAT, 4, who);
		for (int up = 1; up <= bigger(whole(r * 0.75), 1); up++)
			for (int dx = -crown; dx <= crown; dx++) put(c, hx + dx, brow + up, is_straw ? RIM : COAT, 4, who);
	}
	if (s->paddles) return;
	if (pose == WAVE_AT) reach_to(&arm, neck - high * 0.4 + swaying(c->l->flow, 24, LUCK_OF(who, 5)) * high * 0.1, shoulder + high * 0.42);
	else if (pose == POINT) reach_to(&arm, neck + high * 0.48, shoulder + high * 0.16);
	else reach_to(&arm, neck + high * 0.3 * way, rim + 1); /* a hand on the rim beside them */
}

/* A dog that sits up in the bow, with its nose in the wind. */
static void draw_dog(Canoe *c, int x, int foot, double high, double wag) {
	double half = most(high * 0.2, 1), body = high * 0.62, r = high * 0.16;
	for (int up = foot; up <= foot + body; up++) {
		int wide = whole(half * (1.15 - (up - foot) / body * 0.45));
		for (int dx = -wide; dx <= wide; dx++) put(c, x + dx, up, WOOD, dx > wide * 0.4 ? 4 : 2, 0);
	}
	int hx = x + whole(half * 0.7), hy = whole(foot + body + high * 0.1), nose = whole(r * 2.1);
	for (int dy = -whole(r); dy <= whole(r); dy++)
		for (int dx = -whole(r); dx <= nose; dx++)
			if (dx <= r || dy <= 0) put(c, hx + dx, hy + dy, WOOD, dx > r ? 4 : 3, 0);
	put(c, hx + nose, hy, HAIR, 0, 0);
	/* One ear hangs, and its tail goes. */
	line_to(c, (Vec){hx - r * 0.6, hy + r}, (Vec){hx - r * 1.1, hy - r * 0.4}, 1, WOOD, 1, 0);
	line_to(c, (Vec){x - half, foot + 1}, (Vec){x - half - high * 0.24, foot + high * (0.3 + wag * 0.16)}, 1, WOOD, 2, 0);
}

/* Somebody who's only getting along. */
static void draw_calm(Canoe *c, const Seat *s) {
	double tall = c->tall, high = tall * (s->who == 0 ? 0.76 : 0.6); /* whoever sits astern is the largest */
	int x = s->x, foot = s->foot, who = s->who;
	double shoulder = foot + high * 0.56, body = most(high * 0.2, 1), r = most(high * 0.155, 0.8), hy = shoulder + r * 1.15;
	for (int up = foot; up <= shoulder; up++) {
		double t = (up - foot) / most(shoulder - foot, 1);
		int wide = whole(body * (0.85 + t * 0.3)), lean = whole(t * high * 0.1);
		for (int dx = -wide; dx <= wide; dx++) put(c, x + dx + lean, up, COAT, dx < 0 ? 4 : t > 0.7 ? 3 : 2, who);
	}
	int hx = x + whole(high * 0.13), round = whole(r);
	for (int dy = -round; dy <= round; dy++)
		for (int dx = -round; dx <= round; dx++) {
			bool is_hair = dy > r * 0.15 || dx < -r * 0.4;
			if (hypot(dx, dy) <= r + 0.35) put(c, hx + dx, whole(hy + dy), is_hair ? HAIR : SKIN, !is_hair ? 4 : dy > 0 ? 2 : 1, 0);
		}
	if (!s->paddles) return;
	/* The paddle goes in ahead of whoever holds it. */
	double lift, along = along_of(c, &lift);
	lift = lift * tall * 0.2;
	double px = x + high * (0.62 - along * 0.34), py = shoulder + high * 0.12 + lift, reach = py + tall * 0.12 - lift;
	add_blade(c, px - high * 0.08);
	for (int i = 0; i <= reach; i++) {
		double t = i / reach;
		int cx = whole(px - t * high * 0.08), cy = whole(py - i);
		put(c, cx, cy, WOOD, 4, 0);
		if (t > 0.78) put(c, cx + 1, cy, WOOD, 3, 0);
	}
	for (int hand = 0; hand < 2; hand++) {
		double grip = hand ? 0.45 : 0.98;
		Vec from = {x + high * 0.16, shoulder - high * 0.06}, to = {px, py * grip + foot * (1 - grip)};
		int steps = bigger(whole(fabs(to.x - from.x)), 1);
		for (int i = 0; i <= steps; i++) {
			double t = (double)i / steps;
			bool is_hand = t > 0.85;
			put(c, whole(from.x + (to.x - from.x) * t), whole(from.y + (to.y - from.y) * t), is_hand ? SKIN : COAT, is_hand ? 4 : 3, who);
		}
	}
}

static void draw_canoe(Canoe *c, const PixelThing *thing) {
	double tall = c->tall, side = most(tall * 0.24, 1), open = most(tall * 0.16, 1), half = bigger(whole(tall * CANOE_LONG), 9) / 2.0;
	int people = (int)thing->people, base = whole(side + open * 0.4), end = whole(half);
	bool is_lively = !thing->is_calm && people > 0;
	/* Its rim sweeps up to both ends; the hull under it, and the far side of it over the inside. */
#define RIM_AT(dx) (side + pow(fabs((dx) / half), 3.2) * tall * 0.2)
	for (int dx = -end; dx <= half; dx++) {
		double rim = RIM_AT(dx);
		int far = whole(rim + open * most(1 - pow(fabs(dx / half), 2.2), 0));
		for (int up = whole(rim); up <= far; up++) put(c, dx, up, up == far ? RIM : INSIDE, up == far ? 3 : dx % 7 == 0 ? 2 : 1, 0);
	}
	Seat seats[4];
	for (int i = 0; i < people; i++) {
		double at = people == 1 ? -half * 0.45 : -half * 0.68 + (double)i / (people - 1) * half * 1.28;
		seats[i] = (Seat){whole(at), base, tall * (i == 0 ? 0.92 : 0.8 + chance(c->seed + 72, i, 0) * 0.1), i, i == 0 || i == people - 1};
		if (is_lively) draw_lively(c, &seats[i], whole(side));
	}
	if (is_lively && people < 3 && chance(c->seed + 73, 1, 0) < 0.45)
		draw_dog(c, whole(half * 0.12), base, tall * 0.5, swaying(c->l->flow, 32, 0));
	for (int i = 0; i < people && !is_lively; i++) draw_calm(c, &seats[i]);
	for (int dx = -end; dx <= half; dx++) {
		int rim = whole(RIM_AT(dx)), keel = whole((1 - most(1 - pow(fabs(dx / half), 7), 0)) * rim * 0.8);
		for (int up = keel; up <= rim; up++)
			put(c, dx, up, up == rim ? RIM : HULL, up == rim ? 4 : within(whole(1 + (double)(up - keel) / bigger(rim - keel, 1) * 2.4), 1, 3), 0);
	}
	for (int i = 0; i < people && is_lively; i++)
		if (seats[i].paddles) draw_paddle(c, &seats[i]);
}

/* A stroke of light on the water. */
static void wake(const Canoe *c, int dx, int down, int half) {
	const Land *l = c->l;
	int y = c->foot - whole((dx + c->ahead) * 0.17) + down, lit = ramp_of(l, PAINT_WATER, 0);
	for (int i = -half; i <= half; i++) {
		int x = c->x + (dx + c->ahead) * c->side + i;
		if (x >= 0 && x < l->columns && y >= 0 && y < l->rows && is_water(l, l->ramp[y * l->columns + x])) set_pixel(l, x, y, (Tone){lit, 5});
	}
}

/* It's paddled ahead a little, and drifts back while they rest, rocking all the while. */
void paint_canoe(const Land *l, const PixelThing *thing, int foot, uint32_t seed, double tall) {
	double flow = l->flow, speed = most(sin(TAU * flow), 0);
	Canoe c = {.l = l, .brush = brush_with((Pen){l, NULL}, 1), .x = whole(thing->x * l->columns), .foot = foot, .side = thing->is_flipped ? -1 : 1,
		.ahead = whole((1 - cos(TAU * flow)) * 0.5 * tall * 1.1), .ride = tall > 8 ? whole(swaying(flow, 4, 0) * 0.7) : 0,
		.reach = raised(tall) + 8, .hull = thing->color.a ? ramp_of_color(l, thing->color, 0) : -1, .tilt = swaying(flow, 5, 0) * 0.012,
		.tall = tall, .stroke = flow < 0.5 ? wrapped(flow * 2 * STROKES, 1) : 0, .seed = seed};
	c.pens = arena_alloc(l->arena, (size_t)(2 * c.reach + 1) * sizeof *c.pens);
	draw_canoe(&c, thing);
	/* What it leaves on the water while it goes ahead: strokes of light astern, and at the paddles. */
	for (int i = 0; i < 6 && flow > 0; i++) {
		double reach = speed * 6 - i;
		if (reach > 0) wake(&c, whole(-tall * (CANOE_LONG * 0.5 + 0.12 + i * 0.3)), 1 + i % 2 * (1 + (i >> 1)), whole(least(reach, 1) * tall * 0.09));
	}
	for (int i = 0; i < c.blade_count && speed > 0; i++) wake(&c, c.blades[i], 1, bigger(whole(tall * 0.07), 1));
}
