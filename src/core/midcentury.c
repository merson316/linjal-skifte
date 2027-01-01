#include <stdio.h>
#include <string.h>

#include "cutout.h"
#include "midcentury_parts.h"
#include "scene_parts.h"

/* Large flat shapes that take another colour where they cross (Linjal's midCentury/midCentury.ts). */

#define FLOATS 0.07 /* how far a piece floats at full drift, in the picture's shorter side */
#define SWAYS 9     /* and sways, in degrees */
#define ARCH_POWER 2.3
#define PAST 1.2 /* how far a ribbon and a hill reach on past the picture, in its diagonals */
#define MOST_WAVES 14

static double radians(double turn) { return turn * M_PI / 180; }
static double between(double from, double to, double share) { return from + (to - from) * share; }

static Vec turned_about(Vec at, Vec about, double turn) {
	const double c = cos(turn), s = sin(turn), dx = at.x - about.x, dy = at.y - about.y;
	return (Vec){about.x + dx * c - dy * s, about.y + dx * s + dy * c};
}

/* From one place to another and back over a loop, starting where it is. */
static double round_trip(double flow, double start) { return sin((flow + start) * TAU) - sin(start * TAU); }

/* --- The outlines --- */

/* A stretch of an outline that's smooth from its start to its end: part of a shape, or a straight line. */
typedef struct {
	int curves; /* how many it's drawn with; none for a straight line */
	double from, to;
	Vec ends[2];
} Stretch;

/* One band of a piece, its middle at 0, 0. */
typedef struct {
	const MidPiece *piece;
	double size, share, across, up; /* `share` is 1 for the outermost, and less further in */
	double rolls[3], phase;         /* numbers of its own, for a pebble's lumps; how far round its waves have come */
	double wave, tall, lower;       /* of a ribbon, and of a hill */
	Vec middle;                     /* of what's round */
	/* And where it lies. */
	const Maker *m;
	Vec at, way;
	double stands, uneven, waves;
	bool is_bent;
	Stretch stretches[7];
	int count;
} Band;

static Vec shape_at(const Band *b, double t) {
	const double across = b->across, up = b->up, bend = b->piece->bend, size = b->size;
	switch (b->piece->shape) {
	case PIECE_ARCH: {
		/* Even along the round top and along the steep leg alike. */
		const double x = sin(t * M_PI / 2);
		return (Vec){across * x, size / 2 - 2 * up * (1 - pow(fabs(x), ARCH_POWER))};
	}
	case PIECE_LEAF: {
		/* From 0 to 1 down one side, and on to 2 up the other. */
		const double along = t > 1 ? 2 - t : t, way = t > 1 ? -1 : 1, wide = sin(along * M_PI);
		return (Vec){across * wide * way + bend * up * 0.7 * (wide - 0.5), up * (2 * along - 1)};
	}
	case PIECE_STAR: {
		/* From one tip to the next; how far in its sides are drawn: 0 is a square on its tip. */
		const int tip = (int)fmin(t, 3);
		const double way = radians(tip * 90 - 90), next = radians((tip + 1) % 4 * 90 - 90), along = t - tip, in = (1 - (0.72 + 0.26 * bend)) / 2;
		const double c = along * along, a = (1 - along) * (1 - along), mid = 2 * along * (1 - along) * in;
		return (Vec){(cos(way) * (a + mid) + cos(next) * (c + mid)) * across, (sin(way) * (a + mid) + sin(next) * (c + mid)) * up};
	}
	case PIECE_PEBBLE: {
		const double way = t * TAU;
		const double lumps = 0.26 * cos(2 * (way + b->phase * TAU) + b->rolls[0] * TAU) + 0.2 * cos(3 * way + b->rolls[1] * TAU) + 0.07 * cos(4 * way + b->rolls[2] * TAU);
		return (Vec){cos(way) * across * (1 + bend * lumps), sin(way) * up * (1 + bend * lumps)};
	}
	case PIECE_BOOMERANG: {
		/* A bowed line with a round end each way, thickest where it turns. */
		const double half = size * b->piece->proportion / 2, bow = size * 0.62 * bend, along = cos(t * TAU), slope = 2 * bow * 1.3 * along, length = sqrt(half * half + slope * slope);
		const double wide = sin(t * TAU) * size * 0.14 * b->share * (1.25 - 0.35 * along * along);
		return (Vec){half * (0.62 + 0.38 * b->share) * along - slope / length * wide, bow * (along * along - 0.5) * 1.3 + half / length * wide};
	}
	case PIECE_HILL: {
		const double wide = b->wave, near = t / wide, second = (t - 2.3 * wide) / (1.1 * wide);
		return (Vec){t, b->lower + size * (1 - exp(-(near * near))) - size * 0.55 * bend * exp(-(second * second))};
	}
	case PIECE_RIBBON: {
		/* By how far along its upper edge it is, and with a million more, its lower one. */
		const bool is_lower = t > 5e5;
		const double x = is_lower ? t - 1e6 : t, round = TAU / b->wave, turn = x * round + (b->rolls[0] + b->phase) * TAU, slope = b->tall * round * cos(turn);
		const double length = sqrt(1 + slope * slope), way = is_lower ? 1 : -1;
		return (Vec){x - slope / length * up * way, b->tall * sin(turn) + up * way / length};
	}
	default: return (Vec){b->middle.x + cos(radians(t)) * across, b->middle.y + sin(radians(t)) * up};
	}
}

static void stretch(Band *b, int curves, double from, double to) { b->stretches[b->count++] = (Stretch){.curves = curves, .from = from, .to = to}; }
static void straight(Band *b, Vec from, Vec to) { b->stretches[b->count++] = (Stretch){.ends = {from, to}}; }

static void outline_of(Band *b, double diagonal) {
	const double across = b->across, size = b->size, wide = size * b->piece->proportion, reach = diagonal * PAST;
	switch (b->piece->shape) {
	case PIECE_DISC: stretch(b, 8, 0, 360); return;
	case PIECE_HALF:
		/* It stands on its flat side, and its bands too. */
		b->middle = (Vec){0, size / 4};
		stretch(b, 4, 180, 360);
		straight(b, (Vec){across, size / 4}, (Vec){-across, size / 4});
		return;
	case PIECE_QUARTER:
		b->middle = (Vec){-wide / 4, size / 4};
		stretch(b, 2, 270, 360);
		straight(b, (Vec){b->middle.x + across, b->middle.y}, b->middle);
		straight(b, b->middle, (Vec){b->middle.x, b->middle.y - b->up});
		return;
	case PIECE_ARCH:
		stretch(b, 5, -1, 0);
		stretch(b, 5, 0, 1);
		straight(b, (Vec){across, size / 2}, (Vec){-across, size / 2});
		return;
	case PIECE_LEAF:
		stretch(b, 4, 0, 1);
		stretch(b, 4, 1, 2);
		return;
	case PIECE_STAR:
		for (int i = 0; i < 4; i++) stretch(b, 1, i, i + 1);
		return;
	case PIECE_HILL: {
		/* Its bands follow one another down. */
		b->wave = wide, b->lower = (1 - b->share) * size * 1.6;
		const double left = fmax(-2.6 * wide, -reach), right = fmin(4.6 * wide, reach), high = shape_at(b, left).y, low = shape_at(b, right).y;
		if (left > -reach) straight(b, (Vec){-reach, high}, (Vec){left, high});
		stretch(b, 18, left, right);
		if (right < reach) straight(b, (Vec){right, low}, (Vec){reach, low});
		straight(b, (Vec){reach, low}, (Vec){reach, reach * 2});
		straight(b, (Vec){reach, reach * 2}, (Vec){-reach, reach * 2});
		straight(b, (Vec){-reach, reach * 2}, (Vec){-reach, high});
		return;
	}
	case PIECE_RIBBON: {
		b->wave = fmax(wide, 2 * reach / MOST_WAVES), b->tall = b->wave * 0.22 * b->piece->bend;
		const int curves = b->tall == 0 ? 1 : (int)ceil(2 * reach / b->wave * 6);
		stretch(b, curves, -reach, reach);
		straight(b, shape_at(b, reach), shape_at(b, 1e6 + reach));
		stretch(b, curves, 1e6 + reach, 1e6 - reach);
		straight(b, shape_at(b, 1e6 - reach), shape_at(b, -reach));
		return;
	}
	default: stretch(b, 14, 0, 1);
	}
}

/* Where a place of a stretch is in the picture: uneven as if cut by hand, turned, and moved by the picture's own warps. */
static Vec placed(const Band *b, const Stretch *s, double share) {
	const double t = between(s->from, s->to, share), x = between(s->ends[0].x, s->ends[1].x, share), y = between(s->ends[0].y, s->ends[1].y, share);
	Vec at = s->curves ? shape_at(b, t) : (Vec){x, y};
	if (b->uneven != 0) {
		const Vec was = at;
		at.x += b->uneven * (sin(was.y * b->waves * 1.13 + b->rolls[0] * TAU) + 0.5 * sin(was.x * b->waves * 2.1));
		at.y += b->uneven * (sin(was.x * b->waves + b->rolls[1] * TAU) + 0.5 * sin(was.y * b->waves * 1.9));
	}
	at.y += b->stands;
	at = (Vec){b->at.x + at.x * b->way.x - at.y * b->way.y, b->at.y + at.x * b->way.y + at.y * b->way.x};
	const MidCentury *own = &b->m->p->mid_century;
	const double w = b->m->w, h = b->m->h;
	const Vec middle = {w / 2, h / 2};
	if (own->ripple != 0) {
		const double waves = TAU * own->ripple_count / (fmin(w, h) * 1.6), deep = own->ripple * 0.42 / waves;
		at = (Vec){at.x + deep * sin((at.y - middle.y) * waves), at.y + deep * sin((at.x - middle.x) * waves)};
	}
	if (own->swirl != 0) {
		const double near = fmax(1 - hypot(at.x - middle.x, at.y - middle.y) / (hypot(w, h) / 2), 0);
		at = turned_about(at, middle, radians(own->swirl) * near * near);
	}
	return at;
}

static void band_path(Maker *m, const Band *b, Path *path) {
	const double STEP = 1e-4;
	for (int i = 0; i < b->count; i++) {
		const Stretch *s = &b->stretches[i];
		/* What's straight stays so, unless the whole picture is bent. */
		if (!s->curves && !b->is_bent) {
			path_add(m, path, placed(b, s, 0));
			continue;
		}
		const int count = b->is_bent ? (int)fmax(ceil(s->curves * 1.4), 8) : s->curves;
		Vec spot = placed(b, s, 0), slope = {0};
		for (int k = 0; k <= count; k++) {
			/* Taken from inside, so a corner at either end stays one. */
			const double at = (double)k / count, from = fmax(at - STEP, 0), to = fmin(at + STEP, 1), long_ = (to - from) * count * 3;
			const Vec here = placed(b, s, at), a = placed(b, s, from), c = placed(b, s, to), way = {(c.x - a.x) / long_, (c.y - a.y) / long_};
			if (k) path_curve(m, path, spot, (Vec){spot.x + slope.x, spot.y + slope.y}, (Vec){here.x - way.x, here.y - way.y}, here);
			spot = here, slope = way;
		}
	}
}

/* --- The colours: by their numbers alone, so a colour set never changes what goes with what --- */

/* A throw for each colour, the same for the same words. */
static void throw_colors(const Pattern *p, double *throws, const char *format, const char *one, const char *other, int number) {
	char text[96];
	const int length = snprintf(text, sizeof text, format, (unsigned)p->seed, one, other, number);
	for (int i = 0; i < p->color_count; i++) {
		snprintf(text + length, sizeof text - (size_t)length, " %d", i);
		throws[i] = hash_unit(text);
	}
}

static double thrown(const Pattern *p, const char *id, const char *what) {
	char text[64];
	snprintf(text, sizeof text, "%u %s %s", (unsigned)p->seed, id, what);
	return hash_unit(text);
}

static int lowest(const double *costs, int count) {
	int best = 0;
	for (int i = 1; i < count; i++)
		if (costs[i] < costs[best]) best = i;
	return best;
}

/* Which way a line turned so far runs, upright at 0: rounded, so that what's level is so to the last digit. */
static Vec way_of(double turn) {
	const double fine = 1 << 30;
	return (Vec){js_round(-sin(turn) * fine) / fine + 0.0, js_round(cos(turn) * fine) / fine + 0.0};
}

static void deal_colors(Maker *m, const MidLaid *laid, Cutout *cut) {
	const Pattern *p = m->p;
	const int count = p->color_count;
	uint8_t *grounds = arena_alloc(m->arena, MOST_MID_CUTS + 1), *bands = arena_alloc(m->arena, MOST_BANDS);
	double costs[MOST_COLORS], used[MOST_COLORS] = {0};
	for (int i = 0; i < laid->cut_count; i++) {
		const MidCut *one = &laid->cuts[i];
		throw_colors(p, costs, "%u cut %s", one->id, "", 0);
		for (int k = 0; k < count; k++) costs[k] += memchr(grounds, k, (size_t)i + 1) ? 4 : 0;
		grounds[i + 1] = (uint8_t)(one->color_number > 0 ? ((int)one->color_number - 1) % count : lowest(costs, count));
	}
	for (int i = 0; i < laid->piece_count; i++) {
		const MidPiece *one = &laid->pieces[i];
		const CutPiece *piece = &cut->pieces[i];
		int ground = 0;
		for (int k = 0; k < laid->cut_count; k++) {
			const MidCut *line = &laid->cuts[k];
			if (is_past((Vec){line->x * m->w, line->y * m->h}, way_of(radians(line->turn)), (Vec){one->x * m->w, one->y * m->h})) ground = k + 1;
		}
		for (int band = 0; band < piece->count; band++) {
			uint8_t *all = &bands[piece->first];
			throw_colors(p, costs, "%u %s%s %d", one->id, "", band);
			for (int k = 0; k < count; k++) {
				double more = band && all[band - 1] == k ? 100 : 0;
				if (!band) more += grounds[ground] == k ? 8 : memchr(grounds, k, (size_t)laid->cut_count + 1) ? 1.5 : 0;
				if (i && memchr(&bands[piece[-1].first], k, piece[-1].count)) more += 1.6;
				else if (i > 1 && memchr(&bands[piece[-2].first], k, piece[-2].count)) more += 0.5;
				costs[k] += more + used[k] * 0.45 + (band && memchr(all, k, (size_t)band) ? 0.6 : 0);
			}
			all[band] = (uint8_t)(!band && one->color_number > 0 ? ((int)one->color_number - 1) % count : lowest(costs, count));
			used[all[band]] += band ? 0.5 : 1;
		}
	}
	cut->grounds = grounds, cut->bands = bands;
	if (cut->blends) return;
	float *throws = arena_alloc(m->arena, (size_t)(laid->piece_count * MOST_BANDS * count) * sizeof *throws);
	for (int front = 1; front < laid->piece_count; front++)
		for (int behind = 0; behind < front && cut->pieces[front].mixes; behind++)
			for (int band = 0; band < cut->pieces[behind].count; band++) {
				throw_colors(p, costs, "%u %s %s %d", laid->pieces[front].id, laid->pieces[behind].id, band);
				for (int k = 0; k < count; k++) throws[(front * MOST_BANDS + cut->pieces[behind].first + band) * count + k] = (float)costs[k];
			}
	cut->throws = throws;
}

/* --- All of it --- */

static void cut_lines(Maker *m, const MidLaid *laid, Cutout *cut) {
	const MidCentury *own = &m->p->mid_century;
	const double shorter = fmin(m->w, m->h), angle = m->p->angle;
	const Vec middle = {m->w / 2, m->h / 2};
	CutLine *lines = arena_alloc(m->arena, MOST_LINES * sizeof *lines);
	for (int i = 0; i < laid->cut_count; i++) {
		const MidCut *one = &laid->cuts[i];
		const Vec along = way_of(radians(one->turn + angle));
		lines[i] = (CutLine){turned_about((Vec){one->x * m->w, one->y * m->h}, middle, radians(angle)), along, {along.x * one->slide * shorter, along.y * one->slide * shorter}};
	}
	cut->lines = lines, cut->cut_count = cut->line_count = laid->cut_count;
	const Vec along = way_of(radians(own->strip_angle));
	const double across = fabs(along.y) * m->w + fabs(along.x) * m->h;
	for (int i = 1; i < own->strip_count && own->strip_slide != 0; i++) {
		const double off = (i / own->strip_count - 0.5) * across, slide = own->strip_slide * shorter * (i % 2 ? 0.5 : -0.5);
		lines[cut->line_count++] = (CutLine){{middle.x + along.y * off, middle.y - along.x * off}, along, {along.x * slide, along.y * slide}};
	}
}

/* How many bands each piece has, no more of them in all than can be drawn: one of a ribbon takes as long as three. */
static CutPiece *count_bands(Maker *m, const MidLaid *laid) {
	const MidCentury *own = &m->p->mid_century;
	CutPiece *pieces = arena_alloc(m->arena, (MOST_MID_PIECES + 1) * sizeof *pieces);
	int left = MOST_BANDS, first = 0;
	for (int i = 0; i < laid->piece_count; i++) left -= laid->pieces[i].shape == PIECE_RIBBON ? 3 : 1;
	for (int i = 0; i < laid->piece_count; i++) {
		const MidPiece *one = &laid->pieces[i];
		const int cost = one->shape == PIECE_RIBBON ? 3 : 1, room = left > 0 ? left / cost : 0;
		const int wanted = own->band_count > 0 ? (int)own->band_count - 1 : one->band_count > 0 ? (int)one->band_count - 1 : 0, more = wanted < room ? wanted : room;
		left -= more * cost;
		const bool mixes = one->crossing == PIECE_AUTO ? own->mix_share > 0 && thrown(m->p, one->id, "mixes") <= own->mix_share : one->crossing == PIECE_MIXES;
		pieces[i] = (CutPiece){(uint8_t)(more + 1), (uint8_t)first, (uint8_t)one->part_number, mixes};
		first += more + 1;
	}
	return pieces;
}

void add_mid_century(Maker *m) {
	const Pattern *p = m->p;
	const MidCentury *own = &p->mid_century;
	const double w = m->w, h = m->h, shorter = fmin(w, h), flow = p->finish.flow_shift;
	const Vec middle = {w / 2, h / 2};
	MidLaid *laid = arena_alloc(m->arena, sizeof *laid);
	mid_century_lay(p, w, h, laid);
	CutPiece *pieces = count_bands(m, laid);
	Cutout *cut = arena_alloc(m->arena, sizeof *cut);
	*cut = (Cutout){.pieces = pieces, .piece_count = laid->piece_count, .colors = p->colors, .color_count = p->color_count, .swaps = own->swaps_colors, .blends = own->blends};
	Rgba *colors = arena_alloc(m->arena, sizeof p->colors);
	memcpy(colors, p->colors, sizeof p->colors);
	cut->colors = colors;
	cut_lines(m, laid, cut);
	deal_colors(m, laid, cut);

	Path paths[MOST_BANDS] = {0};
	for (int i = 0; i < laid->piece_count; i++) {
		const MidPiece *one = &laid->pieces[i];
		const bool is_wave = one->shape == PIECE_RIBBON;
		const double size = one->size * own->scale * shorter, start = thrown(p, one->id, "start"), float_by = own->drift * FLOATS * shorter;
		const double sway = one->shape == PIECE_RIBBON || one->shape == PIECE_HILL ? 0.2 : one->shape == PIECE_ARCH ? 0.3 : 1;
		const double turn = one->turn + p->angle + own->sway * SWAYS * round_trip(flow, thrown(p, one->id, "sway")) * sway;
		Band band = {.piece = one, .size = size, .rolls = {thrown(p, one->id, "first"), thrown(p, one->id, "second"), thrown(p, one->id, "third")}, .m = m,
			.uneven = own->wobble * 0.035 * fmin(size, shorter), .waves = TAU / fmax(fmin(size, shorter) * 0.62, 1)};
		/* An arch grows from its foot, so it never leaves the ground. A ribbon travels; the others float and sway where they are. */
		band.stands = one->shape == PIECE_ARCH ? (one->size * shorter - size) / 2 : 0;
		band.phase = is_wave ? flow * (thrown(p, one->id, "way") < 0.5 ? -1 : 1) : 0;
		band.is_bent = own->ripple != 0 || own->swirl != 0 || band.uneven > 0;
		const Vec at = turned_about((Vec){middle.x + (one->x - 0.5) * own->spread * w, middle.y + (one->y - 0.5) * own->spread * h}, middle, radians(p->angle));
		for (int k = 0; k < pieces[i].count; k++) {
			band.share = k ? 1 - (1 - own->heart) * k / (pieces[i].count - 1) : 1;
			band.across = size * one->proportion * band.share / 2, band.up = size * band.share / 2;
			const double leant = own->lean * (1 - band.share) * size * 0.5, turned = radians(turn + own->band_turn * k);
			band.at = (Vec){at.x + float_by * round_trip(flow, start) * !is_wave + leant * cos(band.rolls[2] * TAU),
				at.y + float_by * round_trip(flow, thrown(p, one->id, "rise")) * (is_wave ? 0.3 : 0.7) + leant * sin(band.rolls[2] * TAU)};
			band.way = (Vec){cos(turned), sin(turned)};
			band.count = 0;
			outline_of(&band, hypot(w, h));
			Path *path = &paths[pieces[i].first + k];
			band_path(m, &band, path);
			cut->side_count += path->n;
		}
	}
	CutSide *sides = arena_alloc(m->arena, ((size_t)cut->side_count + 1) * sizeof *sides);
	int side = 0;
	for (int i = 0; i < laid->piece_count; i++)
		for (int k = 0; k < pieces[i].count; k++) {
			const Path *path = &paths[pieces[i].first + k];
			for (int n = 0; n < path->n; n++) sides[side++] = (CutSide){path->p[n], path->p[(n + 1) % path->n], (uint8_t)i, (uint8_t)k};
		}
	cut->sides = sides;
	cutout_sort(m->arena, cut, h);

	/* All of it is one shape to its lines: outside that they don't show, and inside it they're seen as wide as they are. */
	const enum Side where = p->finish.side;
	if (where != S_OUTSIDE) add_item(m, I_AREAS, p->colors[0])->cut = cut;
	if (p->has_lines) {
		Item *line = add_lines(m, cutout_edges(m->arena, cut, w, h), T_OPEN, outline_color(p), p->line_width);
		if (where != S_CENTER) line->width *= 2;
	}
	if (where == S_OUTSIDE) add_item(m, I_AREAS, p->colors[0])->cut = cut;
}
