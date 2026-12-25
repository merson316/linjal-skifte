#include "ridgelines_parts.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "own.h"

/* The land is noise on a cylinder: across the picture is along it, and from back to front is round
 * it. All lines share the places they're measured at, so what hides what is found by comparing. */

#define MOST_LINES 120
#define MOST_PLACES 512
#define LEAST_STEP 2.5

/* --- Noise --- */

#define SIDE 256
typedef struct {
	uint8_t dealt[SIDE * 2];
} SpaceNoise;

static void noise_deal(SpaceNoise *noise, double seed) {
	Rng rng = rng_make(seed * 48271 + 11);
	for (int i = 0; i < SIDE; i++) noise->dealt[i] = (uint8_t)i;
	for (int i = SIDE - 1; i > 0; i--) {
		int k = (int)(rng_next(&rng) * (i + 1));
		uint8_t kept = noise->dealt[i];
		noise->dealt[i] = noise->dealt[k];
		noise->dealt[k] = kept;
	}
	memcpy(noise->dealt + SIDE, noise->dealt, SIDE);
}

/* How far a place lies along the way one of twelve corners leans. */
static double lean_of(int corner, double x, double y, double z) {
	int way = corner % 12;
	double u = way < 8 ? x : y, v = way < 4 ? y : way == 8 || way == 9 ? x : z;
	return (way & 1 ? -u : u) + (way & 2 ? -v : v);
}

static double fade(double t) { return t * t * t * (t * (t * 6 - 15) + 10); }

/* Which square of the noise a whole number is in, however large it is. */
static int square_of(double whole) {
	int square = (int)fmod(whole, SIDE);
	return square < 0 ? square + SIDE : square;
}

/* Smooth: about -1 to 1, 0 on average, its bumps 1 apart. */
static double space_noise(const SpaceNoise *noise, double x, double y, double z) {
	const uint8_t *dealt = noise->dealt;
	double fx = floor(x), fy = floor(y), fz = floor(z);
	int ix = square_of(fx), iy = square_of(fy), iz = square_of(fz);
	double dx = x - fx, dy = y - fy, dz = z - fz, tx = fade(dx), ty = fade(dy);
	int a = dealt[ix] + iy, b = dealt[ix + 1] + iy;
	int aa = dealt[a] + iz, ab = dealt[a + 1] + iz, ba = dealt[b] + iz, bb = dealt[b + 1] + iz;
	double near = mixed(mixed(lean_of(dealt[aa], dx, dy, dz), lean_of(dealt[ba], dx - 1, dy, dz), tx),
		mixed(lean_of(dealt[ab], dx, dy - 1, dz), lean_of(dealt[bb], dx - 1, dy - 1, dz), tx), ty);
	double far = mixed(mixed(lean_of(dealt[aa + 1], dx, dy, dz - 1), lean_of(dealt[ba + 1], dx - 1, dy, dz - 1), tx),
		mixed(lean_of(dealt[ab + 1], dx, dy - 1, dz - 1), lean_of(dealt[bb + 1], dx - 1, dy - 1, dz - 1), tx), ty);
	return mixed(near, far, fade(dz));
}

/* --- How the land lies in the box --- */

typedef struct {
	double width, height, shorter, left, right, top, bottom;
	double far; /* how many times as far off the back is as the front */
} View;

static View view_of(const Maker *m) {
	const Ridgelines *r = &m->p->ridgelines;
	View view = {.width = m->w, .height = m->h, .shorter = fmin(m->w, m->h), .left = r->room_beside * m->w,
		.right = m->w - r->room_beside * m->w, .top = r->room_above * m->h, .far = pow(4, r->depth)};
	view.bottom = fmax(m->h - r->room_below * m->h, view.top + m->h * 0.05);
	return view;
}

static double distance_at(const View *view, double along) { return view->far - (view->far - 1) * along; }

/* How large things are there: 1 a little past halfway to the front. */
static double scale_at(const View *view, double along) { return distance_at(view, 0.55) / distance_at(view, along); }

/* How far to the front a place down the land is. */
static double along_at(const View *view, double down) { return down * view->far / (1 + down * (view->far - 1)); }

/* In Waves the lines stay where they are, each with waves running along it. */
static bool is_waved(const Pattern *p) { return p->variant == LAND_WAVES; }

/* Massif and Crater are a plain that only their landforms rise from. */
static bool is_plain(const Pattern *p) { return p->variant == LAND_MASSIF || p->variant == LAND_CRATER; }

#define LEAST_TALL 0.12 /* the tallest thing on a land is taken to be this at least */

/* How high the highest can be: colours go by it. */
static double tallest_of(const Pattern *p) {
	double tallest = is_plain(p) ? LEAST_TALL : p->height;
	for (int i = 0; i < p->ridgelines.landform_count; i++) tallest = fmax(tallest, fabs(p->ridgelines.landforms[i].height));
	return tallest > 0 ? tallest : LEAST_TALL;
}

/* --- What's put on it --- */

typedef struct {
	double turn, out, high, wide;
} Summit;

/* A landform as it stands at a moment of a flight. */
typedef struct {
	const Landform *form;
	Summit summits[4]; /* lower ones round its highest */
	double apart;      /* how far off in the land's roughness it takes its own */
	double x, down;    /* its middle, across in px and how far down the land */
	double half, reach; /* half its width, in px, and how far it reaches down the land */
	double risen;      /* one comes up out of the flat at the horizon */
} Standing;

/* The number at the end of its name, which its shape is thrown by, or one made from the name. */
static double number_of_id(const char *id) {
	size_t at = strlen(id);
	while (at > 0 && isdigit((unsigned char)id[at - 1])) at--;
	return id[at] ? number_at(id + at, NULL) : seed_of_text("", id, 2147483647u) % 1000;
}

static void throw_shape(Standing *one, double seed) {
	double number = number_of_id(one->form->id);
	Rng rng = rng_make((seed + (number - 1) * 131) * 7919 + 5);
	for (int i = 0; i < 4; i++) {
		one->summits[i].turn = rng_next(&rng) * TAU;
		one->summits[i].out = 0.35 + rng_next(&rng) * 0.45;
		one->summits[i].high = 0.3 + rng_next(&rng) * 0.45;
		one->summits[i].wide = 0.3 + rng_next(&rng) * 0.3;
	}
	one->apart = (number - 1) * 23.7;
}

#define FOOT 0.004 /* lower than this, as a share of its height, a landform is as good as flat */

/* How high a mountain is at a place, 1 at its summit: falling away slower and slower. */
static double mountain_at(const Standing *one, double x, double y) {
	double out = sqrt(x * x + y * y * 0.8 + 0.03) - 0.17, low = 1 - exp(-2.1 * out);
	for (int i = 0; i < 4; i++) {
		const Summit *summit = &one->summits[i];
		double sx = (x - cos(summit->turn) * summit->out) / summit->wide;
		double sy = (y - sin(summit->turn) * summit->out) / (summit->wide * 1.4);
		low *= 1 - summit->high * exp(-(sx * sx + sy * sy));
	}
	return 1 - low;
}

static double squared(double x) { return x * x; }

/* A ring of mountains, lower in front so it can be looked into, with a peak in its middle. */
static double crater_at(double x, double y) {
	double out = hypot(x, y), rim = exp(-squared((out - 0.8) / (out > 0.8 ? 0.5 : 0.22)));
	return rim * mixed(1, 0.55, smoothly(-0.4, 0.8, y)) + 0.4 * exp(-squared(out / 0.16));
}

/* How deep a valley is, 1 at its bottom: steep sides round a floor that's nearly flat. */
static double valley_at(double x, double y) {
	double out = hypot(x, y);
	return (1 - smoothly(0.2, 1.05, out)) * (1 - 0.12 * fmin(out, 1));
}

/* How far down the page a shape reaches for its width: a slim one is no long ridge seen from its end. */
static double reach_down(enum LandformShape shape, double width) {
	return (shape == LANDFORM_CRATER ? 0.133 + width * 0.667 : 0.426 + width * 0.889) * fmin(width / 0.3, 1);
}

/* What meets keeps the higher of the two and rounds the fold between them, as land does. */
static double met(double one, double other) {
	return one == 0 ? other : other == 0 ? one : cbrt(one * one * one + other * other * other);
}

/* --- The heights --- */

#define ROUGH_LAYERS 6

typedef struct {
	const Pattern *p;
	View view;
	SpaceNoise noise;
	int many;     /* lines that show at rest */
	double moved; /* how many the view has moved on */
	double further, half, size, round, wide, gain, soft, side, front, own, tallest;
	double drift[ROUGH_LAYERS][2];
	Standing standing[MOST_LANDFORMS * 3];
	int standing_count;
} Ground;

/* Where on the page a line is: how far round the land, how far down it, and how large things are. */
typedef struct {
	double turn, down, scale, wind;
	double label, along, narrower; /* which line it is, how far from the back, and how wide the land is there beside its front */
} Seen;

/* The land's roughness at a place, from 0 to about 1, without the layers too fine to draw there. */
static double rough_at(const Ground *g, double x, double y, double z, double fineness) {
	double sum = 0, whole = 0, strength = 1, sharpness = g->p->ridgelines.sharpness;
	for (int layer = 0; layer < ROUGH_LAYERS; layer++) {
		double fine = 1 << layer, kept = layer == 0 ? 1 : smoothly(1, 2.4, fineness / fine);
		if (kept <= 0 || strength < 0.004) break;
		double one = space_noise(&g->noise, x * fine + layer * 31.7 + g->drift[layer][0],
			y * fine + layer * 17.3 + g->drift[layer][1], z * fine + layer * 7.1);
		/* Rounded, or folded into a ridge, its edge the keener the sharper the land. */
		double ridge = 0.62 - (sqrt(one * one + g->soft * g->soft) - g->soft) * 2.1;
		sum += mixed(one * 1.25, ridge, sharpness) * strength * kept;
		whole += strength * kept;
		strength *= g->gain;
	}
	return clamped(0.5 + sum / whole * 0.85, 0, 1.15);
}

static double winds_at(const Ground *g, double turn) {
	return space_noise(&g->noise, 3.3, cos(turn) * 0.75 + 9, sin(turn) * 0.75) * 2.4 * g->p->ridgelines.winding;
}

/* The lie of the land, about -1 to 1: how high it is over so many peaks. */
static double lie_at(const Ground *g, double turn, double along, double wider, double from) {
	return space_noise(&g->noise, (along + g->drift[0][0] * 0.7) * wider + from,
		cos(turn) * g->wide + g->drift[0][1] * 0.7 * wider, sin(turn) * g->wide);
}

/* Each style's land: how high it is at a place, from 0 to about 1. `beside` is how far from the
 * middle: 1 is half the land's width as seen halfway down it. */
static double style_at(const Ground *g, double turn, double along, double beside, double rough) {
	const Ridgelines *r = &g->p->ridgelines;
	double spread = r->spread;
	switch (g->p->variant) {
	case LAND_RANGE: {
		/* Mountains side by side from edge to edge, with passes and plains between. */
		double over = lie_at(g, turn, along, 0.34, 50) + lie_at(g, turn, along, 0.8, 20) * 0.4 - (0.35 - spread * 0.95);
		double high = 1 - exp(-2.2 * fmax(over, 0));
		return (0.1 + 1.05 * smoothly(0, 0.3, over) * high) * rough;
	}
	case LAND_ISLANDS: {
		/* Whatever rises over the sea's level, highest far from its shore; the rest is sea, and flat. */
		double over = lie_at(g, turn, along, 0.42, 80) * 1.3 - (0.6 - spread * 0.95);
		double inland = 1 - exp(-2.6 * fmax(over, 0));
		return smoothly(0, 0.3, over) * (0.12 + inland * 0.85) * (0.12 + 1.05 * rough);
	}
	case LAND_DUNES: {
		/* Long waves, slow up one side and quick down the other, their crests running off to one side. */
		double phase = along * 1.9 + g->side * turn * 2 + lie_at(g, turn, along, 0.35, 0) * 2.2;
		double wave = 0.5 + 0.5 * sin(phase + 0.75 * sin(phase + 0.4));
		double tall = 0.35 + 0.65 * smoothly(0.25 - spread * 0.9, 0.7 - spread * 0.5, lie_at(g, turn, along, 0.3, 40));
		return tall * pow(wave, 1.1 + r->sharpness) * 0.62 + (rough - 0.5) * 0.16 * g->p->stray;
	}
	default: {
		/* A flat floor that winds between two heights. */
		double floor = 0.05 + 0.5 * (1 - spread);
		return smoothly(floor, floor + 0.75, fabs(beside)) * (0.3 + 0.8 * rough);
	}
	}
}

/* A landform at rest, and as many times as it's in sight while a flight goes over the land. */
static void stand(Ground *g, const Landform *form, double wound) {
	const View *view = &g->view;
	double gap = 1.0 / fmax(g->many - 1, 1), round = (g->many + 1) * gap, middle = view->width / 2;
	Standing one = {.form = form, .x = form->x * view->width, .risen = 1};
	throw_shape(&one, g->p->seed);
	/* One put in the sky stands on the horizon. */
	one.down = clamped((form->y * view->height - view->top) / (view->bottom - view->top), 0, 1);
	double along = g->many == 1 ? 0.5 : along_at(view, one.down), scale = scale_at(view, along);
	/* At least as long as the lines are apart there, or it would come and go between two. */
	double between = view->far / squared(distance_at(view, along)) * gap;
	one.reach = hypot(reach_down(form->shape, form->width), between * 2.2);
	one.half = form->width * (view->right - view->left) / 2;
	if (is_plain(g->p) || g->many == 1 || g->moved == 0) {
		g->standing[g->standing_count++] = one;
		return;
	}
	/* It comes up at the horizon, and is let go of once it's under the front. */
	double rises = fmin(0, along - 0.15), rises_to = fmin(0.15, along), goes = fmax(1, along), goes_to = fmin(goes + 0.3, along + round);
	double now = wrapped(along + g->moved * gap, round);
	for (int i = -1; i <= 1; i++) {
		double at = now + i * round;
		Standing here = one;
		here.risen = (at >= rises_to ? 1 : smoothly(rises, rises_to, at)) * (at <= goes ? 1 : 1 - smoothly(goes, goes_to, at));
		if (here.risen == 0) continue;
		double nearest = fmin(at, 1.25), there = fmax(distance_at(view, nearest), 0.4), grown = distance_at(view, along) / there;
		here.x = middle + ((one.x - middle) / scale + wound * g->p->size) * scale * grown;
		here.down = nearest / there;
		here.half *= grown;
		here.reach *= grown * grown;
		g->standing[g->standing_count++] = here;
	}
}

/* How high a wave is at a share of its length, 1 at its crest: rounded, or pointed when sharp. */
static double crest_at(double share, double sharpness) {
	double off = sin(share * M_PI);
	return 1 - mixed(off * off, fabs(off), sharpness);
}

#define GOLDEN 0.6180339887498949 /* how far on each line's pace is from the last one's, of all there are, give or take */

/* A line in waves that add up, each highest at a place of its own on the land and rolling along the lines or at an
 * angle to them: gives the heights they make, and how they swell all through, from 0 to about 1, which what stands
 * on the land is made of. All the waves of a line go by its one pace, a whole number of lengths for each turn, and
 * never near that of the line beside it; once a turn all the lines are in step. */
static double *wave_heights(Arena *arena, const Ground *g, const Places *places, const Seen *seen, double *heights) {
	const Ridgelines *r = &g->p->ridgelines;
	double *swells = arena_alloc(arena, ((size_t)places->count + 1) * sizeof(double)), whole = 0;
	struct {
		double height, length, shift, middle, across, down, x, wide, taken;
	} own[MOST_LINE_WAVES];
	Rng rng = rng_make((double)g->p->seed * 131 + seen->label * 7919 + 17);
	double strays = wrapped(seen->label * GOLDEN + rng_next(&rng) * 0.2, 1) * 2 - 1;
	/* How many lines are about alike: a few at least, or nearly all of them. */
	double alike = 1.4 * pow(fmax(g->many, 4) / 3, r->likeness);
	double longer = space_noise(&g->noise, 5.47, seen->label / alike + 0.17, r->land_shift * 2.3 + 8.4);
	double tall = space_noise(&g->noise, 41.3 + g->drift[0][0], seen->label / (alike * 1.8) + g->drift[0][1], r->land_shift * 2.3 + 1.7);
	double since = wrapped(g->p->finish.flow_shift, 1) - r->in_step_at, reach = 0.26 + r->spread * 0.95;
	double apart = g->size * seen->scale, broad = g->half * seen->narrower;
	const LineWave *first = NULL;
	bool together = true; /* all in one place */
	int count = 0;
	for (int k = 0; k < r->wave_count; k++) whole += r->waves[k].height;
	for (int k = 0; k < r->wave_count; k++) {
		const LineWave *wave = &r->waves[k];
		/* With all of them flat, what stands on the land still runs in them. */
		if (whole > 0 && wave->height <= 0) continue;
		if (!first) first = wave;
		together &= wave->x == first->x && wave->y == first->y && wave->width == first->width && wave->depth == first->depth;
		/* Whole numbers of lengths, or the line wouldn't be back where it was after a turn. */
		double turns = wave->turns + js_round(wave->turns * 0.75 * r->wave_drift * strays), angle = wave->angle * (M_PI / 180);
		double far = g->many == 1 ? 0 : (seen->along - wave->y) * (2 * g->half / g->size), y = wave->y;
		own[count].height = whole > 0 ? wave->height / whole : 1.0 / r->wave_count;
		own[count].length = wave->length * (1 + longer * 0.6 * (1 - r->likeness * 0.6));
		own[count].shift = wave->place - wrapped(turns * since, 1);
		own[count].x = 2 * wave->x - 1;
		own[count].middle = own[count].x * (broad / apart);
		own[count].across = cos(angle);
		own[count].down = sin(angle) * far;
		own[count].wide = reach * wave->width;
		own[count++].taken = g->many == 1 ? 1 :
			smoothly(y - 0.44 * wave->depth, y, seen->along) * (1 - smoothly(y, y + 0.6 * wave->depth, seen->along));
	}
	double high = clamped(0.86 + tall * 0.75, 0.25, 1.25), level = whole / USUAL_HEIGHT;
	double y = cos(seen->turn) * g->round, z = sin(seen->turn) * g->round + 5.3;
	for (int i = 0; i <= places->count; i++) {
		double off = places->xs[i] - g->view.width / 2, along = off / apart + seen->wind, sum = 0, taken = 0, most = 0;
		double rough = g->p->stray > 0 ? rough_at(g, along, y, z, apart / places->finest) : 0.5;
		rough = (rough - 0.5) * 0.5 * g->p->stray;
		for (int k = 0; k < count; k++) {
			double crest = own[k].height * crest_at(((along - own[k].middle) * own[k].across + own[k].down) / own[k].length + own[k].shift, r->sharpness);
			double share = own[k].taken * exp(-2.4 * squared((off / broad - own[k].x) / own[k].wide));
			sum += crest;
			taken += crest * share;
			most = fmax(most, share);
		}
		double swell = high * fmax(sum * 1.15 + rough, 0);
		swells[i] = count ? swell : 1;
		heights[i] = g->own * (together ? swell * most : high * fmax(taken * 1.15 + rough * most, 0)) * level;
	}
	return swells;
}

#define WAVES_IN_VALLEY 0.7 /* how much of a valley's depth the crests of the waves in it fill at the most */

/* Puts the landforms on a line's heights. `swells` are the line's own waves, if it has any. */
static void raise(Arena *arena, const Ground *g, const Places *places, const Seen *seen, const double *swells, double *heights) {
	if (!g->standing_count) return;
	const View *view = &g->view;
	int count = places->count + 1;
	double gap = 1.0 / fmax(g->many - 1, 1), apart = g->size * seen->scale;
	/* The horizon stays level over a valley: a flight's next line comes in flat there. */
	double sinks = g->many == 1 ? 1 : smoothly(gap, gap * 2 + 0.12, along_at(view, seen->down));
	double *ups = arena_alloc(arena, (size_t)count * sizeof(double)), *downs = arena_alloc(arena, (size_t)count * sizeof(double));
	/* Its peaks stay as they are while the land is looked at farther on. */
	double line_y = cos(seen->turn - g->further) * g->round, line_z = sin(seen->turn - g->further) * g->round;
	for (int k = 0; k < g->standing_count; k++) {
		const Standing *one = &g->standing[k];
		double height = one->form->height, waved = one->form->wave_share, y = (seen->down - one->down) * 2 / one->reach;
		bool valley = height < 0, crater = one->form->shape == LANDFORM_CRATER && !valley;
		/* Past here it's flat, whatever is across. */
		if (fabs(y) > 3.4 || (valley && fabs(y) > 1.05)) continue;
		double high = height * one->risen / g->tallest * (valley ? sinks : 1);
		for (int i = 0; i < count; i++) {
			double across = (places->xs[i] - one->x) / one->half;
			if (fabs(across) > 3) continue;
			double share = valley ? valley_at(across, y) : (crater ? crater_at(across, y) : mountain_at(one, across, y)) - FOOT;
			if (share <= 0) continue;
			/* Low on its foot, what's fine about it is too small to see, and most of it is foot. */
			double fine = apart / places->finest * fmin(fabs(high) * share * 9, 1);
			double rough = rough_at(g, (places->xs[i] - one->x) / apart + seen->wind + one->apart, line_y, line_z, fine);
			if (valley) {
				double deep = -high * share * (0.8 + 0.3 * rough);
				if (swells) {
					/* The waves run on through it, or lie down in it. */
					deep *= 1 - waved * clamped(swells[i], 0, 1) * WAVES_IN_VALLEY;
					heights[i] *= 1 - (1 - waved) * fmin(share * 2, 1);
				}
				downs[i] = met(downs[i], deep);
				continue;
			}
			/* What's inside a crater's ring isn't the land's any more. */
			if (crater)
				heights[i] *= 1 - (1 - smoothly(0.45, 0.85, hypot(across, y))) * fmin(height * one->risen / LEAST_TALL, 1);
			double steepness = crater ? 0.35 + 0.65 * rough : 0.25 + 0.95 * rough;
			ups[i] = met(ups[i], high * share * steepness * (swells ? mixed(1, swells[i], waved) : 1));
		}
	}
	for (int i = 0; i < count; i++) heights[i] = met(ups[i], fmax(heights[i], 0)) + fmin(heights[i], 0) - downs[i];
}

static Ground *ground_make(Maker *m, int many, double moved) {
	static const double paces[ROUGH_LAYERS] = {1, -1, 2, -3, 2, -1};
	const Pattern *p = m->p;
	const Ridgelines *r = &p->ridgelines;
	Ground *g = arena_alloc(m->arena, sizeof *g);
	g->p = p;
	g->view = view_of(m);
	g->many = many;
	g->moved = moved;
	noise_deal(&g->noise, p->seed);
	/* How the dunes run comes after sixteen others of a seed's throws. */
	Rng rng = rng_make((double)p->seed * 7919 + 5);
	for (int i = 0; i < 16; i++) rng_next(&rng);
	g->side = rng_next(&rng) < 0.5 ? -1 : 1;
	g->further = is_plain(p) ? 0 : r->land_shift;
	g->half = (g->view.right - g->view.left) / 2;
	g->size = fmax(p->size, 2);
	/* How far round the cylinder a turn goes: little for lines much alike, far for each its own. */
	g->round = 0.55 * pow(18, 1 - r->likeness);
	g->wide = fmin(g->round, 0.9);
	g->gain = 0.62 * pow(p->stray, 0.8);
	g->soft = 0.09 * (1 - r->sharpness);
	g->tallest = tallest_of(p);
	g->own = p->height / g->tallest;
	/* Drifting, each layer goes round a circle of its own at a whole pace, back at a whole turn. */
	double drift = wrapped(p->finish.field_shift, 1), reach = drift == 0 ? 0 : p->finish.field_reach;
	for (int layer = 0; layer < ROUGH_LAYERS; layer++) {
		double start = layer * 1.9, angle = start + TAU * paces[layer] * drift;
		g->drift[layer][0] = reach * (cos(angle) - cos(start));
		g->drift[layer][1] = reach * (sin(angle) - sin(start));
	}
	g->front = wrapped(-moved, many + 1) / (many + 1) * TAU;
	double wound = winds_at(g, g->front + g->further) - winds_at(g, g->further);
	for (int i = 0; i < r->landform_count; i++)
		if (r->landforms[i].height != 0) stand(g, &r->landforms[i], wound);
	return g;
}

static double *heights_at(Arena *arena, const Ground *g, const Places *places, const Seen *seen) {
	double *heights = arena_alloc(arena, ((size_t)places->count + 1) * sizeof(double));
	double middle = g->view.width / 2, apart = g->size * seen->scale;
	double y = cos(seen->turn) * g->round, z = sin(seen->turn) * g->round;
	const double *swells = is_waved(g->p) ? wave_heights(arena, g, places, seen, heights) : NULL;
	for (int i = 0; i <= places->count && !swells && !is_plain(g->p); i++) {
		double off = places->xs[i] - middle, along = off / apart + seen->wind;
		double rough = rough_at(g, along, y, z, apart / places->finest);
		heights[i] = g->own * style_at(g, seen->turn, along, off / (g->half * seen->scale) + seen->wind * 0.35, rough);
	}
	raise(arena, g, places, seen, swells, heights);
	return heights;
}

Land land_make(Maker *m) {
	const Pattern *p = m->p;
	const Ridgelines *r = &p->ridgelines;
	const View view = view_of(m);
	Land land = {.left = view.left, .right = view.right, .top = view.top, .bottom = view.bottom};
	Places *places = &land.places;
	/* A power of two, so curves can be joined two by two. */
	places->count = (int)fmin(pow(2, ceil(log2(fmax(view.width / LEAST_STEP, 8)))), MOST_PLACES);
	places->step = (view.right - view.left) / places->count;
	places->finest = fmax(view.width / places->count * 2.2, view.width * 0.004);
	places->xs = arena_alloc(m->arena, ((size_t)places->count + 1) * sizeof(double));
	for (int i = 0; i <= places->count; i++) places->xs[i] = to_hundredth(mixed(view.left, view.right, (double)i / places->count));

	/* One line more than show at rest: while the view moves on, one comes in as one goes out.
	 * Whatever is all but a whole line on counts as that. */
	int many = p->count < 1 ? 1 : p->count > MOST_LINES ? MOST_LINES : p->count, slots = many + 1;
	double travelled = is_waved(p) ? 0 : p->finish.flow_shift * slots, nearest = js_round(travelled);
	double moved = fabs(travelled - nearest) < 1e-6 ? nearest : travelled, whole = floor(moved), part = moved - whole;

	/* Where a line passes under the bottom edge: from there on it lies down unseen. Where the land
	 * ends in the picture, it runs out little by little. */
	double under = (view.height - view.top) / (view.bottom - view.top);
	double sinks_from = under >= 1 ? 0.72 : clamped(under * view.far / (1 + under * (view.far - 1)), 0.72, 0.96);
	const Ground *g = ground_make(m, many, moved);
	SpaceNoise *trembles = arena_alloc(m->arena, sizeof *trembles);
	noise_deal(trembles, (double)p->seed + 977);
	land.lines = arena_alloc(m->arena, (size_t)slots * sizeof(Ridge));
	for (int slot = part == 0 ? 1 : 0; slot <= many; slot++) {
		Ridge *line = &land.lines[land.count++];
		/* The farthest waits at the horizon while it comes in, and the nearest in front while it goes. */
		double place = slot + part, along = many == 1 ? 0.5 : clamped((place - 1) / (many - 1), 0, 1);
		double distance = distance_at(&view, along), scale = scale_at(&view, along), label = wrapped(slot - whole, slots);
		line->along = along;
		line->shown = fmin(fmin(place, slots - place), 1);
		line->base = mixed(view.top, view.bottom, along / distance);
		line->rise = g->tallest * 0.7 * view.shorter * scale;
		line->gap = many == 1 ? view.shorter : (view.bottom - view.top) * view.far / squared(distance) / (many - 1);
		/* It comes up out of the flat at the back, and lies down again before it goes in front. */
		double lifted = many == 1 ? 1 :
			smoothly(-2.0 / many, 0.1, along) * fmin(place, 1) * (is_waved(p) ? 1 : 1 - smoothly(sinks_from, 1, along));
		Seen seen = {.turn = label / slots * TAU + g->further, .down = along / distance, .scale = scale, .label = label, .along = along};
		seen.narrower = mixed(r->back_width, 1, seen.down);
		double cut = r->back_width == 1 ? 0 : (1 - seen.narrower) / 2 * places->count;
		line->span = (Stretch){cut, places->count - cut};
		seen.wind = winds_at(g, seen.turn) - winds_at(g, g->front + g->further);
		line->heights = heights_at(m->arena, g, places, &seen);
		line->ys = arena_alloc(m->arena, ((size_t)places->count + 1) * sizeof(double));
		double swing = r->tremble * view.shorter * 0.014 * scale * line->shown;
		double apart = fmax(clamped(p->size * 0.45, view.shorter * 0.015, view.shorter * 0.09) * scale, places->finest * 2);
		for (int i = 0; i <= places->count; i++) {
			double at = (places->xs[i] - view.width / 2) / apart;
			double tremble = swing == 0 ? 0 : space_noise(trembles, at, label * 5.37 + 0.5, 0.5) +
				0.5 * space_noise(trembles, at * 2.3, label * 5.37 + 0.5, 9.5);
			line->heights[i] *= lifted;
			double off = 2.0 * i / places->count - 1, bowed = r->horizon_curve * off * off * view.height * 0.25;
			line->ys[i] = line->base + bowed - line->heights[i] * line->rise - tremble * swing;
		}
		line->crossing = view.width * 0.5 - seen.wind * p->size * scale;
		line->apart = (view.right - view.left) / fmax(r->cross_line_count, 1) * scale;
	}
	return land;
}
