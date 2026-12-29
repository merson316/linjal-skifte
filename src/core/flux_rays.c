#include "flux_parts.h"

/* What each part of a Flux is made of, lines of light, as Linjal's flux/partRays.ts and magnet.ts. */

typedef struct {
	const FluxRoom *room;
	const FluxPart *part;
	Vec at;
	double far, aim, opens, bend; /* its size in px, and in radians which way it goes, how far it opens and how its lines turn */
	double power;
	int count;
	Rng rng;
	Rgba mixed[8]; /* from its first colour to its last, in few steps, so lines alike are one shape */
	const Room *window;
	Path spots;
} Part;

/* How bright, wide and worn a line is. */
typedef struct {
	double level, width, wear, fade;
	bool is_soft;
} Light;

/* How many moments of its swing each string is caught at. */
enum { SWINGS = 24 };

static double thrown(Part *d) { return rng_next(&d->rng); }
static double lerp_uneven(const Part *d, double from, double to) { return part_way(from, to, d->part->uneven); }
static void spot(Part *d, double x, double y) { path_add(d->room->m, &d->spots, (Vec){x, y}); }
static void spot_out(Part *d, double angle, double radius) { spot(d, d->at.x + cos(angle) * radius, d->at.y + sin(angle) * radius); }
/* A place `go` along a line through its middle, and `up` to its side. */
static void spot_beside(Part *d, double go, double up) {
	spot(d, d->at.x + go * cos(d->aim) - up * sin(d->aim), d->at.y + go * sin(d->aim) + up * cos(d->aim));
}

/* The line of the places laid down since the last. */
static void shine(Part *d, double share, const Light *as) {
	const double level = as->level * d->part->strength * d->power;
	const Ray ray = {.color = d->mixed[(int)js_round(between(share, 0, 1) * 7)], .level = level, .width = as->width, .wear = as->wear, .fade = as->fade,
		.is_soft = as->is_soft, .window = d->window};
	d->room->shine(d->room->to, &d->spots, &ray);
	d->spots.n = 0;
}

/* Nothing at a loop's two ends, so what comes and goes does it softly. */
static double comes_and_goes(double share) { return between(fmin(share, 1 - share) * 8, 0, 1); }
static double in_turn(double share) { return share - floor(share); }

/* An arc, which ends where it started when it goes the whole way round. */
static void arc(Part *d, double radius, double from, double to, int pieces) {
	Vec spots[222];
	const int count = arc_of(spots, d->at, radius, radius, from, to, pieces);
	for (int i = 0; i < count; i++) spot(d, spots[i].x, spots[i].y);
	if (count == pieces) spot(d, spots[0].x, spots[0].y);
}

static void sweep(Part *d) {
	const FluxPart *p = d->part;
	const double time = d->room->time, inner = p->hollow * d->far;
	const int pieces = 90 + (int)js_round(fabs(p->bend) / 7);
	for (int i = 0; i < d->count; i++) {
		const double share = (i + 0.5) / d->count, sway = sin((time + share * 0.5) * TAU) - sin(share * 0.5 * TAU), angle = d->aim + (share - 0.5) * d->opens;
		const double turn = d->bend * part_way(1, 0.35 + share * 0.9, fmin(p->uneven * 2, 1)), far = d->far * lerp_uneven(d, 1, 0.6 + thrown(d) * 0.6);
		double x = d->at.x + cos(angle) * inner, y = d->at.y + sin(angle) * inner;
		spot(d, x, y);
		for (int k = 1; k <= pieces; k++) {
			const double go = angle + turn * pow((double)k / pieces, 1.2) + sway * 0.03 * k / pieces;
			spot(d, x += cos(go) * far / pieces, y += sin(go) * far / pieces);
		}
		const double level = 0.6 + 0.6 * thrown(d);
		shine(d, share, &(Light){level, 1 + thrown(d) * 0.6, 0.8, 0.25, false});
	}
}

static void rings(Part *d) {
	for (int i = 0; i < d->count; i++) {
		const double share = in_turn((double)i / d->count + d->room->time), half = d->opens / 2 * (1 - thrown(d) * d->part->uneven * 0.5);
		arc(d, part_way(d->part->hollow, 1, share) * d->far, d->aim - half, d->aim + half, 220);
		shine(d, share, &(Light){(0.45 + thrown(d) * 0.55) * comes_and_goes(share), 1.1, 1, 1, false});
	}
}

static void beam(Part *d) {
	const double a = d->aim - d->opens / 2, b = d->aim + d->opens / 2, width = between(d->far / d->count / d->room->thin * 0.72, 0.8, 60);
	for (int i = 0; i < d->count; i++) {
		const double share = in_turn((double)(i + 1) / d->count + d->room->time), strong = lerp_uneven(d, 1, 0.3 + thrown(d));
		arc(d, part_way(d->part->hollow, 1, share) * d->far, a, b, 90);
		shine(d, share, &(Light){0.75 * (1 - share * 0.75) * strong * comes_and_goes(share), width, 0.7, 1, false});
	}
	for (int side = 0; side < 2; side++) {
		for (int k = 0; k <= 20; k++) spot_out(d, side ? b : a, part_way(d->part->hollow, 1, k / 20.0) * d->far);
		shine(d, 0, &(Light){1, 1.4, 0.3, 1, false});
	}
}

/* Level bars from one side to a torn edge. Turned half round, the other side is the torn one. */
static void slab(Part *d) {
	const FluxPart *p = d->part;
	const double h = d->room->m->h, far = p->size * d->room->m->w, way = cos(d->aim) < 0 ? -1 : 1, from = d->at.x - way * far / 2;
	Noise reads = noise_make(d->room->m->arena, d->room->m->p->seed + 9.0, d->room->short_side * 0.06, 0.9);
	noise_drift(&reads, d->room->time, 0.25);
	const Light bar = {.width = h / d->count / d->room->thin * part_way(1, 0.2, p->hollow), .wear = 0.55, .fade = 1};
	for (int i = 0; i < d->count; i++) {
		const double share = (i + 0.5) / d->count, y = d->at.y + (share - 0.5) * h, read = noise_at(&reads, y * 1.4, d->at.x);
		const double spike = thrown(d) < 0.07 ? thrown(d) * 0.8 : 0, end = 1 + (spike - read * 1.1) * p->uneven + (share - 0.5) * (p->bend / 60);
		for (int k = 0; k <= 12; k++) spot(d, from + way * far * fmax(end, 0.02) * (k / 12.0), y);
		Light as = bar;
		as.level = 0.36 + read * 0.45;
		shine(d, share, &as);
	}
}

/* Lines hang from a hem that winds across the picture, so they crowd where it turns back. */
static void curtain(Part *d) {
	const FluxPart *p = d->part;
	const double wide = d->room->m->w * (p->spread / 100), beside = d->room->short_side, turn = d->room->time * TAU;
	Noise drift = noise_make(d->room->m->arena, d->room->m->p->seed + 21.0, 0.35, 0.6);
	noise_drift(&drift, d->room->time, 0.25);
	for (int i = 0; i < d->count; i++) {
		const double share = (double)i / d->count, fold = share * TAU * p->turns, loose = (noise_at(&drift, share * 3, 1) - 0.5) * beside * 0.3 * p->uneven;
		const double x = d->at.x + (share - 0.5 + sin(fold + turn) * 0.09) * wide, y = d->at.y + cos(fold * 0.5 + 1 + turn) * beside * 0.09 + loose;
		const double far = d->far * lerp_uneven(d, 1, 0.35 + thrown(d) * 0.9), lean = sin(fold * 0.5 + 0.7) * d->bend * far * 0.3;
		for (int n = 0; n <= 30; n++) {
			const double k = n / 30.0;
			spot(d, x + lean * k * k, y - far * k);
		}
		shine(d, share, &(Light){0.55 + 0.8 * cos(fold) * cos(fold), 1.2, 0.8, 0, false});
	}
}

static void strings(Part *d) {
	const FluxPart *p = d->part;
	const int count = (int)fmax(js_round((double)d->count / SWINGS), 1);
	const double high = d->far * between(d->opens / M_PI, 0.02, 2);
	for (int i = 0; i < count * SWINGS; i++) {
		const int string = i / SWINGS;
		const double share = count == 1 ? 0.5 : string / (count - 1.0), waves = fmax(js_round(p->turns + string % 3 * p->uneven * 2), 1);
		const double swing = cos(((double)(i % SWINGS) / SWINGS + d->room->time) * TAU) * (1 - p->hollow);
		const double reach = high / count * lerp_uneven(d, 0.62, 0.3 + string * 7 % 5 * 0.2);
		for (int n = 0; n <= 72; n++) {
			const double k = n / 72.0;
			spot_beside(d, (k - 0.5) * d->far, (share - 0.5) * high + sin(k * M_PI * waves) * swing * reach);
		}
		shine(d, share, &(Light){0.4 + thrown(d) * 0.5, 1.1, 0.8, 1, false});
	}
}

/* Two swings at once, drawn over and over as they die away. */
static void knot(Part *d) {
	const FluxPart *p = d->part;
	const int across = (int)fmax(js_round(p->turns), 1), down = across + 1 + (int)(d->room->m->p->seed % 3), loops = (int)fmax(js_round(d->count / 3.0), 3);
	for (int i = 0; i < loops; i++) {
		const double share = (double)i / loops, left = part_way(1, fmax(p->hollow, 0.02), pow(share, 0.8)) * d->far * 0.5;
		const double late = share * ((p->bend + 40) * M_PI / 180) + d->room->time * TAU;
		for (int n = 0; n <= 40 * down; n++) {
			const double k = n / (40.0 * down);
			spot_beside(d, sin(k * TAU * across + late) * left, sin(k * TAU * down + late * 2) * left * lerp_uneven(d, 1, 0.62));
		}
		shine(d, share, &(Light){0.75, 1.05, 1, 1, false});
	}
}

static void signal_of(Part *d) {
	const FluxPart *p = d->part;
	const double high = d->far * between(d->opens / M_PI, 0.02, 2) * 0.5, still = p->hollow * 0.5;
	for (int i = 0; i < d->count; i++) {
		const double share = (double)i / d->count * 2 - 1, late = thrown(d) * p->uneven;
		for (int n = 0; n <= 170; n++) {
			const double k = n / 170.0, live = between((k - still) / (1 - still), 0, 1), beat = 0.3 + 0.7 * fabs(sin(k * M_PI * p->turns * 0.4 + late));
			spot_beside(d, (k - 0.5) * d->far, sin(k * TAU * p->turns + share * 2.2 - d->room->time * TAU) * (pow(sin(M_PI * live), 1.3) * beat * share * high));
		}
		shine(d, fabs(share), &(Light){0.75, 1.1, 1, 1, false});
	}
}

/* A place about a magnet in a wind, at an angle from the side the wind meets: at 1 it's on the edge of its field, which is pressed in
 * there and drawn out behind. */
static void spot_magnet(Part *d, double angle, double share) {
	const double tail = between(d->part->turns / 4, 0, 1), far = d->far * 0.5 * pow(pow((1 + cos(angle)) / 2, tail * 1.24) + 1 / 81.0, -0.5) * share;
	spot(d, d->at.x - cos(angle) * far, d->at.y + sin(angle) * far);
}

/* Its own field, whose lines leave one pole and come back to the other. Past 1 one is cut where it meets the edge. */
static void magnet(Part *d) {
	const FluxPart *p = d->part;
	const double reach = d->far * 0.5, tilt = d->aim + M_PI / 2, least = fmax(d->far * 0.12 * p->hollow, 1) / reach * 0.92, time = d->room->time;
	const int many = (d->count + 1) / 2, fronts = (d->count + 4) / 5;
	for (int i = 0; i < many * 2; i++) {
		const double share = (double)(i / 2 + 1) / many, out = 0.08 + pow(share, 1.7) * 2.6;
		const Light as = {part_way(1, 0.4, share) * (0.8 + 0.35 * cos((share * 2 - time) * TAU)), 1, 0.8, 1, false};
		for (int k = 0; k <= 201; k++) {
			/* Closer together by the poles, where it bends most. */
			const double even = k / 200.0, round = (even - sin(even * TAU) / TAU / 1.6) * M_PI, at = out * sin(round) * sin(round);
			if (k <= 200 && at >= least && at <= 1) {
				spot_magnet(d, tilt + (i % 2 ? -round : round), at);
				continue;
			}
			if (d->spots.n > 1) {
				d->spots.n = line_simplify(d->room->m->arena, d->spots.p, d->spots.n, reach * 0.0012);
				shine(d, share, &as);
			}
			d->spots.n = 0;
		}
	}
	/* And what lies before it, where the wind is held up. */
	for (int i = 0; i < fronts; i++) {
		const double share = (double)i / fronts, off = pow(share, 1.7) * -0.4;
		for (int k = 0; k <= 110; k++) {
			const double along = k / 110.0 * 2 - 1;
			spot_magnet(d, along * 0.86 * M_PI, 1 + off * (1 - along * along));
		}
		const double beat = 0.8 + 0.35 * cos((share * 2 - time) * TAU);
		shine(d, 1 - share, &(Light){pow(1 - share, 1.3) * p->uneven * 1.6 * beat, 1.2, 0.7, 1, true});
	}
}

/* Arches one inside the other, with both feet on the edge of a disk. */
static void loops(Part *d) {
	const FluxPart *p = d->part;
	const double time = d->room->time;
	const int groups = (int)fmax(js_round(p->turns), 1), many = (int)fmax(js_round((double)d->count / groups), 2);
	for (int group = 0; group < groups; group++) {
		const double middle = d->aim + ((group + 0.5) / groups - 0.5 + (thrown(d) - 0.5) * 0.3 * p->uneven) * d->opens;
		const double wide = d->opens / groups * lerp_uneven(d, 0.5, 0.25 + thrown(d) * 0.55), tall = d->far * lerp_uneven(d, 0.6, 0.2 + thrown(d) * 1.1);
		const double lean = d->bend * lerp_uneven(d, 1, thrown(d) * 2 - 1), late = thrown(d) * TAU;
		for (int i = 0; i < many; i++) {
			const double share = (i + thrown(d) * 0.7) / many, size = part_way(p->hollow, 1, share), stray = (thrown(d) - 0.5) * 0.14 * p->uneven;
			const double swell = 1 + 0.07 * sin(time * TAU + late + share);
			for (int n = 0; n <= 100; n++) {
				const double k = n / 100.0, up = sin(k * M_PI), side = -cos(k * M_PI) * (1 + up * 0.55);
				spot_out(d, middle + (side * size + stray) * wide + lean * up * up * size, d->far + tall * size * swell * up);
			}
			const double level = (0.35 + thrown(d) * 0.75) * (0.8 + 0.4 * cos((share - time) * TAU + late));
			shine(d, share, &(Light){level, 1 + thrown(d) * 0.5, 0.8, 1, false});
		}
	}
}

/* A ball of wire on its axis, whose far side shows through it. */
static void globe(Part *d) {
	const FluxPart *p = d->part;
	const double tilt = cos(d->opens / 2), down = sin(d->opens / 2);
	const int meridians = (int)fmax(js_round(d->count * 0.6), 2), parallels = d->count - meridians > 1 ? d->count - meridians : 1;
	for (int i = 0; i < meridians + parallels; i++) {
		const bool goes_up = i < meridians;
		const int pieces = goes_up ? 60 : 90;
		const double share = goes_up ? 1 - fabs(2.0 * i / meridians - 1) : (i - meridians + 1) / (parallels + 1.0), level = lerp_uneven(d, 0.9, 0.3 + thrown(d));
		bool was_near = false;
		for (int n = 0; n <= pieces + 1; n++) {
			const double k = (double)n / pieces, along = goes_up ? ((double)i / meridians + d->room->time) * TAU : k * TAU;
			const double wide = goes_up ? (k - 0.5) * M_PI : (share - 0.5) * M_PI, x = cos(wide) * sin(along), y = sin(wide), z = cos(wide) * cos(along);
			const bool is_near = y * down + z * tilt >= 0;
			/* A new run starts where the last one ended, so a line has no gap at the edge. */
			if (n && (n > pieces || is_near != was_near)) {
				const Vec last = d->spots.p[d->spots.n - 1];
				if (d->spots.n > 1) shine(d, share, &(Light){level * (was_near ? 1 : 0.35 * (1 - p->hollow)), was_near ? 1.2 : 0.9, 0.7, 1, false});
				d->spots.n = 0;
				spot(d, last.x, last.y);
			}
			if (n <= pieces) spot_beside(d, x * d->far, (y * tilt - z * down) * d->far);
			was_near = is_near;
		}
		d->spots.n = 0;
	}
}

/* Each flies out from the middle, longer and quicker the farther out it is. */
static void streaks(Part *d) {
	const FluxPart *p = d->part;
	const int pieces = p->turns == 0 ? 1 : 40;
	const double wound = p->turns * 20 * M_PI / 180 / d->far;
	for (int i = 0; i < d->count; i++) {
		const double angle = d->aim + ((i + thrown(d)) / d->count - 0.5) * d->opens, starts = thrown(d);
		const double share = in_turn(starts + d->room->time * (1 + floor(thrown(d) * 2))), from = part_way(p->hollow, 1, pow(share, 2.2)) * d->far;
		const double length = from * lerp_uneven(d, 0.35, 0.05 + thrown(d) * 0.8) * (0.3 + share);
		for (int k = 0; k <= pieces; k++) {
			const double radius = from + length * k / pieces;
			spot_out(d, angle + radius * wound, radius);
		}
		const double tint = thrown(d), level = (0.4 + thrown(d) * 0.9) * comes_and_goes(share) * (0.3 + share);
		shine(d, tint, &(Light){level, 0.8 + share * 2.6 * thrown(d), 0.4, 1, false});
	}
}

static void spot_orbit(Part *d, double wide, double high, double turn, double share) {
	const double angle = in_turn(share) * TAU, across = cos(angle) * wide, down = sin(angle) * high;
	spot(d, d->at.x + across * cos(turn) - down * sin(turn), d->at.y + across * sin(turn) + down * cos(turn));
}

static void orbit(Part *d) {
	static const double TRAILS[] = {0.16, 0.08, 0.03};
	const double flat = between(d->opens / M_PI, 0.02, 1);
	for (int i = 0, count = (int)fmax(js_round(d->count / 12.0), 1); i < count; i++) {
		const double size = d->far * 0.5 * fmax(1 - i * 0.11 * (1 - d->part->hollow * 0.8), 0.05), starts = thrown(d) + i * 0.2;
		const double turn = d->aim + i * 0.09 * d->part->uneven;
		for (int k = 0; k <= 240; k++) spot_orbit(d, size, size * flat, turn, k / 240.0);
		shine(d, 0, &(Light){0.75, 1.2, 0.9, 1, false});
		/* What goes round on it, with the trail it leaves. */
		for (int n = 0; n < 3; n++) {
			for (int k = 0; k <= 48; k++) spot_orbit(d, size, size * flat, turn, starts + d->room->time - k / 48.0 * TRAILS[n]);
			shine(d, 0.5, &(Light){0.5 + n * 0.25, 1.4 + n * 1.3, 0, 1, false});
		}
	}
}

void flux_part_rays(const FluxRoom *room, const FluxPart *part, int index, const Room *window) {
	static void (*const DRAWN[FLUX_KINDS])(Part *d) = {sweep, rings, beam, slab, curtain, strings, knot, signal_of, magnet, orbit, loops, globe, streaks};
	const Pattern *p = room->m->p;
	const double power = p->flux.power;
	const Rgba first = p->colors[((int)part->color_number - 1) % p->color_count], last = p->colors[((int)part->end_color_number - 1) % p->color_count];
	Part drawn = {.room = room, .part = part, .at = {part->x * room->m->w, part->y * room->m->h}, .far = part->size * room->short_side,
		.aim = part->angle * M_PI / 180, .opens = part->spread * M_PI / 180, .bend = part->bend * M_PI / 180, .power = power,
		.count = (int)fmax(js_round(part->lines * room->density * part_way(0.35, 1, fmin(power, 1))), 1),
		.rng = rng_make(p->seed * 97.0 + index * 1009), .window = window};
	for (int i = 0; i < 8; i++) drawn.mixed[i] = color_mix(first, last, i / 7.0);
	DRAWN[part->kind](&drawn);
}
