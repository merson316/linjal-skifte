#include <stdio.h>

#include "carved_parts.h"

/* The lands that Carved cuts into steps and the pillars that stand in them, as Linjal's carved/carvedLands.ts and carvedPillars.ts.
 * Every throw is in Linjal's own order. */

static Hills hills_make(double seed, double wide, double time) {
	Rng rng = rng_make(seed * 977 + 5), *by = &rng;
	Hills hills;
	for (int i = 0; i < CARVED_WAVES; i++) {
		const double angle = (i + throw_between(by, 0, 1)) / CARVED_WAVES * TAU, often = TAU / (wide * throw_between(by, 1.5, 2.9));
		hills.waves[i].kx = cos(angle) * often, hills.waves[i].ky = sin(angle) * often;
		hills.waves[i].at = throw_between(by, 0, TAU);
		hills.waves[i].at += sin((time + throw_between(by, 0, 1)) * TAU) * 1.1;
	}
	return hills;
}
static double hills_at(const Hills *hills, double x, double y) {
	double sum = 0;
	for (int i = 0; i < CARVED_WAVES; i++) sum += sin(x * hills->waves[i].kx + y * hills->waves[i].ky + hills->waves[i].at);
	return sum / 2.4;
}

/* Somewhere in the picture, as far from its middle as said. */
static Vec thrown_at(Rng *by, Vec half, double left, double right, double up, double down) {
	const double x = throw_between(by, left, right) * half.x;
	return (Vec){x, throw_between(by, up, down) * half.y};
}

Land carved_land(int style, double seed, double time, Vec half, double winding, double scale) {
	static const unsigned char WINDS[] = {100, 160, 100, 140, 60, 80, 50, 50, 100, 0, 70, 35, 30};
	Rng rng = rng_make(seed * 13 + style + 1), *by = &rng;
	Land land = {.style = style, .time = time, .scale = scale, .winds = winding * (WINDS[style] / 100.0) * 0.3, .half = half}, *l = &land;
	double turn = 0, wide = 0;
	switch ((enum CarvedLand)style) {
	case CARVED_WINDING:
		wide = throw_between(by, 0.5, 0.75);
		l->much = throw_between(by, 0.8, 1.3);
		l->start = throw_between(by, 0, 1);
		break;
	case CARVED_RIBBONS:
		turn = throw_between(by, -1.3, 1.3);
		l->often = throw_between(by, 0.9, 1.7);
		l->start = throw_between(by, 0, 1);
		wide = 0.7;
		break;
	case CARVED_HILLS: wide = throw_between(by, 0.4, 0.65); break;
	case CARVED_CANYON:
		turn = throw_chance(by, 0.5) ? throw_between(by, 0.2, 0.9) : throw_between(by, 1.1, 1.9);
		wide = 0.6, l->more = hills_make(seed + 9, 0.5, time);
		l->start = throw_between(by, -0.25, 0.25);
		break;
	case CARVED_DUNES:
		l->often = throw_between(by, 0.5, 1.1);
		l->start = throw_between(by, 0, 1);
		l->much = throw_between(by, 0.12, 0.24);
		wide = 0.55;
		break;
	case CARVED_BOWL:
		l->at = thrown_at(by, half, -0.7, 0.7, -0.6, 0.4);
		l->much = throw_chance(by, 0.6) ? 1 : -1;
		wide = 0.6;
		break;
	case CARVED_RIPPLES:
		l->often = throw_between(by, 1.5, 2.6);
		l->count = (int)throw_whole(by, 1, 3);
		for (int i = 0; i < l->count; i++) l->lumps[i].at = thrown_at(by, half, -0.9, 0.9, -0.9, 0.9);
		break;
	case CARVED_WHIRL:
		l->at = thrown_at(by, half, -0.5, 0.5, -0.4, 0.4);
		l->much = THROW_OF(by, 1, 2, 2, 3);
		l->often = throw_between(by, 0.9, 1.6);
		if (!throw_chance(by, 0.5)) l->often = -l->often;
		break;
	case CARVED_BLOCKS:
	case CARVED_ISLANDS: {
		const bool is_blocks = style == CARVED_BLOCKS;
		if (is_blocks) turn = throw_chance(by, 0.5) ? M_PI / 4 : 0;
		l->count = (int)(is_blocks ? throw_whole(by, 5, 10) : throw_whole(by, 4, 9));
		for (int i = 0; i < l->count; i++) {
			l->lumps[i].at = thrown_at(by, half, -1, 1, -1, 1);
			l->lumps[i].size.x = is_blocks ? throw_between(by, 0.1, 0.4) : throw_between(by, 0.14, 0.4);
			if (is_blocks) l->lumps[i].size.y = throw_between(by, 0.1, 0.4);
			l->lumps[i].off = throw_between(by, 0, 1);
		}
		break;
	}
	case CARVED_CRATE:
		turn = THROW_OF(by, 0, M_PI / 4, M_PI / 6);
		l->often = throw_between(by, 0.8, 1.7);
		l->start = throw_between(by, 0, 1);
		break;
	case CARVED_FLOWER:
		l->at = thrown_at(by, half, -0.45, 0.45, -0.35, 0.35);
		l->often = throw_whole(by, 3, 9);
		l->much = throw_between(by, 0.12, 0.34);
		l->other = THROW_OF(by, -1, 1);
		l->other *= throw_between(by, 0.4, 1.6);
		break;
	case CARVED_DOMES:
		l->often = half.x * 2 / throw_whole(by, 2, 4);
		l->much = throw_between(by, 0.45, 0.75) * l->often;
		l->start = throw_between(by, 0, 1);
	}
	if (wide > 0) l->hills = hills_make(seed, wide, time);
	l->cos = cos(turn), l->sin = sin(turn);
	l->first = hills_make(seed + 71, 0.62, time), l->second = hills_make(seed + 72, 0.62, time);
	return land;
}

double carved_height(const Land *l, double px, double py) {
	double x = px / l->scale, y = py / l->scale;
	if (l->winds > 0) {
		const double aside = hills_at(&l->first, x, y) * l->winds;
		y += hills_at(&l->second, x, y) * l->winds, x += aside;
	}
	const double across = x * l->cos + y * l->sin, down = -x * l->sin + y * l->cos, dx = x - l->at.x, dy = y - l->at.y, time = l->time;
	double sum = 0;
	switch ((enum CarvedLand)l->style) {
	case CARVED_WINDING: return sin((hills_at(&l->hills, x, y) * l->much + l->start - time * 2) * TAU * 0.5);
	case CARVED_RIBBONS: return sin((across * l->often + l->start - time + hills_at(&l->hills, x, y) * 0.35) * TAU);
	case CARVED_HILLS: return hills_at(&l->hills, x, y);
	case CARVED_CANYON: return fmin(fabs(down + l->start + hills_at(&l->hills, x, y) * 0.28) * 1.6, 1.3) + hills_at(&l->more, x, y) * 0.2;
	case CARVED_DUNES: return y + sin((x * l->often + l->start - time + y * 0.3) * TAU) * l->much + hills_at(&l->hills, x, y) * 0.16;
	case CARVED_BOWL: return l->much * (js_hypot(dx, dy) + hills_at(&l->hills, x, y) * 0.16);
	case CARVED_RIPPLES:
		for (int i = 0; i < l->count; i++) sum += sin((js_hypot(x - l->lumps[i].at.x, y - l->lumps[i].at.y) * l->often - time) * TAU) / l->count;
		return sum;
	case CARVED_WHIRL: {
		const double far = js_hypot(dx, dy);
		/* Its middle is flat, where a spiral has no room to turn. */
		return sin(atan2(dy, dx) * l->much + (far * l->often - time) * TAU) * fmin(far / 0.12, 1);
	}
	case CARVED_ISLANDS:
		for (int i = 0; i < l->count; i++) {
			const double round = (time + l->lumps[i].off) * TAU, wide = l->lumps[i].size.x;
			const double ex = x - l->lumps[i].at.x - cos(round) * 0.06, ey = y - l->lumps[i].at.y - sin(round) * 0.06;
			sum += exp(-(ex * ex + ey * ey) / (wide * wide));
		}
		return sum;
	case CARVED_BLOCKS:
		sum = -0.7;
		for (int i = 0; i < l->count; i++) {
			const double ex = x - l->lumps[i].at.x, ey = y - l->lumps[i].at.y, breath = 1 + sin((time + l->lumps[i].off) * TAU) * 0.12;
			const Vec size = l->lumps[i].size;
			sum = fmax(sum, size.x * breath - fmax(fabs(ex * l->cos + ey * l->sin) * 0.9, fabs(-ex * l->sin + ey * l->cos) * (size.x / size.y)));
		}
		return sum;
	case CARVED_CRATE: return sin((across * l->often + l->start - time) * TAU) * cos((down * l->often + l->start * 2) * TAU);
	case CARVED_FLOWER: {
		const double far = js_hypot(dx, dy), round = atan2(dy, dx) + far * l->other + time * TAU / l->often;
		return -far * (1 + l->much * cos(round * l->often) * fmin(far / 0.1, 1));
	}
	case CARVED_DOMES: {
		const double tall = y + l->half.y, soft = 0.012;
		for (double row = floor(tall / l->much) - 3; row <= tall / l->much + 1; row++) {
			const double along = (x + l->half.x) / l->often + fabs(fmod(row, 2)) * 0.5 + l->start, near = along - floor(along) - 0.5, fall = tall - (row + 1) * l->much;
			const double breath = 1 + sin((time + row * 0.13) * TAU) * 0.05;
			sum += exp((0.52 * breath - js_hypot(near, fall / l->often) + (fall > 0 ? -2 * fall : 0)) / soft);
		}
		return soft * log(sum);
	}
	}
	return 0;
}

int carved_deal(double seed, CarvedPillar *out) {
	Rng rng = rng_make(seed * 7907 + 3), *by = &rng;
	const int many = (int)THROW_OF(by, 0, 1, 1, 1, 1, 2, 3, 5);
	const int kind = (int)THROW_OF(by, PILLAR_ROUND, PILLAR_ROUND, PILLAR_ROUND, PILLAR_ROUND, PILLAR_RING, PILLAR_SQUARE);
	for (int i = 0; i < many; i++) {
		CarvedPillar *one = &out[i];
		*one = USUAL_PILLAR, one->kind = kind;
		snprintf(one->id, sizeof one->id, "c%d", i + 1);
		one->x = throw_between(by, 0.12, 0.88);
		one->y = throw_between(by, 0.12, 0.72);
		one->size = many > 2 ? throw_between(by, 0.06, 0.16) : throw_between(by, 0.12, 0.34);
		if (kind == PILLAR_SQUARE) one->turn = throw_whole(by, -3, 3) * 15;
		one->height = throw_between(by, 0.6, 1.8);
	}
	return many;
}

static int polygon(Vec *out, int corners, double inner, double start, double size) {
	for (int i = 0; i < corners; i++) {
		const double angle = start + i / (double)corners * TAU, far = i % 2 ? inner : 1;
		out[i] = (Vec){cos(angle) * far * size, sin(angle) * far * size};
	}
	return corners;
}

/* Each two wide. */
static int outline_of(enum PillarKind kind, int nth, Vec *out) {
	switch (kind) {
	case PILLAR_SQUARE: return polygon(out, 4, 1, TAU / 8, 1.25);
	case PILLAR_TRIANGLE: return polygon(out, 3, 1, -TAU / 4, 1.15);
	case PILLAR_STAR: return polygon(out, 10, 0.48, -TAU / 4, 1);
	case PILLAR_HEART: case PILLAR_DROP:
		for (int i = 0; i < 120; i++) {
			const double t = i / 120.0 * TAU, half = sin(t / 2);
			out[i] = kind == PILLAR_DROP ? (Vec){sin(t) * (half * half) * 1.15, -cos(t)} :
				(Vec){16 * pow(sin(t), 3) / 16, -(13 * cos(t) - 5 * cos(2 * t) - 2 * cos(3 * t) - cos(4 * t)) / 16};
		}
		return 120;
	case PILLAR_CROSS:
		for (int i = 0; i < 12; i++) {
			const int side = i / 3, k = side % 2 ? 2 - i % 3 : i % 3;
			out[i] = (Vec){(side == 1 || side == 2 ? 1 : -1) * (k ? 0.34 : 1), (side > 1 ? 1 : -1) * (k < 2 ? 0.34 : 1)};
		}
		return 12;
	default:
		return polygon(out, MOST_ROUND, 1, 0, nth ? 0.52 : 1);
	}
}

Pillar carved_pillar(const CarvedPillar *of, double angularity) {
	Pillar p = {.of = of, .count = of->kind == PILLAR_RING ? 2 : 1};
	const double angle = of->turn * M_PI / 180, across = cos(angle) * of->size * 0.5, up = sin(angle) * of->size * 0.5;
	for (int k = 0; k < p.count; k++) {
		Vec spots[MOST_ROUND];
		const int count = outline_of(of->kind, k, spots);
		/* A curve is cut straight from corner to corner, as the edges round it are. */
		const int corners = count < 40 || angularity == 0 ? count : (int)js_round(count * pow(0.05, sqrt(angularity)));
		p.counts[k] = corners;
		for (int i = 0; i < corners; i++) {
			const Vec at = spots[corners == count ? i : (int)floor(i / (double)corners * count)];
			p.spots[k][i] = (Vec){at.x * across - at.y * up, at.x * up + at.y * across};
		}
	}
	return p;
}
