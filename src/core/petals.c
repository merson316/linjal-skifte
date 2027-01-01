#include "scene_parts.h"

/* Petals round a middle, each turned as far from the one before: a flower head, close up (Linjal's petals/petals.ts). */

#define MOST_PETALS 2400 /* any more in a picture, and all of them are larger */

/* For each style: how long and how wide a petal is, next to how far they're apart; how far along it's widest, from 0 at its foot to 1;
 * how round its tip is, and its foot; how far out of its place it starts, as a share of its length; and how far they're apart. */
enum { LENGTH, WIDE, WIDEST, TIP, FOOT, BACK, APART };
enum { RAYS = PETAL_STYLES }; /* those round a sunflower's seeds */
static const double LOOKS[PETAL_STYLES + 1][7] = {
	{2.7, 1.6, 0.66, 0.85, 0.4, 0.4, 1}, {2.9, 2, 0.56, 0.12, 0.8, 0.42, 1.7}, {2, 1.75, 0.6, 0, 0, 0.45, 1}, {1, 0.8, 0.5, 0.4, 0.6, 0.5, 1},
	{5.2, 0.62, 0.75, 0.6, 0.2, 0.3, 1}, {0.94, 0.94, 0.5, 1, 1, 0.5, 1}, {1.24, 1.02, 0.5, 0, 0, 0.5, 1}, {4.6, 1.5, 0.56, 0.12, 0.8, 0.3, 1.7},
};

static double smooth(double share) {
	const double t = fmin(fmax(share, 0), 1);
	return t * t * (3 - 2 * t);
}

typedef struct {
	Maker *m;
	const double *look;
	Vec at, way; /* where it is, and which way it points */
	double length, wide, angle;
	Rgba color;
} Petal;

static Vec placed(const Petal *petal, double along, double aside) {
	const double out = along - petal->look[BACK] * petal->length;
	const double off = aside + petal->m->p->petals.curl * 0.8 * (along * along / petal->length);
	return (Vec){petal->at.x + petal->way.x * out - petal->way.y * off, petal->at.y + petal->way.y * out + petal->way.x * off};
}

/* One petal, or with a `side` of 1 the half of it past its crease. */
static void add_petal(const Petal *petal, int side) {
	Maker *m = petal->m;
	const Petals *o = &m->p->petals;
	const double *look = petal->look, half = petal->wide / 2, length = petal->length, middle = look[WIDEST] * length, tip = look[TIP], foot = look[FOOT], round = 0.5523;
	/* From its foot by one side to its tip, and back by the other: each curve's start and its two handles. */
	Vec own[13] = {{0, 0}, {middle * 0.35 * (1 - foot), half * (0.25 + 0.3 * foot)}, {middle * (1 - round * (0.6 + 0.4 * foot)), half},
		{middle, half}, {middle + (length - middle) * round * (0.55 + 0.45 * tip), half},
		{length - (length - middle) * 0.3 * (1 - tip), half * (0.16 + 0.39 * tip)}, {length, 0}};
	if (tip == 0 && foot == 0) {
		own[1] = (Vec){middle / 3, half / 3}, own[2] = (Vec){middle - middle / 3, half - half / 3};
		own[4] = (Vec){middle + (length - middle) / 3, half - half / 3}, own[5] = (Vec){length - (length - middle) / 3, half / 3};
	}
	for (int i = 1; i <= 6; i++) own[6 + i] = (Vec){own[6 - i].x, -own[6 - i].y};
	const int curves = side > 0 ? 3 : 4;
	if (side > 0) own[7] = (Vec){length - length / 3, 0}, own[8] = (Vec){length / 3, 0}, own[9] = own[0];
	Path path = {0};
	Vec low = {INFINITY, INFINITY}, high = {-INFINITY, -INFINITY};
	for (int i = 0; i < curves; i++) {
		Vec p[4];
		for (int k = 0; k < 4; k++) p[k] = placed(petal, own[i * 3 + k].x, own[i * 3 + k].y);
		path_curve(m, &path, p[0], p[1], p[2], p[3]);
		/* How far it reaches, as Linjal has it: two thirds of the way to each handle. */
		for (int k = 0; k < 3; k++) {
			const Vec end = p[k == 2 ? 3 : 0], at = k ? (Vec){end.x + (p[k].x - end.x) / 1.5, end.y + (p[k].y - end.y) / 1.5} : end;
			low = (Vec){fmin(low.x, at.x), fmin(low.y, at.y)}, high = (Vec){fmax(high.x, at.x), fmax(high.y, at.y)};
		}
	}
	const double facing = cos(petal->angle + side * 0.9 - o->light_angle * (M_PI / 180)) * o->light * 0.17;
	const Rgba base = color_shade(petal->color, facing - (side > 0 ? o->crease * 0.16 : 0));
	static const double STOPS[3][2] = {{0, -0.42}, {0.55, -0.1}, {1, 0.09}};
	Stop *stops = arena_alloc(m->arena, 3 * sizeof *stops);
	for (int i = 0; i < 3; i++) stops[i] = (Stop){STOPS[i][0], color_shade(base, STOPS[i][1] * o->depth)};
	const Vec way = petal->way, at = {(low.x + high.x) / 2, (low.y + high.y) / 2};
	const double reach = (fabs(way.x) * (high.x - low.x) + fabs(way.y) * (high.y - low.y)) / 2;
	Paint *paint = arena_alloc(m->arena, sizeof *paint);
	*paint = (Paint){.from = {at.x - way.x * reach, at.y - way.y * reach}, .to = {at.x + way.x * reach, at.y + way.y * reach}, .stops = stops, .count = 3};
	Item *item = add_item(m, I_FILL, base);
	item->paint = paint;
	add_outline(m, item, &path);
}

/* The outermost first, since the inner ones lie over them. */
static void add_bloom(Maker *m, const PetalBloom *bloom, double scale) {
	const Pattern *p = m->p;
	const Petals *o = &p->petals;
	const double *look = LOOKS[p->variant], shorter = fmin(m->w, m->h), reach = bloom->size * shorter / 2, size = p->size * scale * look[APART];
	const Vec middle = {bloom->x * m->w, bloom->y * m->h};
	const double corner = hypot(fmax(fabs(middle.x), fabs(m->w - middle.x)), fmax(fabs(middle.y), fabs(m->h - middle.y)));
	const double power = 0.5 + o->growth * 0.9, known = fmin(reach, shorter / 2), many = TAU * power * (known / size) * (known / size);
	const double spread = known / pow(many, power), farthest = fmin(reach, corner + size * 6), last = pow(farthest / spread, 1 / power);
	const double turned = o->turn_between * (M_PI / 180);
	/* A loop moves every petal on by as many places as there are arms, and turns it back by the rest. */
	const double flow = p->finish.flow_shift, moved = flow * o->arm_count, rest = o->arm_count * turned, spin = flow * (rest - js_round(rest / TAU) * TAU);
	const double seeds = p->variant == PETALS_SUNFLOWER ? fmin(reach, shorter) * 0.62 : 0, color_reach = fmin(farthest, corner);
	for (double index = floor(last - moved); index + moved > 0.2; index--) {
		const double place = index + moved, far = spread * pow(place, power), share = far / color_reach;
		double way = fmod(index * turned + spin + p->seed * 47.0 * (M_PI / 180), TAU);
		if (way < 0) way += TAU;
		const double apart = far * sqrt(TAU * power / place);
		const double *own = seeds > 0 && far > seeds ? LOOKS[RAYS] : look;
		const double near = own[LENGTH] * apart * o->length * 1.2;
		if (share < o->open_middle || far > farthest) continue;
		const Vec to = {cos(way), sin(way)}, at = {middle.x + to.x * far, middle.y + to.y * far};
		if (at.x < -near || at.x > m->w + near || at.y < -near || at.y > m->h + near) continue;
		double arm = fmod(index, o->arm_count), along = share * o->color_rounds;
		if (arm < 0) arm += o->arm_count;
		if (o->colors_by == PETALS_SPIRALS) along = arm / o->arm_count * 2 * o->color_rounds;
		if (o->colors_by == PETALS_AROUND) along = way / TAU * 2 * fmax(js_round(o->color_rounds), 1);
		/* Out and back again, so colours that come round never jump. */
		along = fmod(fmod(along + bloom->color_shift, 2) + 2, 2);
		const double closed = 1 - o->bud * 0.75 * (1 - smooth(far / (known * 0.55))), edge = reach >= corner ? 1 : 0.35 + 0.65 * smooth((farthest - far) / (apart * 0.9));
		const double grown = closed * smooth(place / 3) * edge * (1 + o->tide * 0.6 * sin(share * o->tide_count * TAU));
		const Petal petal = {m, own, at, to, own[LENGTH] * apart * o->length * grown, own[WIDE] * apart * o->width * (0.45 + 0.55 * grown), way,
			mark_ramp(p, along > 1 ? 2 - along : along)};
		add_petal(&petal, o->crease > 0 ? -1 : 0);
		if (o->crease > 0) add_petal(&petal, 1);
	}
}

void add_petals(Maker *m) {
	const Petals *o = &m->p->petals;
	const double shorter = fmin(m->w, m->h);
	double covered = 0;
	for (int i = 0; i < o->bloom_count; i++) {
		const double wide = o->blooms[i].size * shorter;
		covered += fmin(TAU / 8 * wide * wide, m->w * m->h * 1.3);
	}
	add_backdrop(m);
	for (int i = 0; i < o->bloom_count; i++) add_bloom(m, &o->blooms[i], fmax(sqrt(covered / MOST_PETALS) / m->p->size, 1));
}
