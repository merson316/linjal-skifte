#include "pixel_parts.h"

/* What stands and floats in a Pixel land, each from a recipe that's drawn for the height it has in whole pixels, so a pine of six
 * pixels is a pine and not a small picture of a large one. */

static void dot(const Put *put, int x, int y, enum Ink ink) {
	if (put->is_plain && ink != INK_SNOW && ink != INK_SNOW_DIM) ink = INK_BASE;
	pen_at(&put->pen, put->x + (put->is_flipped ? -x : x), put->y - y, put->inks->of[ink]);
}

static void dots(const Put *put, int from, int to, int y, enum Ink ink) {
	for (int x = from; x <= to; x++) dot(put, x, y, ink);
}

static int height_of(const Sprite *look, int most_low) { return bigger(whole(look->tall), most_low); }

/* A pine: tiers of boughs, each wider than the last, their tips hanging out over the next. */
void draw_pine(const Put *put, const Sprite *look) {
	uint32_t seed = look->seed;
	int h = height_of(look, 2), trunk = h < 7 ? 1 : bigger(whole(h * 0.09), 1), crown = h - trunk, thick = h / 22;
	double wide = most(crown * (0.2 + chance(seed, 1, 0) * 0.07), 1);
	int tiers = bigger(whole(sqrt(crown) * 0.95), 1);
	for (int y = 0; y < trunk; y++) dots(put, -thick, thick, y, INK_DARK);
	for (int i = 0; i < crown; i++) {
		/* From the top down: `u` is how far down its own tier. */
		double down = pow((i + 0.5) / crown, 0.86) * tiers;
		int tier = floored(down);
		double u = down - tier, reach = (tier + 0.75) / tiers * wide, half = i == 0 ? 0 : reach * (0.42 + 0.62 * u);
#define LEAN(right) ((chance(seed, tier * 2 + right, 7) - 0.5) * 0.35 * reach)
		int left = -whole(most(half + LEAN(0) * u, 0)), right = whole(most(half + LEAN(1) * u, 0)), span = right - left;
		for (int x = left; x <= right; x++) {
			int lit = look->light < 0 ? x - left : right - x, far = span - lit;
			/* Snow lies on each tier's shoulders; the light on the tips that face it. */
			bool is_shoulder = u < 0.34 + 0.2 * chance(seed, x, tier + 40) || i < 2;
			enum Ink ink = span >= 3 && far < span * 0.3 && !is_shoulder ? INK_DARK : INK_BASE;
			if (lit <= span * (0.16 + 0.22 * u) && u > 0.3 && h > 7) ink = INK_LIT;
			if (look->snow > 0 && h > 4 && is_shoulder && chance(seed, tier, 90) < 0.35 + look->snow)
				ink = lit <= span * 0.6 ? INK_SNOW : INK_SNOW_DIM;
			dot(put, x, h - 1 - i, ink);
		}
	}
}

typedef struct {
	double x, y, r;
} Ball;

/* What a place in balls of leaves is, each lit on its own from above on the light's side and those in front last: 0 for none of
 * them, 1 in shade, 3 in the light. */
static int ball_at(const Ball *balls, int count, int x, int y, int light) {
	int found = 0;
	bool is_in = false;
	for (int i = 0; i < count; i++) {
		const Ball *one = &balls[i];
		is_in |= square(x - one->x) + square(y - one->y) <= square(one->r);
		double u = (x - one->x) / one->r, v = (y - one->y) / one->r;
		if (u * u + v * v > 1) continue;
		double lit = v * 0.8 + u * light * 0.55;
		found = lit > 0.34 ? 3 : lit < -0.42 ? 1 : 2;
	}
	return is_in && !found ? 2 : is_in ? found : 0;
}

/* From the left and the lowest, to the right and the highest. */
static void bounds_of(const Ball *balls, int count, int bounds[4]) {
	double box[4] = {INFINITY, INFINITY, -INFINITY, -INFINITY};
	for (int i = 0; i < count; i++) {
		box[0] = least(box[0], balls[i].x - balls[i].r);
		box[1] = least(box[1], balls[i].y - balls[i].r);
		box[2] = most(box[2], balls[i].x + balls[i].r);
		box[3] = most(box[3], balls[i].y + balls[i].r);
	}
	for (int i = 0; i < 4; i++) bounds[i] = i < 2 ? floored(box[i]) : raised(box[i]);
}

/* A broad tree: a crown of leaves on a trunk. */
void draw_leafy(const Put *put, const Sprite *look) {
	int h = height_of(look, 3), thick = h / 16, box[4];
	double r = h * 0.3;
	for (int y = 0; y < h * 0.45; y++) dots(put, -thick, thick, y, INK_DARK);
	const Ball balls[4] = {{r * 0.75, h * 0.5, r * 0.72}, {-r * 0.8, h * 0.47, r * 0.68},
		{(chance(look->seed, 3, 0) - 0.5) * r * 0.7, h - r * 0.95 - 0.5, r * 0.92}, {(chance(look->seed, 4, 0) - 0.5) * r, h * 0.52, r * 0.7}};
	bounds_of(balls, 4, box);
	for (int y = box[1]; y <= box[3]; y++)
		for (int x = box[0]; x <= box[2]; x++) {
			int at = ball_at(balls, 4, x, y, look->light);
			if (at) dot(put, x, y, at == 1 ? INK_DARK : at == 2 ? INK_BASE : look->snow > 0.3 ? INK_SNOW : INK_LIT);
		}
}

/* A palm: a trunk that leans and bends up, and fronds that arch from its top. */
void draw_palm(const Put *put, const Sprite *look) {
	uint32_t seed = look->seed;
	int h = height_of(look, 4), light = look->light;
	double lean = (chance(seed, 5, 0) < 0.5 ? -1 : 1) * h * (0.1 + chance(seed, 6, 0) * 0.22), top = h * 0.8;
#define LEANT(y) whole(lean * pow((y) / top, 1.7))
	for (int y = 0; y < top; y++) {
		int wide = (h > 26) + (y < h * 0.08 && h > 14);
		for (int x = 0; x <= wide; x++) dot(put, LEANT(y) + x, y, x == (light < 0 ? 0 : wide) && h > 16 ? INK_LIT : INK_DARK);
	}
	int cx = LEANT(top), cy = whole(top), fronds = h < 12 ? 5 : 7;
	for (int i = 0; i < fronds; i++) {
		double turn = (double)i / (fronds - 1) * (TAU / 2), ox = cos(turn), oy = sin(turn);
		double length = h * 0.34 * (0.85 + chance(seed, i, 9) * 0.3);
		int steps = raised(length * 1.5);
		for (int k = 0; k <= steps; k++) {
			double t = (double)k / steps;
			/* Up and out, then down under its own weight. */
			int x = whole(cx + ox * length * t), y = whole(cy + (oy * 0.75 + 0.35) * length * t - length * 0.95 * t * t);
			dot(put, x, y, h > 10 && (ox * light > 0.2 || oy > 0.8) ? INK_LIT : INK_BASE);
			/* Leaves hang from its rib. */
			for (int d = 1, hang = bigger(whole(h * 0.05 * (1.2 - t)), 1); h > 13 && k % 2 == 0 && t > 0.15 && d <= hang; d++)
				dot(put, x, y - d, INK_BASE);
		}
	}
	if (h > 18) dot(put, cx - 1, cy - 1, INK_DARK), dot(put, cx + 1, cy - 1, INK_DARK);
}

/* Round at its top, and at its elbow where it's an arm; ribbed where there's room for that. */
static void draw_column(const Put *put, const Sprite *look, int x0, int from, int to, int w, int elbow) {
	for (int y = from; y < to; y++) {
		int from_top = to - 1 - y, cut = w > 2 && from_top < w * 0.3 ? raised(w * 0.3 - from_top) : 0;
		int bend = elbow && w > 1 && y - from < w * 0.4 ? raised(w * 0.4 - (y - from)) : 0;
		for (int x = cut + (elbow < 0 ? bend : 0); x <= w - 1 - cut - (elbow > 0 ? bend : 0); x++) {
			int across = look->light < 0 ? x : w - 1 - x; /* from its light side to its dark one */
			bool is_rib = w > 4 && across % 3 == 2 && from_top > w * 0.3;
			dot(put, x0 + x, y, height_of(look, 3) > 7 && across <= (w > 6) ? INK_LIT :
				w > 2 && (across >= w - bigger(whole(w * 0.25), 1) || is_rib) ? INK_DARK : INK_BASE);
		}
	}
}

/* A cactus: a column with an arm or two, each going out and then up. */
void draw_cactus(const Put *put, const Sprite *look) {
	uint32_t seed = look->seed;
	int h = height_of(look, 3), wide = bigger(whole(h * 0.15), h > 8 ? 2 : 1), left = -(wide / 2);
	draw_column(put, look, left, 0, h, wide, 0);
	if (h < 5) return;
	int arm = bigger(whole(wide * 0.75), 1), out = bigger(whole(h * 0.1), 1), first = chance(seed, 12, 0) < 0.5 ? -1 : 1;
	for (int side = -1; side <= 1; side += 2) {
		/* A young one has a single arm, or none yet. */
		if (side != first && chance(seed, 11, 0) < 0.35) continue;
		int y = whole(h * (0.26 + chance(seed, side + 20, 0) * 0.26)), up = whole(h * (0.16 + chance(seed, side + 30, 0) * 0.24));
		int x0 = side < 0 ? left - out - arm : left + wide + out;
		for (int x = side < 0 ? x0 + arm : left + wide; x < (side < 0 ? left : x0); x++)
			for (int d = 0; d < arm; d++)
				dot(put, x, y + d, d == arm - 1 && arm > 1 ? INK_LIT : d == 0 && arm > 2 ? INK_DARK : INK_BASE);
		draw_column(put, look, x0, y, smaller(y + arm + up, h - 1), arm, side);
	}
	/* Flowers on the crowns of a large one. */
	if (h > 30 && chance(seed, 13, 0) < 0.6)
		for (int x = left + 1; x < left + wide - 1; x += 2) dot(put, x, h, INK_PALE);
}

/* A bare tree: a trunk that parts, and parts again. */
static void draw_limb(const Put *put, const Sprite *look, Vec from, double turn, double length, int depth, int n) {
	uint32_t seed = look->seed;
	Vec to = {from.x + sin(turn) * length, from.y + cos(turn) * length};
	int x0 = whole(from.x), y0 = whole(from.y), dx = whole(to.x) - x0, dy = whole(to.y) - y0;
	int steps = bigger(bigger(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy), 1);
	for (int i = 0; i <= steps; i++) {
		int x = whole(x0 + (double)(dx * i) / steps), y = whole(y0 + (double)(dy * i) / steps);
		dot(put, x, y, INK_DARK);
		if (depth == 0 && height_of(look, 4) > 18) dot(put, x + 1, y, INK_BASE);
		if (look->snow > 0.3 && depth > 0 && fabs(turn) > 0.5) dot(put, x, y + 1, INK_SNOW);
	}
	if (length <= 2.4 || depth >= 5) return;
	double open = 0.35 + chance(seed, n, 1) * 0.35;
	draw_limb(put, look, to, turn - open, length * (0.62 + chance(seed, n, 2) * 0.16), depth + 1, n * 2);
	draw_limb(put, look, to, turn + open, length * (0.62 + chance(seed, n, 3) * 0.16), depth + 1, n * 2 + 1);
}

void draw_bare(const Put *put, const Sprite *look) {
	draw_limb(put, look, (Vec){0, 0}, (chance(look->seed, 8, 0) - 0.5) * 0.2, height_of(look, 4) * 0.32, 0, 1);
}

static void draw_block(const Put *put, int x, int y, int wide, int high, enum Ink ink) {
	for (int row = 0; row < high; row++) dots(put, x, x + wide - 1, y + row, ink);
}

static int cabin_length(const Sprite *look, int h) { return whole(h * (0.75 + chance(look->seed, 2, 0) * 0.35)); }

/* A cabin: a gable to the front, a long roof beside it, a door, a lit window, a chimney. The long side goes away from the
 * light, so the gable is what's lit. */
void draw_cabin(const Put *straight, const Sprite *look) {
	Put turned = *straight, *put = &turned;
	turned.is_flipped ^= look->light > 0;
	int h = height_of(look, 4), wall = bigger(whole(h * 0.46), 2), roof = h - wall, half = bigger(roof - 1, 1);
	int length = cabin_length(look, h), shift = -whole(length / 2.0);
	bool is_white = look->snow > 0.25;
	draw_block(put, shift - half + 1, 0, 2 * half - 1, wall, INK_LIT);
	draw_block(put, shift + half, 0, length, wall, INK_BASE);
	for (int i = 0; i < roof; i++) {
		int y = wall + i, w = half - i;
		dots(put, shift - w + 1, shift + w - 1, y, INK_LIT);
		dots(put, shift + bigger(w, 0), shift + w + length, y, !is_white ? INK_DARK : i == 0 ? INK_SNOW_DIM : INK_SNOW);
		dot(put, shift - w, y, is_white ? INK_SNOW : INK_DARK);
	}
	dots(put, shift, shift + length, h, is_white ? INK_SNOW : INK_DARK);
	if (h >= 9) draw_block(put, shift + whole(length * 0.66), h, bigger(whole(h * 0.09), 1), bigger(whole(h * 0.2), 2), INK_DARK);
	/* A door in the gable, and windows with the light on. */
	int pane = bigger(whole(h * 0.13), 1), door = shift - pane / 2;
	if (h >= 7) draw_block(put, door, 0, pane, bigger(whole(wall * 0.66), 2), INK_DARK);
	if (h >= 14) draw_block(put, door, wall + whole(roof * 0.25), pane, pane, INK_LAMP);
	int sill = bigger(whole((wall - pane) / 2.0), 0), windows = h < 12 ? 1 : 2;
	for (int i = 0; i < windows; i++)
		draw_block(put, shift + half + whole(length * (i + 0.5) / windows) - (pane + 1) / 2, sill, pane, pane, INK_LAMP);
}

/* Where a cabin's smoke leaves its chimney, from the middle of its foot; none for one too small. */
bool chimney_of(const Sprite *look, int *x, int *y) {
	int h = height_of(look, 4), length = cabin_length(look, h);
	*x = whole(length * 0.66) - whole(length / 2.0);
	if (look->light > 0) *x = -*x;
	*y = h + bigger(whole(h * 0.2), 2);
	return h >= 9;
}

/* A lighthouse: a tower that narrows, in bands, with its lamp under a cap. */
void draw_lighthouse(const Put *put, const Sprite *look) {
	int h = height_of(look, 6), lamp = bigger(whole(h * 0.1), 1), cap = bigger(whole(h * 0.07), 1), body = h - lamp - cap;
	double foot = most(h * 0.12, 1), neck = most(h * 0.075, 0.6);
	int band = bigger(whole(body / 5.0), 1), half = whole(neck);
	for (int y = 0; y < body; y++) {
		int wide = whole(foot + (neck - foot) * ((double)y / body));
		bool is_pale = y / band % 2 == 0;
		for (int x = -wide; x <= wide; x++) {
			bool is_lit = x * look->light >= -wide * 0.2;
			dot(put, x, y, is_pale ? (is_lit ? INK_PALE : INK_PALE_DIM) : is_lit ? INK_BASE : INK_DARK);
		}
	}
	dots(put, -half - 1, half + 1, body, INK_DARK);
	draw_block(put, -half, body + 1, 2 * half + 1, lamp, INK_LAMP);
	for (int y = 0; y <= cap; y++) {
		int w = whole((half + 0.5) * (1 - (double)y / (cap + 1)));
		dots(put, -w, w, body + 1 + lamp + y, INK_DARK);
	}
}

/* A hull as its rows from the keel up; its stern is cut `slant` times as much as its bow. */
static void draw_hull(const Put *put, int hull, int half, int slant) {
	for (int y = 0; y < hull; y++) {
		int cut = hull - 1 - y;
		dots(put, -half + cut * slant, half - cut, y, y == hull - 1 && hull > 1 ? INK_LIT : INK_DARK);
	}
}

/* A boat under sail: a hull, a mast, a mainsail and a jib. */
void draw_sail(const Put *put, const Sprite *look) {
	int h = height_of(look, 4), hull = bigger(whole(h * 0.13), 1), half = bigger(whole(h * 0.34), 2);
	draw_hull(put, hull, half, 2);
	for (int y = hull; y < h; y++) dot(put, 0, y, INK_DARK);
	int from = hull + (h > 8), sail = h - from - 1;
	for (int i = 0; i <= sail; i++) {
		double t = (double)i / bigger(sail, 1);
		int wide = whole(half * 0.92 * (1 - pow(t, 1.15))), jib = whole(half * 0.7 * (1 - t / 0.84));
		for (int x = 1; x <= wide; x++) dot(put, x, from + i, look->light > 0 || x > wide * 0.55 ? INK_PALE : INK_PALE_DIM);
		dots(put, -jib, -1, from + i, look->light < 0 ? INK_PALE : INK_PALE_DIM);
	}
}

/* A rowing boat, with somebody in it. */
void draw_rowing(const Put *put, const Sprite *look) {
	int h = height_of(look, 3), hull = bigger(whole(h * 0.34), 1), half = bigger(whole(h * 0.95), 2), thick = whole(h * 0.12);
	draw_hull(put, hull, half, 1);
	for (int y = hull; y < h; y++) {
		int w = y >= h - bigger(whole(h * 0.25), 1) ? bigger(thick - 1, 0) : thick;
		dots(put, -w, w, y, INK_DARK);
	}
	int to = whole(half * 0.9), down = hull + 1, steps = bigger(bigger(to, down), 1);
	for (int i = 0; i <= steps; i++) dot(put, whole((double)(to * i) / steps), whole(down + (double)(-down * i) / steps), INK_DARK);
}

static void cloud_dots(CloudMap *map, int y, double from, double to, uint8_t ink) {
	for (int x = whole(from); x <= whole(to); x++) {
		int px = x - map->left, py = y - map->foot;
		if (px >= 0 && py >= 0 && px < map->wide && py < map->high) map->inks[py * map->wide + px] = ink;
	}
}

/* A cloud drawn out flat by the wind: a long lens, thick to one side and thin to the other, with a streak or two come loose from
 * it. Its rows end in long steps, never all at one place. */
static void draw_flat(CloudMap *map, double half, uint32_t seed) {
	int rows = within(whole(half * (0.16 + chance(seed, 1, 0) * 0.12)), 2, 16);
	int side = chance(seed, 2, 0) < 0.5 ? -1 : 1;
	double lean = side * (0.25 + chance(seed, 3, 0) * 0.3);
	for (int y = 0; y < rows; y++) {
		double t = (double)y / bigger(rows - 1, 1);
		/* Widest a little over its base, and drawn in towards its thick end at the top. */
		double length = half * (1 - pow(fabs(t - 0.22), 1.3) * 1.05), middle = lean * half * t * 0.9, loose = half * 0.16;
		bool is_top = y >= rows - bigger(whole(rows * 0.3), 1);
		cloud_dots(map, y, middle - length + (chance(seed, y, 4) - 0.3) * loose, middle + length + (chance(seed, y, 5) - 0.7) * loose,
			is_top ? CLOUD_LIT : y < rows * 0.25 ? CLOUD_DARK : CLOUD_BASE);
		/* Its lit side runs down over the thick end. */
		if (!is_top && y >= rows * 0.25)
			cloud_dots(map, y, middle - length * 0.45 + lean * half * 0.5, middle + length * 0.45 + lean * half * 0.5, CLOUD_LIT);
	}
	/* What the wind took off it, a row clear of the rest. */
	double off = -side * half * (0.7 + chance(seed, 6, 0) * 0.3), length = half * (0.16 + chance(seed, 7, 0) * 0.2);
	cloud_dots(map, bigger(whole(rows * 0.6), 1) + 1, off - length, off + length, CLOUD_LIT);
	if (rows > 3) {
		double under = side * half * (0.2 + chance(seed, 8, 0) * 0.4);
		cloud_dots(map, -2, under - length * 1.2, under + length * 1.2, CLOUD_DARK);
	}
}

/* A cloud heaped up on a level base: its tops in the light, its underside in shade. */
static void draw_puffy(CloudMap *map, double half, uint32_t seed, int light) {
	/* Some lie low, and some tower. */
	double tall = half * (0.34 + pow(chance(seed, 1, 0), 1.5) * 0.56), peak = (chance(seed, 2, 0) - 0.5) * 0.7;
	Ball balls[9];
	int heaps = within(whole(3 + half / 9), 3, 9), base = whole(tall * 0.16), box[4], first = 0, last = 0;
	for (int i = 0; i < heaps; i++) {
		double u = (i + 0.5) / heaps * 2 - 1, swell = most(1 - square((u - peak) / (1.25 + fabs(peak) * 0.4)), 0.12);
		double r = most(tall * swell * (0.52 + chance(seed, i, 3) * 0.3), 1);
		/* Heaps from the outside in, so the largest is in front. */
		int at = i;
		for (; at > 0 && balls[at - 1].r > r; at--) balls[at] = balls[at - 1];
		balls[at] = (Ball){u * (half - r * 0.75), tall * swell * (0.42 + chance(seed, i, 4) * 0.2), r};
	}
	bounds_of(balls, heaps, box);
	bool has_base = false;
	for (int y = bigger(box[1], 0); y <= box[3]; y++)
		for (int x = box[0]; x <= box[2]; x++) {
			int at = ball_at(balls, heaps, x, y, light);
			if (!at) continue;
			cloud_dots(map, y, x, x, y <= base ? CLOUD_DARK : (uint8_t)at);
			if (y == 0) first = has_base ? first : x, last = x, has_base = true;
		}
	/* Its level base runs on a little to either side. */
	int on = whole(half * 0.14);
	cloud_dots(map, 0, first - on, last + on * (1 + whole(chance(seed, 6, 0))), CLOUD_DARK);
}

CloudMap draw_cloud(Arena *arena, bool is_flat, double wide, uint32_t seed, int light) {
	double half = most(wide / 2, 2);
	CloudMap map = {.left = -raised(half * 1.7) - 4, .foot = -2, .high = raised(half * 1.5) + 24};
	map.wide = 1 - 2 * map.left;
	map.inks = arena_alloc(arena, (size_t)map.wide * (size_t)map.high);
	if (is_flat) draw_flat(&map, half, seed);
	else draw_puffy(&map, half, seed, light);
	return map;
}

/* A bird far off: two wings and what joins them. */
void draw_bird(const Land *l, int x, int y, double wide, int beat) {
	int half = bigger(whole(wide / 2), 1);
	double rise = (const double[]){1, 0.4, -0.5, 0.4}[beat & 3];
	for (int i = 0; i <= half; i++) {
		int up = whole(half * 0.62 * rise * sin((double)i / half * (TAU / 2) * 0.72));
		set_pixel(l, x - i, y - up, (Tone){RAMP_LAND, 0});
		set_pixel(l, x + i, y - up, (Tone){RAMP_LAND, 0});
	}
}
