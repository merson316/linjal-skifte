#include <stdlib.h>

#include "own.h"
#include "weave_parts.h"

/* Where a weave's strands are, before any of it is drawn: Linjal's patternWeaveLays.ts, patternWeaveStripes.ts
 * and patternWeaveAreas.ts. Each way they run is a lay (the warp, the weft, cane's diagonals), and where a
 * strand is on top of those it crosses is a float. */

#define MOST_CROSSINGS 26000 /* however small the strands are asked for */
/* And strands of very uneven widths, which only a link can ask for, can be many more where the picture is: they're
 * no closer than leaves this many. */
#define MOST_UNEVEN_CROSSINGS 400000
#define BLEND_STEPS 48   /* that colours blend across a cloth in: enough to look even, few enough to gather */
#define FADE_OVER 0.05   /* how much of a fade it takes a strand to go over to the next colour */
#define TURN_LENGTH 0.65 /* how much of each step a strand takes to turn into its next colour */
#define FOLLOWED_PAST 18 /* strands past the picture's edge that a float is followed to, so its light lies as it would */
#define LEAST_RUN 3      /* the fewest floats at even steps that are drawn as one */
#define OFF_STEP 0.01    /* how far off its step a float may lie */

/* The order that strands are set up in, side by side: so many alike, and then so many of the next. */
typedef struct {
	const WeaveStripe **strands; /* the stripe each is of, over a repeat */
	double *places; /* each one's middle, where a usual strand takes up 1, and that of the next repeat's first */
	int repeat;
	bool even;    /* every strand is as wide as usual */
	double mean_width;
} Sett;

typedef struct {
	Arena *arena;
	const Pattern *p;
	const Weave *weave;
	double w, h;
} Loom;

static int place_of(int index, int repeat) { return (index % repeat + repeat) % repeat; }

/* Which strand of `count` comes at a place, when they run to the last and back, neither end twice over. */
static int mirrored(int index, int count) {
	int repeat = count * 2 - 2;
	if (repeat <= 0) return 0;
	int at = place_of(index, repeat);
	return at < count ? at : repeat - at;
}

/* The stripes that a lay's strands lie in, or null while they're dealt. */
static const Sett *sett_of(const Loom *loom, int sort) {
	const Weave *weave = loom->weave;
	/* The weft takes the warp's where it's the same and has none of its own, unless the colours are split. */
	bool own = sort != 0 && weave->weft_stripe_count > 0;
	if (sort != 0 && !own && (weave->weft_order != ORDER_SAME || weave->splits_colors)) return NULL;
	const WeaveStripe *stripes = own ? weave->weft_stripes : weave->warp_stripes;
	int count = own ? weave->weft_stripe_count : weave->warp_stripe_count, once = 0;
	bool mirrors = own ? weave->mirrors_weft : weave->mirrors_warp;
	if (!count) return NULL;
	Sett *sett = arena_alloc(loom->arena, sizeof *sett);
	sett->even = true;
	for (int i = 0; i < count; i++) {
		once += (int)stripes[i].strand_count;
		sett->even &= stripes[i].width_scale == 1;
	}
	const WeaveStripe **all = arena_alloc(loom->arena, (size_t)once * sizeof *all);
	for (int i = 0, at = 0; i < count; i++)
		for (int k = 0; k < (int)stripes[i].strand_count; k++) all[at++] = &stripes[i];
	sett->repeat = !mirrors ? once : once > 1 ? once * 2 - 2 : 1;
	sett->strands = arena_alloc(loom->arena, (size_t)sett->repeat * sizeof *all);
	for (int n = 0; n < sett->repeat; n++) sett->strands[n] = all[mirrors ? mirrored(n, once) : n];
	sett->places = arena_alloc(loom->arena, ((size_t)sett->repeat + 1) * sizeof(double));
	for (int n = 1; n <= sett->repeat; n++)
		sett->places[n] = sett->places[n - 1] +
			(sett->strands[n - 1]->width_scale + sett->strands[n % sett->repeat]->width_scale) / 2;
	sett->mean_width = sett->places[sett->repeat] / sett->repeat;
	return sett;
}

static const WeaveStripe *stripe_of(const Sett *sett, int index) {
	return sett ? sett->strands[place_of(index, sett->repeat)] : NULL;
}

/* --- Colours --- */

/* How a lay's strands take their colours. */
typedef struct {
	const Loom *loom;
	const Sett *sett;
	int layer;  /* which lay it is */
	enum WeaveOrder order;
	int run, salt;
	Rgba marks[MOST_COLORS];
	int mark_count;
	int dealt[MOST_COLORS], dealt_count; /* the marks this lay has */
	const uint8_t *bands; /* a tartan's strands, from the middle out */
	int band_count;
	double along, across; /* how far its strands reach either way, and how far across they lie unturned */
} Dyer;

/* Bands of colours that mirror themselves, from the middle out. */
static void lay_bands(Dyer *dyer) {
	enum { MOST_BANDS = 16 };
	int counts[MOST_BANDS], colors[MOST_BANDS], n = 0;
	Rng rng = rng_make((double)dyer->loom->p->seed * 7919 + 5);
#define WIDE() (int)fmax(js_round(dyer->run * (0.8 + rng_next(&rng) * 1.4)), 1)
#define THIN() (int)fmax(js_round(dyer->run * (0.15 + rng_next(&rng) * 0.5)), 1)
	counts[n] = WIDE(), colors[n++] = 0;
	int bands = 1 + (int)(rng_next(&rng) * 2);
	bands += dyer->dealt_count < 3 ? dyer->dealt_count : 3;
	for (int band = 1; band < bands; band++) {
		counts[n] = THIN(), colors[n++] = dyer->dealt_count > 1 ? 1 + (band - 1) % (dyer->dealt_count - 1) : 0;
		counts[n] = band == bands - 1 ? WIDE() * 2 : THIN(), colors[n++] = 0;
	}
#undef WIDE
#undef THIN
	for (int i = 0; i < n; i++) dyer->band_count += counts[i];
	uint8_t *strands = arena_alloc(dyer->loom->arena, (size_t)dyer->band_count);
	for (int i = 0, at = 0; i < n; i++)
		for (int k = 0; k < counts[i]; k++) strands[at++] = (uint8_t)colors[i];
	dyer->bands = strands;
}

/* For a lay of one of so many sorts, which each have colours of their own when they're split. */
static Dyer dyer_of(const Loom *loom, int layer, int sort, int sorts, const Sett *sett, double along, double across) {
	const Weave *weave = loom->weave;
	Dyer dyer = {.loom = loom, .sett = sett, .layer = layer, .mark_count = mark_count(loom->p), .along = along, .across = across};
	for (int i = 0; i < dyer.mark_count; i++) dyer.marks[i] = mark_colors(loom->p)[i];
	bool is_warps = sort == 0 || weave->weft_order == ORDER_SAME;
	dyer.order = is_warps ? weave->warp_order : weave->weft_order;
	dyer.run = (int)(is_warps ? weave->warp_run : weave->weft_run);
	dyer.salt = SALT_COLOR + (is_warps ? 0 : sort);
	for (int i = 0; i < dyer.mark_count; i++)
		if (!weave->splits_colors || i * sorts / dyer.mark_count == sort) dyer.dealt[dyer.dealt_count++] = i;
	/* One of them where there are too few to go round. */
	if (!dyer.dealt_count) dyer.dealt[dyer.dealt_count++] = sort % dyer.mark_count;
	if (!sett && dyer.order == ORDER_TARTAN) lay_bands(&dyer);
	return dyer;
}

static int floor_of(int a, int by) { return (a - place_of(a, by)) / by; }

/* Which of the lay's colours a strand takes, by its place from the middle. */
static int color_at(const Dyer *dyer, int index) {
	const int count = dyer->dealt_count, run = dyer->run;
	switch (dyer->order) {
	case ORDER_TURNS: return place_of(floor_of(index, run), count);
	case ORDER_TARTAN: return dyer->bands[mirrored(index, dyer->band_count)];
	/* Two colours by turns, which swap places every so often: the same cloth reads as stripes down, then
	 * as stripes across. */
	case ORDER_CABIN: return place_of(index + floor_of(index, run * 2), count < 2 ? count : 2);
	case ORDER_MIXED: return (int)(of_strand(dyer->loom->p->seed, dyer->salt, floor_of(index, run)) * count) % count;
	default: return 0;
	}
}

/* A strand's colour once the colours have gone so many places on. */
static Rgba color_after(const Dyer *dyer, int places, int index, double spacing) {
	const int all = dyer->mark_count;
	if (dyer->sett) {
		/* The background, asked for by its number, never turns. */
		int number = (int)stripe_of(dyer->sett, index)->color_number;
		return number == 1 ? dyer->loom->p->colors[0] : dyer->marks[place_of(number - 2 + places, all)];
	}
	const int count = dyer->dealt_count;
	Rgba own[MOST_COLORS];
	for (int i = 0; i < count; i++) own[i] = dyer->marks[(dyer->dealt[i] + places) % all];
	if (dyer->order != ORDER_BLEND && dyer->order != ORDER_FADE) return own[color_at(dyer, index)];
	/* From the first colour at one side to the last at the other, a run at a time. */
	int band = floor_of(index, dyer->run);
	double place = (band + 0.5) * dyer->run * spacing, along = held(place / fmax(dyer->across, 1) / 2 + 0.5, 0, 1);
	if (dyer->order == ORDER_BLEND) return color_ramp(own, count, js_round(along * BLEND_STEPS) / BLEND_STEPS);
	/* As it's done on a loom, where strands can't be mixed: more and more of them in the next colour, spread
	 * as evenly as can be, in steps of the golden ratio. */
	double at = along * (count - 1);
	double over = (at - floor(at) - remainder_of(band * 0.6180339887, 1)) / FADE_OVER + 0.5;
	return color_ramp(own, count, (floor(at) + js_round(held(over, 0, 1) * 8) / 8) / fmax(count - 1, 1));
}

/* As the colours turn, every strand takes its next one along itself, from one end to the other and the one
 * beside it the other way, as a shuttle goes. */
static void dye(const Dyer *dyer, Strand *strand, double spacing) {
	const Pattern *p = dyer->loom->p;
	/* All but a whole step counts as one, since a turn is a sum of fractions. */
	double steps = remainder_of(p->finish.color_offset, 1) * dyer->mark_count + 1e-9, part = steps - floor(steps);
	strand->color = color_after(dyer, (int)steps, strand->index, spacing);
	if (part < 1e-6) return;
	strand->next = color_after(dyer, (int)steps + 1, strand->index, spacing);
	Rgba a = strand->color, b = strand->next;
	strand->turns = a.r != b.r || a.g != b.g || a.b != b.b || a.a != b.a;
	/* Each sets off in its own time, and all are done as the next step starts. */
	double start = (1 - TURN_LENGTH) * of_strand(p->seed, SALT_TURN + dyer->layer, strand->index);
	double front = (held((part - start) / TURN_LENGTH, 0, 1) * 2 - 1) * dyer->along;
	bool back = place_of(strand->index, 2) == 1;
	strand->next_from = back ? -front : -INFINITY;
	strand->next_to = back ? INFINITY : front;
}

/* --- Places --- */

Way weave_way(double w, double h, double degrees) {
	double turn = degrees * M_PI / 180;
	Way way = {.along = {js_round(cos(turn) * 1e12) / 1e12 + 0.0, js_round(sin(turn) * 1e12) / 1e12 + 0.0}};
	way.across = (Vec){-way.along.y + 0.0, way.along.x};
	for (int i = 0; i < 4; i++) {
		Vec corner = {i % 2 ? w / 2 : -w / 2, i / 2 ? h / 2 : -h / 2};
		way.along_reach = fmax(way.along_reach, fabs(dot(corner, way.along)));
		way.across_reach = fmax(way.across_reach, fabs(dot(corner, way.across)));
	}
	return way;
}

static double desktop_px(const Loom *loom) { return sqrt(loom->w * loom->h / (1920 * 1080)); }

/* How far apart strands are, with strands down and across `widths` times as wide as usual between them. */
static double pitch_of(const Loom *loom, double widths) {
	return fmax(fmax(loom->p->size, sqrt(loom->w * loom->h / loom->weave->weft_scale / widths / MOST_CROSSINGS)), 2);
}

/* How a strand is spun: as its stripe says where that has a finish of its own, else as the last of the
 * weave's finishes that it's one of, else as the rest. Gives how much of its place it's as wide as. */
static double spin(const Loom *loom, Strand *strand, int sort, int layer, const WeaveStripe *stripe) {
	const Weave *weave = loom->weave;
	const uint32_t seed = loom->p->seed;
	double stray = loom->p->stray, share = 1;
	if (stripe && stripe->has_finish) {
		strand->has_finish = true;
		strand->finish = stripe->finish;
		strand->finish.end_roundness = weave->spun.end_roundness;
	} else {
		for (int i = weave->finish_count - 1; i >= 0; i--) {
			const WeaveFinish *finish = &weave->finishes[i];
			int salt = SALT_FINISH + (own_place(finish->id) * 16 + layer) * 100;
			if (finish->strands != STRANDS_BOTH && (finish->strands == STRANDS_WARP) != (sort == 0)) continue;
			if (of_strand(seed, salt, strand->index) >= finish->share) continue;
			strand->has_finish = true;
			strand->finish = finish->spun;
			stray = finish->stray;
			share = finish->width_share;
			break;
		}
	}
	/* Narrower than its place as those woven by hand are, in a few steps so many are alike. */
	return share * (1 - stray * stray * 0.62 * (floor(of_strand(seed, SALT_WIDTH + layer, strand->index) * 6) / 5));
}

typedef struct {
	int index;
	double at;               /* how far from the middle it is */
	double room, gap, whole; /* what it takes up with half of the gaps beside it, those, and what's left */
} Place;

/* Where the strands of a cloth's lay lie. */
typedef struct {
	const Sett *sett;
	double between, spacing; /* from one usual strand to the next, and from one to the next on average */
	double open;             /* the share of its place that's left open */
	bool even;
} Warping;

static Warping warping_of(const Loom *loom, const Sett *sett, double between) {
	return (Warping){sett, between, between * (sett ? sett->mean_width : 1), loom->p->gap, !sett || sett->even};
}

static Place place_at(const Warping *warping, int index) {
	const double between = warping->between, open = warping->open;
	if (warping->even) return (Place){index, index * between, between, between * open, between * (1 - open)};
	/* A wide strand has no more air round it than a usual one, and a fine one less. */
	const Sett *sett = warping->sett;
	int n = place_of(index, sett->repeat);
	double scale = sett->strands[n]->width_scale, room = scale * between, gap = fmin(scale, 1) * between * open;
	double at = floor_of(index, sett->repeat) * sett->places[sett->repeat] + sett->places[n];
	return (Place){index, at * between, room, gap, room - gap};
}

typedef struct {
	Place *v;
	int n;
} Places;

/* The strands from one side of the picture to the other, and so many more either side. */
static Places places_across(Arena *arena, const Warping *warping, double reach, int more) {
	int counts[2];
	for (int side = 0; side < 2; side++) {
		counts[side] = 0;
		for (int past = 0; past <= more;) {
			Place place = place_at(warping, side ? counts[side] : -1 - counts[side]);
			counts[side]++;
			past += fabs(place.at) > reach + place.room;
		}
	}
	Places places = {arena_alloc(arena, (size_t)(counts[0] + counts[1]) * sizeof(Place)), counts[0] + counts[1]};
	for (int i = 0; i < places.n; i++) places.v[i] = place_at(warping, i - counts[0]);
	return places;
}

/* Of strands that are all as far apart, the middle one's index 0. */
static Places places_even(Arena *arena, const Warping *warping, double reach) {
	int outmost = (int)ceil(reach / warping->between + 1);
	Places places = {arena_alloc(arena, (size_t)(outmost * 2 + 1) * sizeof(Place)), outmost * 2 + 1};
	for (int i = 0; i < places.n; i++) places.v[i] = place_at(warping, i - outmost);
	return places;
}

/* --- Areas: parts of a cloth woven another way. All they change is which of the two is on top. --- */

/* Where an area's own draft is at a crossing; false where the area isn't. `strands_in` is how far inside the
 * picture's nearest edge the crossing is, in strands. */
static bool in_area(const WeaveArea *area, int *i, int *j, double strands_in) {
	const int wide = (int)area->strand_count, period = wide + (int)area->spacing, offset = (int)area->offset;
	/* How far into its band a strand is, the first of them in the middle; past its width, it's between two. */
	const int a = place_of(*i - offset + wide / 2, period), b = place_of(*j - offset + wide / 2, period);
	switch (area->shape) {
	case AREA_DOWN: *i = a; return a < wide;
	case AREA_ACROSS: *j = b; return b < wide;
	case AREA_SQUARES: *i = a, *j = b; return a < wide && b < wide;
	case AREA_CHECKS: *i = a, *j = b; return (a < wide) != (b < wide);
	case AREA_DIAMONDS:
		*i = place_of(*i - offset + period / 2, period) - period / 2;
		*j = place_of(*j - offset + period / 2, period) - period / 2;
		return (abs(*i) + abs(*j)) * 2 < wide;
	default:
		/* A strand along the edge is of it though its middle is outside the picture. */
		return (offset == 0 || strands_in >= offset) && strands_in < offset + wide;
	}
}

/* A cloth whose floats don't all come again at even steps. */
typedef struct {
	const Loom *loom;
	double pitch;
	Way ways[2]; /* of the warp and the weft */
	Draft draft, area_drafts[MOST_AREAS];
	Places crossed[2]; /* the strands of each, a few more of them than are seen */
} Uneven;

static bool warp_over(const Uneven *cloth, int i, int j, double across, double along) {
	const Loom *loom = cloth->loom;
	const Draft *draft = &cloth->draft;
	double strands_in = 0;
	if (loom->weave->area_count) {
		Vec over = cloth->ways[1].along, down = cloth->ways[0].along;
		double x = loom->w / 2 + over.x * across + down.x * along, y = loom->h / 2 + over.y * across + down.y * along;
		strands_in = fmin(fmin(x, loom->w - x), fmin(y, loom->h - y)) / cloth->pitch;
	}
	for (int k = loom->weave->area_count - 1; k >= 0; k--) {
		int at_i = i, at_j = j;
		if (!in_area(&loom->weave->areas[k], &at_i, &at_j, strands_in)) continue;
		draft = &cloth->area_drafts[k];
		i = at_i, j = at_j;
		break;
	}
	return draft->warp_over[place_of(j, draft->rows) * draft->columns + place_of(i, draft->columns)];
}

typedef struct {
	double from, length, alike; /* the last is its length to a thousandth */
	int next;   /* after it of those as long, or -1 */
	bool taken;
} Stretch;

/* Floats gathered into as few runs as they make: those of one length at even steps are one. The lengths come
 * in the order they're first met in. */
static int gather(Arena *arena, Stretch *floats, int count, const Run **out) {
	Run *runs = arena_alloc(arena, ((size_t)count + 1) * sizeof(Run));
	int made = 0, *last = malloc(((size_t)count + 1) * 3 * sizeof(int));
	if (!last) exit(3);
	int *best = last + count + 1, *chain = best + count + 1, lengths = 0;
	int *firsts = arena_alloc(arena, ((size_t)count + 1) * sizeof(int));
	for (int i = 0; i < count; i++) {
		int k = 0;
		floats[i].alike = js_round(floats[i].length * 1e3) / 1e3;
		floats[i].next = -1;
		while (k < lengths && floats[firsts[k]].alike != floats[i].alike) k++;
		if (k == lengths) firsts[lengths++] = i;
		else floats[last[k]].next = i;
		last[k] = i;
	}
	for (int k = 0; k < lengths; k++) {
		for (int first = firsts[k]; first >= 0; first = floats[first].next) {
			if (floats[first].taken) continue;
			double from = floats[first].from;
			int longest = 1;
			best[0] = first;
			/* By the step to each of the next few, since floats of one length may take turns. */
			for (int next = floats[first].next, tries = 0; next >= 0 && tries < 4; next = floats[next].next, tries++) {
				double period = floats[next].from - from;
				int links = 1;
				chain[0] = first;
				for (int i = next; i >= 0; i = floats[i].next) {
					double off = floats[i].from - (from + period * links);
					if (off > OFF_STEP) break;
					if (off > -OFF_STEP && !floats[i].taken) chain[links++] = i;
				}
				if (links >= LEAST_RUN && links > longest) {
					longest = links;
					for (int i = 0; i < links; i++) best[i] = chain[i];
				}
			}
			for (int i = 0; i < longest; i++) floats[best[i]].taken = true;
			runs[made++] = (Run){from, floats[first].alike,
				longest > 1 ? (floats[best[longest - 1]].from - from) / (longest - 1) : INFINITY, longest};
		}
	}
	free(last);
	*out = runs;
	return made;
}

/* Where a strand of a lay is on top, followed crossing by crossing. */
static void follow(const Uneven *cloth, int n, Strand *strand, double at, double width) {
	const Loom *loom = cloth->loom;
	const Places *others = &cloth->crossed[1 - n];
	const Way *way = &cloth->ways[n];
	/* The stretch of it that can be seen at all, wherever the picture's edges cut it. */
	double low = -way->along_reach * 2, high = way->along_reach * 2, side = n == 0 ? -at : at;
	for (int axis = 0; axis < 2; axis++) {
		double along = axis ? way->along.y : way->along.x, across = axis ? way->across.y : way->across.x;
		double most = axis ? loom->h : loom->w, start = most / 2 + across * side;
		if (fabs(along) < 1e-9) continue;
		double a = (0 - width - start) / along, b = (most + width - start) / along;
		low = fmax(low, fmin(a, b));
		high = fmin(high, fmax(a, b));
	}
	Stretch *floats = malloc(((size_t)others->n + 1) * sizeof *floats);
	if (!floats) exit(3);
	int count = 0, first = -1;
	bool always = false;
	for (int k = 0; k <= others->n && !always; k++) {
		const Place *other = &others->v[k];
		if (k < others->n && (n == 0 ? warp_over(cloth, strand->index, other->index, at, other->at) :
			!warp_over(cloth, other->index, strand->index, other->at, at))) {
			if (first < 0) first = k;
			continue;
		}
		if (first < 0) continue;
		if (first == 0 && k == others->n) {
			always = true;
			break;
		}
		const Place *start = &others->v[first], *end = &others->v[k - 1];
		/* Out to the edges of the strands it goes under, or stopping short of its place, cut free. */
		double before = -start->gap, after = -end->gap;
		if (loom->weave->tucks_under) {
			before = first > 0 ? others->v[first - 1].gap : 0;
			after = k < others->n ? other->gap : 0;
		}
		double from = start->at - start->room / 2 - before / 2, to = end->at + end->room / 2 + after / 2;
		first = -1;
		if (to > low && from < high) floats[count++] = (Stretch){.from = from, .length = to - from};
	}
	if (always) {
		Run *run = arena_alloc(loom->arena, sizeof *run);
		*run = (Run){0, 1, 1, INFINITY};
		strand->floats = run;
		strand->float_count = 1;
	} else {
		strand->float_count = gather(loom->arena, floats, count, &strand->floats);
	}
	free(floats);
}

/* --- The warp and the weft of a cloth --- */

/* The floats of each strand of a draft, which come again as it does. */
typedef struct {
	const Run *runs;
	int count;
} Drafted;

static Drafted drafted(const Loom *loom, const Draft *draft, bool is_warp, int strand, double step) {
	const int repeat = is_warp ? draft->rows : draft->columns;
	const bool *over = &draft->warp_over[is_warp ? strand : strand * draft->columns];
	/* Out to the edges of the strands it goes under, or stopping short of its place, cut free. */
	const double out = step * loom->p->gap * (loom->weave->tucks_under ? 1 : -1) / 2;
	Float *floats = arena_alloc(loom->arena, (size_t)repeat * sizeof *floats);
	int count = weave_floats(over, is_warp ? draft->columns : 1, repeat, is_warp, floats);
	Run *runs = arena_alloc(loom->arena, ((size_t)count + 1) * sizeof *runs);
	for (int i = 0; i < count; i++) {
		runs[i] = (Run){(floats[i].from - 0.5) * step - out, floats[i].length * step + out * 2, repeat * step, INFINITY};
		if (floats[i].length == repeat) runs[i].from = 0, runs[i].length = repeat * step;
	}
	return (Drafted){runs, count};
}

static void weave_both(const Loom *loom, Cloth *cloth) {
	const Pattern *p = loom->p;
	const Weave *weave = loom->weave;
	const Sett *setts[2] = {sett_of(loom, 0), sett_of(loom, 1)};
	double pitch = pitch_of(loom, (setts[0] ? setts[0]->mean_width : 1) * (setts[1] ? setts[1]->mean_width : 1));
	Uneven uneven = {.loom = loom, .draft = weave_draft(loom->arena, (enum WeaveStyle)p->variant, &weave->draft),
		.ways = {weave_way(loom->w, loom->h, p->angle + 90), weave_way(loom->w, loom->h, p->angle)}};
	Warping warpings[2];
	bool even;
	for (;;) {
		for (int n = 0; n < 2; n++) warpings[n] = warping_of(loom, setts[n], n ? pitch * weave->weft_scale : pitch);
		/* Every float comes again as the draft does, unless there's more than one or strands lie unevenly. */
		even = !weave->area_count && warpings[0].even && warpings[1].even;
		if (even) break;
		for (int n = 0; n < 2; n++)
			uneven.crossed[n] = places_across(loom->arena, &warpings[n], uneven.ways[n].across_reach, FOLLOWED_PAST);
		double crossings = (double)uneven.crossed[0].n * uneven.crossed[1].n;
		if (crossings <= MOST_UNEVEN_CROSSINGS) break;
		pitch *= fmax(sqrt(crossings / MOST_UNEVEN_CROSSINGS), 1.05);
	}
	uneven.pitch = pitch;
	for (int k = 0; k < weave->area_count && !even; k++)
		uneven.area_drafts[k] = weave_draft(loom->arena, weave->areas[k].style, &weave->areas[k].draft);

	for (int n = 0; n < 2; n++) {
		const bool is_warp = n == 0;
		const Way *way = &uneven.ways[n];
		const Warping *own = &warpings[n], *other = &warpings[1 - n];
		const double step = other->spacing;
		const int repeat = is_warp ? uneven.draft.columns : uneven.draft.rows;
		Drafted *floats = arena_alloc(loom->arena, (size_t)repeat * sizeof *floats);
		for (int i = 0; i < repeat && even; i++) floats[i] = drafted(loom, &uneven.draft, is_warp, i, step);
		/* By the cloth as it lies unturned, so it turns as one, its colours with it. */
		Dyer dyer = dyer_of(loom, n, n, 2, own->sett, way->along_reach, weave_way(loom->w, loom->h, is_warp ? 90 : 0).across_reach);
		Lay *lay = &cloth->lays[n];
		*lay = (Lay){.along = way->along, .across = way->across, .sort = n, .step = step, .unit = step, .desktop_px = desktop_px(loom),
			.lap = weave->tucks_under ? other->between * p->gap : 0, .from = -way->along_reach - step, .to = way->along_reach + step};
		/* The warp runs down, so the next of its strands is to its right, not its left. */
		if (is_warp) lay->across = (Vec){-way->across.x + 0.0, -way->across.y + 0.0};
		Places places = own->even ? places_even(loom->arena, own, way->across_reach) :
			places_across(loom->arena, own, way->across_reach, 0);
		lay->strands = arena_alloc(loom->arena, (size_t)places.n * sizeof(Strand));
		lay->count = places.n;
		for (int i = 0; i < places.n; i++) {
			const Place *place = &places.v[i];
			Strand *strand = &lay->strands[i];
			strand->index = place->index;
			double width = place->whole * spin(loom, strand, n, n, stripe_of(own->sett, place->index));
			/* A narrower one lies a little to one side of its place. */
			double aside = (of_strand(p->seed, SALT_PLACE + n, place->index) - 0.5) * (place->whole - width) * 0.8;
			strand->offset = place->at + aside;
			/* Strands that all but touch lap a hair, so nothing shows between them. */
			strand->width = width + (width == place->whole ? held(0.7 - place->gap, 0, 0.7) : 0);
			dye(&dyer, strand, own->spacing);
			if (even) {
				const Drafted *of = &floats[place_of(place->index, repeat)];
				strand->floats = of->runs;
				strand->float_count = of->count;
			} else {
				follow(&uneven, n, strand, place->at, place->room);
			}
		}
	}
	cloth->lay_count = 2;
	cloth->pass_count = 4;
	const Pass passes[4] = {{0, false}, {1, false}, {1, true}, {0, true}};
	for (int i = 0; i < 4; i++) cloth->passes[i] = passes[i];
}

/* --- Strands that leave holes between them --- */

/* A lay whose strands go over another's: every `every`th, from the `rest`th on, or from one that goes by which
 * strand it's asked of. */
enum { REST_OTHER = -1 };
typedef struct {
	int lay, every, rest;
} Under;

enum Offsets { OFFSET_EVEN, OFFSET_PAIRS, OFFSET_ASLANT };
typedef struct {
	double turn; /* from the pattern's own angle */
	int sort;    /* which strands' colours it goes by */
	enum Offsets offsets;
	double spacing; /* on average */
	int under_count;
	Under under[2];
} OpenLay;

/* How far a strand lies from the middle. */
static double offset_of(const OpenLay *lay, int index, double pitch) {
	const double repeat = pitch * 4.8, half = pitch * 0.42;
	switch (lay->offsets) {
	/* Halfway between strands every way, a hole is in the middle and no three strands meet. */
	case OFFSET_EVEN: return (index + 0.5) * lay->spacing;
	case OFFSET_PAIRS: return floor_of(index, 2) * repeat + (place_of(index, 2) == 0 ? -half : half);
	default: return (index + 0.5) * repeat / M_SQRT2;
	}
}

/* A place along a strand where another lies on it: its middle, and half the length it covers. */
typedef struct {
	double at, half;
} Cover;

/* What's on top of a strand between the places it's covered, which come again every `period`. */
static int floats_between(Cover *covers, int count, double period, double less, Run *out) {
	if (count == 2 && covers[1].at < covers[0].at) {
		Cover first = covers[1];
		covers[1] = covers[0];
		covers[0] = first;
	}
	int made = 0;
	for (int i = 0; i < count; i++) {
		Cover next = covers[(i + 1) % count];
		if (i + 1 == count) next.at += period;
		double from = covers[i].at + covers[i].half + less, length = next.at - next.half - less - from;
		if (length > 0.5) out[made++] = (Run){from, length, period, INFINITY};
	}
	return made;
}

static void open_lays(const Loom *loom, const OpenLay *plan, int count, int sorts, double width, Cloth *cloth) {
	const Pattern *p = loom->p;
	const double pitch = pitch_of(loom, 1);
	Way ways[MOST_LAYS];
	for (int n = 0; n < count; n++) ways[n] = weave_way(loom->w, loom->h, p->angle + plan[n].turn);
	for (int n = 0; n < count; n++) {
		const OpenLay *one = &plan[n];
		const Way *way = &ways[n];
		const Sett *sett = sett_of(loom, one->sort);
		Dyer dyer = dyer_of(loom, n, one->sort, sorts, sett, way->along_reach, weave_way(loom->w, loom->h, one->turn).across_reach);
		int outmost = (int)ceil(way->across_reach / one->spacing + 1);
		Lay *lay = &cloth->lays[n];
		*lay = (Lay){.along = way->along, .across = way->across, .sort = one->sort, .step = pitch * 2, .unit = pitch,
			.desktop_px = desktop_px(loom), .from = -way->along_reach - pitch * 4, .to = way->along_reach + pitch * 4,
			.count = outmost * 2 + 1};
		lay->strands = arena_alloc(loom->arena, (size_t)lay->count * sizeof(Strand));
		for (int i = 0; i < lay->count; i++) {
			Strand *strand = &lay->strands[i];
			strand->index = i - outmost;
			strand->offset = offset_of(one, strand->index, pitch);
			Cover covers[2];
			double period = 0;
			for (int k = 0; k < one->under_count; k++) {
				const Under *under = &one->under[k];
				const OpenLay *over = &plan[under->lay];
				/* How the two cross: along this strand for each pixel across the other's. */
				double slant = dot(ways[under->lay].across, way->along), lean = fabs(dot(ways[under->lay].along, way->along) / slant);
				double aside = dot(ways[under->lay].across, way->across) * strand->offset;
				int rest = under->rest == REST_OTHER ? 1 - place_of(strand->index, 2) : under->rest;
				double at = (offset_of(over, rest, pitch) - aside) / slant;
				period = fabs((offset_of(over, rest + under->every, pitch) - aside) / slant - at);
				covers[k] = (Cover){at, width / 2 / fabs(slant) + width / 2 * lean};
			}
			for (int k = 0; k < one->under_count; k++) covers[k].at = remainder_of(covers[k].at, period);
			Run *runs = arena_alloc(loom->arena, 2 * sizeof(Run));
			strand->float_count = floats_between(covers, one->under_count, period, loom->weave->tucks_under ? 0 : pitch * p->gap * 0.5, runs);
			strand->floats = runs;
			strand->width = width * spin(loom, strand, one->sort, n, stripe_of(sett, strand->index));
			dye(&dyer, strand, one->spacing);
		}
	}
	cloth->lay_count = count;
}

/* Three ways of strands, each over the next and under the last, which leaves holes with six sides: an
 * open basket's weave. */
static void weave_hexagonal(const Loom *loom, Cloth *cloth) {
	const double spacing = pitch_of(loom, 1) * 2.4;
	OpenLay plan[3];
	for (int n = 0; n < 3; n++) plan[n] = (OpenLay){n * 120, n, OFFSET_EVEN, spacing, 1, {{(n + 2) % 3, 1, 0}}};
	open_lays(loom, plan, 3, 3, spacing / 3 * (1 - loom->p->gap), cloth);
	const Pass passes[6] = {{0, false}, {2, false}, {2, true}, {1, false}, {1, true}, {0, true}};
	for (int i = 0; i < 6; i++) cloth->passes[i] = passes[i];
	cloth->pass_count = 6;
}

/* Chair cane: pairs of strands down and across, woven plain, and one strand each way aslant between them,
 * which cuts the square holes to eight sides. */
static void weave_cane(const Loom *loom, Cloth *cloth) {
	const double pitch = pitch_of(loom, 1), repeat = pitch * 4.8;
	const OpenLay plan[4] = {
		{90, 0, OFFSET_PAIRS, repeat / 2, 2, {{1, 2, REST_OTHER}, {2, 1, 0}}},
		{0, 0, OFFSET_PAIRS, repeat / 2, 2, {{0, 2, REST_OTHER}, {3, 1, 0}}},
		{45, 1, OFFSET_ASLANT, repeat / M_SQRT2, 2, {{1, 2, 0}, {1, 2, 1}}},
		{-45, 1, OFFSET_ASLANT, repeat / M_SQRT2, 2, {{0, 2, 0}, {0, 2, 1}}},
	};
	open_lays(loom, plan, 4, 2, pitch * 0.76 * (1 - loom->p->gap), cloth);
	const Pass passes[8] = {{2, false}, {3, false}, {0, false}, {1, false}, {1, true}, {0, true}, {2, true}, {3, true}};
	for (int i = 0; i < 8; i++) cloth->passes[i] = passes[i];
	cloth->pass_count = 8;
}

Cloth weave_cloth(Arena *arena, const Pattern *p, double w, double h) {
	Loom loom = {arena, p, &p->weave, w, h};
	Cloth cloth = {.lay_count = 0};
	if (p->variant == WEAVE_HEXAGONAL) weave_hexagonal(&loom, &cloth);
	else if (p->variant == WEAVE_CANE) weave_cane(&loom, &cloth);
	else weave_both(&loom, &cloth);
	return cloth;
}
