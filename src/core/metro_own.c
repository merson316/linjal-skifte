#include <math.h>
#include <string.h>

#include "kinds.h"
#include "own.h"

/* What Metro is given: its settings, what a random throw makes, and its part of a link. */

#define HELD Metro
#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define THROWN(name, field, least, most, low, high) {name, offsetof(HELD, field), least, most, low, high, 1, 100, 1, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define GROUP(list) {"metro.", list, sizeof list / sizeof *list}

/* In the order that Linjal's schema has them in, with its choices and lists between them. */
static const Own RUNNING[] = {
	PLAIN("lineWidth", line_width, 0.02, 1),
	WHOLE("mostTogether", most_together, 1, MOST_TOGETHER),
	PLAIN("bundleGap", bundle_gap, 0.02, 2),
	PLAIN("togetherness", togetherness, 0, 1),
	PLAIN("straightness", straightness, 0, 1),
	PLAIN("cornerRounding", corner_rounding, 0, 1),
	PLAIN("endsInside", ends_inside, 0, 1),
	WHOLE("loopCount", loop_count, 0, 4),
}, STYLED[] = {
	PLAIN("styledShare", styled_share, 0, 1),
}, STATIONED[] = {
	PLAIN("stationShare", station_share, 0, 1),
}, SIZED[] = {
	PLAIN("stationSize", station_size, 0, 3),
}, MET[] = {
	PLAIN("interchangeSize", interchange_size, 0, 3),
	PLAIN("nameShare", name_share, 0, 1),
	PLAIN("nameSize", name_size, 0.3, 3),
}, MOVING[] = {
	PLAIN("trainShare", train_share, 0, 1),
	PLAIN("trainLength", train_length, 0.5, 12),
	WHOLE("trainRounds", train_rounds, 1, 6),
	PLAIN("drawn", drawn, 0, 1),
	PLAIN("glow", glow, 0, 1),
	PLAIN("bulge", bulge, -1, 1),
	PLAIN("melt", melt, 0, 1),
	PLAIN("slip", slip, 0, 1),
	PLAIN("unravel", unravel, 0, 1),
	PLAIN("relief", relief, 0, 1),
}, GROUNDED[] = {
	PLAIN("riverStrength", river_strength, 0, 1),
	WHOLE("zoneCount", zone_count, 0, 8),
	WHOLE("zoneStops", zone_stops, 1, 8),
	THROWN("zoneVariety", zone_variety, 0, 1, 40, 90),
}, ZONED[] = {
	THROWN("zoneStrength", zone_strength, 0, 1, 4, 7),
};
#undef HELD
#define HELD MetroRiver
static const Own RIVER[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("angle", angle, 0, 360),
	PLAIN("width", width, 0.01, 1),
	PLAIN("bend", bend, 0, 1),
};
#undef HELD
#define HELD MetroHub
static const Own HUB[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("size", size, 0, 4),
};
#undef HELD
#define HELD MetroLine
static const Own LINE[] = {
	PLAIN("width", width, 0.1, 1),
};
#undef HELD

static const char *const DRAWN_AS[] = {"auto", "solid", "hollow", "striped", "dashed"}, *const CROSSINGS[] = {"over", "gap"},
	*const MARKS[] = {"tick", "dot", "ring", "bar"}, *const MET_MARKS[] = {"ring", "joined", "capsule"}, *const TURNS[] = {"level", "slanted"},
	*const ZONES[] = {"plates", "bands"};
enum { GROUPS = 8 };
static const struct {
	OwnGroup own;
	const char *choice; /* that comes after them, if one does */
	size_t at;
	const char *const *names;
	int count;
} PARTS[GROUPS] = {
	{GROUP(RUNNING), "lineStyle", offsetof(Metro, line_style), DRAWN_AS + 1, 4},
	{GROUP(STYLED), "crossings", offsetof(Metro, crossings), CROSSINGS, 2},
	{GROUP(STATIONED), "stationMark", offsetof(Metro, station_mark), MARKS, 4},
	{GROUP(SIZED), "interchangeMark", offsetof(Metro, interchange_mark), MET_MARKS, 3},
	{GROUP(MET), "nameTurn", offsetof(Metro, name_turn), TURNS, 2},
	{GROUP(MOVING), NULL, 0, NULL, 0},
	{GROUP(GROUNDED), "zoneShape", offsetof(Metro, zone_shape), ZONES, 2},
	{GROUP(ZONED), NULL, 0, NULL, 0},
};

static const MetroRiver USUAL_RIVER = {.x = 0.5, .y = 0.5, .width = 0.045, .bend = 0.5};
static const MetroHub USUAL_HUB = {.x = 0.5, .y = 0.5, .size = 1, .is_labelled = true};
static const MetroLine USUAL_LINE = {.width = 1};
static const OwnList LISTS[] = {
	{"rivers", offsetof(Metro, rivers), offsetof(Metro, river_count), sizeof(MetroRiver), MOST_METRO_RIVERS, &USUAL_RIVER, GROUP(RIVER), .placed_at = 0},
	{"hubs", offsetof(Metro, hubs), offsetof(Metro, hub_count), sizeof(MetroHub), MOST_METRO_HUBS, &USUAL_HUB, GROUP(HUB),
		.placed_at = offsetof(MetroHub, is_labelled), .flag = "isLabelled"},
	{"lines", offsetof(Metro, lines), offsetof(Metro, line_count), sizeof(MetroLine), MOST_METRO_LINES, &USUAL_LINE, GROUP(LINE), "style",
		offsetof(MetroLine, style), DRAWN_AS, 5, offsetof(MetroLine, is_loop), "isLoop"},
};

Metro metro_default(void) {
	return (Metro){.line_width = 0.23, .most_together = 5, .bundle_gap = 0.12, .togetherness = 0.7, .straightness = 0.6, .corner_rounding = 0.6, .ends_inside = 0.35,
		.line_style = RUN_HOLLOW, .station_share = 0.6, .station_size = 1, .interchange_mark = MET_CAPSULE, .interchange_size = 1, .name_size = 1,
		.train_length = 3, .train_rounds = 1, .drawn = 1, .river_strength = 0.24, .zone_stops = 2, .zone_variety = 0.7, .zone_strength = 0.04, .deals_hubs = true};
}

#define BLACK 0x1000000 /* a 0 would end the list */
static const uint32_t OWN_SETS[10][9] = {
	{0xf7f4ec, 0xd6282f, 0x0a5fb4, 0x0b8a4b, 0xf4b719, 0x6c3a93, 0x14a3b8, 0x1d2433}, /* Pocket map */
	{BLACK, 0xff453a, 0x0a84ff, 0x30d158, 0xffd60a, 0xbf5af2, 0x64d2ff, 0xff9f0a},    /* Last train */
	{0x2a1512, 0xff6b4a, 0xffc857, 0xf4ead5, 0x7fc8a9, 0xe59ac0, 0x6fa8dc},           /* Enamel sign */
	{0xf4efe4, 0x15181e},                                                             /* Engineer's ink */
	{0x0f3a73, 0xffffff, 0x9cc4f0, 0xffd166},                                         /* Tunnel plan */
	{0xfdf3f0, 0xf28b9b, 0x7fb3e6, 0x7cc8a2, 0xf3c26b, 0xb79be0, 0x68c5c9},           /* Sugar line */
	{0xf3ecdd, 0xe0442e, 0x1f3f77},                                                   /* Red and blue line */
	{0xe1251b, 0xffffff},                                                             /* Emergency brake */
	{0x101b26, 0x5ad1c5, 0xf2a65a, 0xef6f6c, 0x8fb8ff, 0xe9edf0},                     /* Wet platform */
	{0xe9dcc0, 0x9c3b2e, 0x2f5d50, 0xc98a2b, 0x3b4a6b, 0x7a5172},                     /* Old ticket */
};

static double rounded(double x) { return js_round(x * 1000) / 1000 + 0.0; }

/* A whole map each time, now and then with one odd thing. */
void metro_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	static const uint8_t STYLES[21] = {0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 4, 4, 5, 5, 6, 6}, TURNED[] = {45, 90, 30},
		STOPS[] = {STOP_TICK, STOP_TICK, STOP_TICK, STOP_DOT, STOP_RING, STOP_BAR}, MEETS[] = {MET_CAPSULE, MET_CAPSULE, MET_JOINED, MET_RING};
	Metro *o = &p->metro;
	throw_group(thrown, &PARTS[6].own, o);
	throw_group(thrown, &PARTS[7].own, o);
	enum { KIND, DEALT, IS_OWN, LARGE, MANY, GROUND, X, Y, TURN, NAMED, ODD, WHICH, MUCH, WIDE, ROUND, STOP, MARK, MEET, STYLE, INSIDE, TRAINS, ANGLE, ROLLS };
	double r[ROLLS];
	for (int i = 0; i < ROLLS; i++) r[i] = rng_next(rng);
	const double much = r[MUCH], ground = r[GROUND];
	p->variant = STYLES[pick_by(r[KIND], 21)];
	p->size = js_round(48 + pow(r[LARGE], 1.5) * 36);
	p->count = p->variant == METRO_CALM ? 2 + pick_by(r[MANY], 2) : 5 + pick_by(r[MANY], 5);
	p->angle = r[ANGLE] < 0.9 ? 0 : TURNED[pick_by(r[ANGLE] * 10 - 9, 3)];
	p->has_lines = false;
	if (r[IS_OWN] < 0.9 && !in_set) wear_own(p, OWN_SETS[pick_by(r[DEALT], 10)]);
	o->line_width = rounded(0.19 + r[WIDE] * 0.08);
	o->corner_rounding = rounded(0.45 + r[ROUND] * 0.55);
	o->ends_inside = rounded(0.2 + r[INSIDE] * 0.3);
	o->station_share = rounded(0.5 + r[STOP] * 0.25);
	o->station_mark = STOPS[pick_by(r[MARK], 6)], o->interchange_mark = MEETS[pick_by(r[MEET], 4)];
	o->styled_share = r[STYLE] < 0.25 ? 0.35 : 0;
	o->line_style = RUN_HOLLOW + pick_by(fmod(r[STYLE] * 4, 1), 3);
	o->name_share = r[NAMED] < 0.125 ? rounded(0.4 + r[NAMED] * 4.8) : 0;
	o->name_turn = r[NAMED] < 0.03;
	o->train_share = r[TRAINS] < 0.2 ? 0.6 : 0;
	o->river_count = ground < 1.0 / 3;
	if (o->river_count) o->rivers[0] = (MetroRiver){"r1", rounded(0.25 + r[X] * 0.5), rounded(0.25 + r[Y] * 0.5), pick_by(r[TURN], 4) * 45, rounded(0.035 + much * 0.03),
		rounded(0.35 + r[TURN] * 0.5)};
	o->zone_count = ground > 0.9 ? 3 + pick_by(much, 2) : 0;
	o->zone_shape = ground > 0.95;
	switch (r[ODD] < 1.0 / 6 ? pick_by(r[WHICH], 6) : -1) {
	case 0: o->bulge = rounded(much < 0.6 ? 0.25 + much * 0.6 : -0.1 - much * 0.3); break;
	case 1: o->melt = rounded(0.4 + much * 0.6); break;
	case 2: o->slip = rounded(0.15 + much * 0.45); break;
	case 3: o->unravel = rounded(0.4 + much * 0.6); break;
	case 4: o->relief = rounded(0.5 + much * 0.5); break;
	case 5: o->glow = rounded(0.35 + much * 0.5); break;
	default: break;
	}
}

/* Which hubs a line goes by: those that aren't there, or are named again, count for nothing. */
static bool hubs_of(const Members *item, const Metro *o, MetroLine *line) {
	Reader r;
	if (!member(item, "hubIds", &r)) return true;
	if (!next_is(&r, '[')) return false;
	for (int i = 0; !next_is(&r, ']'); i++) {
		char id[ID_ROOM + 1];
		if (i == MOST_METRO_HUBS || (i && !next_is(&r, ',')) || !read_string(&r, id, sizeof id)) return false;
		for (int k = 0; k < o->hub_count; k++)
			if (!strcmp(o->hubs[k].id, id) && !memchr(line->hubs, k, (size_t)line->hub_count)) line->hubs[line->hub_count++] = (uint8_t)k;
	}
	return true;
}

enum LinkRead metro_from(const Members *top, Pattern *p) {
	Reader at;
	Members m, item;
	Metro *o = &p->metro;
	if (!member(top, "metro", &at)) return LINK_READ;
	if (!read_object(&at, &m) || !flag_of(&m, "dealsHubs", &o->deals_hubs)) return LINK_NOT;
	enum LinkRead read = LINK_READ;
	for (int i = 0; i < GROUPS && read == LINK_READ; i++) {
		if (!own_of(&m, &PARTS[i].own, o)) return LINK_NOT;
		if (PARTS[i].choice) read = name_of(&m, PARTS[i].choice, PARTS[i].names, PARTS[i].count, (int *)((char *)o + PARTS[i].at));
	}
	if (read == LINK_READ) read = lists_from(&m, LISTS, 3, o);
	if (read != LINK_READ || !member(&m, "lines", &at) || !next_is(&at, '[')) return read;
	for (int i = 0; i < o->line_count; i++) {
		char id[ID_ROOM];
		bool more;
		next_item(&at, i == 0, &item, id, &more);
		if (!hubs_of(&item, o, &o->lines[i]) || !color_or_none(&item, "color", &o->lines[i].color)) return LINK_NOT;
	}
	return LINK_READ;
}

void metro_put(Writer *w, const Pattern *p) {
	const Metro *o = &p->metro;
	put(w, ",\"metro\":{");
	for (int i = 0; i < GROUPS; i++) {
		if (i == 6) put_lists(w, LISTS, 1, o, ",");
		put_own(w, &PARTS[i].own, o, i ? "," : "");
		if (PARTS[i].choice) put(w, ",\"%s\":\"%s\"", PARTS[i].choice, PARTS[i].names[*(const int *)((const char *)o + PARTS[i].at)]);
	}
	put(w, ",\"dealsHubs\":%s", o->deals_hubs ? "true" : "false");
	put_lists(w, &LISTS[1], 1, o, ",");
	put(w, ",\"lines\":[");
	for (int i = 0; i < o->line_count; i++) {
		const MetroLine *line = &o->lines[i];
		put(w, "%s{\"id\":\"%s\",\"hubIds\":[", i ? "," : "", line->id);
		for (int k = 0; k < line->hub_count; k++) put(w, "%s\"%s\"", k ? "," : "", o->hubs[line->hubs[k]].id);
		put(w, "],\"isLoop\":%s", line->is_loop ? "true" : "false");
		put_color(w, "color", line->color);
		put(w, ",\"style\":\"%s\"", DRAWN_AS[line->style]);
		put_own(w, &LISTS[2].numbers, line, ",");
		put(w, "}");
	}
	put(w, "]}");
}
