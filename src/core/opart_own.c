#include <math.h>
#include <stddef.h>
#include <string.h>

#include "color.h"
#include "kinds.h"

/* What Op art is thrown with, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define SHARE(name, field) PLAIN(name, field, 0, 1)

/* In the order that Linjal's schema has them in. */
#define HELD OpArt
static const Own FIGURE[] = {PLAIN("overallStrength", overall_strength, 0, 2), PLAIN("inkShare", ink_share, 0.1, 0.9)};
#undef HELD
#define HELD OpWarp
static const Own WARP[] = {SHARE("x", x), SHARE("y", y), PLAIN("size", size, 0.05, 3), PLAIN("strength", strength, -1, 1), SHARE("rim", rim),
	PLAIN("angle", angle, -180, 180), PLAIN("waveCount", wave_count, 0.5, 12), PLAIN("waveShift", wave_shift, -100, 100),
	SHARE("accentStrength", accent_strength), SHARE("tone", tone)};
#undef HELD
#define HELD OpTunnel
static const Own TUNNEL[] = {SHARE("x", x), SHARE("y", y), PLAIN("twist", twist, -1, 1), SHARE("accentStrength", accent_strength), SHARE("tone", tone)};
#undef HELD
#define HELD OpLight
static const Own LIGHT[] = {PLAIN("angle", angle, -180, 180), SHARE("strength", strength)};
#undef HELD

#define GROUP(list) {"opArt.", list, sizeof list / sizeof *list}
static const OwnGroup OWN_FIGURE = GROUP(FIGURE), OWN_WARP = GROUP(WARP), OWN_TUNNEL = GROUP(TUNNEL), OWN_LIGHT = GROUP(LIGHT);
static const char *const WARP_NAMES[] = {"bulge", "twirl", "roll", "wave"};
static const char *const INKS_NAMES[] = {"one", "turn"};

static OpWarp warp_default(void) {
	return (OpWarp){.x = 0.5, .y = 0.5, .size = 0.9, .strength = 0.7, .rim = 0.7, .wave_count = 3, .tone = 1};
}

static OpTunnel tunnel_default(void) { return (OpTunnel){.x = 0.5, .y = 0.5, .twist = 0.4, .tone = 1}; }

OpArt op_art_default(void) {
	OpArt o = {.overall_strength = 1, .ink_share = 0.5, .warp_count = 2, .tunnel_count = 1, .light_count = 1,
		.warps = {warp_default(), warp_default()}, .tunnels = {tunnel_default()}, .lights = {{"l1", -40, 0}}};
	OpWarp *first = &o.warps[0], *second = &o.warps[1];
	strcpy(first->id, "w1");
	first->x = 0.35, first->y = 0.46, first->size = 1.05, first->strength = 0.75, first->accent_strength = 1;
	strcpy(second->id, "w2");
	second->x = 0.76, second->y = 0.66, second->size = 0.85, second->strength = -0.7, second->rim = 0.3;
	strcpy(o.tunnels[0].id, "t1");
	o.tunnels[0].accent_strength = 1;
	return o;
}

/* --- Thrown at random --- */

/* The ground, the ink, then what gathers in the middle of a warp. */
static const struct {
	int count;
	uint32_t colors[4];
} OP_ART_SETS[] = {
	{3, {0xf7f3ea, 0x111013, 0xd8291c}},           /* Poster red */
	{2, {0xffffff, 0x0b0b0c}},                     /* Black and white */
	{3, {0x111013, 0xf7f3ea, 0xff4a2b}},           /* Night red */
	{4, {0xf4f1e8, 0x14213d, 0x1f5bff, 0x00b8a9}}, /* Electric */
	{4, {0xfff4df, 0x1d1a3a, 0xff7a00, 0xe5127d}}, /* Tangerine */
	{4, {0x16122b, 0xefeafc, 0x8f6bff, 0xff5fa8}}, /* Violet */
	{4, {0xefe9d2, 0x20261c, 0x6f7d2a, 0xd99a1c}}, /* Olive */
	{4, {0x071c22, 0xe6f4ee, 0x19b5a5, 0xffb53b}}, /* Teal */
};

/* Which warps go together: each bends one part of the picture and leaves another calm. */
enum Look { LOOK_BALL, LOOK_PAIR, LOOK_BALLS, LOOK_TWIRL, LOOK_FOLDS, LOOK_SEA };

typedef struct {
	Rng *rng;
	OpArt *o;
	bool mirrored;
	double accent;
} Throw;

static double hundredths(double x) { return js_round(x * 100) / 100; }
static double share(Rng *rng, double low, double high) { return hundredths(low + rng_next(rng) * (high - low)); }
static bool often(Rng *rng, double chance) { return rng_next(rng) < chance; }
static double across(const Throw *t, double x) { return hundredths(t->mirrored ? 1 - x : x); }

#define PICK(rng, ...) ((const int16_t[]){__VA_ARGS__})[ \
	pick_by(rng_next(rng), (int)(sizeof((const int16_t[]){__VA_ARGS__}) / sizeof(int16_t)))]

static OpWarp *add_warp(Throw *t, enum WarpKind kind) {
	OpWarp *warp = &t->o->warps[t->o->warp_count++];
	*warp = warp_default();
	warp->id[0] = 'w';
	warp->id[1] = (char)('0' + t->o->warp_count);
	warp->kind = kind;
	return warp;
}

/* A ball with its middle and its size between these, in hundredths. */
static OpWarp *add_ball(Throw *t, const uint8_t low[3], const uint8_t high[3]) {
	OpWarp *warp = add_warp(t, WARP_BULGE);
	warp->x = across(t, share(t->rng, low[0] / 100.0, high[0] / 100.0));
	warp->y = share(t->rng, low[1] / 100.0, high[1] / 100.0);
	warp->size = share(t->rng, low[2] / 100.0, high[2] / 100.0);
	warp->strength = share(t->rng, 0.6, 0.95);
	warp->rim = share(t->rng, 0.6, 0.9);
	warp->accent_strength = t->accent;
	return warp;
}
#define BALL(t, x1, x2, y1, y2, size1, size2) add_ball(t, (const uint8_t[]){x1, y1, size1}, (const uint8_t[]){x2, y2, size2})

static void throw_warps(Throw *t, enum Look look, int style) {
	Rng *rng = t->rng;
	OpWarp *warp;
	switch (look) {
	case LOOK_BALL: BALL(t, 36, 64, 44, 56, 105, 150); break;
	case LOOK_PAIR:
		BALL(t, 26, 38, 38, 55, 85, 115);
		warp = add_warp(t, WARP_BULGE);
		warp->x = across(t, share(rng, 0.7, 0.8));
		warp->y = share(rng, 0.5, 0.72);
		warp->size = share(rng, 0.75, 1);
		warp->strength = -share(rng, 0.5, 0.85);
		warp->rim = 0.3;
		break;
	case LOOK_BALLS:
		BALL(t, 24, 32, 40, 62, 85, 105);
		BALL(t, 70, 78, 22, 36, 45, 60);
		BALL(t, 74, 86, 74, 82, 30, 42)->tone = 0;
		break;
	case LOOK_TWIRL:
		warp = add_warp(t, WARP_TWIRL);
		warp->x = across(t, share(rng, 0.35, 0.65));
		warp->y = share(rng, 0.42, 0.58);
		warp->size = share(rng, 1.1, 1.7);
		warp->strength = often(rng, 0.5) ? -1 : 1;
		warp->strength *= share(rng, 0.3, 0.6);
		warp->rim = 0.3;
		warp->accent_strength = t->accent;
		break;
	case LOOK_FOLDS: {
		double angle = style != OP_STRIPES ? PICK(rng, 20, -20, 35, -35) : PICK(rng, 0, 20, -20, 35);
		warp = add_warp(t, WARP_ROLL);
		warp->x = 0.3;
		warp->size = share(rng, 0.7, 1);
		warp->strength = share(rng, 0.6, 0.9);
		warp->angle = angle;
		warp->accent_strength = t->accent;
		warp = add_warp(t, WARP_ROLL);
		warp->x = 0.76;
		warp->size = share(rng, 0.6, 0.9);
		warp->strength = -share(rng, 0.5, 0.8);
		warp->rim = 0.3;
		warp->angle = angle;
		break;
	}
	default:
		warp = add_warp(t, WARP_WAVE);
		warp->size = 3;
		warp->strength = share(rng, 0.3, 0.55);
		warp->rim = 0;
		warp->angle = style == OP_STRIPES ? PICK(rng, 0, 0, 15, -15) : PICK(rng, 90, 0, 45);
		warp->wave_count = PICK(rng, 3, 4, 5);
		BALL(t, 35, 60, 42, 58, 70, 100);
	}
}

/* Where tunnels go, by how many there are, and pairs twice as often. */
static void throw_tunnels(Throw *t) {
	static const struct {
		int count;
		uint8_t at[3][2];
	} places[] = {{1, {{50, 50}}}, {2, {{29, 42}, {71, 58}}}, {3, {{24, 32}, {76, 36}, {46, 80}}}, {2, {{29, 42}, {71, 58}}}};
	OpArt *o = t->o;
	int which = pick_by(rng_next(t->rng), 4);
	/* All wound the same way round. One alone looks good straight too; between several that are, the squares part. */
	double twist = 0;
	if (!(places[which].count == 1 && often(t->rng, 0.35))) {
		twist = often(t->rng, 0.5) ? -1 : 1;
		twist *= share(t->rng, 0.28, 0.5);
	}
	o->tunnel_count = places[which].count;
	for (int i = 0; i < o->tunnel_count; i++) {
		OpTunnel *tunnel = &o->tunnels[i];
		*tunnel = tunnel_default();
		tunnel->id[0] = 't';
		tunnel->id[1] = (char)('1' + i);
		tunnel->x = across(t, places[which].at[i][0] / 100.0 + share(t->rng, -0.06, 0.06));
		tunnel->y = hundredths(places[which].at[i][1] / 100.0 + share(t->rng, -0.06, 0.06));
		tunnel->twist = twist;
		tunnel->accent_strength = t->accent;
	}
}

/* A set made for it, or else the pattern's own colours, lightest on darkest or the other way round: the figure lives by
 * contrast. */
static void throw_colors(Pattern *p, Rng *rng, bool in_set) {
	Rgba sorted[MOST_COLORS];
	int count = p->color_count;
	for (int i = 0; i < count; i++) {
		int at = i;
		for (; at > 0 && color_lightness(sorted[at - 1]) > color_lightness(p->colors[i]); at--) sorted[at] = sorted[at - 1];
		sorted[at] = p->colors[i];
	}
	bool dark_first = often(rng, 0.5);
	int set = often(rng, 0.9) ? pick_by(rng_next(rng), (int)(sizeof OP_ART_SETS / sizeof *OP_ART_SETS)) : -1;
	if (set >= 0 && !in_set) {
		p->set = SET_ITS_OWN;
		memset(p->colors, 0, sizeof p->colors);
		p->color_count = OP_ART_SETS[set].count;
		for (int i = 0; i < p->color_count; i++) {
			uint32_t hex = OP_ART_SETS[set].colors[i];
			p->colors[i] = (Rgba){(uint8_t)(hex >> 16), (uint8_t)(hex >> 8), (uint8_t)hex, 255};
		}
		return;
	}
	if (count < 2) return;
	p->colors[0] = sorted[dark_first ? 0 : count - 1];
	p->colors[1] = sorted[dark_first ? count - 1 : 0];
	for (int i = 2; i < count; i++) p->colors[i] = sorted[i - 1];
}

/* The warps, the colours and how it's inked are all picked to go together. */
void op_art_throw(Pattern *p, Rng *rng, bool in_set) {
	static const uint8_t sizes[][2] = {{28, 56}, {10, 20}, {24, 46}, {30, 58}, {30, 64}};
	OpArt *o = &p->op_art;
	p->variant = PICK(rng, OP_CHECKS, OP_CHECKS, OP_CHECKS, OP_STRIPES, OP_STRIPES, OP_STRIPES, OP_DOTS, OP_DOTS, OP_CUBES, OP_TUNNEL, OP_TUNNEL);
	enum Look look = (enum Look)PICK(rng, LOOK_BALL, LOOK_BALL, LOOK_PAIR, LOOK_PAIR, LOOK_PAIR, LOOK_BALLS, LOOK_TWIRL, LOOK_FOLDS, LOOK_SEA);
	throw_colors(p, rng, in_set);
	Throw t = {.rng = rng, .o = o};
	t.mirrored = often(rng, 0.5);
	t.accent = p->color_count > 2 && often(rng, 0.75);
	/* Tunnels are thrown for every style, and warps for every one, but only a style's own are kept. */
	const OpArt usual = *o;
	throw_tunnels(&t);
	o->warp_count = 0;
	throw_warps(&t, look, p->variant);
	if (p->variant == OP_TUNNEL) {
		o->warp_count = 0;
	} else {
		o->tunnel_count = usual.tunnel_count;
		memcpy(o->tunnels, usual.tunnels, sizeof o->tunnels);
	}
	bool lit = often(rng, 0.3);
	p->size = js_round(share(rng, sizes[p->variant][0], sizes[p->variant][1]));
	/* Rolls bend across their angle, which stripes that lie along it wouldn't show. */
	if (look == LOOK_FOLDS || look == LOOK_SEA) p->angle = look == LOOK_FOLDS && p->variant == OP_STRIPES ? 90 : 0;
	else p->angle = p->variant == OP_CUBES || p->variant == OP_TUNNEL ? 0 : PICK(rng, 0, 0, 0, 0, 45, -20, 90);
	o->inks_in_turn = p->color_count > 3 && t.accent == 0 && often(rng, 0.5);
	o->lights[0].strength = lit ? share(rng, 0.35, 0.7) : 0;
}

/* --- In a link --- */

enum { WARPS, TUNNELS, LIGHTS, LISTS };
static const char *const LIST_NAMES[LISTS] = {"warps", "tunnels", "lights"};

static const char *id_in(const OpArt *o, int list, int at) {
	return list == WARPS ? o->warps[at].id : list == TUNNELS ? o->tunnels[at].id : o->lights[at].id;
}

/* One of a list, whose id was read before. */
static enum LinkRead item_from(const Members *m, const char *id, OpArt *o, int list, int at) {
	if (list == LIGHTS) {
		o->lights[at] = (OpLight){.angle = -40};
		strcpy(o->lights[at].id, id);
		return own_of(m, &OWN_LIGHT, &o->lights[at]) ? LINK_READ : LINK_NOT;
	}
	if (list == TUNNELS) {
		OpTunnel *tunnel = &o->tunnels[at];
		*tunnel = tunnel_default();
		strcpy(tunnel->id, id);
		return own_of(m, &OWN_TUNNEL, tunnel) && flag_of(m, "isPlaced", &tunnel->is_placed) ? LINK_READ : LINK_NOT;
	}
	OpWarp *warp = &o->warps[at];
	*warp = warp_default();
	strcpy(warp->id, id);
	int kind = 0;
	enum LinkRead read = name_of(m, "kind", WARP_NAMES, 4, &kind);
	warp->kind = (enum WarpKind)kind;
	return read != LINK_READ ? read : own_of(m, &OWN_WARP, warp) && flag_of(m, "isPlaced", &warp->is_placed) ? LINK_READ : LINK_NOT;
}

static enum LinkRead list_from(Reader *from, OpArt *o, int list) {
	static const int mosts[LISTS] = {MOST_WARPS, MOST_TUNNELS, MOST_LOTS};
	int *const counts[LISTS] = {&o->warp_count, &o->tunnel_count, &o->light_count};
	Members item;
	char id[ID_ROOM];
	if (!next_is(from, '[')) return LINK_NOT;
	int count = 0;
	bool more, read = next_item(from, true, &item, id, &more);
	for (; read && more; read = next_item(from, false, &item, id, &more)) {
		if (count == mosts[list]) return LINK_NOT;
		for (int i = 0; i < count; i++)
			if (strcmp(id_in(o, list, i), id) == 0) return LINK_NOT;
		enum LinkRead known = item_from(&item, id, o, list, count++);
		if (known != LINK_READ) return known;
	}
	*counts[list] = count;
	return read ? LINK_READ : LINK_NOT;
}

enum LinkRead op_art_from(const Members *top, Pattern *p) {
	OpArt *o = &p->op_art;
	Reader from;
	Members m;
	if (!member(top, "opArt", &from)) return LINK_READ;
	if (!read_object(&from, &m) || !own_of(&m, &OWN_FIGURE, o)) return LINK_NOT;
	int inks = o->inks_in_turn;
	enum LinkRead read = name_of(&m, "inksBy", INKS_NAMES, 2, &inks);
	o->inks_in_turn = inks;
	for (int list = 0; list < LISTS && read == LINK_READ; list++)
		if (member(&m, LIST_NAMES[list], &from)) read = list_from(&from, o, list);
	return read;
}

static void put_list(Writer *w, const OpArt *o, int list) {
	const int counts[LISTS] = {o->warp_count, o->tunnel_count, o->light_count};
	put(w, "\"%s\":[", LIST_NAMES[list]);
	for (int i = 0; i < counts[list]; i++) {
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", id_in(o, list, i));
		if (list == WARPS) put(w, ",\"kind\":\"%s\"", WARP_NAMES[o->warps[i].kind]);
		put_own(w, list == WARPS ? &OWN_WARP : list == TUNNELS ? &OWN_TUNNEL : &OWN_LIGHT,
			list == WARPS ? (const void *)&o->warps[i] : list == TUNNELS ? (const void *)&o->tunnels[i] : &o->lights[i], ",");
		if (list != LIGHTS) put(w, ",\"isPlaced\":%s", (list == WARPS ? o->warps[i].is_placed : o->tunnels[i].is_placed) ? "true" : "false");
		put(w, "}");
	}
	put(w, "]");
}

/* In the order that Linjal's schema has them in. */
void op_art_put(Writer *w, const Pattern *p) {
	const OpArt *o = &p->op_art;
	put(w, ",\"opArt\":{");
	put_list(w, o, WARPS);
	put(w, ",");
	put_list(w, o, TUNNELS);
	put_own(w, &OWN_FIGURE, o, ",");
	put(w, ",\"inksBy\":\"%s\",", INKS_NAMES[o->inks_in_turn]);
	put_list(w, o, LIGHTS);
	put(w, "}");
}
