#include <string.h>

#include "flux_parts.h"

/* What a seed puts in a Flux, as Linjal's flux/fluxDeals.ts and fluxStyles.ts: every throw in its order there. */

typedef struct {
	Rng rng;
	FluxPart *parts;
	int count;
	double way, x, y, near; /* where its main thing is, and how close it's seen: 1 whole, 2 so near that it runs off every side */
	int inks[3];
} Deal;

#define BETWEEN(from, to) throw_between(&d->rng, from, to)
#define CHANCE(share) throw_chance(&d->rng, share)
#define PICK(...) THROW_OF(&d->rng, __VA_ARGS__)

/* A part in the middle of it all, from one of its lights to another. */
static FluxPart *part_of(Deal *d, enum FluxPartKind kind, double from, double to, double strength) {
	FluxPart *part = &d->parts[d->count++];
	*part = USUAL_FLUX_PART;
	part->kind = kind, part->color_number = from, part->end_color_number = to, part->strength = strength;
	return part;
}
static FluxPart *part_at(Deal *d, enum FluxPartKind kind, double from, double to, double strength) {
	FluxPart *part = part_of(d, kind, from, to, strength);
	part->x = d->x, part->y = d->y;
	return part;
}
static void go_round(FluxPart *part) { part->spread = 360, part->uneven = 0; }

static void deal_eclipse(Deal *d, int a, int b, int c) {
	const double hole = BETWEEN(0.17, 0.34) * d->near, reach = BETWEEN(0.3, 1.1) + hole;
	const bool is_part = CHANCE(0.35);
	const double angle = BETWEEN(-180, 180), spread = is_part ? BETWEEN(120, 280) : 360, moon = hole * BETWEEN(0.2, 0.45);
	FluxPart *rays = part_at(d, FLUX_SWEEP, b, b, 0.85), *edge = part_at(d, FLUX_SWEEP, a, a, 0.6), *rim = part_at(d, FLUX_RINGS, a, b, 1.3);
	for (int i = 0; i < 3; i++) rays[i].angle = angle, rays[i].spread = spread, rays[i].uneven = 1;
	rays->size = reach, rays->hollow = hole / reach;
	const double little = BETWEEN(-50, 50), one = BETWEEN(60, 150), other = BETWEEN(-150, -60);
	rays->bend = PICK(0, 0, little, one, other), rays->lines = PICK(90, 200, 420), rays->end_color_number = PICK(b, c);
	edge->size = hole * 1.6, edge->hollow = 1 / 1.6, edge->lines = 260;
	rim->uneven = is_part, rim->size = hole * (is_part ? 1.25 : 1.1), rim->hollow = is_part ? 0.8 : 0.9, rim->lines = is_part ? 40 : 16;
	if (!CHANCE(0.3)) return;
	FluxPart *other_moon = part_of(d, FLUX_RINGS, c, a, 1);
	go_round(other_moon);
	other_moon->x = d->x + BETWEEN(0.2, 0.36) * (d->x > 0.5 ? -1 : 1), other_moon->y = 1 - d->y;
	other_moon->size = moon, other_moon->hollow = 0.86, other_moon->lines = 12;
}

static void deal_whirlpool(Deal *d) {
	const int arms = (int)PICK(1, 2, 2, 3, 5);
	const double turn = BETWEEN(110, 380), open = BETWEEN(0.4, 0.95);
	for (int i = 0; i < arms; i++) {
		FluxPart *arm = part_at(d, FLUX_SWEEP, d->inks[i % 3], d->inks[(i + 1) % 3], 0.75);
		arm->size = BETWEEN(1.5, 2) * d->near, arm->hollow = BETWEEN(0.01, 0.06), arm->angle = i * (360.0 / arms) + BETWEEN(-20, 20);
		arm->spread = 300.0 / arms * open, arm->bend = d->way * turn, arm->lines = js_round(480.0 / arms), arm->uneven = BETWEEN(0.1, 0.6);
	}
}

static void deal_curtains(Deal *d) {
	const int sheets = (int)PICK(1, 2, 3, 4);
	const double first = BETWEEN(0.45, 0.75), last = BETWEEN(0.8, 1.15);
	for (int i = 0; i < sheets; i++) {
		FluxPart *sheet = part_of(d, FLUX_CURTAIN, d->inks[i % 3], d->inks[(i + 1) % 3], 0.7);
		sheet->x = BETWEEN(0.35, 0.65), sheet->y = part_way(first, last, i / fmax(sheets - 1, 1)), sheet->size = BETWEEN(0.35, 0.95) * d->near;
		sheet->spread = BETWEEN(80, 130), sheet->turns = BETWEEN(1, 6), sheet->lines = js_round(BETWEEN(200, 420)), sheet->bend = BETWEEN(-60, 60);
		sheet->uneven = BETWEEN(0.2, 0.9);
	}
}

static void deal_net(Deal *d) {
	static const float CORNERS[6][2] = {{-0.05f, 0}, {1.05f, 0}, {1.05f, 1}, {-0.05f, 1}, {0.5f, -0.1f}, {0.5f, 1.1f}};
	const int first = pick_by(rng_next(&d->rng), 6), step = (int)PICK(1, 2, 5), count = CHANCE(0.6) ? 3 : 2;
	for (int i = 0; i < count; i++) {
		const float *corner = CORNERS[(first + i * step) % 6];
		FluxPart *part = part_of(d, FLUX_SWEEP, d->inks[i % 3], d->inks[(i + 1) % 3], 0.65);
		part->x = js_round(corner[0] * 100) / 100, part->y = js_round(corner[1] * 100) / 100;
		const double to_x = BETWEEN(0.35, 0.65), to_y = BETWEEN(0.35, 0.65);
		part->angle = atan2((to_y - part->y) * 9, (to_x - part->x) * 16) * 180 / M_PI, part->size = 2.6, part->uneven = 0.25;
		part->spread = BETWEEN(28, 75), part->bend = BETWEEN(-70, 70), part->lines = js_round(BETWEEN(110, 210));
	}
}

/* It springs from any side, straight in or leaning, as one plume or many. */
static void deal_fountain(Deal *d) {
	const double from = PICK(-90, -90, 90, 0, 180);
	const bool is_upright = fabs(from) == 90;
	const double x = (is_upright ? 0.5 : from == 0 ? 0.04 : 0.96) + (is_upright ? BETWEEN(-0.3, 0.3) : 0);
	const double y = (is_upright ? from < 0 ? 0.96 : 0.04 : 0.5) + (is_upright ? BETWEEN(-0.12, 0.12) : BETWEEN(-0.3, 0.3));
	const int plumes = (int)PICK(1, 2, 2, 3);
	const double bend = BETWEEN(50, 190), lean = BETWEEN(10, 34), far = BETWEEN(1.3, 2.2) * d->near;
	const bool is_even = CHANCE(0.6);
	for (int i = 0; i < plumes; i++) {
		const double side = plumes == 1 ? PICK(-1, 1) : (i + 1) % 3 ? i * 2 - 1 : 0;
		FluxPart *plume = part_of(d, FLUX_SWEEP, d->inks[(i + 1) % 3], d->inks[i % 3], 0.85);
		plume->x = x, plume->y = y, plume->size = side == 0 ? far * 0.5 : far * (is_even ? 1 : BETWEEN(0.5, 1)), plume->angle = from + side * lean;
		plume->spread = plumes == 1 ? BETWEEN(40, 90) : BETWEEN(16, 50), plume->bend = side * bend * (is_even ? 1 : BETWEEN(0.4, 1.3));
		plume->lines = plumes == 1 ? 360 : 200, plume->uneven = BETWEEN(0.3, 1);
	}
}

static void deal_strings(Deal *d, int a, int b, int c) {
	const double many = PICK(1, 3, 5, 8, 11, 16), leant = BETWEEN(-40, 40), lean = PICK(0, 0, 90, leant);
	FluxPart *one = part_of(d, FLUX_STRINGS, b, a, 0.8);
	one->size = 2.2, one->angle = lean, one->spread = many == 1 ? 60 : BETWEEN(70, 130), one->turns = BETWEEN(1, many > 6 ? 7 : 4);
	one->lines = many * 24, one->uneven = BETWEEN(0, 1);
	if (!CHANCE(0.55)) return;
	FluxPart *other = part_of(d, FLUX_STRINGS, c, c, 0.6);
	other->size = 2, other->angle = lean + BETWEEN(60, 120), other->spread = BETWEEN(8, 60), other->turns = BETWEEN(1, 4);
	other->lines = PICK(24, 72, 120), other->uneven = 0.6;
}

static void deal_knot(Deal *d, int a, int b, int c) {
	for (int i = 0; i < 2; i++) {
		if (i && !CHANCE(0.55)) return;
		FluxPart *knot = i ? part_at(d, FLUX_KNOT, c, c, 0.45) : part_at(d, FLUX_KNOT, b, a, 0.7);
		knot->size = i ? BETWEEN(1.5, 2.2) : BETWEEN(0.9, 1.4) * d->near, knot->angle = BETWEEN(-90, 90), knot->turns = PICK(1, 1, 2, 3, 4);
		knot->bend = BETWEEN(10, 170), knot->hollow = BETWEEN(0, 0.6), knot->uneven = BETWEEN(0, 1), knot->lines = i ? 60 : 130;
	}
}

static void deal_meeting(Deal *d) {
	const int centers = (int)PICK(2, 2, 3);
	const double turned = BETWEEN(0, M_PI), apart = BETWEEN(0.1, 0.36), reach = BETWEEN(1, 1.8);
	for (int i = 0; i < centers; i++) {
		const double angle = turned + (double)i / centers * M_PI * 2, x = 0.5 + cos(angle) * apart, y = 0.5 + sin(angle) * apart * 1.3;
		FluxPart *rings = part_of(d, FLUX_RINGS, d->inks[(i + 1) % 3], d->inks[(i + 1) % 3], 1);
		go_round(rings);
		rings->x = x, rings->y = y, rings->size = reach, rings->hollow = 0.02, rings->lines = PICK(26, 48, 90, 150);
		if (!CHANCE(0.7)) continue;
		FluxPart *rays = part_of(d, FLUX_SWEEP, d->inks[0], d->inks[0], 0.7);
		rays->x = x, rays->y = y, rays->size = BETWEEN(0.15, 0.5), rays->spread = 360, rays->uneven = 1, rays->lines = 130;
	}
}

static void deal_lantern(Deal *d, int a, int b, int c) {
	const int beams = (int)PICK(1, 2, 2, 3);
	const double starts = BETWEEN(0, 360);
	for (int i = 0; i < beams; i++) {
		FluxPart *beam = part_at(d, FLUX_BEAM, i == 0 ? a : i == 1 ? c : b, i == 0 ? b : i == 1 ? c : a, 0.8);
		beam->size = 2.4, beam->angle = starts + i * 360.0 / beams, beam->spread = BETWEEN(8, 40), beam->lines = js_round(BETWEEN(60, 170));
		beam->uneven = BETWEEN(0.2, 0.9);
	}
	FluxPart *rays = part_at(d, FLUX_SWEEP, a, b, 0.6);
	rays->size = BETWEEN(0.2, 0.55), rays->spread = 360, rays->uneven = 1, rays->lines = 150;
}

static void deal_broken(Deal *d) {
	double cuts[5] = {0, 0, 0, 0, 1};
	cuts[1] = BETWEEN(0.15, 0.35), cuts[2] = BETWEEN(0.42, 0.6), cuts[3] = BETWEEN(0.68, 0.88);
	for (int i = 0; i < 4; i++) {
		const double from = cuts[i], to = cuts[i + 1];
		FluxPart *part = part_of(d, FLUX_SLAB, d->inks[i % 3], d->inks[(i + 1) % 3], 0.8);
		if (CHANCE(0.3)) {
			part->x = (from + to) / 2, part->size = (to - from) * 0.9, part->angle = d->way == 1 ? 0 : 180, part->lines = PICK(50, 90, 160);
			part->uneven = BETWEEN(0.4, 1), part->hollow = BETWEEN(0.2, 0.7);
			continue;
		}
		part->kind = (int)PICK(FLUX_RINGS, FLUX_SWEEP, FLUX_SWEEP, FLUX_KNOT, FLUX_MAGNET);
		part->x = d->x + BETWEEN(-0.1, 0.1), part->y = d->y + BETWEEN(-0.25, 0.25), part->spread = 360, part->size = BETWEEN(0.9, 1.6) * d->near;
		part->bend = BETWEEN(-160, 160), part->hollow = 0.04, part->lines = 260, part->seen_from = from, part->seen_to = to;
	}
}

static void deal_magnets(Deal *d) {
	static const uint8_t LINES[] = {180, 90, 60};
	const int count = (int)PICK(1, 2, 2, 3);
	for (int i = 0; i < count; i++) {
		FluxPart *part = part_of(d, FLUX_MAGNET, d->inks[i], d->inks[(i + 1) % 3], 0.8);
		/* All three places are thrown each time, and one of them taken. */
		double x[3], y[3], size[3];
		x[0] = BETWEEN(0.25, 0.6), x[1] = BETWEEN(0.7, 0.9), x[2] = BETWEEN(0.1, 0.5);
		y[0] = BETWEEN(0.3, 0.7), y[1] = BETWEEN(0.15, 0.85), y[2] = BETWEEN(0.8, 1);
		part->x = x[i], part->y = y[i], part->angle = BETWEEN(-180, 180);
		size[0] = BETWEEN(0.45, 0.9) * d->near, size[1] = BETWEEN(0.18, 0.4), size[2] = 0.3;
		part->size = size[i], part->turns = BETWEEN(0, 3.4), part->lines = LINES[i], part->uneven = BETWEEN(0.2, 0.8), part->hollow = 0.2;
	}
}

static void deal_halo(Deal *d, int a, int b, int c) {
	FluxPart *rings = part_at(d, FLUX_RINGS, b, a, 0.9);
	go_round(rings);
	rings->size = BETWEEN(0.24, 0.5) * d->near, rings->hollow = BETWEEN(0.55, 0.9), rings->lines = 34;
	FluxPart *orbit = part_at(d, FLUX_ORBIT, a, a, 0.7);
	orbit->size = BETWEEN(1, 1.9), orbit->angle = BETWEEN(-90, 90), orbit->spread = BETWEEN(15, 110), orbit->lines = PICK(12, 36, 72);
	orbit->uneven = BETWEEN(0, 1);
	FluxPart *wave = part_at(d, FLUX_SIGNAL, c, b, 0.6);
	const double leant = BETWEEN(-45, 45);
	wave->size = 2.1, wave->angle = PICK(0, 0, 90, leant), wave->spread = BETWEEN(12, 50), wave->turns = BETWEEN(3, 14), wave->lines = 40, wave->uneven = 0.6;
}

/* A small sun whole in the picture, or a large one whose edge alone is seen. */
static void deal_flare(Deal *d, int a, int b, int c) {
	const bool is_whole = CHANCE(0.3);
	const double from = PICK(-90, -90, 90, 0, 180), far = is_whole ? BETWEEN(0.2, 0.3) : BETWEEN(0.6, 1.5), turned = from * M_PI / 180;
	const double off = far - BETWEEN(0.12, 0.3);
	if (!is_whole) {
		d->x = 0.5 - cos(turned) * (0.4 + off * 9 / 16) + BETWEEN(-0.15, 0.15);
		d->y = 0.5 - sin(turned) * (0.45 + off);
	}
	const double wide = is_whole ? 360 : BETWEEN(50, 90) / fmax(far, 0.8);
	FluxPart *loops = part_at(d, FLUX_LOOPS, a, b, 0.95);
	loops->size = far, loops->angle = from + BETWEEN(-8, 8), loops->spread = wide, loops->turns = is_whole ? PICK(5, 7, 9) : PICK(1, 2, 3, 4);
	loops->bend = BETWEEN(-14, 14), loops->hollow = BETWEEN(0.05, 0.4), loops->lines = PICK(140, 220, 320), loops->uneven = BETWEEN(0.4, 1);
	FluxPart *rays = part_at(d, FLUX_SWEEP, b, c, 0.45);
	rays->size = far + BETWEEN(0.15, 0.6) * d->near, rays->hollow = far / (far + 0.5), rays->angle = from, rays->spread = is_whole ? 360 : wide * 2.4;
	rays->bend = BETWEEN(-30, 30), rays->lines = 260, rays->uneven = 1;
	FluxPart *rings = part_at(d, FLUX_RINGS, b, a, 1.1);
	go_round(rings);
	rings->size = far, rings->hollow = 1 - BETWEEN(0.05, 0.14) / fmax(far, 0.4), rings->lines = 22;
}

static void deal_globe(Deal *d, int a, int b, int c) {
	const double size = BETWEEN(0.26, 0.46) * d->near, tilt = BETWEEN(-50, 50);
	FluxPart *globe = part_at(d, FLUX_GLOBE, a, b, 1.7);
	globe->size = size, globe->angle = tilt, globe->spread = BETWEEN(10, 100), globe->lines = PICK(28, 48, 80, 130), globe->hollow = BETWEEN(0, 1);
	globe->uneven = BETWEEN(0, 1);
	/* The light round its edge, on the side its sun is. */
	FluxPart *edge = part_at(d, FLUX_RINGS, b, c, 1.1);
	edge->size = size * BETWEEN(1.08, 1.35), edge->hollow = 0.76, edge->angle = BETWEEN(-180, 180), edge->spread = BETWEEN(150, 360);
	edge->lines = 40, edge->uneven = 1;
	const int orbits = (int)PICK(0, 1, 1, 2);
	for (int i = 0; i < orbits; i++) {
		FluxPart *orbit = part_at(d, FLUX_ORBIT, c, a, 0.8);
		orbit->size = size * BETWEEN(3.2, 4.4) * (1 + i * 0.5), orbit->angle = tilt + i * BETWEEN(30, 80), orbit->spread = BETWEEN(12, 50);
		orbit->lines = PICK(48, 72, 12), orbit->hollow = BETWEEN(0.2, 0.9), orbit->uneven = 0.2;
	}
	if (!CHANCE(0.5)) return;
	FluxPart *streaks = part_at(d, FLUX_STREAKS, b, c, 0.9);
	streaks->size = 1.6, streaks->spread = 360, streaks->lines = 260, streaks->hollow = 0.3;
}

static void deal_warp(Deal *d, int a, int b, int c) {
	const double wound = CHANCE(0.45) ? BETWEEN(1, 6) : 0;
	FluxPart *streaks = part_at(d, FLUX_STREAKS, a, b, 2);
	streaks->size = BETWEEN(1.1, 1.7), streaks->spread = 360, streaks->turns = wound, streaks->hollow = BETWEEN(0.02, 0.2);
	streaks->uneven = BETWEEN(0.2, 1), streaks->lines = PICK(420, 800, 1200);
	FluxPart *other = part_at(d, CHANCE(0.5) ? FLUX_RINGS : FLUX_SWEEP, c, b, 0.5);
	go_round(other);
	other->size = BETWEEN(0.25, 1.4), other->hollow = BETWEEN(0.05, 0.4), other->bend = d->way * BETWEEN(0, 160), other->lines = PICK(14, 40, 90);
}

/* What may come beside a picture's main thing, so that two of a style are seldom alike. */
static void deal_extra(Deal *d, int a, int b, int c) {
	const double to = PICK(a, b, c), strength = BETWEEN(0.35, 0.6);
	const bool is_torn = CHANCE(0.25), is_right = d->way == 1;
	const double side = is_right ? BETWEEN(0.6, 0.85) : BETWEEN(0.15, 0.4);
	FluxPart *part = part_of(d, FLUX_SLAB, c, to, strength);
	if (is_torn) {
		part->x = (side + is_right) / 2, part->size = is_right ? 1 - side : side, part->angle = is_right ? 180 : 0, part->bend = BETWEEN(-50, 50);
		part->lines = PICK(40, 80, 150), part->uneven = BETWEEN(0.3, 1), part->hollow = BETWEEN(0.2, 0.8);
		return;
	}
	part->kind = (int)PICK(FLUX_RINGS, FLUX_BEAM, FLUX_ORBIT, FLUX_SIGNAL, FLUX_SWEEP);
	part->uneven = 0.8;
	switch (part->kind) {
	case FLUX_RINGS:
		part->x = d->x, part->y = d->y, part->size = BETWEEN(0.9, 1.7), part->hollow = BETWEEN(0.3, 0.8), part->angle = BETWEEN(-180, 180);
		part->spread = BETWEEN(40, 200), part->lines = js_round(BETWEEN(12, 60));
		break;
	case FLUX_BEAM:
		part->x = BETWEEN(0, 1), part->y = PICK(-0.05, 1.05), part->size = BETWEEN(1.2, 2.2), part->spread = BETWEEN(6, 26), part->lines = 90;
		part->uneven = 0.6, part->angle = BETWEEN(60, 120), part->angle *= PICK(1, -1);
		break;
	case FLUX_ORBIT:
		part->x = d->x, part->y = d->y, part->size = BETWEEN(1, 2), part->angle = BETWEEN(-90, 90), part->spread = BETWEEN(10, 90);
		part->lines = PICK(12, 24, 48);
		break;
	case FLUX_SIGNAL:
		part->y = BETWEEN(0.15, 0.85), part->size = 2.4, part->spread = BETWEEN(6, 26), part->turns = BETWEEN(6, 22), part->lines = 24, part->uneven = 0.7;
		break;
	default:
		part->x = is_right ? 1.1 : -0.1, part->y = BETWEEN(0, 1), part->size = 2.6, part->angle = is_right ? 180 : 0, part->spread = BETWEEN(30, 90);
		part->bend = BETWEEN(-60, 60), part->lines = 110, part->uneven = 0.4;
	}
}

static double to_places(double value, double by) { return js_round(value * by) / by + 0.0; }

/* A part in numbers as somebody would type them. */
static void in_full(FluxPart *part, int number) {
	part->id[0] = 'f', part->id[1] = (char)('0' + number / 10), part->id[2] = (char)('0' + number % 10);
	if (number < 10) memmove(&part->id[1], &part->id[2], 2);
	part->size = to_places(between(part->size, 0.02, 4), 100), part->spread = to_places(between(part->spread, 1, 360), 1);
	part->angle = to_places(fmod(fmod(part->angle + 180, 360) + 360, 360) - 180, 1);
	part->hollow = to_places(between(part->hollow, 0, 1), 100), part->x = to_places(part->x, 1000), part->y = to_places(part->y, 1000);
	part->bend = to_places(part->bend, 1), part->turns = to_places(part->turns, 100), part->strength = to_places(part->strength, 100);
	part->uneven = to_places(part->uneven, 100), part->seen_from = to_places(part->seen_from, 1000), part->seen_to = to_places(part->seen_to, 1000);
}

int flux_deal(uint32_t seed, int variant, FluxPart parts[MOST_FLUX_PARTS]) {
	/* Where it can be: the later ones when it's seen from so near that it's never all in the picture. */
	static const uint8_t PLACES[12][2] = {{50, 50}, {50, 50}, {32, 45}, {68, 55}, {24, 68}, {78, 30}, {50, 95}, {5, 40}, {96, 60}, {50, 50}, {20, 90}, {85, 5}};
	static const uint8_t INKS[5][3] = {{2, 3, 4}, {2, 3, 4}, {2, 4, 3}, {3, 2, 4}, {4, 3, 2}};
	/* A seed goes by the styles in the order they were made in, where the first here is the 13th. */
	const int style = variant == FLUX_FLARE ? 12 : variant <= FLUX_HALO ? variant - 1 : variant;
	FluxPart extras[2];
	Deal deal = {.rng = rng_make((double)(int32_t)((seed + 1) * 1597334677u) + style * 7919), .parts = extras}, *d = &deal;
	d->near = PICK(0.7, 1, 1, 1.2, 1.8);
	const uint8_t *place = PLACES[pick_by(rng_next(&d->rng), 6) + (d->near > 1.5 ? 6 : 0)];
	d->way = CHANCE(0.5) ? 1 : -1;
	d->x = place[0] / 100.0 + BETWEEN(-0.07, 0.07), d->y = place[1] / 100.0 + BETWEEN(-0.07, 0.07);
	const uint8_t *inks = INKS[pick_by(rng_next(&d->rng), 5)];
	const int a = d->inks[0] = inks[0], b = d->inks[1] = inks[1], c = d->inks[2] = inks[2], beside = (int)PICK(0, 0, 1, 1, 2);
	while (d->count < beside) deal_extra(d, a, b, c);
	d->parts = parts, d->count = 0;
	switch (variant) {
	case FLUX_ECLIPSE: deal_eclipse(d, a, b, c); break;
	case FLUX_WHIRLPOOL: deal_whirlpool(d); break;
	case FLUX_CURTAINS: deal_curtains(d); break;
	case FLUX_NET: deal_net(d); break;
	case FLUX_FOUNTAIN: deal_fountain(d); break;
	case FLUX_STRUNG: deal_strings(d, a, b, c); break;
	case FLUX_KNOTTED: deal_knot(d, a, b, c); break;
	case FLUX_MEETING: deal_meeting(d); break;
	case FLUX_LANTERN: deal_lantern(d, a, b, c); break;
	case FLUX_BROKEN: deal_broken(d); break;
	case FLUX_MAGNETS: deal_magnets(d); break;
	case FLUX_HALO: deal_halo(d, a, b, c); break;
	case FLUX_WORLD: deal_globe(d, a, b, c); break;
	case FLUX_WARP: deal_warp(d, a, b, c); break;
	default: deal_flare(d, a, b, c);
	}
	for (int i = 0; i < beside; i++) parts[d->count++] = extras[i];
	for (int i = 0; i < d->count; i++) in_full(&parts[i], i + 1);
	return d->count;
}
