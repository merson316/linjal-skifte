#include <string.h>

#include "engraving_parts.h"

/* The solid things in an engraving that are a ball or a tube along a line (a ring, a shell, a knot): Linjal's
 * patternEngravingForms.ts. */

#define SHADE_STEP 0.13 /* how far apart the places are at which a form's darkness is asked for, in thicknesses */
/* Lines are kept to whole lots of so many along a tube and round it, to meet others that thin alike. */
#define KEPT 16
#define KEPT_ROUND 8
#define SEEN 2.0 /* how far to each side of where it faces the viewer a tube's lines are walked, in radians */
/* How little a tube is still turned to the viewer where its lines end, thinned, at its outline: a shell's sooner, since
 * its turns lie against each other. */
#define TURNED_AWAY 0.07
#define TURNED_AWAY_ON_SHELL 0.12

static Spot spot_mix(Spot a, Spot b, double t) { return (Spot){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}; }
static Spot spot_sum(Spot a, double by, Spot b, double with) { return (Spot){a.x * by + b.x * with, a.y * by + b.y * with, a.z * by + b.z * with}; }
static double spot_dot(Spot a, Spot b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static double spot_long(Spot a) { return sqrt(spot_dot(a, a)); }
static Spot spot_cross(Spot a, Spot b) { return (Spot){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static Spot spot_unit(Spot a) {
	const double length = spot_long(a);
	return spot_sum(a, 1 / (length > 0 ? length : 1), a, 0);
}

Reach reach_of(const Ball *balls, int count) {
	Reach reach = {INFINITY, INFINITY, -INFINITY, -INFINITY};
	for (const Ball *b = balls; b < balls + count; b++) {
		reach.min_x = fmin(reach.min_x, b->x - b->r);
		reach.min_y = fmin(reach.min_y, b->y - b->r);
		reach.max_x = fmax(reach.max_x, b->x + b->r);
		reach.max_y = fmax(reach.max_y, b->y + b->r);
	}
	return reach;
}

static Shading shading_make(Arena *arena, double low, double high, double left, double right, int repeats) {
	Shading s = {.low = low, .left = left};
	s.wide = (int)fmax(ceil((high - low) / SHADE_STEP / repeats), 2) * repeats;
	s.tall = (int)fmax(ceil((right - left) / SHADE_STEP), 2);
	s.step_a = (high - low) / s.wide;
	s.step_b = (right - left) / s.tall;
	const int count = (s.wide + 1) * (s.tall + 1);
	s.known = arena_alloc(arena, (size_t)count * sizeof(double));
	for (int i = 0; i < count; i++) s.known[i] = -1;
	return s;
}

/* --- Tubes --- */

struct Tube {
	int count, repeats; /* into how many stretches its course is parted, and how many times over it's the same */
	bool is_closed, is_mirrored; /* mirrored: the course run the other way is the same too */
	Spot *at, *ways; /* its middle line, and which way that runs */
	double *radii, *growths, *alongs; /* how thick it is, how fast that grows, and how far along it is in thicknesses */
	Spot *cosines, *sines, *always; /* what a way off its middle line is made of: so much by its cosine, its sine, always */
	double *faces, *overs; /* how far round it faces the viewer, and how much nearer than it lies it counts as */
	double whole;
	int known; /* the stretch last asked for */
	Shading shading;
};

/* A tube as it's asked for: its middle at a share of its length, how thick it is there, how much nearer it counts as, and
 * a way off its line which goes with the thing as it turns. */
typedef struct {
	Spot at, out;
	double radius, over;
} Station;

/* Where a thing stands in the picture, and how it lies there: leant back by its tilt, then turned. */
typedef struct {
	enum EngravedThing kind;
	double x, y, radius, turn, tilt, flowed;
	/* Of a link of a chain: how it hangs, its measures, and its middle in the chain. */
	double angle, roll, thick, length, scale, lift;
	Vec middle;
} Stance;

static Spot laid(const Stance *c, Spot own) {
	const double y = own.y * cos(c->tilt) - own.z * sin(c->tilt), z = own.y * sin(c->tilt) + own.z * cos(c->tilt);
	return (Spot){own.x * cos(c->turn) - y * sin(c->turn), own.x * sin(c->turn) + y * cos(c->turn), z};
}

static Spot placed(const Stance *c, Spot own, double z) {
	const Spot at = laid(c, own);
	return (Spot){c->x + at.x, c->y + at.y, z + at.z};
}

/* A way of a link's own: rolled over on its length, then turned to hang with the rest. */
static Spot hung(const Stance *link, double x, double y) {
	const double ac = cos(link->angle), as = sin(link->angle), rc = cos(link->roll), rs = sin(link->roll);
	return (Spot){x * ac - y * rc * as, x * as + y * rc * ac, y * rs};
}

static Station station_at(const Stance *course, double share) {
	const double a = TAU * share, radius = course->radius;
	if (course->kind == ENGRAVED_RING) {
		const double c = cos(a), s = sin(a), scale = course->scale;
		Spot own = hung(course, c * course->length * scale, s * scale);
		own.x += course->middle.x;
		own.y += course->middle.y;
		return (Station){placed(course, own, scale * (course->lift + course->thick)), laid(course, hung(course, c, s * course->length)),
			course->thick * scale, 0};
	}
	if (course->kind == ENGRAVED_KNOT) {
		const double spun = TAU / 3 * course->flowed, far = radius * (0.54 + 0.27 * cos(3 * a)), c = cos(2 * a + spun), s = sin(2 * a + spun);
		return (Station){placed(course, (Spot){c * far, s * far, radius * 0.3 * sin(3 * a)}, radius * (0.5 + 0.6 * fabs(sin(course->tilt)))),
			laid(course, (Spot){c, s, 0}), radius * 0.19, 0};
	}
	/* A shell, each turn of which lies over the edge of the next one out, however it leans. */
	const double turns = 4.5, grows = 2.35, turn = turns * TAU * share, scale = radius / 1.05;
	const double far = pow(grows, turn / TAU) * pow(grows, -turns) * scale, c = cos(turn), s = sin(turn);
	return (Station){placed(course, (Spot){c * far * 0.62, s * far * 0.62, (scale - far) * 0.55}, radius * 0.45), laid(course, (Spot){c, s, 0}),
		far * 0.44, (scale - far) * 0.7 * cos(course->tilt)};
}

/* Which stretch of the course a place along it is in: most often the one asked for last. One right where two meet is in
 * the second, since the tube runs a little otherwise in each. */
static int stretch_at(Tube *tube, double place) {
	const double along = place + HAIR, *alongs = tube->alongs;
	if (alongs[tube->known] <= along && along < alongs[tube->known + 1]) return tube->known;
	int low = 0, high = tube->count - 1;
	while (low < high) {
		const int middle = (low + high + 1) / 2;
		if (alongs[middle] <= along) low = middle;
		else high = middle - 1;
	}
	return tube->known = low;
}

/* How far into a stretch a place is, as a share of it. */
static double part_of(const Tube *tube, int i, double along, double *length) {
	*length = tube->alongs[i + 1] - tube->alongs[i];
	if (*length == 0) *length = 1;
	return (along - tube->alongs[i]) / *length;
}

/* A place on it, which way it faces, and how it moves for a step along the tube and round it. */
typedef struct {
	Spot p, n, ahead, round;
	double radius;
} Surface;

static Surface surface_at(Tube *tube, double along, double around) {
	const int i = stretch_at(tube, clamp(along, 0, tube->whole));
	double length, t = part_of(tube, i, along, &length);
	const double thicker = tube->radii[i + 1] - tube->radii[i], c = cos(around), s = sin(around);
	const Spot *cosines = &tube->cosines[i], *sines = &tube->sines[i], *always = &tube->always[i], *at = &tube->at[i];
	const Spot cosine = spot_mix(cosines[0], cosines[1], t), sine = spot_mix(sines[0], sines[1], t);
	const Spot off = spot_sum(cosine, c, sine, s), base = spot_mix(always[0], always[1], t);
	const Spot turned = spot_sum(spot_sum(cosines[1], c, cosines[0], -c), 1, spot_sum(sines[1], s, sines[0], -s), 1);
	const Spot leant = spot_sum(turned, 1, spot_sum(always[1], 1, always[0], -1), 1), step = spot_sum(at[1], 1, at[0], -1);
	Surface on = {.radius = tube->radii[i] + thicker * t, .n = spot_sum(off, 1, base, 1)};
	on.p = spot_sum(spot_mix(at[0], at[1], t), 1, on.n, on.radius);
	on.ahead = spot_sum(spot_sum(step, 1, leant, on.radius), 1 / length, on.n, thicker / length);
	on.round = spot_sum(sine, c * on.radius, cosine, -s * on.radius);
	return on;
}

static double over_at(Tube *tube, double along) {
	const int i = stretch_at(tube, clamp(along, 0, tube->whole));
	double length, t = part_of(tube, i, along, &length);
	return tube->overs[i] + (tube->overs[i + 1] - tube->overs[i]) * t;
}

/* How dark a place is that's so far along a tube and round it, or for a ball so far from facing the viewer each way. */
static double ask(const Lit *lit, Tube *tube, double a, double b) {
	if (tube) {
		const Surface on = surface_at(tube, a, b);
		return dark_at(lit, on.p, on.n, 0);
	}
	const Ball *ball = lit->form->balls;
	const double off = hypot(a, b), out = off > 0 ? sin(off) / off : 1;
	const Spot n = {a * out, b * out, cos(off)};
	return dark_at(lit, (Spot){ball->x + n.x * ball->r, ball->y + n.y * ball->r, ball->z + n.z * ball->r}, n, 0);
}

static double shaded_at(const Lit *lit, const Shading *s, Tube *tube, double a, double b) {
	const double ga = clamp((a - s->low) / s->step_a, 0, s->wide), gb = clamp((b - s->left) / s->step_b, 0, s->tall);
	const int i = (int)fmin(floor(ga), s->wide - 1), j = (int)fmin(floor(gb), s->tall - 1);
	const double ta = ga - i, tb = gb - j;
	double corners[4];
	for (int k = 0; k < 4; k++) {
		const int x = i + k % 2, y = j + k / 2;
		double *known = &s->known[y * (s->wide + 1) + x];
		if (*known < 0) *known = as_float(ask(lit, tube, s->low + x * s->step_a, s->left + y * s->step_b));
		corners[k] = *known;
	}
	return (corners[0] * (1 - ta) + corners[1] * ta) * (1 - tb) + (corners[2] * (1 - ta) + corners[3] * ta) * tb;
}

static void tube_make(Arena *arena, Tube *tube, const Stance *course) {
	const int count = tube->count, all = count + 1;
	Spot **const spots[] = {&tube->at, &tube->ways, &tube->cosines, &tube->sines, &tube->always};
	double **const numbers[] = {&tube->radii, &tube->growths, &tube->alongs, &tube->faces, &tube->overs};
	for (int i = 0; i < 5; i++) {
		*spots[i] = arena_alloc(arena, (size_t)all * sizeof(Spot));
		*numbers[i] = arena_alloc(arena, (size_t)all * sizeof(double));
	}
	Spot *outs = arena_alloc(arena, (size_t)all * sizeof(Spot)), *at = tube->at;
	double *radii = tube->radii, faced = 0;
	for (int i = 0; i < all; i++) {
		const Station one = station_at(course, (double)i / count);
		at[i] = one.at;
		radii[i] = one.radius;
		tube->overs[i] = one.over;
		outs[i] = one.out;
	}
	bool any = false;
	for (int i = 0; i < all; i++) {
		const int before = tube->is_closed && i == 0 ? count - 1 : i ? i - 1 : 0, next = tube->is_closed && i == count ? 1 : i < count ? i + 1 : count;
		const Spot step = spot_sum(at[next], 1, at[before], -1), way = spot_unit(step);
		const double length = spot_long(step), growth = clamp((radii[next] - radii[before]) / (length > 0 ? length : 1e-9), -0.9, 0.9);
		const double out = sqrt(1 - growth * growth);
		const Spot c = spot_unit(spot_sum(outs[i], 1, way, -spot_dot(outs[i], way))), s = spot_cross(way, c);
		tube->growths[i] = growth;
		tube->ways[i] = way;
		tube->cosines[i] = spot_sum(c, out, c, 0);
		tube->sines[i] = spot_sum(s, out, s, 0);
		tube->always[i] = spot_sum(way, -growth, way, 0);
		/* Where it runs straight at the viewer it faces them no way at all: there it's as beside it. */
		tube->faces[i] = hypot(s.z, c.z) > HAIR ? atan2(s.z, c.z) : NAN;
		if (!any && !isnan(tube->faces[i])) faced = tube->faces[i], any = true;
		if (i > 0) tube->alongs[i] = tube->alongs[i - 1] + spot_long(spot_sum(at[i], 1, at[i - 1], -1)) * 2 / (radii[i - 1] + radii[i]);
	}
	/* Never more than half a turn from the place before; half a turn on is as far one way as the other: always the same one. */
	faced = mod(faced + HAIR, TAU) - HAIR;
	for (int i = 0; i < all; i++) {
		if (!isnan(tube->faces[i])) faced += mod(tube->faces[i] - faced + M_PI + HAIR, TAU) - M_PI - HAIR;
		tube->faces[i] = faced;
	}
	tube->whole = tube->alongs[count];
	tube->shading = shading_make(arena, 0, tube->whole, 0, TAU, tube->repeats);
}

/* The balls a form is, and those its shadow is thrown by, spread evenly so each repeat of a tube throws the same. */
static void add_balls(Arena *arena, Form *form) {
	int balls = 0, shades = 0;
	for (Tube *tube = form->tubes; tube < form->tubes + form->tube_count; tube++) {
		balls += tube->count + 1;
		shades += (int)ceil(tube->whole / 0.6 / tube->repeats) * tube->repeats + 1;
	}
	form->balls = arena_alloc(arena, (size_t)balls * sizeof(Ball));
	form->shades = arena_alloc(arena, (size_t)shades * sizeof(Ball));
	for (Tube *tube = form->tubes; tube < form->tubes + form->tube_count; tube++) {
		for (int i = 0; i <= tube->count; i++)
			form->balls[form->ball_count++] = (Ball){tube->at[i].x, tube->at[i].y, tube->at[i].z + tube->overs[i], tube->radii[i]};
		const int own = (int)ceil(tube->whole / 0.6 / tube->repeats) * tube->repeats;
		for (int i = 0; i < own + !tube->is_closed; i++) {
			const double along = tube->whole * i / own;
			const int k = stretch_at(tube, along);
			double length, t = part_of(tube, k, along, &length);
			const Spot at = spot_sum(tube->at[k], 1 - t, tube->at[k + 1], t);
			form->shades[form->shade_count++] = (Ball){at.x, at.y, at.z, tube->radii[k] * (1 - t) + tube->radii[k + 1] * t};
		}
	}
}

/* One ring, or several each through the next, on the line they hang along. */
static void chain_make(Arena *arena, Form *form, const Stance *whole) {
	const int links = form->tube_count;
	const bool is_one = links == 1;
	/* A link's thickness, its length and how far on the next one is, against its half width. */
	const double thick = is_one ? 3.0 / 7 : 0.25, length = is_one ? 1 : 1.16, pitch = 2 * length - 2.5 * thick;
	const double scale = whole->radius / ((links - 1) * pitch / 2 + length + thick), sag = is_one ? 0 : 0.16 + 0.085 * fmin(links - 1, 6);
	double angles[9], lowest = 0;
	Vec middles[9] = {{0, 0}};
	for (int i = 0; i < links; i++) angles[i] = is_one ? 0 : sag * (1 - 2.0 * i / (links - 1));
	for (int i = 1; i < links; i++) {
		const double way = (angles[i] + angles[i - 1]) / 2;
		middles[i] = (Vec){middles[i - 1].x + cos(way) * pitch * scale, middles[i - 1].y + sin(way) * pitch * scale};
		lowest = fmax(lowest, middles[i].y);
	}
	for (int i = 0; i < links; i++) {
		Stance link = *whole;
		link.angle = angles[i];
		link.roll = M_PI * whole->flowed + (is_one ? 0 : i % 2 ? -M_PI / 4 : M_PI / 4);
		const double leant = sin(whole->tilt + link.roll);
		link.lift = is_one ? sqrt(leant * leant + 0.01) : 0.75;
		link.thick = thick, link.length = length, link.scale = scale;
		link.middle = (Vec){middles[i].x - middles[links - 1].x / 2, middles[i].y - lowest / 2};
		form->tubes[i] = (Tube){.count = 96, .repeats = 1, .is_closed = true, .is_mirrored = true};
		tube_make(arena, &form->tubes[i], &link);
	}
}

Form form_make(Plate *plate, const EngravedForm *own) {
	Arena *arena = plate->arena;
	const double radius = own->size * plate->unit / 2, x = plate->w * own->x, y = plate->h * own->y;
	const int style = plate->m->p->variant;
	Stance course = {.kind = own->kind, .x = x, .y = y, .radius = radius, .turn = radians(own->turn), .tilt = radians(own->tilt),
		.flowed = style == ENGRAVING_KNOTS || style == ENGRAVING_RINGS ? plate->flow : 0};
	Form form = {.own = own, .turn = 0.2};
	if (own->kind == ENGRAVED_CLOUD) {
		form.turn = 0;
		cloud_make(plate, &form, (Vec){x, y}, radius);
	} else if (own->kind == ENGRAVED_BALL) {
		form.turn = course.turn;
		form.balls = form.shades = arena_alloc(arena, sizeof(Ball));
		form.balls[0] = (Ball){x, y, radius * 0.95, radius};
		form.ball_count = form.shade_count = 1;
		form.shading = shading_make(arena, -1.7, 1.7, -1.7, 1.7, 1);
	} else {
		form.tube_count = own->kind == ENGRAVED_RING ? (int)own->links : 1;
		form.tubes = arena_alloc(arena, (size_t)form.tube_count * sizeof(Tube));
		if (own->kind == ENGRAVED_RING) {
			chain_make(arena, &form, &course);
		} else {
			const bool is_knot = own->kind == ENGRAVED_KNOT;
			Tube *tube = form.tubes;
			*tube = is_knot ? (Tube){.count = 240, .repeats = 3, .is_closed = true} : (Tube){.count = 260, .repeats = 1};
			tube_make(arena, tube, &course);
			if (!is_knot) {
				const int end = tube->count;
				form.turn = 0.35;
				form.has_mouth = true;
				form.mouth = tube->at[end];
				form.facing = tube->ways[end];
				form.mouth_radius = tube->radii[end] * sqrt(1 - tube->growths[end] * tube->growths[end]);
			}
		}
		add_balls(arena, &form);
	}
	form.reach = reach_of(form.balls, form.ball_count);
	return form;
}

/* --- Outlines --- */

/* Two ways along a flat cut, square to each other. */
static void mouth_across(const Form *form, Spot *a, Spot *b) {
	*a = spot_unit((Spot){form->facing.y, -form->facing.x, 1e-9});
	*b = spot_cross(*a, form->facing);
}

static int steps_round(double radius) { return (int)fmax(ceil(TAU * radius / LINE_STEP), 24); }

static void tube_outline(const Press *press, Tube *tube, int side) {
	Cut *cut = new_cut(press->plate, 0);
	const int steps = tube->count * 2;
	/* Where it closes it goes on a little, over its own beginning. */
	for (int i = 0; i <= steps + tube->is_closed; i++) {
		const double along = tube->whole * (i > steps ? i - steps : i) / steps;
		const int k = stretch_at(tube, along);
		double length, t = part_of(tube, k, along, &length);
		const double c = tube->cosines[k].z * (1 - t) + tube->cosines[k + 1].z * t, s = tube->sines[k].z * (1 - t) + tube->sines[k + 1].z * t;
		const double always = tube->always[k].z * (1 - t) + tube->always[k + 1].z * t, far = hypot(c, s);
		/* Straight at the viewer it has no side: the line goes on past there. */
		if (far < HAIR) continue;
		/* Where it faces neither way: a little off its side where it thickens. */
		Surface on = surface_at(tube, along, atan2(s, c) + side * acos(clamp(-always / far, -1, 1)));
		on.p.z += over_at(tube, along);
		outline_add(press, on.p, on.n, 1);
	}
	print_cut(press, cut);
}

void form_outline(const Press *press, const Form *form) {
	if (form->heap) {
		heap_outline(press, form);
		return;
	}
	if (form->has_mouth || !form->tube_count) {
		const Ball *ball = form->balls;
		Spot a = {1, 0, 0}, b = {0, 1, 0}, middle = {ball->x, ball->y, ball->z};
		const double radius = form->has_mouth ? form->mouth_radius : ball->r;
		if (form->has_mouth) {
			mouth_across(form, &a, &b);
			middle = form->mouth;
			middle.z += 1;
		}
		Cut *cut = new_cut(press->plate, 0);
		const int count = steps_round(radius);
		for (int i = 0; i <= count; i++) {
			const Spot facing = spot_sum(a, cos(TAU * i / count), b, sin(TAU * i / count));
			outline_add(press, spot_sum(middle, 1, facing, radius), facing, 1);
		}
		print_cut(press, cut);
	}
	for (int i = 0; i < form->tube_count; i++)
		for (int side = -1; side <= 1; side += 2) tube_outline(press, &form->tubes[i], side);
}

/* --- Lines round them --- */

/* The circles that level cuts through a ball leave. */
static void ball_cut(const Press *press, const Form *form, const Lit *lit, double angle) {
	const Hatch *hatch = press->hatch;
	const Ball *ball = form->balls;
	const double radius = ball->r, tilt = radians(form->own->tilt);
	/* The axis the lines go round: square to them on the page, its top leant towards the viewer. */
	const Spot axis = {-sin(angle) * cos(tilt), cos(angle) * cos(tilt), sin(tilt)}, side = {cos(angle), sin(angle), 0};
	const Spot front = spot_cross(side, axis);
	const double facing = front.z < -HAIR ? -1 : 1;
	const int half = (int)fmax(ceil(M_PI * radius / 2 / hatch->spacing), 3);
	const double apart = M_PI / 2 / half;
	for (int line = -half + 1; line < half; line++) {
		const double high = sin(line * apart), low = cos(line * apart);
		const int steps = (int)fmax(ceil(TAU * radius * low / LINE_STEP), 12);
		const Cut *cut = new_cut(press->plate, line);
		/* Started at the back, so the line isn't broken where it's seen. */
		for (int i = 0; i <= steps; i++) {
			const double turn = TAU * i / steps, c = -cos(turn), s = sin(turn);
			const Spot out = spot_sum(side, s, front, c * facing), n = spot_sum(axis, high, out, low);
			const Spot along = spot_sum(side, -c, front, s * facing), over = spot_sum(axis, low, out, -high);
			Place place = {ball->x + n.x * radius, ball->y + n.y * radius, 0, ball->z + n.z * radius, turn * radius * low, 1};
			if (n.z >= -0.05) {
				const double length = hypot(along.x, along.y);
				const double between = fabs(along.x * over.y - along.y * over.x) / (length > 0 ? length : 1e-6) * apart * radius;
				const double level = hypot(n.x, n.y), off = level > 1e-6 ? acos(clamp(n.z, -1, 1)) / level : 1;
				if (!is_crowded_out(hatch->spacing, line, between)) {
					const double dark = shaded_at(lit, &form->shading, NULL, n.x * off, n.y * off);
					place.width = width_at(hatch, line, between, dark);
					place.whole = whole_at(hatch, dark);
				}
			}
			cut_add(press->plate, place);
		}
		print_cut(press, cut);
	}
}

/* The inside of an open end: rings that draw together into the dark. */
static void mouth_cut(const Press *press, const Form *form, const Lit *lit) {
	const Hatch *hatch = press->hatch;
	const Spot at = form->mouth, facing = form->facing;
	const double radius = form->mouth_radius;
	const int count = (int)fmax(ceil(radius * 0.9 / hatch->spacing), 3), steps = steps_round(radius);
	Spot a, b;
	mouth_across(form, &a, &b);
	for (int line = 0; line < count; line++) {
		const double deep = (double)line / count, own = radius * (1 - deep * 0.94);
		const Cut *cut = new_cut(press->plate, line);
		for (int i = 0; i <= steps; i++) {
			const double turn = TAU * i / steps;
			const Spot n = spot_sum(a, cos(turn), b, sin(turn));
			const double x = at.x + n.x * own - facing.x * deep * radius * 0.5, y = at.y + n.y * own - facing.y * deep * radius * 0.5;
			/* On the cut, as far as what's in front of it goes. */
			const double z = at.z - ((x - at.x) * facing.x + (y - at.y) * facing.y) / facing.z;
			const double wall = dark_at(lit, (Spot){x, y, z}, (Spot){-n.x, -n.y, -n.z}, 0), dark = clamp(wall * 0.55 + 0.25 + deep * 0.6, 0, 1);
			cut_add(press->plate, (Place){x, y, width_at(hatch, line, radius / count * hypot(n.x, n.y), dark), z, turn * own, whole_at(hatch, dark)});
		}
		print_cut(press, cut);
	}
}

static int shared_by(int a, int b) { return b == 0 ? a : shared_by(b, a % b); }

/* A hatch as it winds round a tube: its lines are where `along * cos + around * sin` passes another `apart`. */
typedef struct {
	const Press *press;
	const Lit *lit;
	Tube *tube;
	double cos, sin, apart, norm;
} Winding;

static void add_wound(const Winding *w, int line, double along, double around, double run) {
	const Hatch *hatch = w->press->hatch;
	Tube *tube = w->tube;
	const Surface on = surface_at(tube, along, around);
	const double facing = on.n.z, ends = tube->is_closed ? TURNED_AWAY : TURNED_AWAY_ON_SHELL;
	/* Where it falls away steeply, a line a hair off its course isn't under what it's on. */
	const double steep = hatch->spacing * 0.3 * sqrt(fmax(1 - facing * facing, 0));
	const double lift = fmin(steep / fmax(facing, 0.02), on.radius * (tube->is_closed ? 0.35 : 0.2));
	Place place = {on.p.x, on.p.y, 0, on.p.z + over_at(tube, along) + lift, run, 1};
	if (facing >= ends) {
		const double tx = on.round.x * w->cos - on.ahead.x * w->sin, ty = on.round.y * w->cos - on.ahead.y * w->sin;
		const double ox = on.ahead.x * w->cos + on.round.x * w->sin, oy = on.ahead.y * w->cos + on.round.y * w->sin;
		const double length = sqrt(tx * tx + ty * ty);
		const double between = fabs(tx * oy - ty * ox) / (length > 0 ? length : 1e-9) * w->apart / w->norm;
		if (!is_crowded_out(hatch->spacing, line, between)) {
			const double dark = shaded_at(w->lit, &tube->shading, tube, along, mod(around, TAU));
			/* Where it's hardly thicker than its lines are apart, they'd be crumbs. */
			const double room = smooth((on.radius / hatch->spacing - 0.5) / 0.6), rounded = (0.3 + 0.7 * smooth((facing - ends) / 0.2)) * room;
			place.width = width_at(hatch, line, between, dark) * rounded;
			place.whole = whole_at(hatch, dark);
		}
	}
	cut_add(w->press->plate, place);
}

/* Where a line has been met, facing the viewer, and the one before that. */
typedef struct {
	double facing;
	int before; /* counted from 1 */
} Meeting;

/* Each line is walked round from every place where it comes to face the viewer. */
static void wind_round(const Winding *w, int names) {
	Tube *tube = w->tube;
	Plate *plate = w->press->plate;
	Arena *arena = arena_new();
	const int count = tube->count;
	const double spacing = w->press->hatch->spacing;
	/* A hair on, so a line right where it closes is met once, however that's rounded. */
	double *levels = arena_alloc(arena, (size_t)(count + 1) * sizeof(double)), lowest = INFINITY, highest = -INFINITY;
	size_t most = 1;
	for (int i = 0; i <= count; i++) {
		levels[i] = (tube->alongs[i] * w->cos + tube->faces[i] * w->sin) / w->apart + HAIR;
		lowest = fmin(lowest, ceil(levels[i]));
		highest = fmax(highest, ceil(levels[i]));
		if (i) most += (size_t)fabs(ceil(levels[i]) - ceil(levels[i - 1]));
	}
	Meeting *meetings = arena_alloc(arena, most * sizeof(Meeting));
	int *lasts = arena_alloc(arena, (size_t)(highest - lowest + 1) * sizeof(int)), met = 0;
	for (int i = 0; i < count; i++) {
		const double from = levels[i], to = levels[i + 1], high = fmax(from, to);
		for (int line = (int)ceil(fmin(from, to)); line < high; line++) {
			const double t = (line - from) / (to - from), facing = tube->faces[i] + (tube->faces[i + 1] - tube->faces[i]) * t;
			int *last = &lasts[line - (int)lowest], other = *last;
			while (other && fabs(meetings[other - 1].facing - facing) >= SEEN) other = meetings[other - 1].before;
			if (other) continue;
			meetings[met++] = (Meeting){facing, *last};
			*last = met;
			const double radius = tube->radii[i] + (tube->radii[i + 1] - tube->radii[i]) * t;
			const int steps = (int)fmax(ceil(SEEN * 2 * radius / LINE_STEP), 8);
			/* What lines are told by comes back after so many, whichever way round it they're met: so nothing changes as it
			 * turns, and it looks as it did where it comes to lie as it did. */
			int name = names > 0 ? (line % names + names) % names : line;
			const bool is_back = tube->is_mirrored && names > 0 && name * 2 > names;
			if (is_back) name = names - name;
			/* Its flicks come out whole round it, so they stay where they are as it turns. */
			const double flick = FLICK_LENGTH * spacing;
			Cut *cut = new_cut(plate, name);
			cut->flicks_round = (int)fmax(js_round(TAU * radius / flick), 1);
			const double away = (is_back ? -flick : flick) * cut->flicks_round / TAU;
			for (int step = 0; step <= steps; step++) {
				const double around = facing + SEEN * (2.0 * step / steps - 1), along = (line * w->apart - around * w->sin) / w->cos;
				if (!tube->is_closed && (along < 0 || along > tube->whole)) continue;
				/* Right where it closes is where it begins, not where it ends. */
				add_wound(w, line, tube->is_closed ? mod(along + HAIR, tube->whole) - HAIR : along, around, around * away);
			}
			if (cut->n > 1) print_cut(w->press, cut);
		}
	}
	arena_free(arena);
}

/* A tube's lines keep to their places on it however it's turned: each is told by how far along it is and how far round from
 * where the thing itself says a turn begins. */
static void tube_cut(const Press *press, Tube *tube, const Lit *lit, double angle) {
	const double whole = tube->whole;
	double thickest = 0;
	for (int i = 0; i <= tube->count; i++) thickest = fmax(thickest, tube->radii[i]);
	/* In thicknesses, so an angle on it is one on the page; both ways are taken to whole numbers of lines, so where it closes a
	 * line meets its own like. */
	Winding w = {press, lit, tube, cos(angle), sin(angle), press->hatch->spacing / thickest, 1};
	const bool is_round = fabs(w.cos) > 0.35;
	const int kept = KEPT * tube->repeats;
	int lines = 0;
	if (tube->is_closed) {
		lines = (int)js_round(whole * fabs(w.cos) / w.apart / kept);
		if (is_round && lines < 1) lines = 1;
		lines *= kept;
		if (is_round) w.apart = whole * fabs(w.cos) / lines;
		else w.cos = copysign(lines * w.apart / whole, w.cos);
	}
	const int across = (int)js_round(TAU * w.sin / w.apart / KEPT_ROUND) * KEPT_ROUND;
	w.sin = across * w.apart / TAU;
	const double norm = w.cos * w.cos + w.sin * w.sin;
	if (norm > 0) w.norm = norm;
	if (is_round) {
		wind_round(&w, shared_by(lines / tube->repeats, across < 0 ? -across : across));
		return;
	}
	for (int line = 0; line < (across < 0 ? -across : across); line++) {
		const Cut *cut = new_cut(press->plate, line);
		double run = 0, along = 0;
		while (along < whole) {
			const double radius = tube->radii[stretch_at(tube, along)];
			add_wound(&w, line, along, (line * w.apart - along * w.cos) / w.sin, run);
			run += LINE_STEP;
			along += fmax(LINE_STEP / radius, whole / 4000);
		}
		add_wound(&w, line, whole, (line * w.apart - whole * w.cos) / w.sin, run);
		print_cut(press, cut);
	}
}

void form_cut(const Press *press, Form *form, const Lit *lit, double angle) {
	if (is_spent(press->plate)) return;
	if (form->heap) {
		heap_cut(press, form, lit, angle);
		return;
	}
	if (!form->tube_count) ball_cut(press, form, lit, angle);
	for (int i = 0; i < form->tube_count && !is_spent(press->plate); i++) tube_cut(press, &form->tubes[i], lit, angle);
	if (form->has_mouth && form->facing.z > 0.02 && !is_spent(press->plate)) mouth_cut(press, form, lit);
}
