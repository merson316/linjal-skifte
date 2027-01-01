#include <math.h>
#include <stdio.h>

#include "midcentury_parts.h"
#include "num.h"

/* What the seed composes for each style of Mid-century (Linjal's midCentury/midCenturyLayout.ts). Places are in lengths of the
 * picture's shorter side, from its middle. */

#define FOOT_ROOM 0.09 /* how far past the picture's edge arches stand, so their feet stay out of sight as they sway */
#define LEAST_PROPORTION 0.12

typedef struct {
	const Pattern *of;
	MidLaid *out;
	double wide, tall; /* from the picture's middle to its side and to its foot */
	double seed, side; /* which way it leans: -1 or 1 */
	int most;
	MidPiece spare;
} Room;

/* Between two numbers, thrown for one piece: the same whatever else is thrown. */
static double between(const Room *r, int piece, int roll, double from, double to) {
	Rng rng = rng_make(r->seed * 7919 + piece * 131 + 17);
	while (roll--) rng_next(&rng);
	return from + (to - from) * rng_next(&rng);
}
static double fine(double value) { return js_round(value * 1000) / 1000 + 0.0; }
static double finely(const Room *r, int piece, int roll, double from, double to) { return fine(between(r, piece, roll, from, to)); }
static bool under(const Room *r, int piece, int roll, double share) { return between(r, piece, roll, 0, 1) < share; }

static MidPiece *lay(Room *r, enum PieceShape shape, Vec at, double size) {
	MidPiece *one = r->out->piece_count < MOST_MID_PIECES ? &r->out->pieces[r->out->piece_count++] : &r->spare;
	*one = USUAL_MID_PIECE;
	one->shape = shape, one->x = at.x, one->y = at.y, one->size = size;
	return one;
}

static void cut(Room *r, double x, double y, double turn) {
	MidCut *one = &r->out->cuts[r->out->cut_count++];
	*one = USUAL_MID_CUT;
	one->x = x, one->y = y, one->turn = turn;
}

/* Evenly along the picture's longer side, a little aside each. */
static Vec along_at(const Room *r, int i, double aside) {
	const double along = r->most == 1 ? 0 : (i + 0.5) / r->most * 2 - 1, off = between(r, i, 13, -aside, aside), step = between(r, i, 14, -0.1, 0.1);
	return r->wide >= r->tall ? (Vec){along * r->wide + step, off} : (Vec){off, along * r->tall + step};
}

bool mid_century_has_row(const Pattern *p) { return under(&(Room){.seed = p->seed}, 0, 6, 0.35); }

/* One arch far larger than the picture, whose foot smaller ones stand across; or now and then a row of them, all of a size. */
static void arches(Room *r) {
	const double wide = r->wide, tall = r->tall, side = r->side;
	if (mid_century_has_row(r->of)) {
		for (int i = 0; i < r->most; i++) {
			const double size = between(r, i, 0, 0.62, 1.06) * fmin(tall * 2, 1.2);
			MidPiece *one = lay(r, PIECE_ARCH, (Vec){((i + 0.5) / r->most * 2 - 1) * wide * 0.92 + between(r, i, 2, -0.08, 0.08), tall + FOOT_ROOM - size / 2}, size);
			one->proportion = fine(fmin(between(r, i, 1, 1.25, 1.75) * wide * 2 / r->most / size, 1.5));
			one->band_count = 1 + floor(between(r, i, 3, 0, 2.9));
		}
		cut(r, side * wide * between(r, 0, 5, 0.1, 0.5), 0, 0);
		return;
	}
	const double high = between(r, 0, 0, 1.12, 1.5) * fmin(tall * 2, 1.35), broad = fmin(between(r, 0, 1, 1.15, 1.6), wide * 2.6 / high);
	const double x = side * wide * between(r, 0, 2, 0.04, 0.42), foot = tall + FOOT_ROOM;
	/* Bands of colour that lie across the picture beside the cut, the farthest first. */
	const int beside = 1 + (int)between(r, 0, 4, 0, 2.7);
	const double turn = between(r, 20, 1, 4, 16) * (under(r, 20, 2, 0.5) ? -1 : 1);
	for (int k = 0; k < beside; k++) {
		MidPiece *one = lay(r, PIECE_HILL, (Vec){-side * wide * 0.8, -tall * 0.55 + (k + between(r, 20 + k, 3, -0.18, 0.18)) * 0.24}, between(r, 20 + k, 4, 0.06, 0.14));
		one->proportion = 5;
		one->bend = finely(r, 20 + k, 5, -0.6, 0.6);
		one->turn = fine(turn + between(r, 20 + k, 6, -3, 3));
		one->crossing = PIECE_HIDES;
		one->band_count = 1;
		one->part_number = side > 0 ? 1 : 2;
	}
	for (int i = r->most - 1; i > 0; i--) {
		const double way = (i % 2 ? -side : side) * (1 + (i - 1) / 2 * 0.9), size = between(r, i, 0, 0.5, 0.84) * fmin(tall * 2, 1.3);
		MidPiece *one = lay(r, PIECE_ARCH, (Vec){x + way * high * broad * between(r, i, 2, 0.3, 0.46), foot - size / 2}, size);
		one->proportion = finely(r, i, 1, 1, 1.45);
		one->band_count = under(r, i, 3, 0.62) ? 1 : 2;
	}
	MidPiece *one = lay(r, PIECE_ARCH, (Vec){x, foot - high / 2}, high);
	one->proportion = fine(broad);
	one->band_count = 2 + floor(between(r, 0, 3, 0, 1.7));
	cut(r, x - side * high * broad * between(r, 0, 5, 0.27, 0.4), 0, 0);
}

/* Hills one before the other, and a low sun behind them. */
static void hills(Room *r) {
	const int count = r->most > 2 ? r->most - 1 : 1;
	MidPiece *sun = lay(r, PIECE_DISC, (Vec){-r->side * r->wide * between(r, 0, 0, 0.2, 0.62), -r->tall * between(r, 0, 1, 0.22, 0.56)}, between(r, 0, 2, 0.3, 0.52));
	sun->crossing = PIECE_HIDES;
	sun->band_count = under(r, 0, 3, 0.3) ? 2 : 1;
	for (int i = 1; i <= count && r->most > 1; i++) {
		const double way = i % 2 ? r->side : -r->side;
		MidPiece *one = lay(r, PIECE_HILL, (Vec){way * r->wide * between(r, i, 0, 0.15, 0.85), r->tall * (-0.16 + 1.02 * (i - 1) / count + between(r, i, 1, -0.07, 0.07))},
			between(r, i, 2, 0.24, 0.44));
		one->proportion = finely(r, i, 3, 1.4, 2.6);
		one->bend = fine(between(r, i, 4, -0.2, 0.7) * way);
		one->crossing = PIECE_HIDES;
		one->band_count = under(r, i, 5, 0.16) ? 2 : 1;
	}
}

static void circles(Room *r) {
	static const uint8_t SHAPES[] = {PIECE_DISC, PIECE_DISC, PIECE_DISC, PIECE_HALF, PIECE_HALF, PIECE_QUARTER};
	for (int i = 0; i < r->most; i++) {
		MidPiece *one = lay(r, i ? SHAPES[(int)between(r, i, 0, 0, 6)] : PIECE_DISC, along_at(r, i, 0.26), between(r, i, 1, 0.62, 1.08) * fmin(1, 4.0 / r->most + 0.35));
		one->turn = floor(between(r, i, 2, 0, 4)) * 90;
		one->band_count = under(r, i, 3, 0.72) ? 1 : 2 + floor(between(r, i, 4, 0, 2));
	}
	cut(r, r->side * r->wide * between(r, 0, 5, 0.1, 0.5), 0, 0);
}

static void leaves(Room *r) {
	const double lean = between(r, 0, 6, -24, 24);
	for (int i = 0; i < r->most; i++) {
		MidPiece *one = lay(r, PIECE_LEAF, along_at(r, i, 0.12), between(r, i, 0, 0.94, 1.36));
		one->proportion = fine(between(r, i, 1, 0.34, 0.46) * fmin(1.25, fmax(r->wide, r->tall) * 2.6 / r->most + 0.25));
		one->turn = fine((r->tall > r->wide * 1.2 ? 90 : 0) + lean + between(r, i, 2, -26, 26));
		one->bend = finely(r, i, 3, -0.22, 0.22);
		one->band_count = under(r, i, 4, 0.74) ? 1 : 2;
	}
	cut(r, 0, between(r, 0, 7, -0.16, 0.24), 90);
}

static void pebbles(Room *r) {
	for (int i = 0; i < r->most; i++) {
		Vec at = along_at(r, i, 0.08);
		*(r->wide >= r->tall ? &at.y : &at.x) += i % 2 ? 0.22 : -0.22;
		MidPiece *one = lay(r, PIECE_PEBBLE, at, between(r, i, 0, 0.56, 0.8) * fmin(1.1, 3.0 / r->most + 0.4));
		one->proportion = finely(r, i, 1, 1.05, 1.7);
		one->turn = finely(r, i, 2, -40, 40);
		one->bend = finely(r, i, 3, 0.45, 0.95);
		one->band_count = under(r, i, 4, 0.8) ? 1 : 2;
	}
	if (under(r, 0, 5, 0.6)) cut(r, r->side * r->wide * between(r, 0, 6, 0.05, 0.5), 0, 0);
}

static void ribbons(Room *r) {
	const double lean = between(r, 0, 0, -34, 34);
	for (int i = 0; i < r->most; i++) {
		MidPiece *one = lay(r, PIECE_RIBBON, (Vec){0, ((i + 0.5) / r->most - 0.5) * 2 * r->tall * 0.8 + between(r, i, 1, -0.07, 0.07)},
			between(r, i, 2, 0.16, 0.34) * fmin(1, 3.0 / r->most + 0.25));
		one->proportion = finely(r, i, 3, 5.5, 10);
		one->bend = finely(r, i, 4, 0.25, 0.62);
		one->turn = fine(lean + (i % 3 == 1 ? r->side * between(r, i, 5, 34, 74) : between(r, i, 5, -9, 9)));
		one->band_count = under(r, i, 6, 0.6) ? 1 : 2 + floor(between(r, i, 7, 0, 2));
	}
}

/* Halves and discs stacked on one another, one stack or a few side by side, each from the foot to the top. */
static void totem(Room *r) {
	const double stacks = fmax(1, js_round(r->wide * 2 / fmax(1.1, r->tall * 1.1)));
	for (int i = 0; i < r->most; i++) {
		const double stack = fmod(i, stacks), tall = r->tall * 2 / fmax(ceil((r->most - stack) / stacks), 1), roll = between(r, i, 0, 0, 1);
		const enum PieceShape shape = roll < 0.52 ? PIECE_HALF : roll < 0.84 ? PIECE_DISC : PIECE_LEAF;
		MidPiece *one = lay(r, shape, (Vec){((stack + 0.5) / stacks - 0.5) * r->wide * 2 + between(r, (int)stack, 2, -0.06, 0.06), r->tall - tall * (floor(i / stacks) + 0.5)},
			shape == PIECE_DISC ? tall : tall * 2);
		if (shape == PIECE_LEAF) one->proportion = 0.5;
		one->turn = shape == PIECE_LEAF ? 90 : under(r, i, 1, 0.5) ? 180 : 0;
		one->bend = 0;
		one->band_count = 1 + floor(between(r, i, 3, 0, 2.6));
	}
	for (int k = 1; k < fmin(stacks, 5); k++) cut(r, (k / stacks - 0.5) * r->wide * 2, 0, 0);
}

/* Boomerangs, stars and discs that hang in the air. */
static void atomic(Room *r) {
	static const struct {
		uint8_t shape;
		double x, y, least, largest;
	} HUNG[6] = {{PIECE_BOOMERANG, -0.42, 0.12, 0.62, 0.92}, {PIECE_DISC, 0.4, -0.24, 0.42, 0.62}, {PIECE_STAR, 0.12, -0.52, 0.3, 0.5},
		{PIECE_BOOMERANG, 0.56, 0.46, 0.62, 0.92}, {PIECE_STAR, -0.78, -0.52, 0.3, 0.5}, {PIECE_PEBBLE, -0.12, 0.7, 0.3, 0.44}};
	for (int i = 0; i < r->most; i++) {
		const int shape = HUNG[i % 6].shape, round = i / 6, way = round % 2 ? -1 : 1;
		MidPiece *one = lay(r, shape, (Vec){r->wide * (HUNG[i % 6].x * r->side * way + between(r, i, 0, -0.1, 0.1)), r->tall * (HUNG[i % 6].y * way + between(r, i, 1, -0.12, 0.12))},
			between(r, i, 2, HUNG[i % 6].least, HUNG[i % 6].largest) * (round > 0 ? 0.6 : 1));
		if (shape == PIECE_STAR) one->proportion = finely(r, i, 3, 0.5, 0.8);
		if (shape == PIECE_BOOMERANG) one->proportion = finely(r, i, 3, 1.15, 1.5);
		one->turn = shape == PIECE_STAR ? 0 : finely(r, i, 4, -70, 70);
		one->bend = shape == PIECE_STAR ? 0.5 : finely(r, i, 5, 0.5, 0.85);
		one->band_count = shape == PIECE_DISC ? 1 + floor(between(r, i, 6, 0, 2.5)) : 1;
	}
	cut(r, -r->side * r->wide * between(r, 0, 7, -0.1, 0.35), 0, under(r, 0, 8, 0.6) ? 0 : 14);
}

/* One of most sorts, each with a place of its own. */
static void mix(Room *r) {
	static const uint8_t ORDER[] = {1, 2, 0, 3}, MORE[] = {PIECE_DISC, PIECE_LEAF, PIECE_HALF, PIECE_PEBBLE, PIECE_QUARTER};
	const double wide = r->wide, tall = r->tall, side = r->side, high = between(r, 0, 0, 0.78, 1.12) * fmin(tall * 2, 1.3);
	/* Which of the first four is left out when there are fewer, the seed says. */
	const int first = (int)between(r, 0, 1, 0, 4);
	int picked = 0;
	for (int k = 0; k < 6 && k < r->most; k++) picked |= 1 << (k < 4 ? ORDER[(k + first) % 4] : k);
	MidPiece *one;
	if (picked & 1) {
		one = lay(r, PIECE_RIBBON, (Vec){0, tall * between(r, 1, 0, 0.1, 0.55)}, between(r, 1, 1, 0.17, 0.27));
		one->proportion = finely(r, 1, 2, 7, 11), one->bend = finely(r, 1, 3, 0.35, 0.8), one->turn = finely(r, 1, 4, -20, 20);
		one->band_count = 1;
	}
	if (picked & 2) {
		one = lay(r, PIECE_ARCH, (Vec){side * wide * between(r, 2, 0, 0.24, 0.52), tall + FOOT_ROOM - high / 2}, high);
		one->proportion = finely(r, 2, 1, 0.85, 1.15);
		one->band_count = 2 + floor(between(r, 2, 2, 0, 1.7));
	}
	if (picked & 4) {
		one = lay(r, PIECE_DISC, (Vec){-side * wide * between(r, 3, 0, 0.12, 0.5), -tall * between(r, 3, 1, 0.12, 0.5)}, between(r, 3, 2, 0.46, 0.74));
		one->band_count = under(r, 3, 3, 0.7) ? 1 : 2;
	}
	if (picked & 8) {
		one = lay(r, PIECE_LEAF, (Vec){-side * wide * between(r, 4, 0, 0.45, 0.82), tall * between(r, 4, 1, -0.1, 0.4)}, between(r, 4, 2, 0.8, 1.15));
		one->proportion = finely(r, 4, 3, 0.36, 0.48), one->turn = finely(r, 4, 4, -38, 38), one->bend = finely(r, 4, 5, -0.22, 0.22);
		one->band_count = under(r, 4, 6, 0.7) ? 1 : 2;
	}
	if (picked & 16) {
		one = lay(r, PIECE_HALF, (Vec){side * wide * between(r, 5, 0, 0.55, 0.85), -tall * between(r, 5, 1, 0.4, 0.7)}, between(r, 5, 2, 0.5, 0.8));
		one->turn = floor(between(r, 5, 3, 0, 4)) * 90;
		one->band_count = 1;
	}
	if (picked & 32) {
		one = lay(r, PIECE_PEBBLE, (Vec){wide * between(r, 6, 0, -0.3, 0.3), tall * between(r, 6, 1, 0.2, 0.7)}, between(r, 6, 2, 0.36, 0.56));
		one->proportion = finely(r, 6, 3, 1, 1.6), one->turn = finely(r, 6, 4, -60, 60), one->bend = finely(r, 6, 5, 0.5, 0.9);
		one->band_count = 1;
	}
	for (int i = 6; i < r->most; i++) {
		one = lay(r, MORE[i % 5], (Vec){wide * between(r, i, 0, -0.95, 0.95), tall * between(r, i, 1, -0.9, 0.9)}, between(r, i, 2, 0.2, 0.42));
		if (i % 5 == 1) one->proportion = 0.42;
		one->turn = finely(r, i, 3, -90, 90);
	}
	if (!under(r, 0, 2, 0.72)) return;
	if (under(r, 0, 3, 0.62)) cut(r, side * wide * between(r, 0, 4, -0.5, 0.1), 0, 0);
	else cut(r, 0, tall * between(r, 0, 4, -0.1, 0.4), 90);
}

static double shared(double at, double half) { return fmin(fmax(fine(0.5 + at / (half * 2)), -1), 2); }

void mid_century_lay(const Pattern *p, double w, double h, MidLaid *out) {
	static void (*const STYLES[MID_STYLES])(Room *) = {mix, arches, hills, circles, leaves, pebbles, ribbons, totem, atomic};
	const MidCentury *own = &p->mid_century;
	const double shorter = fmin(w, h);
	Room r = {.of = p, .out = out, .wide = w / shorter / 2, .tall = h / shorter / 2, .seed = p->seed, .most = p->count < MOST_MID_PIECES ? p->count : MOST_MID_PIECES};
	r.side = under(&r, 0, 15, 0.5) ? -1 : 1;
	out->piece_count = out->cut_count = 0;
	STYLES[p->variant](&r);
	for (int i = 0; i < out->piece_count; i++) {
		MidPiece *one = &out->pieces[i];
		one->x = shared(one->x, r.wide), one->y = shared(one->y, r.tall), one->size = fine(one->size), one->proportion = fmax(one->proportion, LEAST_PROPORTION);
		snprintf(one->id, sizeof one->id, "p%d", i + 1);
	}
	for (int i = 0; i < out->cut_count; i++) {
		MidCut *one = &out->cuts[i];
		one->x = shared(one->x, r.wide), one->y = shared(one->y, r.tall);
		snprintf(one->id, sizeof one->id, "c%d", i + 1);
	}
	if (!own->deals_pieces) {
		out->piece_count = own->piece_count;
		for (int i = 0; i < own->piece_count; i++) out->pieces[i] = own->pieces[i];
	}
	if (!own->deals_cuts) {
		out->cut_count = own->cut_count;
		for (int i = 0; i < own->cut_count; i++) out->cuts[i] = own->cuts[i];
	}
}
