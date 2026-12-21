#include "own.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "color.h"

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

#define GROUP(path, list) {path, list, sizeof list / sizeof *list}
const OwnGroup OWN_HEAT = GROUP("heat.", HEAT), OWN_HEAT_PULSE = GROUP("heat.", PULSE),
	OWN_GROUND = GROUP("heat.grounds.*.", GROUND), OWN_SPECKS = GROUP("heat.specks.*.", SPECKS),
	OWN_POINT = GROUP("", POINT), OWN_CONNECTION = GROUP("", CONNECTION), OWN_DITHER = GROUP("dither.", DITHER);

const char *const GROUND_NAMES[4] = {"none", "bands", "squares", "hexagons"};
const char *const ROUTE_NAMES[4] = {"straight", "curved", "wavy", "wandering"};
const char *const METHOD_NAMES[9] = {"bayer2", "bayer4", "bayer8", "dots", "lines", "crosshatch", "noise",
	"smooth", "crisp"};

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

uint32_t seed_of_text(const char *before, const char *text, uint32_t most) {
	size_t length = strlen(text);
	if (!*before && length && length <= 16 && strspn(text, "0123456789") == length && strtod(text, NULL) <= most)
		return (uint32_t)strtod(text, NULL);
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
static double share_of(uint32_t thrown, const char *path, const char *name) {
	Rng rng = rng_make(thrown ^ seed_of_text(path, name, MOST_SEED));
	return rng_next(&rng);
}

static void throw_group(uint32_t thrown, const OwnGroup *group, void *held) {
	for (int i = 0; i < group->count; i++) {
		const Own *own = &group->own[i];
		double share = share_of(thrown, group->path, own->name);
		if (share >= own->often) continue;
		double shown = js_round((own->low + share / own->often * (own->high - own->low)) / own->step) * own->step;
		*own_at(held, own) = js_round(shown / own->by * 1e6) / 1e6 + 0.0;
	}
}

void own_throw(Pattern *p, Rng *rng) {
	p->heat = heat_default();
	p->dither = dither_default();
	if (p->kind != K_HEATMAP && p->kind != K_DITHER) return;
	uint32_t thrown = (uint32_t)(rng_next(rng) * MOST_SEED);
	if (p->kind == K_DITHER) {
		static const uint8_t methods[] = {D_BAYER4, D_BAYER4, D_BAYER8, D_BAYER8, D_BAYER2, D_DOTS, D_LINES,
			D_CROSSHATCH, D_NOISE, D_SMOOTH, D_CRISP};
		p->dither.method = (enum Method)methods[(int)(share_of(thrown, "dither.", "method") * 11)];
		p->dither.inverts = share_of(thrown, "dither.", "inverts") < 0.15;
		throw_group(thrown, &OWN_DITHER, &p->dither);
		return;
	}
	static const uint8_t styles[] = {GROUND_BANDS, GROUND_BANDS, GROUND_BANDS, GROUND_SQUARES, GROUND_HEXAGONS, GROUND_NONE};
	throw_group(thrown, &OWN_HEAT, &p->heat);
	throw_group(thrown, &OWN_HEAT_PULSE, &p->heat);
	p->heat.grounds[0].style = (enum Ground)styles[(int)(share_of(thrown, "heat.grounds.*.", "style") * 6)];
	throw_group(thrown, &OWN_GROUND, &p->heat.grounds[0]);
	throw_group(thrown, &OWN_SPECKS, &p->heat.specks[0]);
	/* Fine lines and hotspots far apart: thick ones close together would only be a blot. */
	p->line_width = 0.5 + (int)(rng_next(rng) * 4) * 0.5;
	p->height = 0.5 + js_round(rng_next(rng) * 50) / 100;
	p->center_x = p->center_y = 0.5;
	/* Light can't shine on paper. */
	if (color_lightness(p->colors[0]) > 0.62) p->heat.glow_strength = 0;
}
