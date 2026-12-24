#include <string.h>

#include "guilloche_parts.h"

/* The lines of a Guilloche, each a formula: given how far along it is, where it lies. Curves are fitted to them
 * with as few points as stay true to them. Linjal's patternGuillocheLines.ts, step by step, since a point more or
 * less shows in every picture. */

#define TOLERANCE 0.1 /* how far a curve may stray from its line */
#define RAY_HALVINGS 32 /* rays halve in number up to five times on their way in, where they'd run into each other */

static int common(int a, int b) { return b ? common(b, a % b) : a; }
static int least_multiple(int a, int b) { return a / common(a, b) * b; }

/* --- Edges --- */

/* How much of a sharp crest is rounded off, so a line can still follow it smoothly. */
#define CREST_ROUNDING 0.012

/* A wave that's 1 on a point at whole numbers and hangs between them, like a rope between posts. */
static double pointed(double x) {
	double sine = sin(M_PI * x), low = sqrt(CREST_ROUNDING);
	return 1 - 2 * (sqrt(sine * sine + CREST_ROUNDING) - low) / (sqrt(1 + CREST_ROUNDING) - low);
}

static double wave_at(double x, double tip) {
	double even = cos(TAU * x);
	if (tip == 0) return even;
	return tip > 0 ? lerp(even, pointed(x), tip) : lerp(even, -pointed(x + 0.5), -tip);
}

static const EdgeWave *waves_of(const Laces *laces, const LineRing *ring, int side) {
	return (const EdgeWave *)&laces->numbers[ring->waves[side].first];
}

/* How far across an edge lies, `u` along it, its waves `deep` times as deep as they're set. */
static double edge_at(const Laces *laces, const LineRing *ring, int side, double u, double deep) {
	const EdgeWave *waves = waves_of(laces, ring, side);
	double v = ring->at[side];
	for (int i = 0; i < ring->waves[side].count; i++)
		v += deep * waves[i].depth * wave_at(waves[i].count * u + waves[i].shift, waves[i].tip);
	return v;
}

/* What all the counts of an edge's waves can be divided by, and `with` too. */
static int common_waves(const Laces *laces, const LineRing *ring, int side, int with) {
	const EdgeWave *waves = waves_of(laces, ring, side);
	for (int i = 0; i < ring->waves[side].count; i++) with = common(with, (int)waves[i].count);
	return with;
}

/* --- A line as its formula --- */

typedef struct {
	const Woven *of;
	int number;
	bool closed, straight, has_shares;
	double waves, from;        /* its points come in so many to each of its waves, and where along it one starts */
	double stop;               /* where it needs a point whatever else, along it, or -1 */
	double v;                  /* of one along the ring: how far across it lies */
	double first, needed;      /* of one across it: where it starts, and how much room it needs */
	int side;                  /* of an edge's own line; the others have -1 */
	double grown;
} Formula;

static Vec formula_at(const Formula *line, double t) {
	const Woven *w = line->of;
	if (line->side >= 0) return lay_at(w->lay, t, edge_at(w->laces, w->ring, line->side, t - w->shift_by, w->relief) + line->grown);
	double u = t, across;
	if (w->weave->kind == WEAVE_STRANDS) {
		double angle = TAU * (w->wave_count * t + line->from);
		u = t + w->curl * cos(angle) / (TAU * w->wave_count);
		across = (1 + sin(angle)) / 2;
	} else if (w->weave->kind == WEAVE_COURSES) {
		across = line->v + w->swing * sin(TAU * (w->wave_count * t + line->from));
	} else {
		across = lerp(line->first, 1, t);
		u = (double)line->number / w->count + w->going + w->swing * sin(TAU * (w->wave_count * across - line->v));
	}
	double low = edge_at(w->laces, w->ring, 0, u - w->shift_by, w->relief), high = edge_at(w->laces, w->ring, 1, u - w->shift_by, w->relief);
	return lay_at(w->lay, u, lerp(low, high, across));
}

/* How wide it is there, as a share of its width. */
static double formula_share(const Formula *line, double t) {
	const Woven *w = line->of;
	if (w->weave->kind == WEAVE_RAYS) {
		double near = lay_length(w->lay, w->ring->at[0]), far = lay_length(w->lay, w->ring->at[1]);
		return clamp(2 * lerp(near, far, lerp(line->first, 1, t)) / line->needed - 1, 0, 1);
	}
	double angle = TAU * (w->wave_count * t + line->from);
	return 1 - w->swell * 0.4 * (w->weave->kind == WEAVE_STRANDS ? 1 - sin(angle) : 1 + cos(angle));
}

/* One of a weave's lines; false for a ray that has no room. */
static bool formula_of(const Woven *w, int number, Formula *line) {
	const LineWeave *weave = w->weave;
	*line = (Formula){.of = w, .number = number, .closed = w->lay->closed, .has_shares = w->swell > 0, .waves = w->wave_count, .stop = -1, .side = -1};
	if (weave->kind == WEAVE_STRANDS) {
		line->from = (double)number / w->count + weave->shift - w->wave_count * w->shift_by;
		return true;
	}
	double step = weave->step * floor(number / weave->run) + weave->shift;
	if (weave->kind == WEAVE_COURSES) {
		line->v = w->lay->closed || w->count == 1 ? w->pad + (1 - 2 * w->pad) * (number + 0.5) / w->count : (number + 0.5) / w->count;
		line->from = step - w->wave_count * w->shift_by;
		return true;
	}
	int every = 1;
	while (every < RAY_HALVINGS && number % (every * 2) == 0) every *= 2;
	/* From where as many as it have room beside each other on in, it runs thinner, to nothing where half as many
	 * have: what's drawn is as dark all the way, and no ring shows where it ends. */
	double near = lay_length(w->lay, w->ring->at[0]), far = lay_length(w->lay, w->ring->at[1]);
	line->needed = (double)w->count / every * w->apart * 0.92;
	line->has_shares = near < line->needed;
	if (line->has_shares && far != near) line->first = fmax((line->needed / 2 - near) / (far - near), 0);
	if (line->first >= 0.97) return false;
	line->v = step + w->flow * w->ring->pace;
	line->closed = false;
	line->straight = weave->depth == 0;
	line->waves = weave->depth > 0 ? fmax(w->wave_count * (1 - line->first), 0.5) : 1;
	line->from = weave->depth > 0 ? w->wave_count * line->first - line->v : 0;
	if (line->has_shares) line->stop = clamp(((far == near ? 0 : (line->needed - near) / (far - near)) - line->first) / (1 - line->first), 0, 1);
	return true;
}

/* --- Its points --- */

/* Where along a line its points are, `each` of them to a wave, at its crests and halfway between: in one go for a
 * closed one, as far as the first of its parts that are all alike, and past its start and its stop for others. */
typedef struct {
	double start, step;
	bool closed;
	double ends[3];         /* of an open one: its start, its stop if it has one, and its end */
	double from[2];         /* the first of the evenly spaced ones in each stretch */
	int counts[2];          /* and how many */
	int stretches, count;   /* of all places */
} Places;

static Places places_on(const Formula *line, int each, int parts) {
	Places on = {.start = (0.25 - line->from) / line->waves, .step = 1 / (line->waves * each), .closed = line->closed};
	if (on.closed) {
		on.count = (int)(line->waves * each / parts) + 1;
		return on;
	}
	if (line->stop > 0.001 && line->stop < 0.999) on.ends[++on.stretches] = line->stop;
	on.ends[++on.stretches] = 1;
	on.count = 1;
	for (int i = 0; i < on.stretches; i++) {
		double most = on.ends[i + 1] - on.step * 0.2, first = ceil((on.ends[i] - on.start) / on.step + 0.2);
		/* How many there's room for, found without going by each: only the last can be a hair off. */
		double last = floor((most - on.start) / on.step) + 1;
		while (last >= first && on.start + last * on.step > most) last--;
		on.from[i] = first;
		on.counts[i] = (int)fmax(last - first + 1, 0);
		on.count += on.counts[i] + 1;
	}
	return on;
}

static double place_at(const Places *on, int i) {
	if (on->closed) return on->start + i * on->step;
	if (i == 0) return 0;
	i--;
	int stretch = 0;
	if (i > on->counts[0] && on->stretches > 1) i -= on->counts[0] + 1, stretch = 1;
	return i < on->counts[stretch] ? on->start + (on->from[stretch] + i) * on->step : on->ends[stretch + 1];
}

/* Where a line is at a place and which way it runs there, and how fast. */
typedef struct {
	Vec at, way;
} Sight;

#define DELTA 1e-5
static Sight sight_at(const Formula *line, double t) {
	Vec before = formula_at(line, t - DELTA), after = formula_at(line, t + DELTA);
	return (Sight){formula_at(line, t), {(after.x - before.x) / (2 * DELTA), (after.y - before.y) / (2 * DELTA)}};
}

/* What a fit finds: how much longer the handles at a curve's two ends are than as fast as the line runs, and how
 * far off it is. */
typedef struct {
	double first, second, stray;
} Fit;

/* The curve between two places on a line that lies closest to it: it leaves and arrives the way the line runs, and
 * how long its handles are is worked out from three places between, which is what lets a quarter of a wave be one
 * curve. */
static Fit fit_between(const Formula *line, double from, double to, const Sight *a, const Sight *b) {
	double third = (to - from) / 3, first = 1, second = 1, stray = 0, times[3] = {0.25, 0.5, 0.75};
	const Vec u = {a->way.x * third, a->way.y * third}, v = {b->way.x * third, b->way.y * third};
	const Vec on = {b->at.x - a->at.x, b->at.y - a->at.y};
	const double ridge = 1e-4 * (u.x * u.x + u.y * u.y + v.x * v.x + v.y * v.y) + 1e-9;
	for (int round = 0; round < 4; round++) {
		double m00 = ridge, m01 = 0, m11 = ridge, r0 = 0, r1 = 0;
		stray = 0;
		for (int k = 0; k < 3; k++) {
			double s = 0.25 * (k + 1), r = 1 - s, w1 = s * s * (3 - 2 * s), c0 = 3 * r * r * s, c1 = 3 * r * s * s;
			double x = a->at.x + w1 * on.x + c0 * first * u.x - c1 * second * v.x;
			double y = a->at.y + w1 * on.y + c0 * first * u.y - c1 * second * v.y;
			double e0 = 3 * r * (r - 2 * s), e1 = 3 * s * (2 * r - s);
			double dx = 6 * r * s * on.x + e0 * first * u.x - e1 * second * v.x;
			double dy = 6 * r * s * on.y + e0 * first * u.y - e1 * second * v.y;
			double speed = sqrt(dx * dx + dy * dy);
			if (speed == 0) speed = 1;
			dx /= speed;
			dy /= speed;
			double t = times[k];
			Vec here = formula_at(line, from + (to - from) * t);
			double off_x = here.x - x, off_y = here.y - y, off = dx * off_y - dy * off_x;
			stray = fmax(stray, fabs(off));
			double g0 = c0 * (dx * u.y - dy * u.x), g1 = -c1 * (dx * v.y - dy * v.x);
			m00 += g0 * g0;
			m01 += g0 * g1;
			m11 += g1 * g1;
			r0 += g0 * off;
			r1 += g1 * off;
			/* The line's own place beside this one next time, by how fast it runs about there. */
			double q = 1 - t, f0 = 3 * q * (q - 2 * t), f1 = 3 * t * (2 * q - t);
			double run_x = 6 * q * t * on.x + f0 * u.x - f1 * v.x, run_y = 6 * q * t * on.y + f0 * u.y - f1 * v.y;
			double ahead = (dx * off_x + dy * off_y) / fmax(fmax(sqrt(run_x * run_x + run_y * run_y), speed * 0.2), 1e-6);
			times[k] = fmin(fmax(t - ahead, t / 2), (1 + t) / 2);
		}
		if (round == 3) break;
		double det = m00 * m11 - m01 * m01, more = (r0 * m11 - r1 * m01) / det, more_too = (r1 * m00 - r0 * m01) / det;
		first = clamp(first + more, 0.1, 4);
		second = clamp(second + more_too, 0.1, 4);
		/* Changed by so little, they're as good as they get. */
		if (round > 0 && fabs(more) < 0.003 && fabs(more_too) < 0.003) break;
	}
	return (Fit){first * third, second * third, stray};
}

/* How many points to a wave a line needs for curves through them to be true to it. */
static int points_needed(const Formula *line, int parts) {
	static const uint8_t EACH[] = {2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 24, 32, 48};
	enum { MOST_LOOKED = 24 };
	if (line->straight) return 1;
	for (size_t i = 0; i + 1 < sizeof EACH; i++) {
		if (line->has_shares && EACH[i] < 4) continue;
		Places on = places_on(line, EACH[i], parts);
		int curves = on.count - 1, looked = curves < MOST_LOOKED ? curves : MOST_LOOKED, k = 0;
		for (; k < looked; k++) {
			int at = (int)((double)k * curves / looked);
			double from = place_at(&on, at), to = place_at(&on, at + 1);
			Sight a = sight_at(line, from), b = sight_at(line, to);
			if (fit_between(line, from, to, &a, &b).stray > TOLERANCE) break;
		}
		if (k == looked) return EACH[i];
	}
	return EACH[sizeof EACH - 1];
}

static Vec moved(const double by[4], Vec at) { return (Vec){by[0] * at.x + by[2] * at.y, by[1] * at.x + by[3] * at.y}; }

/* A line traced through its points; on a disk, turned, stretched and put in its place, all its parts of it. */
static LaceLine traced(Arena *arena, const Formula *line, int each, int parts, double turned) {
	const Lay *lay = line->of->lay;
	Places on = places_on(line, each, parts);
	int own = line->closed ? on.count - 1 : on.count;
	LaceLine made = {arena_alloc(arena, (size_t)own * parts * sizeof(LacePoint)), own * parts, line->closed, line->straight, line->has_shares};
	LacePoint *points = made.points;
	double from = place_at(&on, 0);
	Sight start = sight_at(line, from), here = start;
	for (int i = 0; i < own; i++) {
		points[i].at = here.at;
		points[i].share = line->has_shares ? formula_share(line, from) : 1;
		if (i + 1 == on.count) break;
		double to = place_at(&on, i + 1);
		Sight next = sight_at(line, to);
		if (!line->straight) {
			Fit fit = fit_between(line, from, to, &here, &next);
			points[i].out = (Vec){here.way.x * fit.first, here.way.y * fit.first};
			/* The first point as the next part has it is turned on from where it is here. */
			Vec way = i + 1 < own ? next.way : start.way;
			points[(i + 1) % own].into = (Vec){-way.x * fit.second, -way.y * fit.second};
		}
		from = to;
		here = next;
	}
	if (lay->on != ON_DISK) return made;
	for (int part = parts - 1; part >= 0; part--) {
		double angle = TAU * (turned + (double)part / parts), c = cos(angle), s = sin(angle);
		const double by[4] = {lay->a * c + lay->c * s, lay->b * c + lay->d * s, lay->c * c - lay->a * s, lay->d * c - lay->b * s};
		for (int i = 0; i < own; i++) {
			Vec at = moved(by, points[i].at);
			points[part * own + i] = (LacePoint){{at.x + lay->e, at.y + lay->f}, moved(by, points[i].into), moved(by, points[i].out), points[i].share};
		}
	}
	return made;
}

/* --- Weaves --- */

/* How many parts all alike a ring falls into: turned by one of them it's the same ring again. */
static int alike_parts(const Laces *laces, const LineRing *ring) {
	const LineWeave *weaves = &laces->weaves[ring->weaves.first];
	int all = common_waves(laces, ring, 1, common_waves(laces, ring, 0, 0)), strands = 0;
	for (int i = 0; i < ring->weaves.count; i++) {
		if (weaves[i].kind == WEAVE_COURSES) all = common(all, (int)weaves[i].wave_count);
		if (weaves[i].kind == WEAVE_STRANDS) strands = common((int)weaves[i].wave_count, strands);
	}
	return all ? all : strands ? strands : 12;
}

/* How many strands fall into parts as the ring does, each ink in each of them as often. */
static int even_strands(double wave_count, int alike, int ink_count) {
	return least_multiple(2, ink_count * (alike / common(alike, (int)wave_count)));
}

static double depth_of(const LineRing *ring, const Lay *lay) { return fmax(fabs(ring->at[1] - ring->at[0]), 0.002) * lay->width; }

/* About how many strands there's room for, of so many waves each. */
static double strands_for(const LineWeave *weave, const LineRing *ring, const Lay *lay, const Weaving *by) {
	double wave = lay_length(lay, (ring->at[0] + ring->at[1]) / 2) / weave->wave_count;
	double slope = depth_of(ring, lay) * M_PI / wave, wanted = wave * (slope / hypot(1, slope)) * weave->density / by->spacing;
	double narrowest = lay_length(lay, fmin(ring->at[0], ring->at[1])) / weave->wave_count;
	return clamp(fmin(wanted, narrowest / (by->line_width * weave->line_scale * 1.8)), 1, 400);
}

/* The nearest whole multiple of a step to a number, and at least one of it. */
static int multiple_of(int step, double value) { return (int)fmax(js_round(value / step), 1) * step; }

Woven woven_make(const Laces *laces, const LineRing *ring, const LineWeave *weave, const Lay *lay, const Weaving *by) {
	/* Where there's no room for each part to have as many strands as the next, it's fewer parts, each a longer way. */
	int alike = alike_parts(laces, ring);
	for (int i = 0; i < ring->weaves.count; i++) {
		const LineWeave *one = &laces->weaves[ring->weaves.first + i];
		if (one->kind == WEAVE_STRANDS && even_strands(one->wave_count, alike, by->ink_count) > strands_for(one, ring, lay, by) * 1.5)
			alike = common(alike, (int)one->wave_count);
	}
	const bool is_disk = lay->on == ON_DISK, has_waves = ring->waves[0].count + ring->waves[1].count > 0;
	Woven w = {.lay = lay, .laces = laces, .ring = ring, .weave = weave, .swell = by->swell, .relief = by->relief, .flow = by->flow,
		.gone = by->flow * ring->pace / alike, .parts = 1};
	/* A disk's lines are all turned as one once they're traced; a band's run along it. */
	*(is_disk ? &w.turned : &w.shift_by) = w.gone;
	/* Courses that don't swing, between edges that don't, are plain circles. */
	w.wave_count = weave->kind == WEAVE_COURSES && weave->depth == 0 && !has_waves ? 4 : weave->wave_count;
	const double apart = fmax(by->spacing / weave->density, by->line_width * weave->line_scale * 1.8);
	if (is_disk) w.parts = common_waves(laces, ring, 1, common_waves(laces, ring, 0, (int)w.wave_count));
	if (weave->kind == WEAVE_STRANDS) {
		double most = strands_for(weave, ring, lay, by);
		int even = even_strands(w.wave_count, alike, by->ink_count);
		w.count = multiple_of(even <= most * 1.5 ? even : by->ink_count, most);
		w.curl = clamp(weave->loop + by->loop, -1, 1) * 4.4;
	} else if (weave->kind == WEAVE_COURSES) {
		w.count = (int)fmin(fmax(js_round(depth_of(ring, lay) / apart), 1), 600);
		w.swing = weave->depth * by->relief / w.count;
		w.pad = fmin(weave->depth / w.count, 0.4); /* its waves stay inside the ring's edges */
	} else {
		/* After so many the same come again: one that's drawn whole, and those between. */
		int set = least_multiple(RAY_HALVINGS, by->ink_count);
		w.count = multiple_of(has_waves ? alike * set : least_multiple(set, 8), fmin(lay_length(lay, fmax(ring->at[0], ring->at[1])) / apart, 1200));
		/* Edges without waves let it go round by a set at a time, or it would race. */
		w.going = has_waves ? w.gone : by->flow * ring->pace * set / w.count;
		w.swing = weave->depth * by->relief / w.count;
		w.apart = apart;
		w.swell = w.turned = 0;
		w.parts = 1;
	}
	/* As many points to a wave as the neediest of three lines takes: they're alike but for where they start. */
	Formula line;
	int there = w.count;
	if (weave->kind == WEAVE_RAYS)
		for (int i = there = 0; i < w.count; i++) there += formula_of(&w, i, &line);
	const int looked[] = {0, there / 3, there - 1};
	w.each = 1;
	for (int i = 0, k = 0, nth = 0; i < w.count && k < 3; i++) {
		if (!formula_of(&w, i, &line)) continue;
		if (nth == looked[k]) w.each = (int)fmax(w.each, points_needed(&line, w.parts));
		while (k < 3 && looked[k] <= nth) k++;
		nth++;
	}
	if (weave->kind != WEAVE_RAYS && lay->closed) {
		w.points = w.wave_count * w.each * w.count;
		return w;
	}
	for (int i = 0; i < w.count; i++)
		if (formula_of(&w, i, &line)) w.points += places_on(&line, w.each, 1).count;
	return w;
}

bool woven_line(Arena *arena, const Woven *woven, int number, LaceLine *line) {
	Formula formula;
	if (!formula_of(woven, number, &formula)) return false;
	*line = traced(arena, &formula, woven->each, woven->parts, woven->turned);
	return true;
}

LaceLine edge_line(Arena *arena, const Laces *laces, const LineRing *ring, int side, const Lay *lay, double gone, double relief, double grown) {
	const bool is_disk = lay->on == ON_DISK;
	Woven of = {.lay = lay, .laces = laces, .ring = ring, .relief = relief, .shift_by = is_disk ? 0 : gone};
	const EdgeWave *waves = waves_of(laces, ring, side);
	int parts = is_disk ? common_waves(laces, ring, side, 0) : 1, most = 4;
	if (!parts) parts = 4;
	for (int i = 0; i < ring->waves[side].count; i++) most = (int)fmax(most, waves[i].count);
	Formula line = {.of = &of, .closed = lay->closed, .waves = least_multiple(most, parts), .from = 0.25, .stop = -1, .side = side, .grown = grown};
	return traced(arena, &line, points_needed(&line, parts), parts, gone);
}
