#include "own.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "color.h"
#include "kinds.h"

#define SHARE(name, field, low, high) {name, offsetof(HELD, field), 0, 1, low, high, 1, 100, 1, false}
#define PLAIN(name, field, least, most, whole) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, whole}

#define HELD Heat
static const Own HEAT[] = {
	{"pathCount", offsetof(Heat, path_count), 0, 400, 50, 200, 1, 1, 1, true},
	SHARE("bundling", bundling, 30, 95),
	SHARE("linger", linger, 0, 70),
	SHARE("strayShare", stray_share, 0, 45),
	{"reach", offsetof(Heat, reach), 0.002, 0.3, 1.5, 6, 0.1, 100, 1, false},
	{"exposure", offsetof(Heat, exposure), 0, 4, 80, 150, 5, 100, 1, false},
	{"contrast", offsetof(Heat, contrast), 0.2, 4, 50, 120, 5, 100, 1, false},
	{"swell", offsetof(Heat, swell), 0, 6, 0, 220, 5, 100, 1, false},
	{"glowStrength", offsetof(Heat, glow_strength), 0, 3, 40, 200, 5, 100, 1, false},
	{"glowReach", offsetof(Heat, glow_reach), 0, 120, 6, 30, 1, 1, 1, false},
};
static const Own PULSE[] = {
	SHARE("pulseStrength", pulse_strength, 0, 70),
	{"pulseCount", offsetof(Heat, pulse_count), 1, 12, 1, 4, 1, 1, 1, true},
};
#undef HELD
#define HELD HeatGround
static const Own GROUND[] = {
	SHARE("strength", strength, 25, 85),
	{"steps", offsetof(HeatGround, steps), 2, 24, 5, 24, 1, 1, 1, true},
	{"cellSize", offsetof(HeatGround, cell_size), 4, 200, 16, 60, 1, 1, 1, false},
	{"cellGap", offsetof(HeatGround, cell_gap), 0, 0.9, 0, 30, 1, 100, 1, false},
};
#undef HELD
#define HELD HeatSpecks
static const Own SPECKS[] = {
	{"count", offsetof(HeatSpecks, count), 0, 4000, 0, 1600, 10, 1, 1, true},
	{"size", offsetof(HeatSpecks, size), 0.5, 40, 2, 6, 0.5, 1, 1, false},
	SHARE("variation", variation, 20, 100),
	SHARE("spread", spread, 5, 80),
	SHARE("twinkle", twinkle, 0, 80),
};
#undef HELD
#define HELD Hotspot
static const Own POINT[] = {PLAIN("x", x, 0, 1, false), PLAIN("y", y, 0, 1, false), PLAIN("pull", pull, 0, 1, false)};
#undef HELD
#define HELD HeatConnection
static const Own CONNECTION[] = {
	PLAIN("bend", bend, -1, 1, false),
	PLAIN("waveCount", wave_count, 0.5, 20, false),
	PLAIN("pathCount", path_count, 1, 100, true),
	PLAIN("fan", fan, 0, 1, false),
	PLAIN("pulseStrength", pulse_strength, 0, 1, false),
	PLAIN("pulseCount", pulse_count, 1, 12, true),
	PLAIN("pulseSpeed", pulse_speed, -8, 8, true),
	PLAIN("sway", sway, 0, 1, false),
};
#undef HELD
static const Own DITHER[] = {
	{"strength", offsetof(Dither, strength), 0, 1, 75, 100, 1, 100, 1, false},
	{"scale", offsetof(Dither, scale), 0.1, 5, 60, 170, 5, 100, 1, false},
	{"brightness", offsetof(Dither, brightness), -1, 1, -8, 15, 1, 100, 1, false},
	{"contrast", offsetof(Dither, contrast), 0, 5, 80, 160, 5, 100, 1, false},
	{"warp", offsetof(Dither, warp), 0, 1, 15, 70, 1, 100, 0.4, false},
	{"edgeFade", offsetof(Dither, edge_fade), 0, 1, 20, 80, 1, 100, 0.35, false},
	{"shrink", offsetof(Dither, shrink), 0, 1, 30, 80, 1, 100, 0.3, false},
	{"glitch", offsetof(Dither, glitch), 0, 1, 5, 45, 1, 100, 0.12, false},
	{"glowStrength", offsetof(Dither, glow_strength), 0, 3, 30, 120, 5, 100, 0.35, false},
	{"glowReach", offsetof(Dither, glow_reach), 0, 120, 6, 26, 1, 1, 1, false},
};

#define HELD Industrial
static const Own INDUSTRIAL[] = {
	SHARE("fullness", fullness, 3, 38),
	SHARE("accentShare", accent_share, 5, 45),
	{"markKinds", offsetof(Industrial, mark_kinds), 1, 12, 1, 6, 1, 1, 1, true},
	SHARE("iconShare", icon_share, 20, 100),
	SHARE("codeShare", code_share, 0, 70),
	SHARE("gaugeShare", gauge_share, 0, 70),
	SHARE("textureShare", texture_share, 0, 70),
	SHARE("letteringShare", lettering_share, 10, 80),
	SHARE("finePrint", fine_print, 20, 90),
	{"cornerSize", offsetof(Industrial, corner_size), 0, 0.5, 10, 35, 1, 100, 1, false},
};
#undef HELD
#define HELD Hero
static const Own HERO[] = {
	PLAIN("take", take, 1, 999, true),
	{"size", offsetof(Hero, size), 0.1, 2, 50, 115, 1, 100, 1, false},
	SHARE("x", x, 28, 72),
	SHARE("y", y, 42, 58),
	PLAIN("turn", turn, -360, 360, false),
	{"grooveDepth", offsetof(Hero, groove_depth), 0, 1, 40, 95, 1, 100, 0.4, false},
};
#undef HELD
#define HELD Guide
static const Own GUIDE[] = {
	{"step", offsetof(Guide, step), 1, 12, 1, 4, 1, 1, 1, true},
	{"size", offsetof(Guide, size), 0.01, 1, 6, 24, 1, 100, 1, false},
	SHARE("strength", strength, 25, 80),
};
#undef HELD

#define GROUP(path, list) {path, list, sizeof list / sizeof *list}
const OwnGroup OWN_HEAT = GROUP("heat.", HEAT), OWN_HEAT_PULSE = GROUP("heat.", PULSE),
	OWN_GROUND = GROUP("heat.grounds.*.", GROUND), OWN_SPECKS = GROUP("heat.specks.*.", SPECKS),
	OWN_POINT = GROUP("", POINT), OWN_CONNECTION = GROUP("", CONNECTION), OWN_DITHER = GROUP("dither.", DITHER),
	OWN_INDUSTRIAL = GROUP("nuIndustrial.", INDUSTRIAL), OWN_HERO = GROUP("nuIndustrial.heroes.*.", HERO),
	OWN_GUIDE = GROUP("nuIndustrial.grids.*.", GUIDE);

const char *const GROUND_NAMES[4] = {"none", "bands", "squares", "hexagons"};
const char *const ROUTE_NAMES[4] = {"straight", "curved", "wavy", "wandering"};
const char *const METHOD_NAMES[9] = {"bayer2", "bayer4", "bayer8", "dots", "lines", "crosshatch", "noise",
	"smooth", "crisp"};
const char *const COMPOSITION_NAMES[COMPOSITIONS] = {"auto", "corner", "band", "crop", "split", "row", "block", "middle", "stripe"};
const char *const ICON_SET_NAMES[4] = {"all", "parts", "marks", "signs"};
const char *const ICON_STYLE_NAMES[4] = {"solid", "plate", "outline", "mixed"};
const char *const CORNERS_NAMES[3] = {"square", "cut", "round"};
const char *const SUBJECT_NAMES[6] = {"icon", "number", "dial", "ribs", "burst", "none"};
const char *const GUIDES_NAMES[5] = {"squares", "crosses", "corners", "lines", "none"};

const Finish USUAL_FINISH = {.line_opacity = 1, .gap_scale = 1, .dash_scale = 1, .heavy_every = 5,
	.shade_strength = 1, .field_reach = 0.25};

HeatGround ground_default(void) {
	return (HeatGround){.id = "g1", .style = GROUND_BANDS, .strength = 0.55, .steps = 16, .cell_size = 24, .cell_gap = 0.08};
}

HeatSpecks specks_default(void) {
	return (HeatSpecks){.id = "s1", .count = 900, .size = 4, .variation = 0.6, .spread = 0.35, .twinkle = 0.3};
}

Hotspot hotspot_default(void) { return (Hotspot){.x = 0.5, .y = 0.5, .pull = 0.7}; }

HeatConnection connection_default(void) {
	return (HeatConnection){.route = ROUTE_CURVED, .bend = 0.35, .wave_count = 3, .path_count = 14, .fan = 0.2,
		.pulse_strength = 0.6, .pulse_count = 2, .pulse_speed = 1};
}

Heat heat_default(void) {
	return (Heat){.path_count = 110, .bundling = 0.6, .linger = 0.4, .stray_share = 0.25, .reach = 0.03, .exposure = 1,
		.contrast = 0.8, .swell = 1, .glow_strength = 1.2, .glow_reach = 14, .pulse_strength = 0.35, .pulse_count = 2,
		.ground_count = 1, .specks_count = 1, .grounds = {ground_default()}, .specks = {specks_default()}};
}

Dither dither_default(void) {
	return (Dither){.method = D_BAYER4, .strength = 1, .scale = 1, .contrast = 1.2, .glow_reach = 12};
}

Hero hero_default(void) {
	return (Hero){.id = "h1", .subject = SUBJECT_ICON, .has_callouts = true, .take = 1, .size = 0.6, .x = 0.62, .y = 0.5};
}

Guide guide_default(void) {
	return (Guide){.id = "g1", .style = GUIDES_CROSSES, .step = 2, .size = 0.12, .strength = 0.5};
}

Industrial industrial_default(void) {
	return (Industrial){.fullness = 0.15, .accent_share = 0.25, .mark_kinds = 4, .icon_share = 0.6, .code_share = 0.4,
		.gauge_share = 0.4, .texture_share = 0.4, .lettering_share = 0.5, .fine_print = 0.5, .corner_size = 0.18,
		.hero_count = 1, .guide_count = 1, .heroes = {hero_default()}, .guides = {guide_default()}};
}

uint32_t seed_of_text(const char *before, const char *text, uint32_t most) {
	size_t length = strlen(text);
	if (!*before && length && length <= 16 && strspn(text, "0123456789") == length && number_at(text, NULL) <= most)
		return (uint32_t)number_at(text, NULL);
	uint32_t hash = 0x811c9dc5;
	for (; *before; before++) hash = (hash ^ (uint8_t)*before) * 0x01000193u;
	for (; *text; text++) hash = (hash ^ (uint8_t)*text) * 0x01000193u;
	return hash % (most + 1);
}

int own_place(const char *id) {
	size_t length = strlen(id);
	/* The ids that Linjal's page gives, a letter and a number from 1, count from 0. */
	if (length >= 2 && length <= 4 && id[0] >= 'a' && id[0] <= 'z' && id[1] != '0' &&
		strspn(id + 1, "0123456789") == length - 1)
		return atoi(id + 1) - 1;
	return (int)seed_of_text("", id, 997) + 1000;
}

#define MOST_SEED 2147483647u

/* Each has a throw of its own, by its name, so one that's added changes nothing about the others. */
double own_share(uint32_t thrown, const char *path, const char *name) {
	Rng rng = rng_make(thrown ^ seed_of_text(path, name, MOST_SEED));
	return rng_next(&rng);
}

void throw_group(uint32_t thrown, const OwnGroup *group, void *held) {
	for (int i = 0; i < group->count; i++) {
		const Own *own = &group->own[i];
		double share = own_share(thrown, group->path, own->name);
		if (share >= own->often) continue;
		double shown = js_round((own->low + share / own->often * (own->high - own->low)) / own->step) * own->step;
		*own_at(held, own) = js_round(shown / own->by * 1e6) / 1e6 + 0.0;
	}
}

int pick_by(double share, int count) { return (int)(share * count); }

void wear_own(Pattern *p, const uint32_t *colors) {
	p->set = SET_ITS_OWN;
	memset(p->colors, 0, sizeof p->colors);
	for (p->color_count = 0; *colors; colors++)
		p->colors[p->color_count++] = (Rgba){(uint8_t)(*colors >> 16), (uint8_t)(*colors >> 8), (uint8_t)*colors, 255};
}

/* Colours that suit it best, on any of them: the first of each is often its ground. */
static const struct {
	int count;
	uint32_t colors[5];
} INDUSTRIAL_SETS[8] = {
	{3, {0xffd60a, 0x0d0d0c, 0xf7f7f3}},                     /* Caution */
	{4, {0xeceeea, 0x0d0e11, 0x2437ff, 0xc6f432}},           /* Clean Room */
	{5, {0xc6f432, 0x0b0c0e, 0xf1f3ee, 0x2437ff, 0xff4a1c}}, /* Hazmat */
	{3, {0xff4a1c, 0x0b0c0e, 0xf1f3ee}},                     /* Signal */
	{4, {0x2437ff, 0xf1f3ee, 0x0b0c0e, 0xc6f432}},           /* Blueprint */
	{4, {0x00d5c8, 0x061a1f, 0xf4f7f5, 0xff5a36}},           /* Coolant */
	{3, {0x0d0d0c, 0xf7f7f3, 0xffd60a}},                     /* Night Shift */
	{2, {0xf7f7f3, 0x0d0d0c}},                               /* Sterile */
};

static void throw_industrial(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	static const char *const own = "nuIndustrial.", *const large = "nuIndustrial.heroes.*.", *const guides = "nuIndustrial.grids.*.";
	Industrial *n = &p->industrial;
	Hero *hero = &n->heroes[0];
	throw_group(thrown, &OWN_INDUSTRIAL, n);
	n->corner_style = (enum Corners)CHOICE(thrown, own, "cornerStyle", CORNERS_SQUARE, CORNERS_SQUARE, CORNERS_SQUARE,
		CORNERS_CUT, CORNERS_CUT, CORNERS_ROUND);
	n->icon_set = (enum IconSet)CHOICE(thrown, own, "iconSet", ICONS_ALL, ICONS_ALL, ICONS_PARTS, ICONS_MARKS, ICONS_MARKS);
	n->icon_style = (enum IconStyle)CHOICE(thrown, own, "iconStyle", ICON_MIXED, ICON_SOLID, ICON_SOLID, ICON_SOLID,
		ICON_PLATE, ICON_OUTLINE);
	throw_group(thrown, &OWN_HERO, hero);
	hero->subject = (enum Subject)CHOICE(thrown, large, "subject", SUBJECT_ICON, SUBJECT_ICON, SUBJECT_ICON,
		SUBJECT_NUMBER, SUBJECT_DIAL, SUBJECT_RIBS, SUBJECT_BURST, SUBJECT_NONE);
	hero->has_callouts = own_share(thrown, large, "hasCallouts") < 0.75;
	throw_group(thrown, &OWN_GUIDE, &n->guides[0]);
	n->guides[0].style = (enum Guides)CHOICE(thrown, guides, "style", GUIDES_CROSSES, GUIDES_CROSSES, GUIDES_SQUARES,
		GUIDES_CORNERS, GUIDES_LINES, GUIDES_NONE);

	double is_own = rng_next(rng), dealt = rng_next(rng), ground = rng_next(rng), few = rng_next(rng), style = rng_next(rng);
	if (is_own < 0.8 && !in_set) {
		p->set = SET_ITS_OWN;
		int set = pick_by(dealt, 8), count = INDUSTRIAL_SETS[set].count, first = pick_by(ground, count);
		p->color_count = 0;
		memset(p->colors, 0, sizeof p->colors);
		for (int i = -1; i < count; i++) {
			if (i == first) continue;
			uint32_t rgb = INDUSTRIAL_SETS[set].colors[i < 0 ? first : i];
			p->colors[p->color_count++] = (Rgba){(uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 255};
		}
	}
	/* Three are enough more often than not: the ground, what's read on it, and one more. */
	double light = color_lightness(p->colors[0]), most = -1;
	int ink = 1;
	for (int i = 1; i < p->color_count; i++) {
		double apart = fabs(color_lightness(p->colors[i]) - light);
		if (apart > most) most = apart, ink = i;
	}
	if (few < 0.65 && p->color_count > 3) {
		int other = 1 + pick_by(few / 0.65, p->color_count - 2);
		if (other >= ink) other++;
		const Rgba kept[3] = {p->colors[0], p->colors[ink], p->colors[other]};
		memset(p->colors, 0, sizeof p->colors);
		memcpy(p->colors, kept, sizeof kept);
		p->color_count = 3;
	}
	p->variant = (const uint8_t[]){V_POSTER, V_POSTER, V_POSTER, V_SHEET, V_SHEET, V_SHEET, V_PANELS, V_ICONS,
		V_TAPE}[pick_by(style, 9)];
	p->gap = rng_next(rng) < 0.7 ? 0 : 0.04;
}

/* What a link takes that says nothing of them. */
void own_default(Pattern *p) {
	switch (p->kind) {
	case K_HEATMAP: p->heat = heat_default(); return;
	case K_DITHER: p->dither = dither_default(); return;
	case K_INDUSTRIAL: p->industrial = industrial_default(); return;
	case K_SASHIKO: p->sashiko = sashiko_default(); return;
	case K_RIDGELINES: p->ridgelines = ridgelines_default(); return;
	case K_WEAVE: p->weave = weave_default(); return;
	case K_ONE_LINE: p->one_line = one_line_default(); return;
	case K_OP_ART: p->op_art = op_art_default(); return;
	case K_CITY: p->city = city_default(); return;
	case K_PIXEL_LAND: p->pixel_land = pixel_land_default(); return;
	case K_GUILLOCHE: p->guilloche = guilloche_default(); return;
	case K_ENGRAVING: p->engraving = engraving_default(); return;
	case K_BOTANICAL: p->botanical = botanical_default(); return;
	case K_SPECTROGRAM: p->spectrogram = spectrogram_default(); return;
	case K_SCANLINES: p->scanlines = scanlines_default(); return;
	case K_GROWTH: p->growth = growth_default(); return;
	case K_SPLIT_COLOR: p->split = split_color_default(); return;
	case K_LIGHT_BARS: p->light_bars = light_bars_default(); return;
	case K_GLASS_LIGHTS: p->glass_lights = glass_lights_default(); return;
	case K_ASCII: p->ascii = ascii_default(); return;
	case K_READOUTS: p->readouts = readouts_default(); return;
	case K_FIGURES: p->figures = figures_default(); return;
	case K_TURING: p->turing = turing_default(); return;
	case K_CIRCUIT: p->circuit = circuit_default(); return;
	case K_CORAL: p->coral = coral_default(); return;
	case K_MAP: p->map = map_default(); return;
	case K_FLUX: p->flux = flux_default(); return;
	case K_CARVED: p->carved = carved_default(); return;
	case K_BLACK_HOLE: p->black_hole = black_hole_default(); return;
	case K_FOLDED: p->folded = folded_default(); return;
	case K_WIREFRAME: p->wireframe = wireframe_default(); return;
	case K_MARBLING: p->marbling = marbling_default(); return;
	case K_MID_CENTURY: p->mid_century = mid_century_default(); return;
	case K_PETALS: p->petals = petals_default(); return;
	case K_METRO: p->metro = metro_default(); return;
	default: return;
	}
}

void own_throw(Pattern *p, Rng *rng, bool in_set) {
	if (p->kind < K_HEATMAP) return;
	/* Only what its own kind goes by: a throw is often only to see which kind it gives, and there can be thousands. */
	const uint32_t thrown = (uint32_t)(rng_next(rng) * MOST_SEED);
	own_default(p);
	switch (p->kind) {
	case K_SASHIKO: sashiko_throw(p, thrown, rng, in_set); return;
	case K_RIDGELINES: ridgelines_throw(p, thrown, rng, in_set); return;
	case K_WEAVE: weave_throw(p, thrown, rng, in_set); return;
	case K_ONE_LINE: one_line_throw(p, thrown, rng, in_set); return;
	case K_OP_ART: op_art_throw(p, rng, in_set); return;
	case K_CITY: city_throw(p, thrown, rng, in_set); return;
	case K_PIXEL_LAND: pixel_land_throw(p, thrown, rng, in_set); return;
	case K_GUILLOCHE: guilloche_throw(p, thrown, rng, in_set); return;
	case K_ENGRAVING: engraving_throw(p, thrown, rng, in_set); return;
	case K_BOTANICAL: botanical_throw(p, thrown, rng, in_set); return;
	case K_SPECTROGRAM: spectrogram_throw(p, thrown, rng, in_set); return;
	case K_SCANLINES: scanlines_throw(p, thrown, rng, in_set); return;
	case K_GROWTH: growth_throw(p, thrown); return;
	case K_SPLIT_COLOR: split_color_throw(p, thrown, rng, in_set); return;
	case K_LIGHT_BARS: light_bars_throw(p, thrown, rng, in_set); return;
	case K_GLASS_LIGHTS: glass_lights_throw(p, thrown, rng, in_set); return;
	case K_ASCII: ascii_throw(p, thrown, rng, in_set); return;
	case K_READOUTS: readouts_throw(p, thrown, rng, in_set); return;
	case K_FIGURES: figures_throw(p, rng, in_set); return;
	case K_TURING: turing_throw(p, rng, in_set); return;
	case K_CIRCUIT: circuit_throw(p, thrown, rng, in_set); return;
	case K_CORAL: coral_throw(p, thrown, rng, in_set); return;
	case K_MAP: map_throw(p, thrown, rng, in_set); return;
	case K_FLUX: flux_throw(p, thrown, rng, in_set); return;
	case K_CARVED: carved_throw(p, thrown, rng, in_set); return;
	case K_BLACK_HOLE: black_hole_throw(p, thrown, rng, in_set); return;
	case K_FOLDED: folded_throw(p, thrown, rng, in_set); return;
	case K_WIREFRAME: wireframe_throw(p, thrown, rng, in_set); return;
	case K_MARBLING: marbling_throw(p, rng, in_set); return;
	case K_MID_CENTURY: mid_century_throw(p, thrown, rng, in_set); return;
	case K_PETALS: petals_throw(p, thrown, rng, in_set); return;
	case K_METRO: metro_throw(p, thrown, rng, in_set); return;
	default: break;
	}
	if (p->kind == K_INDUSTRIAL) {
		throw_industrial(p, thrown, rng, in_set);
		return;
	}
	if (p->kind == K_DITHER) {
		static const uint8_t methods[] = {D_BAYER4, D_BAYER4, D_BAYER8, D_BAYER8, D_BAYER2, D_DOTS, D_LINES,
			D_CROSSHATCH, D_NOISE, D_SMOOTH, D_CRISP};
		p->dither.method = (enum Method)methods[(int)(own_share(thrown, "dither.", "method") * 11)];
		p->dither.inverts = own_share(thrown, "dither.", "inverts") < 0.15;
		throw_group(thrown, &OWN_DITHER, &p->dither);
		return;
	}
	static const uint8_t styles[] = {GROUND_BANDS, GROUND_BANDS, GROUND_BANDS, GROUND_SQUARES, GROUND_HEXAGONS, GROUND_NONE};
	throw_group(thrown, &OWN_HEAT, &p->heat);
	throw_group(thrown, &OWN_HEAT_PULSE, &p->heat);
	p->heat.grounds[0].style = (enum Ground)styles[(int)(own_share(thrown, "heat.grounds.*.", "style") * 6)];
	throw_group(thrown, &OWN_GROUND, &p->heat.grounds[0]);
	throw_group(thrown, &OWN_SPECKS, &p->heat.specks[0]);
	/* Fine lines and hotspots far apart: thick ones close together would only be a blot. */
	p->line_width = 0.5 + (int)(rng_next(rng) * 4) * 0.5;
	p->height = 0.5 + js_round(rng_next(rng) * 50) / 100;
	p->center_x = p->center_y = 0.5;
	/* Light can't shine on paper. */
	if (color_lightness(p->colors[0]) > 0.62) p->heat.glow_strength = 0;
}
