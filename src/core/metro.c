#include <string.h>

#include "metro_parts.h"

/* A metro map: lines that run together, part and meet, drawn as it's laid out. Linjal's metro.ts, metroColors.ts, metroOdd.ts,
 * metroParts.ts, metroMarks.ts and metroTrains.ts. */

enum { MOST_SLIP = 4, CALM_LINES = 3 };

/* --- Its lines in px --- */

double rail_hub_size(const Rails *o, Node at) {
	double most = -1;
	for (int i = 0; i < o->hub_count; i++)
		for (int k = 0; k < o->own->hub_count && !rails_between(o, o->hubs[i].at, at); k++)
			if (o->hubs[i].ids >> k & 1) most = fmax(most, o->own->hubs[k].size);
	return most < 0 ? 1 : most;
}

double rail_wider(const Rails *o, Vec at) {
	double least = 1;
	/* Any interchange or end holds them together. */
	for (int i = 0; i < o->station_count && o->unravel > 0; i++) {
		const Vec held = rail_at(o, o->stations[i].at.c, o->stations[i].at.r);
		least = fmin(least, eased(js_hypot(at.x - held.x, at.y - held.y) / o->step / 2.5));
	}
	return 1.6 * o->unravel * least;
}

static double off_stretch(const Rails *o, Vec at, const Node *places) {
	const Vec a = rail_at(o, places[0].c, places[0].r), b = rail_at(o, places[1].c, places[1].r);
	const double x = b.x - a.x, y = b.y - a.y, far = x * x + y * y, along = between(((at.x - a.x) * x + (at.y - a.y) * y) / (far ? far : 1), 0, 1);
	return js_hypot(a.x + x * along - at.x, a.y + y * along - at.y);
}

/* Its lines spread wider, by how wide they're spread at each spot. */
static Path fanned(const Rails *o, const Running *line, const Path *spots, double pitch) {
	const double length = line_length(spots);
	const int many = (int)fmax(ceil(length / (o->step / 8) - HAIR), 1);
	Vec *walked = arena_alloc(o->m->arena, (size_t)(many + 1) * sizeof *walked);
	double *offs = arena_alloc(o->m->arena, (size_t)(many + 1) * sizeof *offs), gone = 0;
	for (int i = 0, k = 1, step = 0; i <= many; i++) {
		const double at = fmin(length * i / many, length - 1e-6);
		walked[i] = spots->p[spots->n - 1];
		for (; k < spots->n; k++) {
			const Vec a = spots->p[k - 1], b = spots->p[k];
			const double far = js_hypot(b.x - a.x, b.y - a.y), start = fmax(at - gone, 0);
			if (fmin(length - gone, far) > start && far > 0) {
				walked[i] = (Vec){a.x + (b.x - a.x) * start / far, a.y + (b.y - a.y) * start / far};
				break;
			}
			gone += far;
		}
		while (step < line->places.n - 2 && off_stretch(o, walked[i], line->places.v + step + 1) < off_stretch(o, walked[i], line->places.v + step) - HAIR) step++;
		offs[i] = line->slots[step] * rail_wider(o, walked[i]) * pitch;
	}
	Path out = {0};
	for (int i = 0; i <= many; i++) {
		const Vec a = walked[i ? i - 1 : 0], b = walked[i < many ? i + 1 : many];
		const double x = b.x - a.x, y = b.y - a.y, length_by = js_hypot(x, y), far = length_by ? length_by : 1;
		double sum = 0;
		const int from = i < 4 ? 0 : i - 4, to = i + 4 > many ? many : i + 4;
		for (int k = from; k <= to; k++) sum += offs[k];
		const double off = sum / (to - from + 1);
		path_add(o->m, &out, (Vec){walked[i].x - y / far * off, walked[i].y + x / far * off});
	}
	return out;
}

Path *rail_lines(const Rails *o, double pitch) {
	Path *lines = arena_alloc(o->m->arena, (size_t)(o->line_count + 1) * sizeof *lines);
	for (int i = 0; i < o->line_count; i++) {
		const Running *line = &o->lines[i];
		Path course = {0};
		rail_course(o, line, pitch, &course);
		for (int side = 0; side < 2; side++) {
			if (!side && (line->plan.is_loop || line->plan.ends_inside[0])) for (int k = 0; k < course.n; k++) path_add(o->m, &lines[i], course.p[k]);
			if (line->plan.is_loop || line->plan.ends_inside[side]) continue;
			/* Always as far, so trains keep their places as the map begins to slide in from past the edge. */
			const Vec end = course.p[side ? course.n - 1 : 0], before = course.p[side ? course.n - 2 : 1];
			const double x = end.x - before.x, y = end.y - before.y, length = js_hypot(x, y), far = (MOST_SLIP + 1) * o->step, by = length ? length : 1;
			path_add(o->m, &lines[i], (Vec){end.x + x / by * far, end.y + y / by * far});
			for (int k = 0; !side && k < course.n; k++) path_add(o->m, &lines[i], course.p[k]);
		}
		if (o->unravel > 0) lines[i] = fanned(o, line, &lines[i], pitch);
	}
	return lines;
}

/* --- Colours --- */

typedef struct {
	Rgba ground, fill, rim, type, shadow;
	const Rgba *lines;
	int line_count;
	Rgba plain;
} MetroInks;

static MetroInks metro_inks(const Pattern *p) {
	const Rgba ground = p->colors[0], plain = contrast_on(ground);
	MetroInks k = {.ground = ground, .plain = plain, .lines = p->colors + 1, .line_count = p->color_count - 1};
	const bool is_dark = color_lightness(ground) < 0.5;
	Rgba strongest = k.line_count > 0 ? k.lines[0] : plain;
	for (int i = 1; i < k.line_count; i++)
		if (contrast_of(k.lines[i], ground) > contrast_of(strongest, ground)) strongest = k.lines[i];
	/* An interchange is light with a dark rim, on a dark map too. */
	k.fill = is_dark ? color_mix(plain, ground, 0.05) : ground, k.rim = is_dark ? ground : color_mix(strongest, plain, 0.55);
	k.type = is_dark ? color_mix(plain, ground, 0.08) : color_mix(strongest, plain, 0.7);
	/* On a map that's nearly black only something lighter can lie under a line. */
	k.shadow = color_lightness(ground) < 0.12 ? color_mix(ground, (Rgba){255, 255, 255, 255}, 0.24) : color_mix(ground, (Rgba){0, 0, 0, 255}, is_dark ? 0.5 : 0.2);
	return k;
}

static bool is_alike(Rgba a, Rgba b) { return !memcmp(&a, &b, sizeof a); }

/* Each in a colour that no line beside it has, where there are enough. */
static Rgba *line_colors(const Rails *o, const MetroInks *inks, const MetroLine *const *own) {
	Rgba *given = arena_alloc(o->m->arena, (size_t)(o->line_count + 1) * sizeof *given);
	const int count = inks->line_count > 0 ? inks->line_count : 1;
	const Rgba *const all = inks->line_count > 0 ? inks->lines : &inks->plain;
	int used[MOST_COLORS] = {0};
	for (int i = 0; i < o->line_count; i++) {
		int best = -1, least[3] = {0};
		for (int k = 0; k < count; k++) {
			int score[3] = {0, used[k], around(k - i, count)};
			/* How long it runs beside each of that colour. */
			for (int step = 0; step < o->lines[i].places.n - 1; step++) {
				const TrackHere *here = &o->tracks[o->lines[i].tracks[step]].here;
				for (int j = 0; j < here->n; j++) score[0] += here->slots[j].line < i && is_alike(given[here->slots[j].line], all[k]);
			}
			const int by = score[0] != least[0] ? 0 : score[1] != least[1] ? 1 : 2;
			if (best < 0 || score[by] < least[by]) best = k, memcpy(least, score, sizeof least);
		}
		const bool has_own = own[i] && own[i]->color.a;
		used[best] += !has_own;
		/* With a line of its colour beside it, it's drawn in another shade of that. */
		given[i] = has_own ? own[i]->color : least[0] > 0 && count > 2 ? color_mix(all[best], inks->plain, 0.4) : all[best];
	}
	return given;
}

/* The picture's ground, moved a little towards another colour. */
static Rgba towards(Rgba ground, Rgba color, double strength) {
	const Lab from = color_lab(ground), to = color_lab(color);
	/* The eye tells dark tones apart less well, so a dark ground is moved further. */
	const double by = fmin(strength * part_way(1.9, 1, between(from.l / 0.6, 0, 1)), 1);
	return color_of_lab((Lab){part_way(from.l, to.l, by), part_way(from.a, to.a, by), part_way(from.b, to.b, by)}, 255);
}

/* --- What no map should do: it swells, melts and slides apart --- */

enum { BANDS = 5 };
typedef struct {
	Bending bent, swollen;
	double shares[BANDS], edges[BANDS - 1], far, larger;
	bool is_wide;
	double tall;
	Vec from, to; /* a mark goes whole, by where its middle goes */
	double size;
} Carry;

static Vec slid(const Carry *by, Vec at) {
	const double across = (by->is_wide ? at.y : at.x) / by->tall;
	double share = by->shares[0];
	/* Each band holds still inside, and all of the way to the next is made near their edge. */
	for (int i = 0; i < BANDS - 1; i++) share += (by->shares[i + 1] - by->shares[i]) * eased((across - by->edges[i]) / 0.045 + 0.5);
	return by->is_wide ? (Vec){at.x + share * by->far, at.y} : (Vec){at.x, at.y + share * by->far};
}

static Vec settled(const Carry *by, Vec at) {
	const Vec to = bending_at(&by->bent, at), middle = by->bent.middle;
	return (Vec){middle.x + (to.x - middle.x) * by->larger, middle.y + (to.y - middle.y) * by->larger};
}

static Vec carried(const void *of, Vec at) { return settled(of, slid(of, at)); }
static Vec carried_whole(const void *of, Vec at) {
	const Carry *by = of;
	return (Vec){by->to.x + (at.x - by->from.x) * by->size, by->to.y + (at.y - by->from.y) * by->size};
}

static void carry_mark(Carry *by, Vec from) {
	const Vec at = slid(by, from), a = bending_at(&by->swollen, at), b = bending_at(&by->swollen, (Vec){at.x + 1, at.y + 1});
	/* As much larger as the map is there, but never out of shape. */
	by->from = from, by->to = settled(by, at), by->size = js_hypot(b.x - a.x, b.y - a.y) / sqrt(2) * by->larger;
}

static Carry carry_make(const Rails *o) {
	Maker *m = o->m;
	const Metro *own = o->own;
	const double unit = o->step * 9, reach = js_hypot(m->w, m->h) / 2, nearest = fmin(m->w, m->h) / 2 / reach;
	Carry by = {.bent = bending_make(m, own->melt * 0.55, own->bulge, unit, 0), .swollen = bending_make(m, 0, own->bulge, unit, 0), .far = own->slip * MOST_SLIP * o->step,
		.is_wide = m->w >= m->h, .tall = fmin(m->w, m->h)};
	/* Drawn in, the map is made larger by as much, so its edges stay outside the picture. */
	by.larger = own->bulge < 0 ? 1 / (1 + own->bulge * 0.75 * (1 - nearest * nearest)) : 1;
	Rng random = rng_make(o->seed * 61 + 5);
	for (int i = 0; i < BANDS; i++) by.shares[i] = (fmod(i + o->seed, 2) == 0 ? 1 : -1) * (0.35 + rng_next(&random) * 0.65);
	for (int i = 0; i < BANDS - 1; i++) {
		double most = -1;
		/* No two bands part at a station. */
		for (int k = 0; k < 9; k++) {
			const double edge = (i + 1.0) / BANDS + (k % 2 ? 1 : -1) * ((k + 1) / 2) * 0.022;
			double room = 0.07;
			for (int j = 0; j < o->station_count; j++) {
				const Vec at = rail_at(o, o->stations[j].at.c, o->stations[j].at.r);
				room = fmin(room, fabs((by.is_wide ? at.y : at.x) / by.tall - edge));
			}
			room = js_round(room * 1000 + HAIR);
			if (room > most) most = room, by.edges[i] = edge;
		}
	}
	return by;
}

/* --- How far a map has been drawn: out from every interchange at once, along each of its lines --- */

typedef struct {
	const Rails *o;
	Pen pen;
	const Path *spots;
	MetroInks inks;
	const Rgba *ink_of;
	const double *widths;
	const uint8_t *styles;
	struct Begun {
		double length, *from; /* where along it drawing starts, in order */
		int count;
	} *begun;
	double reached, met_share, mark, border;
	bool is_growing;
	Carry *carry; /* or NULL */
} Drawn;

static double along_of(const Path *line, Vec at) {
	double best = 0, least = INFINITY, gone = 0;
	for (int i = 1; i < line->n; i++) {
		const Vec a = line->p[i - 1], b = line->p[i];
		const double x = b.x - a.x, y = b.y - a.y, length = js_hypot(x, y), far = length * length, share = between(((at.x - a.x) * x + (at.y - a.y) * y) / (far ? far : 1), 0, 1);
		const double off = js_hypot(a.x + x * share - at.x, a.y + y * share - at.y);
		if (off < least - 1e-6) best = gone + length * share, least = off;
		gone += length;
	}
	return best;
}

static double least_from(const struct Begun *line, double along) {
	double least = INFINITY;
	for (int i = 0; i < line->count; i++) least = fmin(least, fabs(line->from[i] - along));
	return least;
}

static void begin_drawing(Drawn *d) {
	const Rails *o = d->o;
	double furthest = 0;
	d->begun = arena_alloc(o->m->arena, (size_t)(o->line_count + 1) * sizeof *d->begun);
	for (int i = 0; i < o->line_count; i++) {
		struct Begun *line = &d->begun[i];
		line->length = line_length(&d->spots[i]);
		line->from = arena_alloc(o->m->arena, (size_t)(o->station_count + 1) * 3 * sizeof(double));
		for (int k = 0; k <= o->station_count; k++) {
			bool is_by = k == o->station_count && !line->count;
			for (int j = 0; k < o->station_count && o->stations[k].is_met && j < o->stations[k].line_count; j++) is_by |= o->stations[k].lines[j] == i;
			if (!is_by) continue;
			const double at = k == o->station_count ? line->length / 2 : along_of(&d->spots[i], rail_at(o, o->stations[k].at.c, o->stations[k].at.r));
			/* A loop's interchange is at both ends of it, if it's where the loop was begun. */
			for (int by = o->lines[i].plan.is_loop ? -1 : 0; by <= o->lines[i].plan.is_loop; by++) {
				int to = line->count++;
				for (; to > 0 && line->from[to - 1] > at + by * line->length; to--) line->from[to] = line->from[to - 1];
				line->from[to] = at + by * line->length;
			}
		}
		furthest = fmax(furthest, fmax(least_from(line, 0), least_from(line, line->length)));
		for (int k = 1; k < line->count; k++) {
			const double at = (line->from[k] + line->from[k - 1]) / 2;
			if (at > 0 && at < line->length) furthest = fmax(furthest, least_from(line, at));
		}
	}
	const double met = 1.5 * o->step, gone = o->own->drawn * (furthest + met + 0.6 * o->step);
	d->reached = fmax(gone - met, 0), d->met_share = eased(gone / met);
}

/* How much there is of a mark on some lines, from none until all of them have reached it. */
static double shown_at(const Drawn *d, Vec at, const Station *station, const TrackHere *here) {
	if (!d->is_growing) return 1;
	double least = INFINITY;
	for (int i = 0; i < (station ? station->line_count : here->n); i++) {
		const int line = station ? station->lines[i] : here->slots[i].line;
		least = fmin(least, d->reached - least_from(&d->begun[line], along_of(&d->spots[line], at)));
	}
	return eased(least / (0.6 * d->o->step));
}

/* --- Lines --- */

static void stroke(Drawn *d, const Path *runs, int count, double off, Rgba color, double width, int how) {
	for (int i = 0; i < count; i++) {
		if (runs[i].n < 2) continue;
		Path moved = runs[i];
		if (off > 0) {
			moved = (Path){0};
			for (int k = 0; k < runs[i].n; k++) path_add(d->o->m, &moved, (Vec){runs[i].p[k].x + off * 0.7, runs[i].p[k].y + off});
		}
		pen_line(&d->pen, moved.p, moved.n, color, width, 0, how);
	}
}

/* One line, or pieces of it, with what its style has inside it. */
static void draw_runs(Drawn *d, const Path *runs, int count, int line) {
	const int style = d->styles[line];
	const Rgba color = d->ink_of[line];
	d->pen.areas++;
	if (style == RUN_DASHED) d->pen.dash = 1.6, d->pen.gap = 0.7;
	stroke(d, runs, count, 0, color, d->widths[line], PEN_GLOWS);
	d->pen.dash = d->pen.gap = 0;
	if (style != RUN_HOLLOW && style != RUN_STRIPED) return;
	d->pen.areas++;
	stroke(d, runs, count, 0, style == RUN_HOLLOW ? d->inks.ground : color_mix(color, d->inks.ground, 0.6), d->widths[line] * (style == RUN_HOLLOW ? 0.44 : 0.3), 0);
}

static const Path *shown_runs(const Drawn *d, int line, int *count) {
	*count = 1;
	if (!d->is_growing) return &d->spots[line];
	const struct Begun *begun = &d->begun[line];
	Path *runs = arena_alloc(d->o->m->arena, (size_t)(begun->count + 1) * sizeof *runs);
	double from = 0, to = -1;
	*count = 0;
	for (int i = 0; i <= begun->count && d->reached > 0; i++) {
		const double start = i < begun->count ? fmax(begun->from[i] - d->reached, 0) : INFINITY, end = i < begun->count ? fmin(begun->from[i] + d->reached, begun->length) : INFINITY;
		if (to >= 0 && start <= to) to = fmax(to, end);
		else {
			if (to >= 0) line_part(d->o->m, &d->spots[line], from, to, &runs[(*count)++]);
			to = -1;
			if (end > start) from = start, to = end;
		}
	}
	return runs;
}

/* The trains on a line, each in carriages. */
static void draw_trains(Drawn *d, int line) {
	const Rails *o = d->o;
	const Metro *own = o->own;
	Rng random = rng_make(o->seed * 53 + line * 31 + 7);
	const double has = rng_next(&random), starts = rng_next(&random), turned = rng_next(&random), gap = 0.14, flow = o->m->p->finish.flow_shift;
	if (has >= own->train_share || d->is_growing) return;
	Path course = d->spots[line];
	if (turned >= 0.5) {
		course = (Path){0};
		for (int i = d->spots[line].n; i--;) path_add(o->m, &course, d->spots[line].p[i]);
	}
	const bool is_loop = o->lines[line].plan.is_loop;
	const int many = (int)fmax(js_round(own->train_length / (1 + gap)), 1);
	const double length = line_length(&course), train = own->train_length * o->step, carriage = train / (many + (many - 1) * gap), all = is_loop ? length : length + train;
	const int trains = (int)fmax(js_round(length / (26 * o->step)), 1);
	const Rgba color = contrast_of(d->inks.fill, d->ink_of[line]) > 2 ? d->inks.fill : d->inks.type;
	d->pen.areas++;
	for (int i = 0; i < trains * many; i++) {
		const double place = flow * own->train_rounds + starts + (double)(i / many) / trains, to = (place - floor(place)) * all - i % many * carriage * (1 + gap);
		for (int k = 0; k < 1 + (is_loop && to - carriage < 0); k++) {
			Path part = {0};
			line_part(o->m, &course, fmax(to - carriage + k * length, 0), fmin(to + k * length, length), &part);
			stroke(d, &part, 1, 0, color, d->widths[line] * 0.56, PEN_GLOWS);
		}
	}
}

/* Where one bundle crosses another with both running straight on, the lower one stops short of the upper. */
static void draw_gaps(Drawn *d) {
	const Rails *o = d->o;
	enum { PASSED = 1, IS_BENT = 2 };
	uint8_t *at_place = arena_alloc(o->m->arena, (size_t)o->many);
	for (int i = 0; i < o->line_count; i++)
		for (int k = 0; k < o->lines[i].places.n; k++)
			at_place[rail_index(o, o->lines[i].places.v[k])] |= PASSED | (k && k < o->lines[i].places.n - 1 && o->lines[i].ways[k - 1] == o->lines[i].ways[k] ? 0 : IS_BENT);
	for (int i = 0; i < o->station_count; i++)
		if (o->stations[i].is_met) at_place[rail_index(o, o->stations[i].at)] = 0;
	for (int i = 0; i < o->many; i++) {
		TrackHere here[MOST_WAYS_BY];
		if (at_place[i] != PASSED || tracks_by(o, rail_node(o, i), here) != 2) continue;
		const Node place = rail_node(o, i);
		const Vec middle = rail_at(o, place.c, place.r), on = o->headings[here[0].way], right = rail_right(o, here[0].way);
		const double first = here[0].slots[0].slot - 0.5, last = here[0].slots[here[0].n - 1].slot + 0.5;
		const double under = fmax(fabs(here[1].slots[0].slot), fabs(here[1].slots[here[1].n - 1].slot)), length = fmin((under + 0.5) * o->pitch * 1.45 + o->width * 0.35, o->step * 0.6);
		/* It opens once every line that goes over has come by. */
		if (!(shown_at(d, middle, NULL, &here[0]) > 0)) continue;
		d->pen.areas++;
		for (int k = -1; k < here[0].n; k++) {
			const Vec at = moved_by(middle, right, (k < 0 ? (first + last) / 2 : here[0].slots[k].slot) * o->pitch);
			const double by = length + (k < 0 ? 0 : 0.5);
			const Path run = {(Vec[]){moved_by(at, on, -by), moved_by(at, on, by)}, 2, 2};
			if (k < 0) stroke(d, &run, 1, 0, d->inks.ground, (last - first) * o->pitch + o->width * 0.5, 0);
			else draw_runs(d, &run, 1, here[0].slots[k].line);
		}
	}
}

/* --- Marks --- */

static void draw_ring(Drawn *d, Vec at, double reach, Rgba color) {
	Vec round[120];
	if (!(reach > 0)) return;
	pen_rimmed_area(&d->pen, d->inks.fill, color, d->border);
	pen_outline(&d->pen, round, arc_of(round, at, reach, reach, 0, TAU, 120));
}

/* A line that grows from its first end, or from its middle. */
static void draw_bar(Drawn *d, Vec a, Vec b, double share, double from, Rgba color, double width, int how) {
	const double start = part_way(from, 0, share), end = part_way(from, 1, share);
	pen_line(&d->pen, (Vec[]){{part_way(a.x, b.x, start), part_way(a.y, b.y, start)}, {part_way(a.x, b.x, end), part_way(a.y, b.y, end)}}, share > 0 ? 2 : 0, color, width, 0, how);
}

static void draw_stop(Drawn *d, const MetroStop *stop, double share) {
	const Rails *o = d->o;
	const TrackHere *here = stop->here;
	const Vec right = rail_right(o, here->way);
	const double apart = o->pitch * (1 + rail_wider(o, stop->at));
	const int mark = o->own->station_mark;
	for (int i = 0; i < here->n && (mark == STOP_DOT || mark == STOP_RING); i++) {
		const Vec at = moved_by(stop->at, right, here->slots[i].slot * apart);
		if (mark == STOP_DOT) pen_dot(&d->pen, at, share, d->inks.fill, d->mark * 0.62, d->is_growing ? 5 : 1);
		else draw_ring(d, at, d->mark * 0.5 * share, d->inks.rim);
	}
	if (mark == STOP_DOT || mark == STOP_RING) return;
	const double first = here->slots[0].slot, by = o->width * 0.2 / apart;
	if (here->n > 1 || mark == STOP_BAR) /* one mark over them all says that every line stops */
		draw_bar(d, moved_by(stop->at, right, (first - by) * apart), moved_by(stop->at, right, (here->slots[here->n - 1].slot + by) * apart), share, 0.5, d->inks.fill, d->mark * 0.46, PEN_ROUND);
	else {
		const Vec from = moved_by(stop->at, right, first * apart);
		draw_bar(d, from, moved_by(from, right, tick_side(o, here->slots[0].line, here->way) * (o->width * 0.5 + d->mark * 0.85)), share, 0, d->ink_of[here->slots[0].line], d->mark * 0.66, 0);
	}
}

static void draw_end(Drawn *d, const Station *end, Vec at, double share) {
	const Rails *o = d->o;
	const TrackHere *here = &end->tracks[0];
	const Vec right = rail_right(o, here->way);
	const double reach = o->width * 0.5 + d->mark * 0.75;
	for (int i = 0; i < here->n; i++) {
		const Vec spot = moved_by(at, right, here->slots[i].slot * o->pitch);
		const Rgba color = d->ink_of[here->slots[i].line];
		if (o->own->station_mark == STOP_TICK || o->own->station_mark == STOP_BAR) draw_bar(d, moved_by(spot, right, -reach), moved_by(spot, right, reach), share, 0.5, color, d->mark * 0.66, 0);
		else draw_ring(d, spot, d->mark * 0.8 * share, color);
	}
}

static void draw_interchange(Drawn *d, const Station *met, Vec at) {
	const Rails *o = d->o;
	const double size = o->own->interchange_size * rail_hub_size(o, met->at), by = size * d->met_share;
	if (!(by > 0)) return;
	/* Where lines are half a place apart, the last digit says which marker it is. */
	const Vec along = rail_heading(o, met->at, met->tracks[0].way), right = {-along.y, along.x};
	/* Where lines come by along the marker, and how far those that run along it lie off it. */
	double first = INFINITY, last = -INFINITY, off = 0;
	for (int i = 0; i < met->track_count; i++) {
		const Vec on = rail_heading(o, met->at, met->tracks[i].way);
		const double across = on.x * right.y - on.y * right.x;
		for (int k = 0; k < met->tracks[i].n; k++) {
			const double slot = met->tracks[i].slots[k].slot;
			if (fabs(across) < 0.1) off = fmax(off, fabs(slot));
			else first = fmin(first, slot / across), last = fmax(last, slot / across);
		}
	}
	const double reach = o->width * 1.2 * by;
	if (o->own->interchange_mark == MET_RING) {
		draw_ring(d, at, fmax(fmax(-first, last), off) * o->pitch * by + reach, d->inks.rim);
		return;
	}
	const Vec ends[2] = {moved_by(at, right, first * o->pitch), moved_by(at, right, last * o->pitch)};
	if (o->own->interchange_mark == MET_JOINED && last - first > 0.5) {
		pen_line(&d->pen, ends, 2, d->inks.rim, o->width * 1.4 * size, 0, 0);
		for (int i = 0; i < 2; i++) draw_ring(d, ends[i], o->width * 0.95 * by, d->inks.rim);
		pen_line(&d->pen, ends, 2, d->inks.fill, o->width * 0.5 * size, 0, 0);
		return;
	}
	/* A straight line's outline, its corners round. */
	const double angle = atan2(ends[1].y - ends[0].y, ends[1].x - ends[0].x), aside = off * o->pitch * by;
	Vec pill[84];
	for (int i = 0; i < 4; i++) {
		const double side = (i == 1 || i == 2 ? 1 : -1) * aside;
		const Vec end = ends[i < 2];
		arc_of(pill + i * 21, (Vec){end.x - sin(angle) * side, end.y + cos(angle) * side}, reach, reach, angle + (i - 1) * M_PI / 2, angle + i * M_PI / 2, 20);
	}
	pen_rimmed_area(&d->pen, d->inks.fill, d->inks.rim, d->border);
	pen_outline(&d->pen, pill, 84);
}

static void mark_at(Drawn *d, Vec at) {
	if (!d->carry) return;
	carry_mark(d->carry, at);
	d->pen.melt = carried_whole;
}

static void draw_names(Drawn *d) {
	const Rails *o = d->o;
	const double size = o->step * 0.3 * o->own->name_size, slanted = o->own->name_turn ? sqrt(0.5) : 0;
	const PenType as = {.color = d->inks.type, .halo = d->inks.ground, .size = size, .turn = slanted ? -45 : 0, .face = FACE_PLAIN};
	int count;
	MetroName *names = rails_names(o, size, &count);
	int shown = 0;
	for (int i = 0; i < count; i++)
		if (names[i].rank < o->own->name_share || o->own->name_share == 1) names[shown++] = names[i];
	for (int i = 0; i < shown; i++) pen_ready(&d->pen, &as, names[i].text);
	for (MetroName *name = names; name < names + shown; name++) {
		Vec at = name->middle;
		if (d->carry) carry_mark(d->carry, name->at), at = carried_whole(d->carry, at);
		/* As the map is drawn they're written out, a letter at a time. */
		name->text[(int)ceil((double)strlen(name->text) * shown_at(d, name->at, name->station, name->here))] = 0;
		pen_type(&d->pen, name->text, (Vec){at.x - name->half.x * (slanted ? slanted : 1), at.y + name->half.x * slanted}, &as);
	}
}

/* --- All of it --- */

static void draw_ground(Drawn *d) {
	const Rails *o = d->o;
	const Metro *own = o->own;
	const Rgba ground = d->inks.ground, *const lines = d->inks.line_count > 0 ? d->inks.lines : &d->inks.plain;
	const int zones = (int)own->zone_count;
	/* The widest lies lowest, on a page that's the zone outside them all and is never bent. */
	if (zones) {
		const Path *const outlines = rails_zones(o);
		const double w = o->m->w, h = o->m->h, room = o->step, strength = own->zone_strength * part_way(1.5, 1, between(color_lab(ground).l / 0.6, 0, 1));
		const Vec page[] = {{-room, -room}, {w + room, -room}, {w + room, h + room}, {-room, h + room}};
		for (int i = zones; i >= 0; i--) {
			/* The middle one is left clear. Each round it is darker, or every other one is. */
			pen_area(&d->pen, towards(ground, d->inks.plain, strength * (own->zone_shape ? i % 2 * 1.7 : i)));
			pen_outline(&d->pen, i == zones ? page : outlines[i].p, i == zones ? 4 : outlines[i].n);
			if (d->carry) d->pen.melt = carried;
		}
	}
	if (d->carry) d->pen.melt = carried;
	/* Water is in the line's colour that's nearest to blue. */
	Rgba blue = lines[0];
	double most = -INFINITY;
	for (int i = 0; i < (d->inks.line_count > 0 ? d->inks.line_count : 1); i++) {
		const Lab lab = color_lab(lines[i]);
		const double along = lab.a * -0.57 + lab.b * -0.82;
		if (along > most) most = along, blue = lines[i];
	}
	for (int i = 0; i < own->river_count; i++) {
		Path river = {0};
		rails_river(o, i, &river);
		pen_area(&d->pen, towards(ground, blue, own->river_strength)), pen_outline(&d->pen, river.p, river.n);
	}
}

void add_metro(Maker *m) {
	const Pattern *p = m->p;
	const Metro *own = &p->metro;
	add_backdrop(m);
	Rails o = {.m = m, .own = own, .seed = p->seed, .count = p->variant == METRO_CALM && p->count > CALM_LINES ? CALM_LINES : p->count};
	rails_lay(&o);
	rails_plan(&o);
	rails_route(&o);
	rails_bundle(&o);
	/* Lines that never run side by side have no room between them to widen. */
	const bool is_apart = own->most_together == 1;
	const double most = 1.4 / own->most_together * o.step, gap = is_apart ? 0 : own->bundle_gap;
	o.unravel = is_apart ? 0 : own->unravel;
	o.pitch = fmin(own->line_width * (1 + gap) * o.step, most), o.room_pitch = fmax(o.pitch, fmin(0.3 * o.step, most)), o.width = o.pitch / (1 + gap);
	rails_stop(&o);

	const int count = o.line_count;
	const MetroLine **owns = arena_alloc(m->arena, (size_t)(count + 1) * sizeof *owns);
	double *widths = arena_alloc(m->arena, (size_t)(count + 1) * sizeof *widths);
	uint8_t *styles = arena_alloc(m->arena, (size_t)count + 1);
	for (int i = 0; i < count; i++) {
		for (int k = own->line_count; k--;)
			if (!strcmp(own->lines[k].id, o.lines[i].plan.id)) owns[i] = &own->lines[k];
		Rng random = rng_make(p->seed * 37.0 + i * 23.0 + 1);
		const bool is_styled = rng_next(&random) < own->styled_share;
		widths[i] = o.width * (owns[i] ? owns[i]->width : 1);
		styles[i] = (uint8_t)(owns[i] && owns[i]->style ? owns[i]->style - 1 : is_styled ? own->line_style : RUN_SOLID);
	}
	Drawn d = {.o = &o, .pen = {.m = m, .slack = HAIR}, .spots = rail_lines(&o, o.pitch), .inks = metro_inks(p), .widths = widths, .styles = styles, .met_share = 1,
		.mark = o.width * own->station_size, .border = between(o.width * 0.45, 0.5, 200), .is_growing = own->drawn < 1};
	d.ink_of = line_colors(&o, &d.inks, owns);
	if (d.is_growing) begin_drawing(&d);
	Carry carry;
	if (own->bulge != 0 || own->melt != 0 || own->slip != 0) carry = carry_make(&o), d.carry = &carry, d.pen.melted = &carry;
	const double room = o.width * 2;
	const Room window = {-room, -room, m->w + room * 2, m->h + room * 2};
	d.pen.window = &window;
	draw_ground(&d);

	d.pen.areas++;
	for (int i = 0; i < count && own->relief > 0; i++) {
		int runs;
		const Path *shown = shown_runs(&d, i, &runs);
		stroke(&d, shown, runs, own->relief * o.width * 0.9, d.inks.shadow, widths[i], 0);
	}
	for (int i = 0; i < count; i++) {
		int runs;
		const Path *shown = shown_runs(&d, i, &runs);
		draw_runs(&d, shown, runs, i);
		/* Right over its own line, so that one which crosses later covers it too. */
		draw_trains(&d, i);
	}
	if (own->crossings) draw_gaps(&d);

	d.pen.areas++;
	for (int i = 0; i < o.stop_count && d.mark > 0; i++) {
		mark_at(&d, o.stops[i].at);
		draw_stop(&d, &o.stops[i], shown_at(&d, o.stops[i].at, NULL, o.stops[i].here));
	}
	for (int i = 0; i < o.station_count * 2; i++) {
		const Station *station = &o.stations[i % o.station_count];
		const bool are_met = i >= o.station_count;
		if (station->is_met != are_met || (!are_met && !(d.mark > 0))) continue;
		const Vec at = rail_at(&o, station->at.c, station->at.r);
		mark_at(&d, at);
		if (are_met) draw_interchange(&d, station, at);
		else draw_end(&d, station, at, shown_at(&d, at, station, NULL));
	}
	if (own->name_share > 0) draw_names(&d);
	pen_end(&d.pen, own->glow, between(o.width * 2.4 * own->glow, 0.5, 2000));
}
