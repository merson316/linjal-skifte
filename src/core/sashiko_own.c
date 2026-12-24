#include <math.h>
#include <string.h>

#include "kinds.h"
#include "own.h"

/* Sashiko's settings: SashikoSchema in Linjal's schema.ts, and what's thrown for them in its
 * patternOwnSettings.ts and patterns.ts. */

#define PLAIN(name, field, least, most, whole) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, whole}
#define PERCENT(name, field, least, most, low, high, often) {name, offsetof(HELD, field), least, most, low, high, 1, 100, often, false}
#define WHOLE(name, field, least, most, low, high, often) {name, offsetof(HELD, field), least, most, low, high, 1, 1, often, true}

#define HELD Sashiko
static const Own STITCHES[] = {
	PERCENT("stitchLength", stitch_length, 0.04, 0.4, 8, 15, 1),
	PERCENT("stitchGap", stitch_gap, 0.15, 2, 35, 80, 1),
	PLAIN("meetingGap", meeting_gap, 0, 3, false),
	WHOLE("strandCount", strand_count, 1, 3, 2, 2, 0.15),
	PERCENT("lengthVariation", length_variation, 0, 1, 10, 50, 1),
	PERCENT("wobble", wobble, 0, 1, 5, 45, 1),
	PERCENT("slack", slack, 0, 1, 0, 40, 1),
	PERCENT("relief", relief, 0, 1, 35, 80, 1),
};
static const Own PATCHES[] = {
	WHOLE("patchCount", patch_count, 1, 60, 4, 28, 0.6),
	PERCENT("patchVariation", patch_variation, 0, 1, 15, 100, 1),
	PERCENT("crookedness", crookedness, 0, 1, 0, 70, 1),
	WHOLE("motifCount", motif_count, 1, 14, 3, 14, 1),
};
static const Own TURNED[] = {PERCENT("turnedShare", turned_share, 0, 1, 15, 50, 0.35)};
static const Own SHADES[] = {
	PERCENT("shadeVariation", shade_variation, 0, 1, 20, 100, 1),
	PERCENT("accentShare", accent_share, 0, 1, 0, 45, 1),
};
static const Own CLOTH[] = {
	PERCENT("weaveStrength", weave_strength, 0, 1, 15, 70, 1),
	PERCENT("fadeStrength", fade_strength, 0, 1, 10, 70, 1),
	PERCENT("chalkStrength", chalk_strength, 0, 1, 30, 80, 0.1),
	PLAIN("unpickedShare", unpicked_share, 0.05, 1, false),
};
#undef HELD
#define HELD SewnMotif
static const Own MOTIF[] = {
	PLAIN("share", share, 0, 1, false),
	PLAIN("scale", scale, 0.25, 4, false),
	PLAIN("turn", turn, -180, 180, false),
};
#undef HELD
#define HELD SeamSewing
static const Own SEAM[] = {
	PLAIN("inset", inset, 0, 1, false),
	PLAIN("stitchScale", stitch_scale, 0.4, 3, false),
	WHOLE("threadOffset", thread_offset, 0, 8, 1, 1, 0.25),
};
#undef HELD
#define HELD Hem
static const Own HEM[] = {
	WHOLE("rowCount", row_count, 0, 8, 1, 3, 0.2),
	PLAIN("inset", inset, 0, 3, false),
	PLAIN("spacing", spacing, 0.5, 6, false),
	PLAIN("stitchScale", stitch_scale, 0.4, 3, false),
	WHOLE("threadOffset", thread_offset, 0, 8, 1, 1, 0.35),
};
#undef HELD
#define HELD Mends
static const Own MENDS[] = {
	WHOLE("count", count, 0, 60, 1, 9, 0.4),
	PERCENT("size", size, 0.04, 0.6, 16, 36, 1),
	PERCENT("frayLength", fray_length, 0, 1, 0, 90, 1),
};
#undef HELD
#define HELD StripedCloth
/* Its direction is between the first and the rest. */
static const Own STRIPED[] = {PERCENT("share", share, 0, 1, 0, 40, 1)};
static const Own STRIPES[] = {
	PLAIN("spacing", spacing, 0.3, 6, false),
	PLAIN("thickness", thickness, 0.2, 3, false),
};
#undef HELD

#define GROUP(path, list) {path, list, sizeof list / sizeof *list}
static const OwnGroup OWN_STITCHES = GROUP("sashiko.", STITCHES), OWN_PATCHES = GROUP("sashiko.", PATCHES),
	OWN_TURNED = GROUP("sashiko.", TURNED), OWN_SHADES = GROUP("sashiko.", SHADES), OWN_CLOTH = GROUP("sashiko.", CLOTH),
	OWN_MOTIF = GROUP("sashiko.motifs.*.", MOTIF), OWN_SEAM = GROUP("sashiko.seams.*.", SEAM), OWN_HEM = GROUP("sashiko.hems.*.", HEM),
	OWN_MENDS = GROUP("sashiko.mends.*.", MENDS), OWN_STRIPED = GROUP("sashiko.stripes.*.", STRIPED),
	OWN_STRIPES = GROUP("sashiko.stripes.*.", STRIPES);

static const char *const COLORING_NAMES[5] = {"one", "patch", "motif", "line", "blend"};
static const char *const SEAM_NAMES[4] = {"none", "running", "whip", "cross"};
static const char *const WAY_NAMES[3] = {"mixed", "upright", "across"};

static const SewnMotif USUAL_MOTIF = {.share = 0.5, .scale = 1};
static const SeamSewing USUAL_SEAM = {.id = "s1", .style = SEAM_RUNNING, .stitch_scale = 1};
static const Hem USUAL_HEM = {.id = "h1", .row_count = 1, .spacing = 1, .stitch_scale = 1};
static const Mends USUAL_MENDS = {.id = "m1", .count = 3, .size = 0.26, .fray_length = 0.4};
static const StripedCloth USUAL_STRIPES = {.id = "t1", .share = 0.15, .spacing = 1, .thickness = 1};

Sashiko sashiko_default(void) {
	Sashiko s = {.stitch_length = 0.11, .stitch_gap = 0.55, .meeting_gap = 1, .strand_count = 1, .length_variation = 0.25,
		.wobble = 0.2, .slack = 0.15, .relief = 0.5, .thread_coloring = THREAD_PATCH, .patch_count = 1, .patch_variation = 0.5,
		.crookedness = 0.15, .motif_count = 7, .shade_variation = 0.5, .accent_share = 0.12, .weave_strength = 0.4,
		.fade_strength = 0.3, .unpicked_share = 0.35, .seam_count = 1, .hem_count = 1, .mends_count = 1, .stripes_count = 1,
		.seams = {USUAL_SEAM}, .hems = {USUAL_HEM}, .mends = {USUAL_MENDS}, .stripes = {USUAL_STRIPES}};
	s.hems[0].row_count = s.mends[0].count = 0;
	return s;
}

/* Colours that suit it best: the cloth first, then the threads. */
static const struct {
	int count;
	uint32_t colors[4];
} SASHIKO_SETS[8] = {
	{2, {0x1d2d52, 0xf5eddd}},                     /* Indigo */
	{4, {0x22355c, 0xf3ead7, 0x9db6cf, 0xc9553c}}, /* Mended */
	{3, {0xe8dcc6, 0xb2352a, 0x2f3f63}},           /* Red Thread */
	{3, {0x17171b, 0xd9a648, 0xf2e7d0}},           /* Night Gold */
	{3, {0xb4c7d6, 0x1f3a63, 0xffffff}},           /* Washed */
	{3, {0x8a2f2b, 0xf7e9d5, 0xe8b765}},           /* Madder */
	{3, {0x2f4038, 0xefe6cf, 0xcda24a}},           /* Moss */
	{4, {0x2c2d31, 0xebe5da, 0x8fa3ad, 0xd98a5b}}, /* Charcoal */
};

void sashiko_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	Sashiko *s = &p->sashiko;
	throw_group(thrown, &OWN_STITCHES, s);
	s->thread_coloring = (enum ThreadColoring)CHOICE(thrown, "sashiko.", "threadColoring", THREAD_PATCH, THREAD_PATCH,
		THREAD_MOTIF, THREAD_LINE, THREAD_BLEND, THREAD_ONE);
	throw_group(thrown, &OWN_PATCHES, s);
	throw_group(thrown, &OWN_TURNED, s);
	throw_group(thrown, &OWN_SHADES, s);
	throw_group(thrown, &OWN_CLOTH, s);
	throw_group(thrown, &OWN_SEAM, &s->seams[0]);
	s->seams[0].style = (enum SeamStyle)CHOICE(thrown, "sashiko.seams.*.", "style", SEAM_RUNNING, SEAM_RUNNING, SEAM_RUNNING,
		SEAM_WHIP, SEAM_CROSS);
	throw_group(thrown, &OWN_HEM, &s->hems[0]);
	throw_group(thrown, &OWN_MENDS, &s->mends[0]);
	throw_group(thrown, &OWN_STRIPED, &s->stripes[0]);

	double is_own = rng_next(rng), dealt = rng_next(rng), upright = rng_next(rng), turn = rng_next(rng), thickness = rng_next(rng);
	if (is_own < 0.8 && !in_set) {
		int set = pick_by(dealt, 8);
		p->set = SET_ITS_OWN;
		p->color_count = SASHIKO_SETS[set].count;
		memset(p->colors, 0, sizeof p->colors);
		for (int i = 0; i < p->color_count; i++) {
			uint32_t rgb = SASHIKO_SETS[set].colors[i];
			p->colors[i] = (Rgba){(uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 255};
		}
	}
	/* Sewn along the cloth's own threads as a rule, or halfway across them. */
	p->angle = upright < 0.88 ? 0 : (const double[]){45, 90, -45, 30}[pick_by(turn, 4)];
	p->line = L_SOLID;
	/* As thick as goes with how large the motif is. */
	p->line_width = fmax(js_round(p->size * (0.022 + thickness * 0.016) * 2) / 2, 2);
}

/* The lists, in the order a link has them in. */
enum { MOTIFS, SEAMS, HEMS, LOTS, CLOTHS, LISTS };
static const struct {
	const char *name;
	int most;
} LIST[LISTS] = {{"motifs", MOST_MOTIFS}, {"seams", MOST_LOTS}, {"hems", MOST_LOTS}, {"mends", MOST_LOTS}, {"stripes", MOST_LOTS}};

static const char *id_in(const Sashiko *s, int list, int at) {
	return list == MOTIFS ? s->motifs[at].id : list == SEAMS ? s->seams[at].id : list == HEMS ? s->hems[at].id :
		list == LOTS ? s->mends[at].id : s->stripes[at].id;
}

static enum LinkRead one_from(const Members *m, Sashiko *s, int list, int at, const char *id) {
	int named = 0;
	enum LinkRead read = LINK_READ;
	bool fits;
	if (list == MOTIFS) {
		SewnMotif *one = &s->motifs[at];
		*one = USUAL_MOTIF;
		strcpy(one->id, id);
		read = name_of(m, "motif", KINDS[K_SASHIKO].variants, SASHIKO_STYLES, &one->motif);
		fits = own_of(m, &OWN_MOTIF, one);
	} else if (list == SEAMS) {
		SeamSewing *one = &s->seams[at];
		*one = USUAL_SEAM;
		strcpy(one->id, id);
		named = (int)one->style;
		read = name_of(m, "style", SEAM_NAMES, 4, &named);
		one->style = (enum SeamStyle)named;
		fits = own_of(m, &OWN_SEAM, one);
	} else if (list == HEMS) {
		s->hems[at] = USUAL_HEM;
		strcpy(s->hems[at].id, id);
		fits = own_of(m, &OWN_HEM, &s->hems[at]);
	} else if (list == LOTS) {
		s->mends[at] = USUAL_MENDS;
		strcpy(s->mends[at].id, id);
		fits = own_of(m, &OWN_MENDS, &s->mends[at]);
	} else {
		StripedCloth *one = &s->stripes[at];
		*one = USUAL_STRIPES;
		strcpy(one->id, id);
		read = name_of(m, "direction", WAY_NAMES, 3, &named);
		one->way = (enum StripeWay)named;
		fits = own_of(m, &OWN_STRIPED, one) && own_of(m, &OWN_STRIPES, one);
	}
	return read != LINK_READ ? read : fits ? LINK_READ : LINK_NOT;
}

enum LinkRead sashiko_from(const Members *top, Pattern *p) {
	Sashiko *s = &p->sashiko;
	Reader r;
	Members m, item;
	if (!member(top, "sashiko", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !own_of(&m, &OWN_STITCHES, s) || !own_of(&m, &OWN_PATCHES, s) || !own_of(&m, &OWN_TURNED, s) ||
		!own_of(&m, &OWN_SHADES, s) || !own_of(&m, &OWN_CLOTH, s))
		return LINK_NOT;
	int coloring = (int)s->thread_coloring;
	enum LinkRead named = name_of(&m, "threadColoring", COLORING_NAMES, 5, &coloring);
	if (named != LINK_READ) return named;
	s->thread_coloring = (enum ThreadColoring)coloring;
	int *const counts[LISTS] = {&s->motif_list_count, &s->seam_count, &s->hem_count, &s->mends_count, &s->stripes_count};
	for (int list = 0; list < LISTS; list++) {
		if (!member(&m, LIST[list].name, &r)) continue;
		if (!next_is(&r, '[')) return LINK_NOT;
		int count = 0;
		char id[ID_ROOM];
		bool more, read = next_item(&r, true, &item, id, &more);
		for (; read && more; read = next_item(&r, false, &item, id, &more)) {
			if (count == LIST[list].most) return LINK_NOT;
			for (int i = 0; i < count; i++)
				if (strcmp(id_in(s, list, i), id) == 0) return LINK_NOT;
			enum LinkRead one = one_from(&item, s, list, count++, id);
			if (one != LINK_READ) return one;
		}
		if (!read) return LINK_NOT;
		*counts[list] = count;
	}
	return LINK_READ;
}

/* In the order that Linjal's schema has them in. */
void sashiko_put(Writer *w, const Pattern *p) {
	const Sashiko *s = &p->sashiko;
	put_own(w, &OWN_STITCHES, s, ",\"sashiko\":{");
	put(w, ",\"threadColoring\":\"%s\"", COLORING_NAMES[s->thread_coloring]);
	put_own(w, &OWN_PATCHES, s, ",");
	put(w, ",\"motifs\":[");
	for (int i = 0; i < s->motif_list_count; i++) {
		put(w, "%s{\"id\":\"%s\",\"motif\":\"%s\"", i ? "," : "", s->motifs[i].id, KINDS[K_SASHIKO].variants[s->motifs[i].motif]);
		put_own(w, &OWN_MOTIF, &s->motifs[i], ",");
		put(w, "}");
	}
	put_own(w, &OWN_TURNED, s, "],");
	put(w, ",\"seams\":[");
	for (int i = 0; i < s->seam_count; i++) {
		put(w, "%s{\"id\":\"%s\",\"style\":\"%s\"", i ? "," : "", s->seams[i].id, SEAM_NAMES[s->seams[i].style]);
		put_own(w, &OWN_SEAM, &s->seams[i], ",");
		put(w, "}");
	}
	put(w, "],\"hems\":[");
	for (int i = 0; i < s->hem_count; i++) {
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", s->hems[i].id);
		put_own(w, &OWN_HEM, &s->hems[i], ",");
		put(w, "}");
	}
	put(w, "],\"mends\":[");
	for (int i = 0; i < s->mends_count; i++) {
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", s->mends[i].id);
		put_own(w, &OWN_MENDS, &s->mends[i], ",");
		put(w, "}");
	}
	put_own(w, &OWN_SHADES, s, "],");
	put(w, ",\"stripes\":[");
	for (int i = 0; i < s->stripes_count; i++) {
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", s->stripes[i].id);
		put_own(w, &OWN_STRIPED, &s->stripes[i], ",");
		put(w, ",\"direction\":\"%s\"", WAY_NAMES[s->stripes[i].way]);
		put_own(w, &OWN_STRIPES, &s->stripes[i], ",");
		put(w, "}");
	}
	put_own(w, &OWN_CLOTH, s, "],");
	put(w, "}");
}
