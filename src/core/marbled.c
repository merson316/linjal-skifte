/* The program is built without this to be small, which takes this twice the time. */
#pragma GCC optimize("tree-sra")

#include "marbled.h"

#include <emmintrin.h>
#include <math.h>

/* A marbled sheet a pixel at a time, a port of Linjal's marbledShader.ts and inkAt.ts for four places at once, in what every
 * x64 processor has. */

#define TAU 6.283185f
#define HOLLOW_LINE 0.005f /* how thick the edge of a hollow ink is, in units */
#define ENOUGH 0.004f      /* less than this that's still to be seen isn't looked for */
#define NEAR_EDGE 1.25f    /* so many pixels from an edge, a pixel is looked at in more places */
#define STREAKED (1 / 64.0f) /* and in the most, where ink is drawn out thinner than a pixel, or near it */
#define FADED 5.5f         /* so many times its width from an edge, what's darkened or lit there has worn off */
#define APART 0.12f        /* looks that are no further apart than this need no more */
#define ALIKE 0.012f       /* nor does a pixel with no edge near that its neighbours look like, so far */
enum { LANES = 4, LOOKS = 4, MORE_LOOKS = 4, BLOCK = 32 };

typedef float Four __attribute__((vector_size(16)));
typedef int32_t Ints __attribute__((vector_size(16)));
typedef uint32_t Bits __attribute__((vector_size(16)));

#define ALL(x) ((Four){x, x, x, x})
#define INLINE static inline __attribute__((always_inline))
INLINE Four root(Four x) { return (Four)_mm_sqrt_ps((__m128)x); }
INLINE Four least(Four a, Four b) { return (Four)_mm_min_ps((__m128)a, (__m128)b); }
INLINE Four most(Four a, Four b) { return (Four)_mm_max_ps((__m128)a, (__m128)b); }
INLINE Four where(Ints is, Four yes, Four no) { return (Four)((is & (Ints)yes) | (~is & (Ints)no)); }
INLINE Four only(Ints is, Four x) { return (Four)(is & (Ints)x); }
INLINE bool any(Ints is) { return _mm_movemask_ps((__m128)is) != 0; }
INLINE Four size_of(Four x) { return (Four)((Ints)x & 0x7fffffff); }
INLINE Ints whole(Four x) { return (Ints)_mm_cvttps_epi32((__m128)x); }
INLINE Four real(Ints x) { return (Four)_mm_cvtepi32_ps((__m128i)x); }
INLINE Four under(Four x) {
	const Four cut = real(whole(x));
	return cut - only(cut > x, ALL(1.0f));
}
INLINE Four within(Four x, float low, float high) { return least(most(x, ALL(low)), ALL(high)); }
INLINE Four mixed(Four a, Four b, Four share) { return a + (b - a) * share; }

/* 2 to a power. */
static Four power_of_two(Four x) {
	x = within(x, -120, 120);
	const Four down = under(x), f = x - down;
	const Four part = 1 + f * (0.6931472f + f * (0.2402265f + f * (0.05550411f + f * (0.009618129f + f * 0.00133336f))));
	return (Four)((Ints)part + (whole(down) << 23));
}
INLINE Four exp_of(Four x) { return power_of_two(x * 1.442695f); }
/* e to minus this, which is 0 or more. */
INLINE Four faded(Four x) {
	x = least(x * 1.442695f, ALL(120));
	const Ints down = whole(x);
	const Four f = x - real(down);
	return (Four)((Ints)(1 - f * (0.6931394f - f * (0.2400981f - f * (0.05471836f - f * 0.007756957f)))) - (down << 23));
}

static Four log_two(Four x) {
	const Four m = (Four)(((Ints)x & 0x7fffff) | 0x3f800000), t = (m - 1) / (m + 1), s = t * t;
	return real(((Ints)x >> 23) - 127) + 2.885390f * t * (1 + s * (0.3333333f + s * (0.2f + s * 0.1428571f)));
}

/* The sine of so many turns. */
static Four sine(Four turns) {
	Four t = turns - under(turns + 0.5f);
	t = where(size_of(t) > 0.25f, where(t < 0, ALL(-0.5f), ALL(0.5f)) - t, t);
	const Four x = t * TAU, s = x * x;
	return x * (1 + s * (-0.1666667f + s * (0.008333333f + s * (-0.0001984127f + s * (2.755732e-6f - s * 2.505211e-8f)))));
}

/* Whole numbers mixed up, the same as on every graphics card. */
INLINE Four mixed_up(Bits x, Bits y, uint32_t seed) {
	Bits h = x * 374761393u + y * 668265263u + seed * 2147483647u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return real((Ints)((h ^ (h >> 16)) >> 8)) / 16777216.0f;
}

/* From 0 to 1, patches in patches: how little ink the paper took there. */
static Four uneven_at(Four x, Four y, int seed) {
	Four sum = ALL(0);
	float share = 0.5f;
	for (int k = 0; k < 5; k++, share /= 2) {
		const Four left = under(x), top = under(y);
		Four u = x - left, v = y - top;
		u = u * u * (3 - 2 * u), v = v * v * (3 - 2 * v);
		const Bits i = (Bits)whole(left), j = (Bits)whole(top);
		const uint32_t own = (uint32_t)(seed + k);
		sum += share * mixed(mixed(mixed_up(i, j, own), mixed_up(i + 1, j, own), u), mixed(mixed_up(i, j + 1, own), mixed_up(i + 1, j + 1, own), u), v);
		const Four was = x;
		x = x * 1.68f - y * 1.26f + 3.7f, y = was * 1.26f + y * 1.68f + 1.3f;
	}
	return sum / 0.96875f;
}

/* Four places on their way back, and how they move as the ones looked at go right and down. */
typedef struct {
	Four x, y, xx, yx, xy, yy;
} Places;

/* Moves them by a map whose own changes are known. */
INLINE void change(Places *at, Four a, Four b, Four c, Four d) {
	const Four xx = at->xx, xy = at->xy;
	at->xx = a * xx + b * at->yx, at->yx = c * xx + d * at->yx;
	at->xy = a * xy + b * at->yy, at->yy = c * xy + d * at->yy;
}

INLINE Four spread(const Places *at) { return root((at->xx * at->xx + at->yx * at->yx + at->xy * at->xy + at->yy * at->yy) * 0.5f); }

/* Along one way, by as much as how far across it they lie says. */
INLINE void slide(Places *at, float a, float b, Four by, Four slope) {
	at->x += a * by, at->y += b * by;
	const Four x = (a * at->yx - b * at->xx) * slope, y = (a * at->yy - b * at->xy) * slope;
	at->xx += a * x, at->yx += b * x, at->xy += a * y, at->yy += b * y;
}

static void undo_comb(Places *at, const InkStep *s) {
	const float a = s->n[1], b = s->n[2], spacing = s->n[3], pull = s->n[5], grip = s->n[6];
	const Four teeth = (a * at->y - b * at->x - s->n[4]) / spacing, h = (teeth - under(teeth) - 0.5f) * 2;
	if (grip < 0.02f) {
		slide(at, a, b, pull * (h * h - 0.5f), pull * 4 * h / spacing);
		return;
	}
	const Four up = exp_of(grip * h), down = 1 / up;
	slide(at, a, b, pull * (((up + down) * 0.5f - 1) * s->ready[0] - 0.5f), pull * grip * (up - down) * s->ready[0] / spacing);
}

static void undo_ripple(Places *at, const InkStep *s) {
	const float a = s->n[1], b = s->n[2], height = s->n[3], length = s->n[4];
	const Four turn = (a * at->y - b * at->x) / length + s->n[5];
	slide(at, a, b, height * sine(turn), height * TAU / length * sine(turn + 0.25f));
}

static void undo_swirl(Places *at, const InkStep *s) {
	const float reach = s->n[3], turn = s->n[4];
	const Four px = at->x - s->n[1], py = at->y - s->n[2], far = root(px * px + py * py);
	const Ints felt = far < reach;
	if (!any(felt)) return;
	const Four left = only(felt, 1 - far / reach), turns = turn / TAU * left * left, c = sine(turns + 0.25f), n = sine(turns);
	const Four qx = px * c - py * n, qy = px * n + py * c, by = only(far > 1e-6f, -2 * turn * left / (reach * most(far, ALL(1e-6f))));
	at->x = where(felt, s->n[1] + qx, at->x), at->y = where(felt, s->n[2] + qy, at->y);
	change(at, where(felt, c - qy * by * px, ALL(1)), only(felt, -n - qy * by * py), only(felt, n + qx * by * px), where(felt, c + qx * by * py, ALL(1)));
}

/* A push: a stream along with it, and back again to either side, so no ink is made or lost. */
static void undo_push(Places *at, const InkStep *s) {
	const float c = s->n[3], d = s->n[4], e = s->n[5], blunt = c * (float)PUSH_BLUNT, end = s->n[6] * (float)PUSH_LEFT;
	const Four px = at->x - s->n[1], py = at->y - s->n[2], far = root(px * px + py * py + blunt * blunt);
	const Ints felt = far <= c * (float)PUSH_FELT;
	if (!any(felt)) return;
	const Four ahead = d * px + e * py, aside = d * py - e * px, pushed = s->n[6] * exp_of((blunt - far) / c);
	/* Both it and how it changes are nothing where it ends, so no seam shows. */
	const Four g = pushed - end * (1 + (float)PUSH_FELT - far / c), k = (end - pushed) / (c * far);
	const Four forward = only(felt, g + k * aside * aside), side = only(felt, -k * ahead * aside);
	/* How those change with a step ahead and a step aside. */
	const Four fade = (pushed / (c * c) - k) / (far * far), ka = fade * ahead, kb = fade * aside;
	const Four fa = only(felt, k * ahead + ka * aside * aside), fb = only(felt, 3 * k * aside + kb * aside * aside);
	const Four sa = only(felt, -(ka * ahead * aside + k * aside)), sb = only(felt, -(kb * ahead * aside + k * ahead));
	/* Turned from the push's own way to the sheet's. */
	const Four xa = d * fa - e * sa, ya = e * fa + d * sa, xb = d * fb - e * sb, yb = e * fb + d * sb;
	at->x += d * forward - e * side, at->y += e * forward + d * side;
	change(at, 1 + xa * d - xb * e, xa * e + xb * d, ya * d - yb * e, 1 + ya * e + yb * d);
}

typedef struct {
	Four color[3];
	Ints edge;    /* whether one is near */
	Four stretch; /* how many times further apart a pixel's two sides lay on the water before it was combed */
} Looked;

static void look(const Marbled *ink, Four x, Four y, float pixel, Looked *out) {
	const Four start_x = x, start_y = y;
	if (ink->slices) {
		const Four strip = under(within((y / ink->half[1] + 1) * 0.5f, 0, 0.99999f) * (float)ink->slices);
		x += (mixed_up((Bits)whole(strip), (Bits){7, 7, 7, 7}, (uint32_t)ink->seed) - 0.5f) * 2 * ink->slid;
		/* What slides in from outside is the sheet again. */
		const Four far = size_of(x), back = 2 * ink->half[0] - far;
		x = where(far > ink->half[0], where(x < 0, -back, back), x);
	}
	Places at = {x, y, ALL(1), ALL(0), ALL(0), ALL(1)}, before = at;
	if (ink->folds[0]) at.xx = where(x > 0, ALL(-1), ALL(1)), at.x *= at.xx;
	if (ink->folds[1]) at.yy = where(y > 0, ALL(-1), ALL(1)), at.y *= at.yy;
	const float wide = pixel + ink->bleed, near = pixel * NEAR_EDGE;
	const bool bleeds = ink->bleed > 0, rims = ink->rim[0] > 0, lit = ink->relief[0] > 0;
	const float rim_each = 1 / ink->rim[1], relief_each = 1 / ink->relief[1];
	const Four hollow_cover = ALL(fminf(fmaxf(1 - ink->bleed * 40, 0), 1));
	Four color[3] = {ALL(0), ALL(0), ALL(0)}, left = ALL(1), rim = ALL(1), light = ALL(0), stretch = ALL(1), last = ALL(1);
	Ints going = {-1, -1, -1, -1}, edge = {0};
	/* From further than this off an edge, there's nothing of it. */
	const float at_edge = fmaxf(wide, near), felt = fmaxf(at_edge, fmaxf(rims ? ink->rim[1] * FADED : 0, lit ? ink->relief[1] * FADED : 0)), felt_twice = felt * felt * 2;
	for (const InkStep *s = ink->steps, *end = s + ink->count; s < end; s++) {
		const int kind = (int)s->n[0];
		Four off, grow_x, grow_y, flat; /* the last is one over how fast the way to the edge grows from pixel to pixel */
		Ints in;
		if (kind == INK_DROP) {
			const float radius = s->n[3] * s->n[3];
			const Four px = at.x - s->n[1], py = at.y - s->n[2], far_far = most(px * px + py * py, ALL(1e-14f));
			grow_x = px * at.xx + py * at.yx, grow_y = px * at.xy + py * at.yy;
			const Four grow = grow_x * grow_x + grow_y * grow_y, deep = far_far - radius;
			in = far_far <= radius;
			/* No roots yet, which take longest: most drops are too far from most places to do anything there but push them. */
			const bool is_near = any(going & (in | (deep * deep * far_far < felt_twice * (far_far + radius) * grow)));
			const Four share = radius / far_far, kept = most(root(most(1 - share, ALL(0))), ALL(1e-4f)), by = share / (kept * far_far);
			const Four by_x = by * grow_x, by_y = by * grow_y;
			if (is_near) {
				const Four far = root(far_far);
				flat = 1 / most(root(grow), ALL(1e-7f)), off = size_of(far - fabsf(s->n[3])) * far * flat;
			}
			const Places was = at;
			at.x = s->n[1] + px * kept, at.y = s->n[2] + py * kept;
			at.xx = at.xx * kept + px * by_x, at.yx = at.yx * kept + py * by_x;
			at.xy = at.xy * kept + px * by_y, at.yy = at.yy * kept + py * by_y;
			if (!is_near) continue;
			before = was;
		} else if (kind == INK_BAND) {
			const float a = s->ready[0], b = s->ready[1];
			const Four across = a * at.x + b * at.y - s->n[2], side = where(across < 0, ALL(-1), ALL(1)), deep = size_of(across) - s->n[3];
			grow_x = side * (a * at.xx + b * at.yx), grow_y = side * (a * at.xy + b * at.yy);
			flat = 1 / most(root(grow_x * grow_x + grow_y * grow_y), ALL(1e-7f));
			off = size_of(deep) * flat, in = deep <= 0, before = at;
			if (!any(going & (in | (off < felt)))) continue;
		} else {
			if (kind == INK_PASS_OVER) {
				const Four dx = at.x - s->n[1], dy = at.y - s->n[2];
				if (!any(going & (dx * dx + dy * dy <= s->n[3] * s->n[3]))) s += (int)s->n[4];
			} else if (kind == INK_COMB) undo_comb(&at, s);
			else if (kind == INK_RIPPLE) undo_ripple(&at, s);
			else if (kind == INK_SWIRL) undo_swirl(&at, s);
			else undo_push(&at, s);
			continue;
		}
		in &= going;
		if (rims) rim *= 1 - only(going, faded(off * rim_each));
		if (lit) {
			const Four shines = only(going, (grow_x * ink->light[0] + grow_y * ink->light[1]) * flat * faded(off * relief_each));
			light -= where(in, -shines, shines);
		}
		/* Most only darken or light it from further off. */
		if (!any(in | (going & (off < at_edge)))) continue;
		const bool is_hollow = kind == INK_DROP && s->n[3] < 0;
		edge |= going & (off < near);
		Four cover = only(off < wide, 1 - off / wide);
		if (bleeds) cover *= cover;
		if (is_hollow) cover *= hollow_cover;
		const Four full = is_hollow ? within((HOLLOW_LINE - off) / pixel + 0.5f, 0, 1) : ALL(1), shows = only(going, where(in, full, cover)) * left;
		for (int c = 0; c < 3; c++) color[c] += s->n[4 + c] * shows;
		left -= shows;
		if (any(in)) stretch = where(in, spread(&before), stretch);
		const Ints stays = going & (left > ENOUGH) & (kind == INK_DROP ? ~in : going);
		if (any(going ^ stays)) {
			last = where(going & ~stays, spread(&before), last);
			going = stays;
			if (!any(going)) break;
		}
	}
	out->stretch = where(going, spread(&at), last), out->edge = edge;
	const Four drawn = 1 - left;
	Four pale = ALL(0), dim = ALL(1), bare = ALL(0);
	if (ink->thinning > 0) pale = ink->thinning * drawn * (1 - power_of_two(-0.7f * log_two(most(stretch, ALL(1))))) * 0.9f;
	if (rims) dim = 1 - ink->rim[0] * (1 - rim) * 0.62f;
	if (ink->uneven[0] > 0) {
		const Four took = uneven_at(start_x / ink->uneven[1] + 40, start_y / ink->uneven[1] + 40, ink->seed);
		bare = ink->uneven[0] * drawn * within((took - 0.38f) * 2.6f, 0, 1) * 0.85f;
	}
	const Four shade = within(light, -1, 1) * ink->relief[0], cube = shade * shade * shade;
	const Four shine = only(shade > 0, 0.34f * shade + 0.5f * cube * cube), dark = where(shade > 0, ALL(1), 1 + shade * 0.5f);
	for (int c = 0; c < 3; c++) {
		Four one = color[c] + ink->water[c] * left;
		one = mixed(one, ALL(ink->water[c]), pale) * dim;
		one = mixed(one, ALL(ink->water[c]), bare);
		out->color[c] = (one + (1 - one) * shine) * dark;
	}
}

/* A pixel that's looked at in several places. */
typedef struct {
	int x, y;
	float sum[3], low[3], high[3];
	bool is_streaked;
} Closer;

typedef struct {
	const Marbled *ink;
	Vec from, across, down;
	float pixel;
} Seen;

/* So many more looks at each of some pixels, as many at once as go together. */
static void look_closer(const Seen *sheet, Closer *pixels, int count, const float (*places)[2], int looks) {
	for (int i = 0; i < count * looks; i += LANES) {
		Four x, y;
		const int some = count * looks - i < LANES ? count * looks - i : LANES;
		for (int k = 0; k < LANES; k++) {
			const int one = i + (k < some ? k : 0);
			const float *place = places[one % looks];
			const double along = pixels[one / looks].x + (double)place[0], below = pixels[one / looks].y + (double)place[1];
			x[k] = (float)(sheet->from.x + sheet->across.x * along + sheet->down.x * below), y[k] = (float)(sheet->from.y + sheet->across.y * along + sheet->down.y * below);
		}
		Looked seen;
		look(sheet->ink, x, y, sheet->pixel, &seen);
		for (int k = 0; k < some; k++) {
			Closer *to = &pixels[(i + k) / looks];
			to->is_streaked |= seen.stretch[k] * sheet->pixel > STREAKED;
			for (int c = 0; c < 3; c++) {
				const float color = seen.color[c][k];
				to->sum[c] += color, to->low[c] = fminf(to->low[c], color), to->high[c] = fmaxf(to->high[c], color);
			}
		}
	}
}

/* A block of pixels, looked at once with those round it, and again where that wasn't enough. */
static void draw_block(const Seen *sheet, const float (*places)[2], int left, int top, int width, int height, int stride, float (*out)[3]) {
	enum { ROUND = BLOCK + 2 + LANES };
	float once[BLOCK + 2][ROUND][3];
	bool is_fine[BLOCK + 2][ROUND], is_edge[BLOCK + 2][ROUND];
	for (int j = 0; j < height + 2; j++)
		for (int i = 0; i < width + 2; i += LANES) {
			Four x, y;
			for (int k = 0; k < LANES; k++) {
				const double along = left + i + k - 1, below = top + j - 1;
				x[k] = (float)(sheet->from.x + sheet->across.x * along + sheet->down.x * below), y[k] = (float)(sheet->from.y + sheet->across.y * along + sheet->down.y * below);
			}
			Looked seen;
			look(sheet->ink, x, y, sheet->pixel, &seen);
			const Ints fine = seen.edge | (seen.stretch * sheet->pixel > STREAKED);
			for (int k = 0; k < LANES; k++) {
				is_fine[j][i + k] = fine[k], is_edge[j][i + k] = seen.edge[k];
				for (int c = 0; c < 3; c++) once[j][i + k][c] = seen.color[c][k];
			}
		}
	Closer closer[BLOCK * BLOCK];
	int some = 0, streaked = 0;
	for (int j = 0; j < height; j++)
		for (int i = 0; i < width; i++) {
			const float *own = once[j + 1][i + 1], *round[4] = {once[j][i + 1], once[j + 2][i + 1], once[j + 1][i], once[j + 1][i + 2]};
			float apart = 0;
			for (int c = 0; c < 3; c++) {
				out[j * stride + i][c] = own[c];
				for (int k = 0; k < 4; k++) apart = fmaxf(apart, fabsf(own[c] - round[k][c]));
			}
			if (is_edge[j + 1][i + 1] || (is_fine[j + 1][i + 1] && apart > ALIKE)) closer[some++] = (Closer){.x = left + i, .y = top + j, .low = {9, 9, 9}, .high = {-9, -9, -9}};
		}
	look_closer(sheet, closer, some, places, LOOKS);
	for (int i = 0; i < some; i++) {
		const Closer it = closer[i];
		for (int c = 0; c < 3; c++) out[(it.y - top) * stride + it.x - left][c] = it.sum[c] / LOOKS;
		if (it.is_streaked && !sheet->ink->is_long && fmaxf(fmaxf(it.high[0] - it.low[0], it.high[1] - it.low[1]), it.high[2] - it.low[2]) > APART) closer[streaked++] = it;
	}
	look_closer(sheet, closer, streaked, places + LOOKS, MORE_LOOKS);
	for (int i = 0; i < streaked; i++)
		for (int c = 0; c < 3; c++) out[(closer[i].y - top) * stride + closer[i].x - left][c] = closer[i].sum[c] / (LOOKS + MORE_LOOKS);
}

void marbled_rows(const Marbled *ink, Vec from, Vec across, Vec down, int width, int height, float (*out)[3]) {
	/* Places spread out in a pixel, so an edge at any angle is smooth, and more of them for what's finer. */
	float places[LOOKS + MORE_LOOKS][2];
	for (int i = 0; i < LOOKS + MORE_LOOKS; i++) {
		const double k = i < LOOKS ? i + 0.5 : i - LOOKS + 0.5, x = i < LOOKS ? k / LOOKS : k * 0.7548777, y = k * (i < LOOKS ? 0.618034 : 0.5698403);
		places[i][0] = (float)(x - floor(x) - 0.5), places[i][1] = (float)(y - floor(y) - 0.5);
	}
	const int many = ink->coarse;
	const double middle = (many - 1) / 2.0;
	const Seen sheet = {ink, {from.x + (across.x + down.x) * middle, from.y + (across.y + down.y) * middle}, {across.x * many, across.y * many}, {down.x * many, down.y * many},
		(float)fmax(sqrt(fabs(across.x * down.y - across.y * down.x)) * many, 1e-5)};
	const int wide = (width + many - 1) / many, high = (height + many - 1) / many;
	for (int top = 0; top < high; top += BLOCK)
		for (int left = 0; left < wide; left += BLOCK)
			draw_block(&sheet, places, left, top, wide - left < BLOCK ? wide - left : BLOCK, high - top < BLOCK ? high - top : BLOCK, width, out + (size_t)top * width + left);
	if (many == 1) return;
	/* From the last on, as each goes no further back than where it comes from. */
	for (int y = height - 1; y >= 0; y--)
		for (int x = width - 1; x >= 0; x--)
			for (int c = 0; c < 3; c++) out[(size_t)y * width + x][c] = out[(size_t)(y / many) * width + x / many][c];
}
