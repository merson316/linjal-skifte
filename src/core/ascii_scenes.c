#include <stddef.h>

#include "ascii_parts.h"

static const Seen NOTHING = {0, false};
static Seen seen(double tone) { return (Seen){tone, false}; }

static double smooth(double from, double to, double value) {
	const double t = between((value - from) / (to - from), 0, 1);
	return t * t * (3 - 2 * t);
}

static Loop loop_make(Arena *arena, double seed, int across, int around) {
	Rng rng = rng_make(seed);
	float *values = arena_alloc(arena, (size_t)across * around * sizeof(float));
	for (int i = 0; i < across * around; i++) values[i] = (float)rng_next(&rng);
	return (Loop){across, around, values};
}

static double loop_at(const Loop *loop, double x, double y) {
	const double left = floor(x), top = floor(y), tx = smooth(0, 1, x - left), ty = smooth(0, 1, y - top);
	const int x0 = (int)left_of(left, loop->across), y0 = (int)left_of(top, loop->around);
	const int x1 = (x0 + 1) % loop->across, y1 = (y0 + 1) % loop->around;
	const float *upper = &loop->values[y0 * loop->across], *lower = &loop->values[y1 * loop->across];
	return part_way(part_way(upper[x0], upper[x1], tx), part_way(lower[x0], lower[x1], tx), ty);
}

/* --- Solids: how far a place is from one, below 0 inside it, and which of its parts is nearest --- */

typedef struct {
	double x, y, z;
} Place;

static double length(double x, double y, double z) { return sqrt(x * x + y * y + z * z); }
static double donut(double x, double y, double z, double wide, double thick) { return length(length(x, 0, z) - wide, y, 0) - thick; }
static double beam(double a, double b, double c) { return length(fmax(a, 0), fmax(b, 0), fmax(c, 0)) + fmin(fmax(fmax(a, b), c), 0); }

/* An egg: its middle and its reach each way, in thousandths. */
static double egg(Place p, const int16_t s[6]) {
	const double x = (p.x - s[0] / 1000.0) / (s[3] / 1000.0), y = (p.y - s[1] / 1000.0) / (s[4] / 1000.0), z = (p.z - s[2] / 1000.0) / (s[5] / 1000.0);
	return (length(x, y, z) - 1) * (fmin(fmin(s[3], s[4]), s[5]) / 1000.0);
}

static double melt(double one, double other, double soft) {
	const double share = between(0.5 + (other - one) / (2 * soft), 0, 1);
	return part_way(other, one, share) - soft * share * (1 - share);
}

/* A stone head on its stand: skull, jaw, nose, brow, neck and shoulders, how softly each melts into those before it, and
 * the holes for the eyes and the ears, of the one side. */
static double head(Place p) {
	static const int16_t PARTS[6][6] = {{0, -280, 40, 370, 450, 420}, {0, 20, -120, 240, 270, 260}, {0, -160, -420, 55, 140, 100},
		{0, 55, -360, 100, 32, 60}, {0, 420, 60, 170, 360, 170}, {0, 900, 60, 720, 240, 300}};
	static const uint8_t SOFT[6] = {0, 140, 70, 35, 120, 160};
	double far = egg(p, PARTS[0]);
	for (int i = 1; i < 6; i++) far = melt(far, egg(p, PARTS[i]), SOFT[i] / 1000.0);
	for (int side = -1; side <= 1; side += 2) {
		far = -melt(-far, egg(p, (const int16_t[]){(int16_t)(side * 145), -240, -410, 85, 50, 80}), 0.05);
		far = melt(far, egg(p, (const int16_t[]){(int16_t)(side * 375), -200, 50, 40, 100, 70}), 0.03);
	}
	return far * 0.8;
}

enum { TURNED = 0, EIGHTHS = 6 }; /* where `v` has how a solid is turned, and a gem's sides */

static double solid_at(const View *s, double px, double py, double pz, bool *is_second) {
	/* Turned round the upright axis and then tipped. */
	const double *t = &s->v[TURNED], x0 = px * t[0] + py * t[1], y0 = py * t[0] - px * t[1];
	const double y = y0 * t[2] + pz * t[3], z1 = pz * t[2] - y0 * t[3], x = x0 * t[4] + z1 * t[5], z = z1 * t[4] - x0 * t[5];
	double far, other = INFINITY;
	switch (s->scene) {
	case ASCII_DONUT: far = donut(x, y, z, 0.6, 0.27); break;
	case ASCII_LINKS: far = donut(x + 0.3, y, z, 0.48, 0.13), other = donut(x - 0.3, z, y, 0.48, 0.13); break;
	case ASCII_CUBE: {
		/* A frame of twelve beams with a ball caught in it. */
		const double ax = fabs(x) - 0.52, ay = fabs(y) - 0.52, az = fabs(z) - 0.52;
		const double ix = fabs(ax + 0.1) - 0.1, iy = fabs(ay + 0.1) - 0.1, iz = fabs(az + 0.1) - 0.1;
		far = fmin(fmin(beam(ax, iy, iz), beam(ix, ay, iz)), beam(ix, iy, az)), other = length(x, y, z) - 0.24;
		break;
	}
	case ASCII_GEM:
		/* Eight sides that lean in to a point below, eight more to a flat table above. */
		far = -y - 0.42;
		for (int i = 0; i < 8; i++) {
			const double out = x * s->v[EIGHTHS + 2 * i] + z * s->v[EIGHTHS + 1 + 2 * i];
			far = fmax(far, fmax(out * 0.74 + y * 0.67 - 0.52, out * 0.72 - y * 0.69 - 0.62));
		}
		break;
	default: far = head((Place){x, y, z});
	}
	*is_second = other < far;
	return fmin(far, other);
}

/* Seen from the front and lit from up at the left. */
static Seen solid_seen(const View *s, double x, double y) {
	const bool is_head = s->scene == ASCII_HEAD;
	const double most = is_head ? 0.8 : 1.1, step = is_head ? 0.014 : 0.012, pace = is_head ? 1 : 0.85;
	double z = is_head ? -0.95 : -1.1;
	if (!is_head && length(x, y, 0) > 1.05) return NOTHING;
	for (int i = 0; i < (is_head ? 46 : 40) && z < most; i++) {
		bool is_second, unused;
		const double far = solid_at(s, x, y, z, &is_second);
		if (far < 0.006) {
			const double nx = solid_at(s, x + step, y, z, &unused) - far, ny = solid_at(s, x, y + step, z, &unused) - far;
			const double nz = solid_at(s, x, y, z + step, &unused) - far, all = length(nx, ny, nz), whole = all > 0 ? all : 1;
			if (is_head) return seen(between(0.09 + pow(fmax((nx * -0.72 + ny * -0.42 + nz * -0.55) / whole, 0), 1.2) * 0.95, 0.06, 1));
			const double lit = (nx * -0.5 + ny * -0.55 + nz * -0.67) / whole, rim = 1 - fmax(-nz / whole, 0);
			return (Seen){between(0.1 + pow(fmax(lit, 0), 1.15) * 0.86 + rim * rim * rim * rim * 0.22, 0.06, 1), is_second};
		}
		z += far * pace;
	}
	return NOTHING;
}

/* --- Every scene, from its seed and how far round its loop it is, still at 0 and there again at 1 --- */

static double beat(double flow, double at) {
	const double off = left_of(flow - at + 0.5, 1) - 0.5;
	return exp(-(off * off) / 0.0016);
}

View *view_make(Arena *arena, int scene, double seed, double flow) {
	/* What each one's throws go by: its seed times the first and the second more. */
	static const uint16_t FROM[ASCII_SCENES][2] = {[ASCII_PLANET] = {13, 2}, [ASCII_FIRE] = {41, 7}, [ASCII_DONUT] = {331, 5}, [ASCII_LINKS] = {331, 5},
		[ASCII_CUBE] = {331, 5}, [ASCII_GEM] = {331, 5}, [ASCII_SEA] = {37, 1}, [ASCII_TUNNEL] = {7, 9}, [ASCII_GALAXY] = {11, 3},
		[ASCII_LAVA] = {53, 6}, [ASCII_MOUNTAINS] = {61, 5}, [ASCII_RIPPLES] = {83, 3}, [ASCII_HEAD] = {89, 1}};
	/* And its noise: the same, then how many steps across and round. */
	static const struct { uint8_t scene, by, more, across, around; } LOOPS[] = {{ASCII_FIRE, 17, 3, 64, 6}, {ASCII_FIRE, 23, 11, 64, 12},
		{ASCII_FIRE, 29, 1, 64, 3}, {ASCII_PLANET, 19, 4, 12, 64}, {ASCII_GALAXY, 31, 8, 32, 32}, {ASCII_HEART, 73, 2, 32, 16}, {ASCII_EYE, 79, 4, 48, 8}};
	View *s = arena_alloc(arena, sizeof *s);
	*s = (View){.scene = scene, .seed = seed, .flow = flow};
	double *v = s->v, r[ASCII_THROWS];
	Rng rng = rng_make(seed * FROM[scene][0] + FROM[scene][1]);
	for (int i = 0; i < ASCII_THROWS; i++) r[i] = rng_next(&rng);
	for (int i = 0, n = 0; i < (int)(sizeof LOOPS / sizeof *LOOPS); i++)
		if (LOOPS[i].scene == scene) s->loops[n++] = loop_make(arena, seed * LOOPS[i].by + LOOPS[i].more, LOOPS[i].across, LOOPS[i].around);
	switch (scene) {
	case ASCII_FIRE:
		v[0] = (r[0] - 0.5) * 0.7;
		for (int i = 0; i < 26; i++) {
			const double *of = &r[1 + i * 4], start = of[1], gone = left_of(start + flow * (1 + floor(of[2] * 2)), 1);
			double *spark = &v[1 + i * 3]; /* where it is, and how bright */
			spark[0] = v[0] + (of[0] - 0.5) * 2.4 + sin(gone * TAU * 1.5 + start * 9) * (0.03 + of[3] * 0.09);
			spark[1] = 0.35 + gone * 1.65;
			spark[2] = 0.95 * (1 - gone) + 0.08;
		}
		break;
	case ASCII_PLANET: {
		const double tilt = -0.42 + r[0] * 0.3;
		v[0] = cos(tilt), v[1] = sin(tilt), v[2] = 13 + r[1] * 9, v[3] = 0.5 + r[2] * 0.25;
		break;
	}
	case ASCII_DONUT: case ASCII_LINKS: case ASCII_CUBE: case ASCII_GEM: case ASCII_HEAD: {
		const bool is_head = scene == ASCII_HEAD;
		const double yaw = is_head ? sin(TAU * flow) * 0.85 + (r[0] - 0.5) * 0.6 : r[0] * TAU + TAU * flow, pitch = is_head ? 0.06 : 0.55 + r[1] * 0.5;
		const double roll = is_head ? 0 : (r[2] - 0.5) * 0.9 + sin(TAU * flow) * 0.3;
		v[0] = cos(roll), v[1] = sin(roll), v[2] = cos(pitch), v[3] = sin(pitch), v[4] = cos(yaw), v[5] = sin(yaw);
		for (int i = 0; i < 8; i++) v[EIGHTHS + 2 * i] = cos(i / 8.0 * TAU), v[EIGHTHS + 1 + 2 * i] = sin(i / 8.0 * TAU);
		break;
	}
	case ASCII_SEA:
		for (int i = 0; i < 7; i++) {
			v[i * 4] = (r[i * 3] - 0.5) * (3 + i * 2.2);
			v[i * 4 + 1] = 2.2 + i * 1.7 + r[i * 3 + 1];
			v[i * 4 + 2] = r[i * 3 + 2] * TAU;
			v[i * 4 + 3] = 1 / (1 + i * 0.55);
		}
		v[28] = (r[21] - 0.5) * 0.9;
		break;
	case ASCII_TUNNEL: v[0] = 6 + floor(r[0] * 5) * 2, v[1] = (r[1] - 0.5) * 2.6, v[2] = (r[2] - 0.5) * 0.5, v[3] = (r[3] - 0.5) * 0.4; break;
	case ASCII_CLOUDS:
		for (int i = 0; i < 2; i++) {
			s->noises[i] = noise_make(arena, seed + (i ? 51 : 3), 100, i ? 0.5 : 0.75);
			noise_drift(&s->noises[i], flow - js_round(flow), i ? 0.7 : 0.9);
		}
		break;
	case ASCII_GALAXY: {
		const double lean = (r[3] - 0.5) * 1.1;
		v[0] = 2 + floor(r[0] * 2), v[1] = 2 + r[1] * 1.4, v[2] = 0.42 + r[2] * 0.25, v[3] = cos(lean), v[4] = sin(lean);
		break;
	}
	case ASCII_LAVA:
		for (int i = 0; i < 9; i++) {
			const double *of = &r[i * 5], round = TAU * flow * (1 + i % 2) + of[1] * TAU, size = 0.1 + pow(of[3], 1.5) * 0.2;
			v[i * 3] = (of[0] - 0.5) * 1.5 + sin(round) * ((of[4] - 0.5) * 0.3);
			v[i * 3 + 1] = cos(round) * (0.45 + of[2] * 0.5);
			v[i * 3 + 2] = size * size;
		}
		break;
	case ASCII_MOUNTAINS:
		v[0] = (r[0] - 0.5) * 1.6, v[1] = -0.55 - r[1] * 0.15;
		for (int i = 0; i < 5; i++) {
			s->loops[i] = loop_make(arena, seed * 67 + i * 101, 24, 2);
			s->loops[5 + i] = loop_make(arena, seed * 71 + i * 103, 96, 2);
		}
		break;
	/* Two beats, one after the other, and a rest. */
	case ASCII_HEART: v[0] = 1 + 0.09 * (beat(flow, 0.25) + 0.6 * beat(flow, 0.4)); break;
	case ASCII_EYE: {
		/* A blink at the end of the loop, open again as it starts over. */
		const double at = left_of(flow + 0.12, 1) - 0.05;
		v[0] = sin(TAU * flow) * 0.24, v[1] = sin(TAU * flow * 2) * 0.05, v[2] = 1 - exp(-(at * at) / 0.0006);
		break;
	}
	case ASCII_RIPPLES:
		for (int i = 0; i < 3; i++) {
			const double *of = &r[i * 4];
			v[i * 4] = (of[0] - 0.5) * 2.4, v[i * 4 + 1] = (of[1] - 0.5) * 1.5, v[i * 4 + 2] = 1.7 + of[2] * 1.4, v[i * 4 + 3] = 2 + floor(of[3] * 2);
		}
		break;
	default: break;
	}
	return s;
}

static Seen fire_at(const View *s, double x, double y) {
	const double up = between(1 - y, 0, 3), flow = s->flow, heart = s->v[0];
	/* The higher up, the more a tongue leans and curls. */
	const double at = x + (loop_at(&s->loops[0], x * 1.4 + 9, y * 1.2 + flow * 6) - 0.5) * 0.9 * fmin(up, 1.2);
	/* Long tongues, thinner ones on them and flecks on those, each rising faster. */
	const double burn = 0.52 * loop_at(&s->loops[2], at * 3.1 + 20, up * -0.8 + flow * 3) + 0.3 * loop_at(&s->loops[0], at * 6.3 + 5, y * 1.9 + flow * 6) +
		0.18 * loop_at(&s->loops[1], at * 11 + 7, y * 4 + flow * 12);
	const double aside = (x - heart) / 0.85, high = 0.42 + 1.3 * exp(-(aside * aside)), left = 1 - up / high;
	/* Torn more the higher it gets, till only tips are left. */
	const double tone = between(left * 0.95 + 0.12 + (burn - 0.53) * (1.1 + up * 1.7), 0, 1);
	for (int i = 0; i < 26 && tone < 0.05; i++) {
		const double *spark = &s->v[1 + i * 3];
		if (fabs(up - spark[1]) < 0.018 && fabs(x - spark[0]) < 0.012) return seen(spark[2]);
	}
	return seen(tone);
}

static Seen planet_at(const View *s, double x, double y) {
	const double *v = s->v, across = x * v[0] + y * v[1], down = y * v[0] - x * v[1];
	const double far = length(x, y, 0) / 0.58, ring = length(across, down / 0.2, 0) / 0.58;
	if (ring > 1.3 && ring < 2.15 && !(ring > 1.72 && ring < 1.8) && (far > 1 || down > 0)) {
		/* What's in the planet's shadow is dark; the rest brightens as it goes round. */
		const double grooves = 0.72 + 0.28 * sin(ring * 21), lit = 0.66 + 0.34 * cos(atan2(down / 0.2, across) - 2.7 - TAU * s->flow);
		return (Seen){between(lit * grooves + 0.08, 0.05, 1), true};
	}
	if (far >= 1) return NOTHING;
	const double high = sqrt(1 - far * far), lit = fmax((x * -v[3] - y * 0.45) / 0.58 + high * 0.66, 0);
	const double round = atan2(across / 0.58, high) / TAU, latitude = down / 0.58;
	const double swirl = loop_at(&s->loops[0], (round + s->flow) * 12, latitude * 9 + 20);
	return seen(between(lit * (0.72 + 0.28 * sin(latitude * v[2] + (swirl - 0.5) * 3.4)) + 0.07, 0.05, 1));
}

static Seen sea_at(const View *s, double x, double y) {
	const double horizon = -0.18, moon = s->v[28];
	if (y < horizon) {
		const double far = length(x - moon, y + 0.62, 0);
		if (far < 0.24) return (Seen){between(1.05 - length(x - moon + 0.09, y + 0.68, 0) / 0.36 * 0.35, 0.3, 1), true};
		return seen(0.2 * exp(-(far - 0.24) * 5));
	}
	const double away = 0.62 / (y - horizon + 0.07), px = x * away;
	double high = 0;
	for (int i = 0; i < 7; i++) {
		const double *swell = &s->v[i * 4];
		high += swell[3] * sin(px * swell[0] + away * swell[1] + swell[2] + TAU * s->flow * (1 + i % 3));
	}
	const double crest = smooth(0.1, 2.3, high), aside = (x - moon) / (0.07 + (y - horizon) * 0.42), near = smooth(horizon, 1, y);
	const double glint = exp(-(aside * aside)) * smooth(-0.6, 1.4, high);
	return (Seen){between(0.05 + crest * (0.25 + near * 0.5) + glint * 0.85, 0, 1), glint > 0.42};
}

static Seen tunnel_at(const View *s, double x, double y) {
	const double *v = s->v, near = between(1 - length(x, y, 0) / 1.4, 0, 1), dx = x - v[2] * near, dy = y - v[3] * near;
	const double far = fmax(length(dx, dy, 0), 0.02), deep = 0.55 / far, way = atan2(dy, dx) / TAU + deep * v[1] * 0.12, ring = deep * 2.2 + s->flow * 2;
	const bool is_light = left_of(floor(way * v[0]) + floor(ring), 2) == 0;
	const double lines = fmax(smooth(0.42, 0.5, fabs(left_of(way * v[0], 1) - 0.5)), smooth(0.42, 0.5, fabs(left_of(ring, 1) - 0.5)));
	const double lit = smooth(0.03, 0.85, far);
	return (Seen){between((is_light ? 0.85 : 0.16) * lit + lines * 0.25 * lit, 0, 1), !is_light};
}

/* Two drops a column, each falling a whole number of times. */
static Seen rain_at(const View *s, double x, double y, const TypedGrid *grid) {
	const double column = floor(x / grid->wide + 0.001), rows = ceil(grid->reach * 2 / grid->tall), row = floor((y + grid->reach) / grid->tall + 0.001);
	Rng rng = rng_make(s->seed * 977 + column * 131 + 40017);
	double tone = 0;
	for (int drop = 0; drop < 2; drop++) {
		double r[5];
		for (int i = 0; i < 5; i++) r[i] = rng_next(&rng);
		if (drop && r[4] < 0.45) continue;
		const double tail = 0.12 + r[1] * r[1] * 0.7, head = floor(left_of(r[0] + s->flow * (1 + floor(r[2] * 3)), 1) * (1 + tail) * rows);
		const double behind = (head - row) / rows;
		if (behind >= 0 && behind < tail) tone = fmax(tone, head == row ? 1 : pow(1 - behind / tail, 1.5) * 0.78 * (0.35 + r[3] * 0.65));
	}
	return seen(tone);
}

static Seen galaxy_at(const View *s, double x, double y) {
	const double *v = s->v, across = x * v[3] + y * v[4], down = (y * v[3] - x * v[4]) / v[2], far = length(across, down, 0);
	const double wave = cos(v[0] * atan2(down, across) + v[1] * v[0] * log(far + 0.05) + TAU * s->flow);
	const double arm = pow((1 + wave) / 2, 2.2) * exp(-far * 1.35) * (0.55 + loop_at(&s->loops[0], across * 13 + 40, down * 13 + 40) * 0.95);
	const double core = exp(-pow(far / 0.17, 1.5));
	return (Seen){between(arm * 1.25 + core, 0, 1) * smooth(1.6, 1.1, far), core < 0.3 && wave > 0.55};
}

static Seen lava_at(const View *s, double x, double y) {
	double sum = 0;
	for (int i = 0; i < 9; i++) {
		const double *blob = &s->v[i * 3], dx = x - blob[0], dy = y - blob[1];
		sum += blob[2] / (dx * dx + dy * dy + 0.001);
	}
	/* The bottom and the top of the lamp hold a pool of it. */
	sum += 0.03 / fmax(1.12 - y, 0.03) + 0.018 / fmax(1.12 + y, 0.03);
	return seen(sum < 0.62 ? 0 : between(0.16 + log(sum + 0.45) * 0.5, 0.1, 1));
}

static Seen mountains_at(const View *s, double x, double y) {
	for (int i = 4; i >= 0; i--) {
		const double along = x * (1.5 + i * 0.35) + 12 + s->flow * 24, peak = 1 - fabs(loop_at(&s->loops[i], along, 0) - 0.5) * 2;
		const double edge = -0.32 + i * 0.27 + (0.55 - peak) * (0.62 - i * 0.07) + (loop_at(&s->loops[5 + i], along * 4, 0) - 0.5) * 0.12;
		/* Snow on the tops, and each range fainter the farther off it is. */
		if (y > edge) return seen(between(0.12 + (4 - i) * 0.05 + exp(-(y - edge) * (9 + i * 2)) * (0.75 - i * 0.05), 0.07, 1));
	}
	const double far = length(x - s->v[0], y - s->v[1], 0);
	return far < 0.2 ? (Seen){between(1 - far * 1.2, 0, 1), true} : NOTHING;
}

static Seen heart_at(const View *s, double x, double y) {
	const double u = x / 0.7 / s->v[0] * 1.15, v = -(y - 0.06) / 0.7 / s->v[0] * 1.15, round = u * u + v * v - 1;
	if (round * round * round - u * u * (v * v * v) > 0) return NOTHING;
	const double deep = loop_at(&s->loops[0], u * 4 + 10, v * 4 + s->flow * 16) - 0.5;
	return seen(between(0.52 - u * 0.32 + v * 0.26 + deep * 0.4, 0.08, 1));
}

static Seen eye_at(const View *s, double x, double y) {
	const double wide = 1 - x / 1.05 * (x / 1.05);
	if (wide <= 0) return NOTHING;
	const double open = 0.56 * pow(wide, 0.85) * s->v[2];
	if (fabs(y) > open) {
		const double crease = fabs(fabs(y) - open);
		return y < 0 && crease < 0.1 ? seen(0.5 * (1 - crease / 0.1) + 0.12) : NOTHING;
	}
	const double dx = x - s->v[0], dy = y - s->v[1], far = length(dx, dy, 0) / 0.43;
	if (length(dx + 0.13, dy + 0.15, 0) < 0.055) return seen(1);
	if (far < 0.42) return NOTHING;
	if (far >= 1) return seen(between(0.34 - fabs(x) * 0.22, 0.08, 1));
	const double thread = loop_at(&s->loops[0], left_of(atan2(dy, dx) / TAU, 1) * 48, far * 3);
	return (Seen){between(0.3 + thread * 0.75 - smooth(0.82, 1, far) * 0.5, 0.05, 1), true};
}

static Seen ripples_at(const View *s, double x, double y) {
	double sum = 0;
	for (int i = 0; i < 3; i++) {
		const double *drop = &s->v[i * 4], far = length(x - drop[0], y - drop[1], 0);
		sum += cos(TAU * (far * drop[2] - s->flow * drop[3])) / (1 + far * 1.5);
	}
	return seen(between(0.2 + sum * 0.52, 0, 1));
}

static Seen clouds_at(const View *s, double x, double y) {
	const double push_x = noise_at(&s->noises[1], x * 70 + 900, y * 110 + 900) - 0.5, push_y = noise_at(&s->noises[1], x * 70 + 3000, y * 110 + 100) - 0.5;
	const double thick = noise_at(&s->noises[0], x * 95 + push_x * 210 + 5000, y * 190 + push_y * 260 + 5000);
	return seen(pow(between((thick - 0.4) * 3, 0, 1), 1.15));
}

Seen view_at(const View *s, double x, double y, const TypedGrid *grid) {
	switch (s->scene) {
	case ASCII_FIRE: return fire_at(s, x, y);
	case ASCII_RAIN: return rain_at(s, x, y, grid);
	case ASCII_SEA: return sea_at(s, x, y);
	case ASCII_TUNNEL: return tunnel_at(s, x, y);
	case ASCII_CLOUDS: return clouds_at(s, x, y);
	case ASCII_GALAXY: return galaxy_at(s, x, y);
	case ASCII_LAVA: return lava_at(s, x, y);
	case ASCII_MOUNTAINS: return mountains_at(s, x, y);
	case ASCII_HEART: return heart_at(s, x, y);
	case ASCII_EYE: return eye_at(s, x, y);
	case ASCII_RIPPLES: return ripples_at(s, x, y);
	case ASCII_PLANET: return planet_at(s, x, y);
	default: return solid_seen(s, x, y);
	}
}
