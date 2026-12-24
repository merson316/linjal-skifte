#include <string.h>

#include "kinds.h"
#include "own.h"
#include "weave_parts.h"

#define SHARE(name, field) {name, offsetof(HELD, field), 0, 1, 0, 0, 1, 1, 0, false}
#define THROWN(name, field, least, most, low, high, often) {name, offsetof(HELD, field), least, most, low, high, 1, 100, often, false}
#define NUMBER(name, field, least, most, whole) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, whole}
#define GROUP(name, path, list) static const OwnGroup name = {path, list, sizeof list / sizeof *list}

#define HELD WeaveDraft
static const Own COUNTS[] = {NUMBER("overCount", over_count, 1, 16, true), NUMBER("underCount", under_count, 1, 16, true),
	NUMBER("twillStep", twill_step, 1, 16, true)};
static const Own TURNS[] = {NUMBER("turnEvery", turn_every, 1, 64, true)};
#undef HELD
#define HELD Weave
static const Own RUNS[] = {NUMBER("warpRun", warp_run, 1, 64, true), NUMBER("weftRun", weft_run, 1, 64, true)};
static const Own WEFT[] = {NUMBER("weftScale", weft_scale, 0.2, 5, false)};
static const Own STRANDS[] = {
	SHARE("endRoundness", spun.end_roundness),
	THROWN("depth", depth, 0, 1, 15, 70, 1),
	NUMBER("depthReach", depth_reach, 0.05, 1, false),
	SHARE("roundness", spun.roundness),
	THROWN("gloss", spun.gloss, 0, 1, 0, 35, 1),
	NUMBER("fiberCount", spun.fiber_count, 0, 16, true),
};
#undef HELD
#define HELD WeaveArea
static const Own AREA[] = {NUMBER("strandCount", strand_count, 1, 200, true), NUMBER("spacing", spacing, 0, 200, true),
	NUMBER("offset", offset, 0, 200, true)};
#undef HELD
#define HELD WeaveStripe
static const Own STRIPE[] = {NUMBER("strandCount", strand_count, 1, 64, true),
	NUMBER("colorNumber", color_number, 1, 64, true), NUMBER("widthScale", width_scale, 0.2, 8, false)};
#undef HELD
#define HELD WeaveSpun
static const Own SPUN[] = {SHARE("roundness", roundness), SHARE("gloss", gloss), NUMBER("fiberCount", fiber_count, 0, 16, true)};
#undef HELD
#define HELD WeaveStreaks
static const Own STREAKS_ON[] = {SHARE("share", share)};
static const Own STREAKS[] = {
	{"length", offsetof(WeaveStreaks, length), 0.5, 80, 3, 16, 0.5, 1, 1, false},
	{"spacing", offsetof(WeaveStreaks, spacing), 0.5, 80, 6, 30, 0.5, 1, 1, false},
	SHARE("softness", softness),
};
static const Own SPEED[] = {NUMBER("speed", speed, -8, 8, true)};
#undef HELD
#define HELD WeaveShine
static const Own SHINE[] = {
	THROWN("strength", strength, 0, 1, 10, 45, 0.6),
	THROWN("width", width, 0.05, 2, 30, 120, 1),
	{"angle", offsetof(WeaveShine, angle), -360, 360, 15, 75, 1, 1, 1, false},
	THROWN("place", place, 0, 1, 15, 85, 1),
};
#undef HELD
#define HELD WeaveFinish
static const Own FINISH_ON[] = {SHARE("share", share)};
static const Own FINISH[] = {
	SHARE("roundness", spun.roundness),
	SHARE("gloss", spun.gloss),
	NUMBER("fiberCount", spun.fiber_count, 0, 16, true),
	SHARE("endRoundness", spun.end_roundness),
	NUMBER("widthShare", width_share, 0.1, 1, false),
	SHARE("stray", stray),
};
#undef HELD

#define STREAKS_PATH "weave.streaks.*."
GROUP(OWN_COUNTS, "weave.", COUNTS);
GROUP(OWN_TURNS, "weave.", TURNS);
GROUP(OWN_RUNS, "weave.", RUNS);
GROUP(OWN_WEFT, "weave.", WEFT);
GROUP(OWN_STRANDS, "weave.", STRANDS);
GROUP(OWN_AREA, "", AREA);
GROUP(OWN_STRIPE, "", STRIPE);
GROUP(OWN_SPUN, "", SPUN);
GROUP(OWN_STREAKS_ON, STREAKS_PATH, STREAKS_ON);
GROUP(OWN_STREAKS, STREAKS_PATH, STREAKS);
GROUP(OWN_SPEED, STREAKS_PATH, SPEED);
GROUP(OWN_SHINE, "weave.shines.*.", SHINE);
GROUP(OWN_FINISH_ON, "weave.finishes.*.", FINISH_ON);
GROUP(OWN_FINISH, "weave.finishes.*.", FINISH);

static const char *const ORDERS[WEAVE_ORDERS] = {"single", "turns", "tartan", "cabin", "mixed", "fade", "blend", "same"};
static const char *const ON[3] = {"both", "warp", "weft"};
static const char *const STREAK_COLORS[3] = {"next", "last", "light"};
static const char *const AREA_SHAPES[6] = {"down", "across", "squares", "checks", "diamonds", "border"};
/* Cane and hexagonal are no drafts, so no area is woven so. */
static const char *const AREA_STYLES[7] = {"twill", "plain", "herringbone", "diamond", "satin", "basket", "own"};
static enum WeaveStyle style_of(int named) { return named == 6 ? WEAVE_OWN : (enum WeaveStyle)named; }
static const char *name_of_style(enum WeaveStyle style) { return AREA_STYLES[style == WEAVE_OWN ? 6 : style]; }

static WeaveDraft draft_default(void) {
	return (WeaveDraft){.over_count = 2, .under_count = 2, .twill_step = 1, .turn_every = 8, .own_rows = 4,
		.own_draft = {"1100", "0110", "0011", "1001"}};
}

static WeaveArea area_default(void) {
	return (WeaveArea){.style = WEAVE_PLAIN, .draft = draft_default(), .shape = AREA_BORDER, .strand_count = 12, .spacing = 12};
}

static WeaveStripe stripe_default(void) {
	return (WeaveStripe){.strand_count = 4, .color_number = 2, .width_scale = 1, .finish = {.roundness = 0.8, .gloss = 0.6}};
}

static WeaveStreaks streaks_default(void) {
	return (WeaveStreaks){.id = "s1", .share = 0.3, .length = 7, .spacing = 14, .speed = 1};
}

static WeaveShine shine_default(void) {
	return (WeaveShine){.id = "l1", .strength = 0.3, .width = 0.6, .angle = 35, .place = 0.35};
}

static WeaveFinish finish_default(void) {
	return (WeaveFinish){.id = "f1", .share = 1, .strands = STRANDS_WEFT, .width_share = 1, .spun = {.roundness = 0.8, .gloss = 0.6}};
}

Weave weave_default(void) {
	Weave weave = {.draft = draft_default(), .warp_order = ORDER_TURNS, .weft_order = ORDER_SAME, .splits_colors = true,
		.tucks_under = true, .warp_run = 2, .weft_run = 2, .weft_scale = 1, .depth = 0.5, .depth_reach = 0.6,
		.spun = {.roundness = 0.3, .gloss = 0.2}, .streaks_count = 1, .shine_count = 1, .finish_count = 1,
		.streaks = {streaks_default()}, .shines = {shine_default()}, .finishes = {finish_default()}};
	/* There are some, but none of the strands are. */
	weave.streaks[0].share = weave.finishes[0].share = 0;
	return weave;
}

/* --- Thrown --- */

void weave_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	static const char *const own = "weave.";
	Weave *weave = &p->weave;
	WeaveStreaks *streaks = &weave->streaks[0];
	weave->draft.leans_left = own_share(thrown, own, "leansLeft") < 0.3;
	weave->warp_order = (enum WeaveOrder)CHOICE(thrown, own, "warpOrder", ORDER_SINGLE, ORDER_TURNS, ORDER_TARTAN);
	weave->splits_colors = own_share(thrown, own, "splitsColors") < 0.5;
	throw_group(thrown, &OWN_STRANDS, weave);
	streaks->color_from = (enum WeaveStreakColor)CHOICE(thrown, STREAKS_PATH, "colorFrom", STREAK_NEXT, STREAK_LAST, STREAK_LAST,
		STREAK_LIGHT);
	streaks->strands = (enum WeaveStrands)CHOICE(thrown, STREAKS_PATH, "strands", STRANDS_BOTH, STRANDS_BOTH, STRANDS_WARP,
		STRANDS_WEFT);
	throw_group(thrown, &OWN_STREAKS, streaks);
	throw_group(thrown, &OWN_SHINE, &weave->shines[0]);
	weave_look(p, rng, in_set);
}

/* --- Out of a link --- */

/* A name out of a list of them, if it's said. */
#define NAMED(m, name, names, to, type) do { \
		int at_ = (int)(to); \
		enum LinkRead read_ = name_of(m, name, names, (int)(sizeof names / sizeof *names), &at_); \
		if (read_ != LINK_READ) return read_; \
		(to) = (type)at_; \
	} while (0)

static enum LinkRead draft_from(const Members *m, WeaveDraft *draft) {
	Reader r;
	if (!own_of(m, &OWN_COUNTS, draft) || !own_of(m, &OWN_TURNS, draft) || !flag_of(m, "leansLeft", &draft->leans_left)) return LINK_NOT;
	if (!member(m, "ownDraft", &r)) return LINK_READ;
	if (!next_is(&r, '[')) return LINK_NOT;
	draft->own_rows = 0;
	do {
		char row[MOST_OWN_STRANDS + 2];
		if (draft->own_rows == MOST_OWN_STRANDS || !read_string(&r, row, sizeof row)) return LINK_NOT;
		size_t length = strlen(row);
		if (!length || length > MOST_OWN_STRANDS || strspn(row, "01") != length) return LINK_NOT;
		strcpy(draft->own_draft[draft->own_rows++], row);
	} while (next_is(&r, ','));
	return next_is(&r, ']') ? LINK_READ : LINK_NOT;
}

static enum LinkRead area_from(const Members *m, void *item) {
	WeaveArea *area = item, usual = area_default();
	memcpy(usual.id, area->id, ID_ROOM);
	*area = usual;
	int style = WEAVE_PLAIN;
	NAMED(m, "style", AREA_STYLES, style, int);
	area->style = style_of(style);
	NAMED(m, "shape", AREA_SHAPES, area->shape, enum WeaveShape);
	return own_of(m, &OWN_AREA, area) ? draft_from(m, &area->draft) : LINK_NOT;
}

static enum LinkRead stripe_from(const Members *m, void *item) {
	WeaveStripe *stripe = item, usual = stripe_default();
	memcpy(usual.id, stripe->id, ID_ROOM);
	*stripe = usual;
	if (!own_of(m, &OWN_STRIPE, stripe)) return LINK_NOT;
	Reader r;
	Members finish;
	if (!member(m, "finish", &r)) return LINK_READ;
	return read_object(&r, &finish) && own_of(&finish, &OWN_SPUN, &stripe->finish) &&
		flag_of(&finish, "enabled", &stripe->has_finish) ? LINK_READ : LINK_NOT;
}

static enum LinkRead streaks_from(const Members *m, void *item) {
	WeaveStreaks *streaks = item, usual = streaks_default();
	memcpy(usual.id, streaks->id, ID_ROOM);
	*streaks = usual;
	NAMED(m, "strands", ON, streaks->strands, enum WeaveStrands);
	NAMED(m, "colorFrom", STREAK_COLORS, streaks->color_from, enum WeaveStreakColor);
	return own_of(m, &OWN_STREAKS_ON, streaks) && own_of(m, &OWN_STREAKS, streaks) && own_of(m, &OWN_SPEED, streaks) ? LINK_READ :
		LINK_NOT;
}

static enum LinkRead shine_from(const Members *m, void *item) {
	WeaveShine *shine = item, usual = shine_default();
	memcpy(usual.id, shine->id, ID_ROOM);
	*shine = usual;
	return own_of(m, &OWN_SHINE, shine) ? LINK_READ : LINK_NOT;
}

static enum LinkRead finish_from(const Members *m, void *item) {
	WeaveFinish *finish = item, usual = finish_default();
	memcpy(usual.id, finish->id, ID_ROOM);
	*finish = usual;
	NAMED(m, "strands", ON, finish->strands, enum WeaveStrands);
	return own_of(m, &OWN_FINISH_ON, finish) && own_of(m, &OWN_FINISH, finish) ? LINK_READ : LINK_NOT;
}

/* A list of items that each start with their name, read one by one: no two by one name. */
static enum LinkRead list_from(const Members *m, const char *name, void *items, size_t size, int most, int *count,
	enum LinkRead (*from)(const Members *, void *)) {
	Reader r;
	Members item;
	char id[ID_ROOM], *list = items;
	bool more;
	if (!member(m, name, &r)) return LINK_READ;
	if (!next_is(&r, '[')) return LINK_NOT;
	*count = 0;
	bool read = next_item(&r, true, &item, id, &more);
	for (; read && more; read = next_item(&r, false, &item, id, &more)) {
		if (*count == most) return LINK_NOT;
		for (int i = 0; i < *count; i++)
			if (strcmp(list + (size_t)i * size, id) == 0) return LINK_NOT;
		char *at = list + (size_t)(*count)++ * size;
		memcpy(at, id, ID_ROOM);
		enum LinkRead known = from(&item, at);
		if (known != LINK_READ) return known;
	}
	return read ? LINK_READ : LINK_NOT;
}
#define LIST(name, list, most, count, from) list_from(&m, name, weave->list, sizeof *weave->list, most, &weave->count, from)

enum LinkRead weave_from(const Members *top, Pattern *p) {
	Weave *weave = &p->weave;
	Reader r;
	Members m;
	if (!member(top, "weave", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !own_of(&m, &OWN_RUNS, weave) || !own_of(&m, &OWN_WEFT, weave) || !own_of(&m, &OWN_STRANDS, weave) ||
		!flag_of(&m, "splitsColors", &weave->splits_colors) || !flag_of(&m, "mirrorsWarpStripes", &weave->mirrors_warp) ||
		!flag_of(&m, "mirrorsWeftStripes", &weave->mirrors_weft) || !flag_of(&m, "tucksUnder", &weave->tucks_under))
		return LINK_NOT;
	NAMED(&m, "warpOrder", ORDERS, weave->warp_order, enum WeaveOrder);
	NAMED(&m, "weftOrder", ORDERS, weave->weft_order, enum WeaveOrder);
	if (weave->warp_order == ORDER_SAME) return LINK_NOT; /* as what? */
	enum LinkRead read = draft_from(&m, &weave->draft);
	if (read == LINK_READ) read = LIST("areas", areas, MOST_AREAS, area_count, area_from);
	if (read == LINK_READ) read = LIST("warpStripes", warp_stripes, MOST_STRIPES, warp_stripe_count, stripe_from);
	if (read == LINK_READ) read = LIST("weftStripes", weft_stripes, MOST_STRIPES, weft_stripe_count, stripe_from);
	if (read == LINK_READ) read = LIST("streaks", streaks, MOST_LOTS, streaks_count, streaks_from);
	if (read == LINK_READ) read = LIST("shines", shines, MOST_LOTS, shine_count, shine_from);
	if (read == LINK_READ) read = LIST("finishes", finishes, MOST_LOTS, finish_count, finish_from);
	return read;
}

/* --- Into a link, in the order that Linjal's schema has them in --- */

static const char *truth(bool is) { return is ? "true" : "false"; }

static void put_draft(Writer *w, const WeaveDraft *draft, const char *before) {
	put_own(w, &OWN_COUNTS, draft, before);
	put(w, ",\"leansLeft\":%s", truth(draft->leans_left));
	put_own(w, &OWN_TURNS, draft, ",");
	put(w, ",\"ownDraft\":[");
	for (int i = 0; i < draft->own_rows; i++) put(w, "%s\"%s\"", i ? "," : "", draft->own_draft[i]);
	put(w, "]");
}

static void put_stripes(Writer *w, const char *name, const WeaveStripe *stripes, int count) {
	put(w, ",\"%s\":[", name);
	for (int i = 0; i < count; i++) {
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", stripes[i].id);
		put_own(w, &OWN_STRIPE, &stripes[i], ",");
		put(w, ",\"finish\":{\"enabled\":%s", truth(stripes[i].has_finish));
		put_own(w, &OWN_SPUN, &stripes[i].finish, ",");
		put(w, "}}");
	}
	put(w, "]");
}

/* Whether its other finishes are as every weave starts: its link says nothing of them then. */
static bool no_finishes(const Weave *weave) {
	const WeaveFinish *one = &weave->finishes[0], usual = finish_default();
	return weave->finish_count == 1 && strcmp(one->id, usual.id) == 0 && one->share == 0 && one->strands == usual.strands &&
		one->width_share == usual.width_share && one->stray == 0 && one->spun.roundness == usual.spun.roundness &&
		one->spun.gloss == usual.spun.gloss && one->spun.fiber_count == 0 && one->spun.end_roundness == 0;
}

void weave_put(Writer *w, const Pattern *p) {
	const Weave *weave = &p->weave;
	put_draft(w, &weave->draft, ",\"weave\":{");
	put(w, ",\"areas\":[");
	for (int i = 0; i < weave->area_count; i++) {
		const WeaveArea *area = &weave->areas[i];
		put(w, "%s{\"id\":\"%s\",\"style\":\"%s\"", i ? "," : "", area->id, name_of_style(area->style));
		put_draft(w, &area->draft, ",");
		put(w, ",\"shape\":\"%s\"", AREA_SHAPES[area->shape]);
		put_own(w, &OWN_AREA, area, ",");
		put(w, "}");
	}
	put(w, "],\"warpOrder\":\"%s\",\"weftOrder\":\"%s\"", ORDERS[weave->warp_order], ORDERS[weave->weft_order]);
	put_own(w, &OWN_RUNS, weave, ",");
	put(w, ",\"splitsColors\":%s", truth(weave->splits_colors));
	put_stripes(w, "warpStripes", weave->warp_stripes, weave->warp_stripe_count);
	put_stripes(w, "weftStripes", weave->weft_stripes, weave->weft_stripe_count);
	put(w, ",\"mirrorsWarpStripes\":%s,\"mirrorsWeftStripes\":%s", truth(weave->mirrors_warp), truth(weave->mirrors_weft));
	put_own(w, &OWN_WEFT, weave, ",");
	put(w, ",\"tucksUnder\":%s", truth(weave->tucks_under));
	put_own(w, &OWN_STRANDS, weave, ",");
	put(w, ",\"streaks\":[");
	for (int i = 0; i < weave->streaks_count; i++) {
		const WeaveStreaks *streaks = &weave->streaks[i];
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", streaks->id);
		put_own(w, &OWN_STREAKS_ON, streaks, ",");
		put(w, ",\"strands\":\"%s\"", ON[streaks->strands]);
		put_own(w, &OWN_STREAKS, streaks, ",");
		put(w, ",\"colorFrom\":\"%s\"", STREAK_COLORS[streaks->color_from]);
		put_own(w, &OWN_SPEED, streaks, ",");
		put(w, "}");
	}
	put(w, "],\"shines\":[");
	for (int i = 0; i < weave->shine_count; i++) {
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", weave->shines[i].id);
		put_own(w, &OWN_SHINE, &weave->shines[i], ",");
		put(w, "}");
	}
	put(w, "]");
	if (!no_finishes(weave)) {
		put(w, ",\"finishes\":[");
		for (int i = 0; i < weave->finish_count; i++) {
			const WeaveFinish *finish = &weave->finishes[i];
			put(w, "%s{\"id\":\"%s\"", i ? "," : "", finish->id);
			put_own(w, &OWN_FINISH_ON, finish, ",");
			put(w, ",\"strands\":\"%s\"", ON[finish->strands]);
			put_own(w, &OWN_FINISH, finish, ",");
			put(w, "}");
		}
		put(w, "]");
	}
	put(w, "}");
}
