#include <stdio.h>

#include "wireframe_parts.h"

/* What each style is made of, as Linjal's wireframe/wireframeDeals.ts. Every throw is in Linjal's own order. */

/* A solid with as many lines as suits what it is. */
static WireThing some_solid(Rng *by, double most) {
	WireThing t = USUAL_WIRE_THING;
	t.shape = (int)THROW_OF(by, WIRE_CUBE, WIRE_OCTAHEDRON, WIRE_DODECAHEDRON, WIRE_ICOSAHEDRON, WIRE_CRYSTAL, WIRE_PYRAMID);
	t.line_count = t.shape == WIRE_CRYSTAL ? throw_whole(by, 5, 9) : t.shape == WIRE_PYRAMID ? throw_whole(by, 3, 8) : throw_whole(by, 1, most);
	t.form = throw_between(by, 0.2, 0.7);
	t.tilt = throw_between(by, -35, 35);
	t.turn = throw_between(by, 0, 360);
	t.roll = throw_between(by, -25, 25);
	return t;
}

/* The same turn, between a half one either way. */
static double rounded_turn(double degrees) { return fmod(fmod(degrees + 180, 360) + 360, 360) - 180; }

static int dealt(int style, Rng *by, double wide, WireThing *out) {
	WireThing t = USUAL_WIRE_THING, *next = out;
	switch (style) {
	default: {
		const int shape = (int)THROW_OF(by, WIRE_ICOSAHEDRON, WIRE_ICOSAHEDRON, WIRE_DODECAHEDRON, WIRE_OCTAHEDRON, WIRE_CUBE, WIRE_CRYSTAL);
		t = some_solid(by, 6), t.shape = shape;
		t.line_count = shape == WIRE_CRYSTAL ? throw_whole(by, 6, 12) : THROW_OF(by, 1, 2, 3, 4, 6, 9);
		/* Now and then so near that the picture can't hold it. */
		if (throw_chance(by, 0.3)) t.size = throw_between(by, 1.3, 1.9), t.x = throw_between(by, 0.25, 0.75), t.y = throw_between(by, 0.35, 0.8);
		else t.size = throw_between(by, 0.76, 0.9);
		break;
	}
	case WIRE_NESTED: {
		const int many = (int)throw_whole(by, 3, 5);
		for (int i = 0; i < many; i++) {
			t = some_solid(by, 2);
			t.size = 0.9 * pow(1 - i / (double)many, 0.8) * throw_between(by, 0.94, 1.04);
			t.color_number = 2 + i, t.spin = i % 2 ? -1 : 1;
			*next++ = t;
		}
		return many;
	}
	case WIRE_SWARM: {
		const double rows = throw_whole(by, 2, 4), across = fmax(js_round(rows * wide), 2);
		for (int i = 0; i < fmin(rows * across, 50); i++) {
			t = some_solid(by, 3);
			t.x = (fmod(i, across) + 0.5 + throw_between(by, -0.28, 0.28)) / across;
			t.y = (floor(i / across) + 0.5 + throw_between(by, -0.28, 0.28)) / rows;
			t.size = throw_between(by, 0.35, 0.95) / rows * 0.92;
			t.nearness = throw_between(by, -0.5, 0.2);
			t.color_number = throw_whole(by, 2, 6);
			t.spin = throw_whole(by, 0, 1) * 2 - 1;
			*next++ = t;
		}
		return (int)(next - out);
	}
	case WIRE_PLANET: {
		const bool is_near = throw_chance(by, 0.35);
		t.shape = WIRE_GLOBE;
		t.x = is_near ? throw_between(by, 0.2, 0.8) : throw_between(by, 0.42, 0.58);
		t.y = is_near ? throw_between(by, 0.6, 0.85) : 0.5;
		t.size = is_near ? throw_between(by, 0.8, 1.15) : throw_between(by, 0.46, 0.64);
		t.tilt = throw_between(by, 12, 26);
		t.roll = throw_between(by, -28, 28);
		t.line_count = throw_whole(by, 9, 18) * 2;
		*next++ = t;
		t.shape = WIRE_DISC;
		t.size *= throw_between(by, 1.8, 2.3);
		t.line_count = throw_whole(by, 16, 36);
		t.form = throw_between(by, 0.58, 0.72);
		t.color_number = 3;
		*next++ = t;
		if (!throw_chance(by, 0.7)) return 2;
		const double x = t.x;
		t = USUAL_WIRE_THING;
		t.shape = (int)THROW_OF(by, WIRE_GLOBE, WIRE_ICOSAHEDRON);
		t.x = x > 0.5 ? throw_between(by, 0.1, 0.2) : throw_between(by, 0.8, 0.9);
		t.y = throw_between(by, 0.16, 0.34);
		t.size = throw_between(by, 0.08, 0.17);
		t.line_count = 4, t.color_number = 4, t.nearness = -0.4;
		break;
	}
	case WIRE_RINGED: {
		const bool is_pair = throw_chance(by, 0.45);
		t.shape = WIRE_RING;
		t.size = is_pair ? throw_between(by, 0.7, 0.8) : throw_between(by, 0.85, 1.05);
		t.tilt = throw_between(by, 25, 65);
		t.turn = throw_between(by, 0, 90);
		t.roll = throw_between(by, -30, 30);
		t.line_count = throw_whole(by, 16, 44);
		t.form = is_pair ? throw_between(by, 0.2, 0.35) : throw_between(by, 0.35, 0.9);
		if (!is_pair) break;
		/* Two are linked, one through the other's hole. */
		t.x = 0.41, t.tilt = 68, t.roll = 12;
		*next++ = t;
		t.x = 0.59, t.tilt = -22, t.color_number = 3, t.spin = -1;
		break;
	}
	case WIRE_KNOTTED:
		t.shape = WIRE_KNOT;
		if (throw_chance(by, 0.3)) t.size = throw_between(by, 1.5, 2.1), t.x = throw_between(by, 0.3, 0.7), t.y = throw_between(by, 0.4, 0.7);
		else t.size = throw_between(by, 0.92, 1.05);
		t.tilt = throw_between(by, 35, 80);
		t.turn = throw_between(by, 0, 360);
		t.line_count = throw_whole(by, 16, 38);
		t.form = throw_between(by, 0.25, 0.85);
		break;
	case WIRE_VASES:
		t.shape = WIRE_VASE;
		t.size = throw_between(by, 0.8, 0.9);
		t.tilt = throw_between(by, 14, 32);
		t.line_count = throw_whole(by, 16, 44);
		t.form = throw_between(by, 0.3, 0.6);
		t.twist = throw_between(by, -0.3, 0.3);
		break;
	case WIRE_SHELLS:
		t.shape = WIRE_SHELL, t.y = 0.54;
		t.size = throw_between(by, 1.1, 1.4);
		t.tilt = throw_between(by, 15, 60);
		t.turn = throw_between(by, 0, 360);
		t.roll = throw_between(by, -25, 25);
		t.line_count = throw_whole(by, 16, 30);
		t.form = throw_between(by, 0.3, 0.8);
		break;
	case WIRE_LANDS:
		t.shape = WIRE_LAND, t.tilt = t.turn = 0;
		t.y = throw_between(by, 0.68, 0.8);
		t.size = throw_between(by, 0.8, 1.2);
		t.line_count = throw_whole(by, 22, 44);
		t.form = throw_between(by, 0.2, 0.75);
		*next++ = t;
		if (!throw_chance(by, 0.75)) return 1;
		t.shape = throw_chance(by, 0.7) ? WIRE_SUN : WIRE_GLOBE;
		t.x = throw_between(by, 0.36, 0.64);
		t.y = throw_between(by, 0.28, 0.4);
		t.size = throw_between(by, 4.6, 6) * 0.8;
		t.line_count = throw_whole(by, 9, 18);
		t.form = USUAL_WIRE_THING.form, t.nearness = -8, t.color_number = 3;
		break;
	case WIRE_RIPPLING:
		t.shape = WIRE_RIPPLES, t.y = 0.53, t.spin = 2;
		t.size = throw_between(by, 1.25, 1.7);
		t.tilt = throw_between(by, 26, 46);
		t.turn = throw_between(by, 20, 70);
		t.line_count = throw_whole(by, 28, 48);
		t.form = throw_between(by, 0.35, 1);
		break;
	case WIRE_WELL:
		t.shape = WIRE_FUNNEL;
		t.y = throw_between(by, 0.32, 0.42);
		t.size = throw_between(by, 1.4, 2);
		t.tilt = throw_between(by, 24, 44);
		t.line_count = throw_whole(by, 24, 48);
		t.form = throw_between(by, 0.3, 0.7);
		*next++ = t;
		if (!throw_chance(by, 0.6)) return 1;
		t = USUAL_WIRE_THING;
		t.shape = WIRE_GLOBE, t.line_count = 12, t.nearness = 0.1, t.color_number = 3;
		t.x = throw_between(by, 0.68, 0.8);
		t.y = throw_between(by, 0.2, 0.3);
		t.size = throw_between(by, 0.1, 0.2);
		break;
	case WIRE_TUNNELS: {
		t.shape = WIRE_TUNNEL, t.tilt = 0;
		t.size = throw_between(by, 1.3, 2.2);
		t.turn = throw_between(by, 0, 60);
		const double some = throw_whole(by, 12, 32), more = throw_whole(by, 16, 40);
		t.line_count = THROW_OF(by, 4, 6, 8, some, more);
		t.form = throw_between(by, 0, 0.8);
		t.twist = throw_between(by, -0.3, 0.3);
		break;
	}
	case WIRE_CITIES:
		t.shape = WIRE_CITY;
		t.y = throw_between(by, 0.66, 0.72);
		t.size = throw_between(by, 1.05, 1.5);
		t.tilt = throw_between(by, 18, 40);
		t.turn = throw_between(by, 20, 70);
		t.line_count = throw_whole(by, 9, 17);
		t.form = throw_between(by, 0.35, 0.7);
		break;
	case WIRE_HYPERCUBES:
		t.shape = WIRE_HYPERCUBE;
		t.size = throw_between(by, 0.95, 1.12);
		t.tilt = throw_between(by, 14, 30);
		t.turn = throw_between(by, 15, 40);
		t.line_count = throw_whole(by, 1, 3);
		t.form = throw_between(by, 0, 1);
		break;
	case WIRE_GYROSCOPE: {
		const int many = (int)throw_whole(by, 3, 6);
		t.shape = WIRE_DISC;
		t.line_count = throw_whole(by, 14, 30);
		for (int i = 0; i < many; i++) {
			t.size = 0.94 - i * (0.56 / many);
			t.form = throw_between(by, 0.86, 0.93);
			t.tilt = throw_between(by, -80, 80);
			t.turn = throw_between(by, 0, 360);
			t.roll = throw_between(by, -80, 80);
			t.color_number = 2 + i % 3, t.spin = i % 2 ? -1 : 1;
			*next++ = t;
		}
		t = some_solid(by, 3);
		t.size = throw_between(by, 0.18, 0.3);
		t.color_number = 3;
		break;
	}
	case WIRE_SPIRALS:
		t.shape = WIRE_SPIRAL;
		t.size = throw_between(by, 0.95, 1.5);
		t.tilt = throw_between(by, -34, 34);
		t.turn = throw_between(by, 0, 360);
		t.roll = throw_between(by, -40, 40);
		t.line_count = throw_whole(by, 16, 40);
		t.form = throw_between(by, 0.5, 1);
		t.tallness = throw_between(by, 0.9, 1.5);
		t.twist = throw_between(by, -0.6, 1);
		if (!throw_chance(by, 0.5)) break;
		/* Two wind round each other. */
		*next++ = t;
		t.turn += 180, t.color_number = 3;
		break;
	case WIRE_ROWS: {
		const double rows = throw_whole(by, 2, 5), across = fmax(js_round(rows * wide), 2);
		const WireThing one = some_solid(by, 3);
		const double by_place = throw_between(by, 4, 24), by_row = throw_between(by, 6, 30), by_size = THROW_OF(by, 0, 0, 0.5);
		/* All alike, each turned a little further than the one before. */
		for (int i = 0; i < fmin(rows * across, MOST_WIRE_THINGS); i++) {
			const double row = floor(i / across), place = fmod(i, across);
			t = one;
			t.x = (place + 0.5) / across, t.y = (row + 0.5) / rows;
			t.size = 0.78 / rows * (1 - by_size * place / across);
			t.turn += place * by_place, t.tilt += row * by_row;
			t.color_number = 2 + fmod(row, 3);
			*next++ = t;
		}
		return (int)(next - out);
	}
	}
	*next++ = t;
	return (int)(next - out);
}

int wire_deal(const Pattern *p, double wide, WireThing *out) {
	Rng by = rng_make(p->seed * 4517.0 + 61);
	const int count = dealt(p->variant, &by, wide, out);
	for (int i = 0; i < count; i++) {
		out[i].id[0] = 't';
		snprintf(&out[i].id[1], sizeof out[i].id - 1, "%d", i + 1);
		out[i].tilt = rounded_turn(out[i].tilt), out[i].turn = rounded_turn(out[i].turn);
	}
	return count;
}
