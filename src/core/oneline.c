#include <string.h>

#include "oneline_parts.h"

/* One line, Linjal's patternOneLine.ts: a single unbroken line that fills the picture and never crosses itself.
 * Where it lies is worked out in oneline_course.c; here it's drawn, with whatever runs along its length: colour,
 * swells, pulses, and how much of it is there. */

#define FULLEST 0.95      /* however thick it's asked for, so much of its room it fills at most */
#define A_HAIR 1e-6       /* added before rounding, so the last digits of a sum never decide which way it goes */
#define COLOR_STEPS 48    /* from one colour to the next */
#define PULSE_STEPS 80    /* in how bright a pulse is */
#define MOST_DIMMED 0.74  /* how far the line sinks into the ground between pulses at full strength */
#define PULSE_SWELL 0.3   /* how much wider it is at one */
#define DASH_GAP_SHARE 0.45 /* of the bare room beside the line, that the gaps along it are at most */
#define DOT_GAP_SHARE 0.18  /* dots have no direction of their own to lead on by, so they lie closer */
#define MOST_DASHES 20000
#define THINNEST_RUN 0.8  /* however fast its width changes, a run of it is no shorter */
#define SHORTEST_STEP 2.5 /* and however fast a pulse comes and goes, a step of its light */

/* What the line looks like at a place on it. */
typedef struct {
	Rgba color;
	double width;
	int pulse; /* how bright one is there, in steps */
} Seen;

/* From where to where along the line. */
typedef struct {
	double from, to;
} Stretch;

typedef struct {
	const Pattern *p;
	const OneLine *line;
	const Course *course;
	Arena *arena;
	Rgba ring[MOST_COLORS * 2]; /* from the first to the last and back, so there's no jump where they start over */
	int around, marks;
	bool is_banded, has_pulses, is_many_colored;
	double pulse_strength;
	double reach; /* how many times round them the whole line goes */
	Vec along;    /* the way the angle points, and how far it is across the box that way */
	double low, high;
	double waves[MOST_OF_LINE], shifts[MOST_OF_LINE]; /* of the swells */
	double step; /* how far along the line its look stays the same, near enough */
	Rgba *known; /* its colours by step and pulse, as they're found */
	bool *is_known;
} Look;

/* What's drawn along the line: itself, or a companion of one colour. */
typedef struct {
	const Look *look;
	const LineCompanion *companion;
	Rgba color;
} Drawing;

/* --- What it looks like --- */

/* How bright one lot of pulses is at a share of the line, from 0 to 1: comets, their tails behind. */
static double pulse_at(const Look *look, const LinePulse *pulse, double share) {
	double way = pulse->speed < 0 ? 1 - share : share;
	double behind = mod(0.62 + look->p->finish.flow_shift * fabs(pulse->speed) - way * pulse->count, 1), ahead = 1 - behind;
	/* Its head is round, about as long as the line has room, and never blinks in at once. */
	double head = fmin(look->course->square * 1.2 * pulse->count / look->course->length, 0.25);
	if (ahead < head) return smooth_step(1 - ahead / head);
	return fmax(exp(-3.4 * behind / pulse->length) - exp(-3.4 / pulse->length), 0);
}

/* Where lots of them meet, the brightest there shows: a quick one passes through a slow one. */
static double brightest_at(const Look *look, double share) {
	double most = 0;
	for (int i = 0; i < look->line->pulse_count; i++) {
		const LinePulse *pulse = &look->line->pulses[i];
		if (pulse->strength > 0) most = fmax(most, pulse->strength / look->pulse_strength * pulse_at(look, pulse, share));
	}
	return most;
}

/* Black or white, whichever reads on a colour. */
static Rgba contrast_on(Rgba color) { return color_lightness(color) > 0.62 ? (Rgba){0, 0, 0, 255} : (Rgba){255, 255, 255, 255}; }

static Rgba color_at(const Look *look, int step, int pulse) {
	int held = step * (PULSE_STEPS + 1) + pulse, index = step / COLOR_STEPS;
	if (look->is_known[held]) return look->known[held];
	Rgba color = look->ring[index], ground = look->p->colors[0];
	if (!look->is_banded && look->around > 1)
		color = color_mix(color, look->ring[(index + 1) % look->around], (double)step / COLOR_STEPS - index);
	/* Off its pulses the line sinks towards the ground; at a pulse's head it's all but white. */
	double share = (double)pulse / PULSE_STEPS;
	if (look->has_pulses && share < 0.75)
		color = color_mix(color_mix(color, ground, look->pulse_strength * MOST_DIMMED), color, share / 0.75);
	else if (look->has_pulses) color = color_mix(color, contrast_on(ground), (share - 0.75) / 0.25 * look->pulse_strength * 0.6);
	look->known[held] = color;
	look->is_known[held] = true;
	return color;
}

/* The width without what runs along it: where companions and dots take theirs from. */
static double plain_width(const Look *look, double room) {
	const Course *course = look->course;
	/* Where its squares are far from square, the line is thinner, or it all but fills the narrow way. */
	double oblong = fmin(course->room_share / 0.8, 1), even = look->line->even_width;
	return oblong * look->line->thickness * pow(fmax(room, 0), 1 - even) * pow(course->square * course->finest, even);
}

/* How far through its colours the line is at a place on it, in whole turns. */
static double turn_at(const Look *look, double share, Vec place) {
	const OneLine *line = look->line;
	double once = line->color_runs * (look->marks - 1) / look->around, turn = 0;
	switch (line->coloring) {
	case ALONG_LENGTH:
	case ALONG_BANDS: turn = share * look->reach; break;
	case ALONG_PLACE:
		turn = (place.x * look->along.x + place.y * look->along.y - look->low) / fmax(look->high - look->low, 1e-6) * once;
		break;
	case ALONG_FOCUS:
		for (int i = 0; i < line->focus_count; i++) turn = fmax(turn, amount_at(look->course, i, place));
		turn *= once;
		break;
	default: break;
	}
	return turn + look->p->finish.color_offset;
}

/* At a share of the line, which is this place before anything bent it, with so much room there. */
static Seen seen_at(const Drawing *drawing, double share, Vec place, double room, Vec way) {
	const Look *look = drawing->look;
	const OneLine *line = look->line;
	double pulse = look->has_pulses ? brightest_at(look, share) : 0, much = 1;
	for (int i = 0; i < line->focus_count; i++) {
		double swell = line->focuses[i].swell;
		if (swell != 0) much *= 1 + swell * (swell > 0 ? 2 : 0.94) * amount_at(look->course, i, place);
	}
	for (int i = 0; i < line->swell_count; i++) {
		if (line->swells[i].strength <= 0) continue;
		double wave = 0.5 + 0.5 * cos(TAU * (share * look->waves[i] - look->shifts[i]));
		much *= 1 - line->swells[i].strength * 0.92 * (1 - wave);
	}
	if (line->nib > 0) {
		/* The width of a flat pen's stroke: its whole edge across the way it's held, a corner along it. */
		double onto = way.x * look->along.x + way.y * look->along.y, by = way.y * look->along.x - way.x * look->along.y;
		much *= hypot(by, onto * (1 - line->nib * 0.92));
	}
	double width = plain_width(look, room) * much;
	/* A little wider at a pulse, and a little thinner between them. */
	if (look->has_pulses) width *= 1 + look->pulse_strength * PULSE_SWELL * (1.5 * pulse - 0.5);
	width = fmax(fmin(width, room * look->course->room_share * FULLEST), 0.1);
	if (drawing->companion) {
		const LineCompanion *own = drawing->companion;
		if (own->style == BESIDE_CASING) width += (room - width) * own->width;
		else if (own->style != BESIDE_SHADOW) width *= own->width;
		return (Seen){drawing->color, fmax(width, 0.1), 0};
	}
	double raw = look->marks > 1 ? mod(turn_at(look, share, place), 1) * look->around * COLOR_STEPS : 0;
	int step = (int)(look->is_banded ? floor(raw / COLOR_STEPS + A_HAIR) * COLOR_STEPS : js_round(raw + A_HAIR));
	int pulse_step = (int)js_round(pulse * PULSE_STEPS);
	return (Seen){color_at(look, step % (look->around * COLOR_STEPS), pulse_step), width, pulse_step};
}

static Look look_of(Arena *arena, const Pattern *p, const Course *course) {
	const OneLine *line = &p->one_line;
	const Finish *finish = &p->finish;
	Look look = {.p = p, .line = line, .course = course, .arena = arena, .is_banded = line->coloring == ALONG_BANDS};
	const int count = finish->has_line_color ? 1 : mark_count(p);
	const Rgba *marks = finish->has_line_color ? &finish->line_color : mark_colors(p);
	look.marks = count;
	for (int i = 0; i < count; i++) look.ring[look.around++] = marks[i];
	for (int i = count - 2; !look.is_banded && i > 0; i--) look.ring[look.around++] = marks[i];
	size_t colors = (size_t)look.around * COLOR_STEPS * (PULSE_STEPS + 1);
	look.known = arena_alloc(arena, colors * sizeof(Rgba));
	look.is_known = arena_alloc(arena, colors);
	for (int i = 0; i < line->pulse_count; i++) look.pulse_strength = fmax(look.pulse_strength, line->pulses[i].strength);
	look.has_pulses = look.pulse_strength > 0;

	double turn = p->angle * M_PI / 180;
	look.along = (Vec){cos(turn), sin(turn)};
	const Box box = course->box;
	const Vec corners[4] = {{box.min_x, box.min_y}, {box.max_x, box.min_y}, {box.max_x, box.max_y}, {box.min_x, box.max_y}};
	look.low = INFINITY, look.high = -INFINITY;
	for (int i = 0; i < 4; i++) {
		double span = corners[i].x * look.along.x + corners[i].y * look.along.y;
		look.low = fmin(look.low, span);
		look.high = fmax(look.high, span);
	}
	/* Half a round is from the first to the last. */
	bool is_round = course->closed && line->drawn_share == 1;
	look.reach = look.is_banded || is_round ? line->color_runs : line->color_runs * (count - 1) / look.around;

	const double finest = fmax(course->square * 0.3, 3), runs = fmax(look.reach, 1.0 / look.around) * look.around * COLOR_STEPS;
	const bool goes_along = count > 1 && (line->coloring == ALONG_LENGTH || look.is_banded);
	const bool is_placed = count > 1 && (line->coloring == ALONG_PLACE || line->coloring == ALONG_FOCUS);
	bool is_swelling = false;
	for (int i = 0; i < line->focus_count; i++) is_swelling |= line->focuses[i].swell != 0;
	look.step = !goes_along ? INFINITY : look.is_banded ? finest * 1.5 : fmax(course->length / runs, finest);
	if (look.has_pulses || is_placed || is_swelling) look.step = fmin(look.step, finest);
	for (int i = 0; i < line->swell_count; i++) {
		const LineSwell *swell = &line->swells[i];
		look.waves[i] = fmax(js_round(course->length / course->square / swell->spacing), 1);
		/* As far as the short ones go in a turn of the flow, in whole swells. */
		look.shifts[i] = finish->flow_shift * fmax(js_round(6 / swell->spacing), 1);
		if (swell->strength > 0) look.step = fmin(look.step, fmax(swell->spacing * course->square / 24, finest));
	}
	look.is_many_colored = look.has_pulses ||
		(count > 1 && line->coloring != ALONG_SINGLE && (line->coloring != ALONG_FOCUS || line->focus_count > 0));
	return look;
}

/* --- Which parts of it are there --- */

/* How much of the line is there: from where to where, as shares of its length. */
static Stretch drawn_part(const OneLine *line) {
	double turn = mod(line->draw_shift, 1), share = line->drawn_share;
	if (turn < 1e-6 || turn > 1 - 1e-6) return (Stretch){0, share};
	/* Never quite nothing: at its shortest it's a dot, where the pen would rest. */
	return turn < 0.5 ? (Stretch){share * fmin(turn * 2, 1 - A_HAIR), share} : (Stretch){0, share * fmax(turn * 2 - 1, A_HAIR)};
}

/* The parts of a stretch its dashes cover, where the line runs finest `width` wide in its `room`. */
static Stretch *dashes_in(Arena *arena, const Pattern *p, Stretch whole, double length, double width, double room, int *count) {
	const Finish *f = &p->finish;
	if (p->line == L_SOLID) {
		Stretch *all = arena_alloc(arena, sizeof *all);
		*all = whole;
		*count = 1;
		return all;
	}
	const bool dotted = p->line == L_DOTTED;
	/* What's nearest to a dash or a dot is then always the next one along the line, and it's followed. */
	double beside = fmax(room - width, 0) * (dotted ? DOT_GAP_SHARE : DASH_GAP_SHARE);
	/* Round and square ends reach half the line's width into the gap from either side. */
	double ends = dotted || f->ends == E_ROUND || f->ends == E_SQUARE ? width : 0;
	double dash = dotted ? 0 : width * 4 * f->dash_scale;
	double gap = dotted ? (width + fmin(width * 1.5, beside)) * f->gap_scale : fmin(width * 3, beside) * f->gap_scale + ends;
	/* A whole number of them, so a line that comes back round has no odd one where it began. */
	int dashes = (int)clamp(js_round(length / (dash + gap)), 1, MOST_DASHES);
	double step = length / dashes;
	/* What's left over by fitting them goes to the dashes, so the gaps stay as wide as they should be. */
	double wide = dotted ? 0.01 : fmax(step - gap, step * dash / (dash + gap) / 2), start = mod(f->dash_offset, 1) * step;
	Stretch *found = arena_alloc(arena, ((size_t)dashes + 2) * sizeof *found);
	*count = 0;
	for (int i = -1; i <= dashes; i++) {
		double a = fmax(start + i * step, whole.from), b = fmin(start + i * step + wide, whole.to);
		if (b - a > (dotted ? 0.005 : 0.05)) found[(*count)++] = (Stretch){a, b};
	}
	return found;
}

/* --- In runs of one colour --- */

/* A stretch of a piece of the line drawn as one: one colour, and a width that runs straight. */
typedef struct {
	const Piece *piece;
	double from, to; /* where on its piece, from 0 to 1 */
	Rgba color;
	double widths[2];
} Run;

typedef struct {
	Run *v;
	int n, room;
} Runs;

static void add_run(Arena *arena, Runs *runs, Run run) {
	if (runs->n == runs->room) {
		runs->room = runs->room ? runs->room * 2 : 32;
		Run *grown = arena_alloc(arena, (size_t)runs->room * sizeof(Run));
		if (runs->n) memcpy(grown, runs->v, (size_t)runs->n * sizeof(Run));
		runs->v = grown;
	}
	runs->v[runs->n++] = run;
}

/* How far a line's width may be off between two of its points without showing. */
static double width_slack(double width) { return clamp(width * 0.02, 0.03, 0.12); }

static bool is_same_color(Rgba a, Rgba b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

static double long_of(const Run *run) { return (run->to - run->from) * run->piece->length; }

static Seen seen_in(const Drawing *drawing, const Piece *piece, double t) {
	return seen_at(drawing, (piece->from + t * piece->length) / drawing->look->course->length,
		lerp_vec(piece->places[0], piece->places[1], t), room_at(piece, t), way_at(piece, t));
}

/* From one place on a piece to another, cut where its colour or width asks for it. Runs before `first` are
 * another piece's. */
static void lay_runs(const Drawing *drawing, Runs *runs, int first, const Piece *piece, double a, double b, Seen at_a, Seen at_b) {
	double middle = (a + b) / 2, length = (b - a) * piece->length;
	Seen own = seen_in(drawing, piece, middle);
	double off = fabs(own.width - (at_a.width + at_b.width) / 2);
	bool jumps = at_a.pulse - at_b.pulse > 2 || at_b.pulse - at_a.pulse > 2;
	if ((jumps && length > SHORTEST_STEP) || (off > width_slack(own.width) && length > THINNEST_RUN)) {
		lay_runs(drawing, runs, first, piece, a, middle, at_a, own);
		lay_runs(drawing, runs, first, piece, middle, b, own, at_b);
		return;
	}
	Run *last = runs->n > first ? &runs->v[runs->n - 1] : NULL;
	if (last && is_same_color(last->color, own.color)) {
		double straight = lerp(last->widths[0], at_b.width, (last->to - last->from) / (b - last->from));
		if (fabs(straight - at_a.width) < width_slack(straight) / 4) {
			last->to = b;
			last->widths[1] = at_b.width;
			return;
		}
	}
	add_run(drawing->look->arena, runs, (Run){piece, a, b, own.color, {at_a.width, at_b.width}});
}

static void add_runs(const Drawing *drawing, Runs *runs, const Piece *piece, Stretch on) {
	int parts = (int)fmax(ceil((on.to - on.from) * piece->length / drawing->look->step - A_HAIR), piece->starts_sharp ? 2 : 1);
	int first = runs->n;
	Seen start = seen_in(drawing, piece, on.from);
	for (int part = 0; part < parts; part++) {
		double b = lerp(on.from, on.to, (part + 1.0) / parts);
		Seen end = seen_in(drawing, piece, b);
		lay_runs(drawing, runs, first, piece, lerp(on.from, on.to, (double)part / parts), b, start, end);
		start = end;
	}
}

/* What a line does at a corner that isn't rounded, before the run at `at`: the colour stays, or there would be
 * a cut in it, and a width that's another past it (a broad pen's) is reached within the corner. */
static void turn_sharply(Arena *arena, Runs *runs, int at, const Run *before) {
	Run first = runs->v[at];
	double wide = before->widths[1], own = first.widths[0];
	runs->v[at].color = first.color = before->color;
	if (fabs(own - wide) <= width_slack(wide)) return;
	double share = fmin(wide / 2 / long_of(&first), 0.5), cut = lerp(first.from, first.to, share);
	double width = lerp(own, first.widths[1], share);
	Run rest = first;
	first.to = rest.from = cut;
	first.widths[0] = wide;
	first.widths[1] = rest.widths[0] = width;
	add_run(arena, runs, rest);
	memmove(&runs->v[at + 2], &runs->v[at + 1], (size_t)(runs->n - at - 2) * sizeof(Run));
	runs->v[at] = first;
	runs->v[at + 1] = rest;
}

/* Whether runs are all of a closed line: it has no ends then, and comes back to its first point. */
static bool is_whole_ring(const Course *course, const Runs *runs) {
	const Run *first = &runs->v[0], *last = &runs->v[runs->n - 1];
	return course->closed && first->piece->from + first->from * first->piece->length <= 0 &&
		last->piece->from + last->to * last->piece->length >= course->length - 1e-6;
}

/* The runs of one stretch, end to end. `index` is the piece the stretch before it began in. A dash is all the
 * colour it starts in. */
static Runs laid_on(const Drawing *drawing, Stretch on, int *index, bool dashed) {
	const Course *course = drawing->look->course;
	Arena *arena = drawing->look->arena;
	const Piece *pieces = course->pieces;
	Runs laid = {0};
	while (*index > 0 && pieces[*index].from > on.from) --*index;
	while (*index < course->count - 1 && pieces[*index].from + pieces[*index].length <= on.from) ++*index;
	for (int i = *index; i < course->count && pieces[i].from < on.to; i++) {
		const Piece *piece = &pieces[i];
		Stretch part = {clamp((on.from - piece->from) / piece->length, 0, 1), clamp((on.to - piece->from) / piece->length, 0, 1)};
		if (part.to - part.from <= 1e-9) continue;
		int first = laid.n;
		add_runs(drawing, &laid, piece, part);
		if (first > 0 && piece->starts_sharp) turn_sharply(arena, &laid, first, &(Run){.color = laid.v[first - 1].color,
			.widths = {0, laid.v[first - 1].widths[1]}});
	}
	if (laid.n > 1 && laid.v[0].piece->starts_sharp && is_whole_ring(course, &laid)) {
		Rgba color = laid.v[0].color;
		int before = laid.n;
		turn_sharply(arena, &laid, 0, &(Run){.color = color, .widths = {0, laid.v[laid.n - 1].widths[1]}});
		if (laid.n > before) laid.v[1].color = color;
	}
	for (int i = 1; dashed && i < laid.n; i++) laid.v[i].color = laid.v[0].color;
	return laid;
}

static Runs *laid_in(const Drawing *drawing, const Stretch *stretches, int count, bool dashed, int *found) {
	Runs *laid = arena_alloc(drawing->look->arena, (size_t)count * sizeof(Runs));
	int index = 0;
	*found = 0;
	for (int i = 0; i < count; i++) {
		Runs runs = laid_on(drawing, stretches[i], &index, dashed);
		if (runs.n) laid[(*found)++] = runs;
	}
	return laid;
}

static double inside(double width) { return width - fmin(1, width * 0.1); }

/* The same stretch of line with its changes of colour moved to where the runs given have none, and a little
 * narrower. Two flat ends side by side leave a hairline of what's under them: with this under the line, that's
 * a colour of the line's own. */
static Runs under_runs(Arena *arena, const Runs *laid, bool is_ring) {
	Runs under = {0};
	Rgba last_color = laid->v[laid->n - 1].color, before = is_ring ? last_color : laid->v[0].color;
	for (int start = 0, end, index = 0; start < laid->n; start = end, index++) {
		Rgba color = laid->v[start].color;
		int cut = start;
		for (end = start + 1; end < laid->n && is_same_color(laid->v[end].color, color); end++)
			if (long_of(&laid->v[end]) > long_of(&laid->v[cut]) + A_HAIR) cut = end;
		/* Every other colour reaches out to the middle of the two beside it, and a ring's last one over the place
		 * where it closes. */
		Rgba after = index % 2 || end == laid->n ? color : laid->v[end].color;
		if (index % 2) before = color;
		for (int i = start; i < end; i++) {
			Run run = laid->v[i];
			run.widths[0] = inside(run.widths[0]);
			run.widths[1] = inside(run.widths[1]);
			run.color = i <= cut ? before : after;
			if (i != cut || index % 2) {
				add_run(arena, &under, run);
				continue;
			}
			Run rest = run;
			double middle = inside(lerp(laid->v[i].widths[0], laid->v[i].widths[1], 0.5));
			run.to = rest.from = (run.from + run.to) / 2;
			run.widths[1] = rest.widths[0] = middle;
			rest.color = after;
			add_run(arena, &under, run);
			add_run(arena, &under, rest);
		}
		before = color;
	}
	return under;
}

/* --- As items --- */

/* What's drawn as one: its items, one for each colour. */
typedef struct {
	Item *items;
	int count;
} Drawn;

/* Some of the runs of a stretch, all of one colour. */
typedef struct {
	const Runs *runs;
	int first, count;
	bool is_ring, wraps; /* and on from the end of a ring over its start: `first` is near its end */
	int next;   /* of its colour, counted from 1 */
} Part;

/* Which parts are of a colour, the first of them and the last, in the order the colours first come. */
typedef struct {
	Rgba color;
	int first, last; /* counted from 1 */
} Shade;

typedef struct {
	Arena *arena;
	Part *parts;
	Shade *shades;
	int part_count, shade_count;
	int *slots; /* of a table from colour to shade, counted from 1 */
	uint32_t mask;
} Sorted;

static Shade *shade_of(Sorted *s, Rgba color) {
	uint32_t key = (uint32_t)color.r << 16 | (uint32_t)color.g << 8 | color.b, slot = key * 2654435761u >> 8 & s->mask;
	while (s->slots[slot] && !is_same_color(s->shades[s->slots[slot] - 1].color, color)) slot = (slot + 1) & s->mask;
	if (!s->slots[slot]) {
		s->shades[s->shade_count++] = (Shade){color, 0, 0};
		s->slots[slot] = s->shade_count;
	}
	return &s->shades[s->slots[slot] - 1];
}

static void add_part(Sorted *s, Part part) {
	Shade *shade = shade_of(s, part.runs->v[part.first].color);
	s->parts[s->part_count++] = part;
	if (shade->last) s->parts[shade->last - 1].next = s->part_count;
	else shade->first = s->part_count;
	shade->last = s->part_count;
}

static Sorted by_color(Arena *arena, const Course *course, const Runs *laid, int count) {
	size_t most = 1, room = 16;
	for (int i = 0; i < count; i++) most += (size_t)laid[i].n;
	while (room < most * 2) room *= 2;
	Sorted s = {.arena = arena, .parts = arena_alloc(arena, most * sizeof(Part)), .shades = arena_alloc(arena, most * sizeof(Shade)),
		.slots = arena_alloc(arena, room * sizeof(int)), .mask = (uint32_t)room - 1};
	for (int i = 0; i < count; i++) {
		const Runs *runs = &laid[i];
		const bool is_ring = is_whole_ring(course, runs);
		int from = 0, to = runs->n;
		/* A ring's last colour goes on into its first if they're alike, as one line. */
		if (is_ring && is_same_color(runs->v[0].color, runs->v[to - 1].color)) {
			while (to > 0 && is_same_color(runs->v[to - 1].color, runs->v[0].color)) to--;
			if (to > 0)
				while (is_same_color(runs->v[from].color, runs->v[0].color)) from++;
			add_part(&s, (Part){runs, to, runs->n - to + from, true, true, 0});
		}
		for (int end; from < to; from = end) {
			for (end = from + 1; end < to && is_same_color(runs->v[end].color, runs->v[from].color);) end++;
			add_part(&s, (Part){runs, from, end - from, is_ring, false, 0});
		}
	}
	return s;
}

/* A part as a line of curves, with how wide it is at each end of them. */
static Strand strand_of(Arena *arena, const Part *part, double widest, double by, bool *is_even) {
	const int all = part->runs->n;
	Curve *curves = arena_alloc(arena, (size_t)part->count * sizeof(Curve));
	double *shares = arena_alloc(arena, ((size_t)part->count + 1) * sizeof(double));
	*is_even = true;
	for (int i = 0; i < part->count; i++) {
		const Run *run = &part->runs->v[(part->first + i) % all];
		const Curve *whole = &run->piece->curve;
		if (run->piece->is_straight) {
			Vec a = lerp_vec(whole->p[0], whole->p[3], run->from), b = lerp_vec(whole->p[0], whole->p[3], run->to);
			curves[i] = (Curve){{a, a, b, b}};
		} else {
			curves[i] = curve_part(whole, run->from, run->to);
		}
		for (int k = 0; k < 4; k++) curves[i].p[k] = (Vec){curves[i].p[k].x + by, curves[i].p[k].y + by};
		/* Each starts as wide as the one before it ends. */
		double width = run == part->runs->v ? run->widths[0] : run[-1].widths[1];
		shares[i] = js_round(width / widest * 1e5) / 1e5;
		*is_even &= shares[i] == 1;
	}
	/* And a ring ends as wide as it starts, wherever this part of it does. */
	int last = (part->first + part->count - 1) % all;
	bool closes = last == all - 1 && part->is_ring;
	shares[part->count] = js_round((closes ? part->runs->v[0].widths[0] : part->runs->v[last].widths[1]) / widest * 1e5) / 1e5;
	*is_even &= shares[part->count] == 1;
	return (Strand){.curves = curves, .shares = shares, .count = part->count, .closed = part->wraps && part->count == all};
}

static Chain chain_of(Maker *m, const Strand *strand) {
	Path path = {0};
	for (int i = 0; i < strand->count; i++) {
		const Vec *p = strand->curves[i].p;
		path_curve(m, &path, p[0], p[1], p[2], p[3]);
	}
	if (!strand->closed) path_add(m, &path, strand->curves[strand->count - 1].p[3]);
	return (Chain){path.p, path.n, strand->closed};
}

/* Runs as lines, or as filled outlines where their width changes, moved by `by` both ways. */
static Drawn drawn_of(Maker *m, const Look *look, const Runs *laid, int count, enum Cap cap, double by) {
	Arena *arena = look->arena;
	double widest = 0;
	bool all_even = true;
	for (int i = 0; i < count; i++)
		for (int k = 0; k < laid[i].n; k++) widest = fmax(widest, fmax(laid[i].v[k].widths[0], laid[i].v[k].widths[1]));
	const double width = js_round(widest * 1e4) / 1e4;
	for (int i = 0; i < count; i++)
		for (int k = 0; k < laid[i].n; k++) all_even &= width - fmin(laid[i].v[k].widths[0], laid[i].v[k].widths[1]) < 0.02;
	const bool miters = look->line->roundness == 0;
	Sorted sorted = by_color(arena, look->course, laid, count);
	Drawn drawn = {arena_alloc(arena, ((size_t)sorted.shade_count * 2 + 1) * sizeof(Item)), 0};
	for (int i = 0; i < sorted.shade_count; i++) {
		const Shade *shade = &sorted.shades[i];
		Item fill = {.type = I_FILL, .color = shade->color, .opacity = 1};
		Item line = {.type = I_LINE, .color = shade->color, .opacity = 1, .width = width, .cap = cap, .miters = miters};
		int parts = 0;
		for (int at = shade->first; at; at = sorted.parts[at - 1].next) parts++;
		Chain *chains = NULL;
		for (int at = shade->first; at; at = sorted.parts[at - 1].next) {
			bool is_even;
			Strand strand = strand_of(arena, &sorted.parts[at - 1], widest, by, &is_even);
			if (all_even || is_even) {
				if (!chains) chains = arena_alloc(m->arena, (size_t)parts * sizeof(Chain));
				chains[line.chain_count++] = chain_of(m, &strand);
				/* Drawn side by side, each of them round where it meets the next, it would bulge out at a flat end. */
				if (cap == CAP_BUTT) add_strand(m, arena, &line, &strand, width / 2, cap, miters);
			} else {
				add_strand(m, arena, &fill, &strand, width / 2, cap, miters);
			}
		}
		line.chains = chains;
		if (fill.shape.n) drawn.items[drawn.count++] = fill;
		if (line.chain_count) drawn.items[drawn.count++] = line;
	}
	return drawn;
}

static void add_drawn(Maker *m, const Drawn *drawn, double opacity) {
	for (int i = 0; i < drawn->count; i++) {
		Item *item = add_item(m, drawn->items[i].type, drawn->items[i].color);
		*item = drawn->items[i];
		item->opacity = opacity;
	}
}

/* What's at an end of the line: the cap asked for, where it's cut flat, or a dot. */
static bool end_of(Maker *m, const Drawing *drawing, double far, bool is_end, enum Cap cap, bool is_cut, Item *item) {
	const OneLine *line = drawing->look->line;
	const Course *course = drawing->look->course;
	double dot = 0;
	for (int i = 0; i < line->dot_count; i++)
		if (line->dots[i].at == DOT_BOTH || line->dots[i].at == (is_end ? DOT_END : DOT_START)) dot = fmax(dot, line->dots[i].size);
	if (!is_cut && dot == 0) return false;
	int at = 0;
	while (at < course->count - 1 && far > course->pieces[at].from + course->pieces[at].length + 1e-6) at++;
	const Piece *piece = &course->pieces[at];
	double t = clamp((far - piece->from) / piece->length, 0, 1), room = room_at(piece, t);
	Vec spot = curve_at(&piece->curve, t), out = way_at(piece, t);
	Seen seen = seen_at(drawing, far / course->length, lerp_vec(piece->places[0], piece->places[1], t), room, out);
	double half = seen.width / 2, large = room * FULLEST * dot;
	*item = (Item){.type = I_FILL, .color = seen.color, .opacity = 1};
	if (is_cut && cap == CAP_SQUARE && large <= seen.width) {
		/* Out from the end of the line, which it starts a hair inside of. */
		Vec on = {out.x * (is_end ? half : -half), out.y * (is_end ? half : -half)}, p[4];
		static const double places[4][2] = {{-0.1, -1}, {1, -1}, {1, 1}, {-0.1, 1}};
		for (int i = 0; i < 4; i++)
			p[i] = (Vec){spot.x + on.x * places[i][0] - on.y * places[i][1], spot.y + on.y * places[i][0] + on.x * places[i][1]};
		polys_add(m->arena, &item->shape, p, 4);
	} else {
		double radius = fmax(is_cut ? half : 0, large / 2);
		add_ellipse(m, item, spot, radius, radius);
	}
	return true;
}

/* A line that goes with it. */
static void add_companion(Maker *m, const Look *look, const LineCompanion *companion, Stretch whole) {
	if (companion->strength == 0) return;
	const Pattern *p = look->p;
	const Course *course = look->course;
	Drawing drawing = {look, companion, own_line(p, mark_colors(p)[0])};
	if (companion->style == BESIDE_INLINE) drawing.color = p->colors[0];
	if (companion->style == BESIDE_SHADOW) drawing.color = color_shade(p->colors[0], -0.28);
	if (companion->style == BESIDE_TRACK) whole = (Stretch){0, course->length};
	int count;
	const Runs *laid = laid_in(&drawing, &whole, 1, false, &count);
	Drawn drawn = drawn_of(m, look, laid, count, CAP_ROUND, companion->style == BESIDE_SHADOW ? course->square * companion->width * 0.5 : 0);
	add_drawn(m, &drawn, companion->strength);
}

/* The line itself, over its glows and what lies under it, and with its ends. */
static void add_itself(Maker *m, const Look *look, Stretch whole) {
	const Pattern *p = look->p;
	const OneLine *line = look->line;
	const Course *course = look->course;
	Arena *arena = look->arena;
	const Drawing drawing = {look, NULL, {0}};
	const double finest = course->square * course->finest, narrowest = finest * course->room_share;
	int stretch_count, count;
	const Stretch *stretches = dashes_in(arena, p, whole, course->length, fmin(plain_width(look, finest), narrowest * FULLEST),
		narrowest, &stretch_count);
	/* Dashes are flat and lines round unless something else is asked for; a dot is always round. */
	const enum Ends ends = p->finish.ends;
	const bool dashed = p->line != L_SOLID;
	enum Cap cap = p->line == L_DOTTED || ends == E_ROUND || (ends == E_AUTO && !dashed) ? CAP_ROUND :
		ends == E_SQUARE ? CAP_SQUARE : CAP_BUTT;
	const Runs *laid = laid_in(&drawing, stretches, stretch_count, dashed, &count);
	if (!count) return;
	/* Where its colour changes on its way it's cut flat, and its ends are put on after: round ends lying over
	 * each other all along it would show as beads. */
	const bool joined = look->is_many_colored && !dashed;
	Drawn drawn = drawn_of(m, look, laid, count, joined ? CAP_BUTT : cap, 0), beneath = {0};
	if (joined) {
		Runs *under = arena_alloc(arena, (size_t)count * sizeof(Runs));
		for (int i = 0; i < count; i++) under[i] = under_runs(arena, &laid[i], is_whole_ring(course, &laid[i]));
		beneath = drawn_of(m, look, under, count, CAP_BUTT, 0);
	}
	Item tips[2];
	int tip_count = 0;
	if (!(course->closed && whole.from <= 0 && whole.to >= course->length))
		for (int i = 0; i < 2; i++)
			tip_count += end_of(m, &drawing, i ? whole.to : whole.from, i, cap, joined && cap != CAP_BUTT, &tips[tip_count]);

	/* Each glow is behind a line just like it, and the last behind what's under the line as well. */
	const LineGlow *glows[MOST_OF_LINE + 1] = {NULL};
	int glow_count = 0;
	for (int i = 0; i < line->glow_count; i++)
		if (line->glows[i].strength > 0 && line->glows[i].reach > 0) glows[glow_count++] = &line->glows[i];
	const int lines = glow_count ? glow_count : 1, shapes = lines + joined + tip_count;
	const double opacity = p->finish.line_opacity;
	const bool together = opacity < 1 && shapes > 1;
	const int first = m->scene.layer_count;
	for (int i = 0; i < lines; i++) {
		if (joined && i == lines - 1) {
			add_layer(m);
			add_drawn(m, &beneath, 1);
		}
		Layer *layer = add_layer(m);
		if (glows[i]) layer->glow_radius = glows[i]->reach, layer->glow_strength = glows[i]->strength;
		/* Nothing of it lies over itself, so without a glow it's as well for each of its colours to fade alone. */
		if (!together && glows[i]) layer->opacity = opacity;
		add_drawn(m, &drawn, together || glows[i] ? 1 : opacity);
	}
	if (tip_count) {
		add_layer(m);
		add_drawn(m, &(Drawn){tips, tip_count}, 1);
	}
	end_layer(m);
	if (together) {
		m->scene.layers[first].together = m->scene.layer_count - first;
		m->scene.layers[first].fade = opacity;
	}
}

void add_one_line(Maker *m) {
	const Pattern *p = m->p;
	const OneLine *line = &p->one_line;
	/* What's worked out on the way takes far more room than what's drawn in the end. */
	Arena *arena = arena_new();
	Course course = course_make(arena, p, m->w, m->h);
	add_backdrop(m);
	if (course.count) {
		Look look = look_of(arena, p, &course);
		Stretch whole = drawn_part(line);
		whole = (Stretch){whole.from * course.length, whole.to * course.length};
		for (int i = 0; i < line->companion_count; i++)
			if (line->companions[i].style != BESIDE_INLINE) add_companion(m, &look, &line->companions[i], whole);
		add_itself(m, &look, whole);
		for (int i = 0; i < line->companion_count; i++)
			if (line->companions[i].style == BESIDE_INLINE) add_companion(m, &look, &line->companions[i], whole);
	}
	arena_free(arena);
}
