#include "city_parts.h"

/* What an Isometric city is coloured with, all of it from the pattern's own colours: the first is its streets, the second
 * its lowest quarters and its parks, and from there up to the last, its tallest towers. One light gives every building
 * three tones: its roof, the side the light is on and the side in shade. Which side that is, and how warm or dim it all
 * is, goes by the hour. */

/* At some hours: when that is, night, gold, blue, how much of the shadows is left, and how many windows are lit. */
static const float STOPS[][6] = {
	{0, 1, 0, 0, 0, 1.05}, {3.4, 0.94, 0, 0.12, 0, 0.5}, {4.9, 0.5, 0, 1, 0, 0.55}, {6, 0.16, 0.62, 0.4, 0.35, 0.75},
	{7, 0, 1, 0, 1, 0.8}, {9, 0, 0.2, 0, 1, 0.7}, {11, 0, 0, 0, 1, 0.65}, {14, 0, 0.06, 0, 1, 0.7}, {15.8, 0, 0.6, 0, 1, 0.8},
	{17.2, 0.02, 1, 0, 1, 1}, {18.2, 0.16, 0.72, 0.4, 0.4, 1.3}, {19.4, 0.46, 0, 1, 0, 1.9}, {20.6, 0.7, 0, 0.75, 0, 2},
	{22.2, 1, 0, 0, 0, 1.6}, {24, 1, 0, 0, 0, 1.05},
};

/* Taken from a little before an hour to a little after it, so nothing turns sharply at a stop. */
static double amount_at(double hour, int what) {
	double sum = 0;
	for (int k = 0; k < 6; k++) {
		double h = fmod(hour + (k * 24 - 60) / 100.0 + 24, 24);
		int next = 1;
		while (STOPS[next][0] <= h) next++;
		double from = STOPS[next - 1][0], to = STOPS[next][0];
		sum += lerp(STOPS[next - 1][what], STOPS[next][what], (h - from) / (to - from));
	}
	return sum / 6;
}

CityLight city_light(double hour) {
	double h = fmod(hour, 24), off = 12 - h;
	return (CityLight){amount_at(h, 1), amount_at(h, 2), amount_at(h, 3),
		/* Longer and longer the lower the sun is. */
		held(off * 0.14 + off * off * off * 0.0032, -1.5, 1.5), amount_at(h, 4), amount_at(h, 5),
		h < 17 ? 1 - smoothly(11, 14.4, h) : smoothly(21.4, 23.4, h)};
}

#define WHITE ((Rgba){255, 255, 255, 255})
#define RGB(hex) ((Rgba){(hex) >> 16, (hex) >> 8 & 255, (hex) & 255, 255})

static Rgba mix(Rgba from, Rgba to, double share) { return color_mix(from, to, held(share, 0, 1)); }

static Rgba faded(Rgba color, double share) {
	color.a = share >= 0.999 ? 255 : (uint8_t)js_round(held(share, 0, 1) * 255);
	return color;
}

/* A colour with so much of its light left, leaning so far to the hue of what's darkest. */
static Rgba dimmed(const Hues *h, Rgba color, double left, double lean) {
	Lab c = color_lab(color);
	return color_of_lab((Lab){c.l * left, lerp(c.a, h->dark_lab.a, lean), lerp(c.b, h->dark_lab.b, lean)});
}

static Rgba raised(Rgba color, double by) {
	Lab c = color_lab(color);
	return color_of_lab((Lab){c.l + (fmax(0.97, c.l) - c.l) * by, c.a * (1 - by * 0.5), c.b * (1 - by * 0.5)});
}

/* A colour on its way to the night's blue. A strong one gets there round the circle of hues, as a sky does at dusk: yellow
 * through red and purple, green through turquoise. Straight across it would be grey halfway, which a pale one may be. */
static Lab towards_night(const Hues *h, Lab c, double lean, double depth, double afterglow) {
	double strong = hypot(c.a, c.b), goal = h->dusk_hue + 0.95 * afterglow;
	Lab straight = {c.l, lerp(c.a, cos(goal) * depth, lean), lerp(c.b, sin(goal) * depth, lean)};
	double round = smoothly(0.025, 0.075, strong);
	if (round == 0) return straight;
	double hue = atan2(c.b, c.a), back = fmod(hue - h->dusk_hue + 2 * TAU, TAU);
	/* Through red up to where yellow turns green, and the other way from there. */
	double at = hue + (back < 3.75 ? -back : TAU - back) * lean, chroma = lerp(strong, depth, lean);
	return (Lab){c.l, lerp(straight.a, cos(at) * chroma, round), lerp(straight.b, sin(at) * chroma, round)};
}

/* A colour in the light of the hour, on something the sun is on by so much, from 0 to 1: a low sun makes gold of what it's
 * on and leaves the rest to the blue of the sky, and after it everything goes towards the night's blue, what's far from it
 * the most. */
static Rgba at_hour(const Hues *h, Rgba color, double sunlit) {
	const double night = h->light.night, gold = h->light.gold, blue = h->light.blue;
	Lab c = color_lab(color);
	double strong = hypot(c.a, c.b);
	/* On a pale ground there's more to take off before a lit window shows. */
	double dimness = night * (0.48 + h->paleness * 0.14) + blue * (1 - night) * 0.2;
	double apart = strong < 0.02 ? 0.5 : (1 - (c.a * h->dusk_a + c.b * h->dusk_b) / strong) / 2;
	double usual = held(night * lerp(0.42, 0.82, apart) + blue * lerp(0.16, 0.42, apart), 0, 0.92);
	/* Pale greys and blues have no hues of their own to tell their nights apart by, so the walls that face where the sun
	 * went down keep some of its glow. */
	double plain = h->paleness * (1 - smoothly(0.045, 0.1, strong));
	double lean = lerp(usual, fmax(usual, fmin(night + blue * 0.5, 1) * 0.86), plain);
	double lit = gold * sunlit * (1 - night), cool = gold * (1 - sunlit);
	Lab warm = {(c.l + (fmax(c.l, 0.9) - c.l) * lit * 0.2) * (1 - dimness) * (1 - cool * 0.12),
		lerp(c.a, 0.075, lit * 0.42) + cool * 0.012, lerp(c.b, 0.115, lit * 0.42) - cool * 0.026};
	return color_of_lab(towards_night(h, warm, lean, 0.055 + blue * 0.045 + 0.04 * c.l, plain * fmax(sunlit * 2 - 1, 0)));
}

/* The colour of a building's shade. It keeps to the set's own colours for most of the way, since halfway between two of
 * them is often grey. */
static Rgba base_of(const Hues *h, int at, int set) {
	double share = at > SHADES ? 0.2 + 0.8 * (at - SHADES - 1) / (CAR_SHADES - 1) : (double)at / SHADES;
	int last = h->ramp_counts[set] - 1;
	double along = share * last;
	int from = (int)fmin(floor(along), last - 1);
	return mix(h->ramps[set][from], h->ramps[set][from + 1], (along - from - 0.5) * 2.4 + 0.5);
}

static Rgba turned(const Hues *h, Rgba base, double share, double most) {
	double off = 0.3 * most * (1 - share) * h->city->contrast;
	return dimmed(h, base, 1 - off, off);
}

/* How much of a low sun a face has: a roof takes it at a slant. */
static double sunlit_on(const Hues *h, enum Facing facing) {
	double left = h->light.from_left;
	switch (facing) {
	case UP: return 0.55;
	case LIGHT: return left;
	case SHADE: return 1 - left;
	case SLOPE_LIGHT: return lerp(0.35, 1, left);
	case SLOPE_SHADE: return lerp(0.35, 1, 1 - left);
	default: return lerp(0.3, 0.8, left);
	}
}

static Rgba face_in(const Hues *h, Rgba base, enum Facing facing) {
	double by = h->city->contrast, left = h->light.from_left, own = facing == SHADE || facing == SLOPE_SHADE ? 1 - left : left;
	switch (facing) {
	case UP: base = raised(base, 0.34 * by); break;
	case LIGHT:
	case SHADE: base = turned(h, base, own, 1); break;
	case SLOPE_LIGHT:
	case SLOPE_SHADE: base = raised(turned(h, base, own, 0.6), 0.14 * by * own); break;
	default: base = raised(base, lerp(0.3, 0.46, left) * by);
	}
	return at_hour(h, base, sunlit_on(h, facing));
}

Hues hues_of(const Pattern *p, CityLight light) {
	Hues h = {.city = &p->city, .light = light, .ground = p->colors[0]};
	Rgba darkest = p->colors[0], brightest = darkest;
	for (int i = 1; i < p->color_count; i++) {
		if (color_lightness(p->colors[i]) < color_lightness(darkest)) darkest = p->colors[i];
		if (color_lightness(p->colors[i]) >= color_lightness(brightest)) brightest = p->colors[i];
	}
	h.is_dark = color_lightness(h.ground) < 0.55;
	/* Shade is the darkest of them, and darker still where even that is light. */
	h.dark = color_lightness(darkest) > 0.4 ? mix(darkest, RGB(0x0b0a14), 0.55) : darkest;
	h.bright = color_lightness(brightest) < 0.75 ? mix(brightest, WHITE, 0.5) : brightest;
	int count = p->color_count - 1;
	for (int i = 0; i < count; i++) h.ramps[0][i] = p->colors[i + 1];
	if (count < 1) h.ramps[0][0] = mix(h.ground, h.is_dark ? h.bright : h.dark, 0.35);
	if (count < 2) h.ramps[0][1] = h.ramps[0][0], h.ramps[0][0] = mix(h.ground, h.ramps[0][0], 0.5), count = 2;
	h.ramp_counts[0] = count;
	for (int k = 0; k < p->city.set_count; k++) {
		const CityColors *set = &p->city.sets[k];
		Rgba *ramp = h.ramps[k + 1];
		memcpy(ramp, set->colors, sizeof set->colors);
		h.ramp_counts[k + 1] = set->color_count > 1 ? set->color_count : 2;
		if (set->color_count == 1) ramp[0] = mix(set->colors[0], h.dark, 0.14), ramp[1] = mix(set->colors[0], h.bright, 0.1);
	}
	h.dark_lab = color_lab(h.dark);
	/* The hue of its nights: a blue that leans to the set's own darkest colour, as an ink does. */
	double strong = hypot(h.dark_lab.a, h.dark_lab.b);
	h.dusk_a = (strong < 0.02 ? -0.02 : h.dark_lab.a / strong) * 0.45 - 0.02 * 0.55;
	h.dusk_b = (strong < 0.02 ? -1 : h.dark_lab.b / strong) * 0.45 - 0.55;
	double length = hypot(h.dusk_a, h.dusk_b);
	h.dusk_a /= length > 0 ? length : 1;
	h.dusk_b /= length > 0 ? length : 1;
	h.dusk_hue = atan2(h.dusk_b, h.dusk_a);
	h.paleness = smoothly(0.5, 0.9, color_lightness(h.ground));
	h.after_dark = smoothly(0.12, 0.55, light.night);
	h.lamp = mix(mix(h.ramps[0][count - 1], h.bright, 0.55), RGB(0xff8a24), 0.8);
	/* Lit windows are near white by day, and warm once it's dark round them. */
	h.window = mix(mix(h.bright, WHITE, 0.15), RGB(0xffc76a), 0.42 * h.after_dark);
	Rgba nature = h.ramps[0][0];
	h.water = h.is_dark ? mix(h.ground, nature, 0.3) : mix(mix(h.ground, nature, 0.62), RGB(0x5f9fc4), 0.18);
	h.water_now = at_hour(&h, raised(h.water, h.is_dark ? 0.1 : 0.3), 0.5);
	return h;
}

static Rgba tree_in(const Hues *h, Rgba color, bool is_own, bool on_light) {
	bool night = h->is_dark && !is_own;
	if (on_light) return at_hour(h, night ? raised(color, 0.26) : color, 0.8);
	return at_hour(h, dimmed(h, color, night ? 0.74 : 0.76, 0.25), 0.2);
}

static Rgba own_or(const CitySort *sort, Rgba color) { return sort->has_color ? sort->color : color; }

Rgba hue_of(const Hues *h, Part part) {
	const CitySorts *sorts = h->city->sorts;
	const Rgba nature = h->ramps[0][0], ground = h->ground;
	int at = part >> 5 & 31, set = part >> 13 & 15;
	enum Facing facing = (enum Facing)(part >> 10 & 7);
	double share = (part >> 17) / 100.0, night = h->light.night;
	Rgba far = h->is_dark ? h->bright : h->dark, color;
	switch ((enum PartKind)(part & 31)) {
	case P_GROUND: color = ground; break;
	case P_PAVEMENT: color = mix(mix(ground, far, 0.07), nature, h->is_dark ? 0.16 : 0.12); break;
	case P_LAWN: color = mix(ground, nature, h->is_dark ? 0.62 : 0.6); break;
	case P_PATH: color = mix(mix(ground, nature, 0.5), h->bright, 0.34); break;
	case P_MARKING: color = mix(ground, far, h->is_dark ? 0.24 : 0.16); break;
	case P_WATER: return h->water_now;
	case P_RIPPLE: color = raised(h->water, h->is_dark ? 0.34 : 0.75); break;
	case P_SHALLOWS: return mix(h->water_now, at_hour(h, raised(h->water, h->is_dark ? 0.34 : 0.85), 0.5), 0.42);
	case P_MORNING:
	case P_EVENING:
		return faded(RGB(0xffdf9e), 0.8 * h->light.gold * sunlit_on(h, (part & 31) == P_MORNING ? LIGHT : SHADE));
	case P_QUAY_LIGHT: color = mix(mix(ground, far, 0.2), nature, 0.3); break;
	case P_QUAY_SHADE: color = mix(mix(ground, far, h->is_dark ? 0.08 : 0.34), nature, 0.3); break;
	case P_TREE_LIGHT:
	case P_TREE_SHADE: return tree_in(h, nature, false, (part & 31) == P_TREE_LIGHT);
	case P_HULL: color = mix(h->bright, h->dark, 0.35); break;
	case P_GLASS: color = mix(h->dark, nature, 0.2); break;
	case P_SHADOW:
		return faded(mix(h->dark, RGB(0), 0.35), js_round(h->city->shadow_strength * h->light.shadow_share * 0.8 * 100) / 100);
	case P_CLOUD_SHADOW: return faded(mix(h->dark, RGB(0), 0.35), 0.1 + 0.16 * (1 - night));
	case P_BEAM: return faded(h->lamp, 0.55 * h->after_dark);
	case P_FACE:
		color = face_in(h, base_of(h, at, set), facing);
		if (share == 0) return color;
		color = mix(color, h->dark, share);
		/* Glass: with the sun low before it, it's the sun it shows. */
		return share > 0.15 ? mix(color, RGB(0xffd790), h->light.gold * (1 - night) * sunlit_on(h, facing) * 0.75) : color;
	case P_MIRROR: return mix(h->water_now, face_in(h, base_of(h, at, set), facing), 0.34);
	case P_OWN_TREE: return tree_in(h, sorts[CITY_TREES].at[at].color, true, facing == LIGHT);
	case P_VEHICLE: return face_in(h, own_or(&sorts[CITY_TRAFFIC].at[at], raised(h->bright, 0.5)), facing);
	case P_WINDOW: return faded(own_or(&sorts[CITY_LIGHTS].at[at], h->window), share);
	case P_LAMP: return faded(own_or(&sorts[CITY_LIGHTS].at[at], h->lamp), share * sorts[CITY_LIGHTS].at[at].amount * h->after_dark);
	case P_BEACON: return faded(own_or(&sorts[CITY_LIGHTS].at[at], RGB(0xff4436)), share * h->after_dark);
	default: {
		const CitySort *cloud = &sorts[CITY_CLOUDS].at[at];
		if (facing == LIGHT) return faded(at_hour(h, own_or(cloud, mix(h->bright, WHITE, 0.7)), 0.9), lerp(0.96, 0.62, night));
		color = cloud->has_color ? mix(cloud->color, h->dark, 0.1) : mix(h->bright, WHITE, 0.4);
		return faded(at_hour(h, mix(color, h->dark, 0.2), 0.3), lerp(0.96, 0.4, night));
	}
	}
	return at_hour(h, color, 0.5);
}
