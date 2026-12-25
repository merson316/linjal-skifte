#include <string.h>

#include "crop.h"
#include "guilloche_parts.h"

/* Guilloche: hair-thin lines woven as those of an engraver's lathe are. Fine fields behind, ribbons, rosettes and
 * borders over them, each a stack of rings laid on a disk or along a band. Linjal's patternGuilloche.ts, and where
 * its parts lie from patternGuillochePlaces.ts. */

/* The most points it's drawn with: past that its lines are laid further apart. */
#define MOST_POINTS 60000
/* And where a link's still have more, for lines that swing hundreds of times: the last weaves are left out. */
#define MOST_DRAWN 250000
/* A link's lines can swing thousands of times as wide as the picture too: past so many straight pieces, curves are drawn
 * as one each. And past so many dashes, lines are drawn whole. */
#define MOST_PIECES 8000000
#define MOST_DASHES 4000000

/* --- Where parts lie --- */

#define COMPOSED_FOR (16.0 / 9) /* the shape places are given in, wide by tall */
#define HELD_AT_ENDS 0.25       /* how far from either end nothing moves as the picture gets longer, in shorter sides */

/* The picture as parts are laid in it: lying on its longer side. */
typedef struct {
	double along, across; /* its longer and its shorter side */
	bool stands;
	/* How a style takes to a picture shorter than it's composed for: spread evenly from end to end, as much wider as
	 * it's longer, or as much nearer to its middle line as its parts are smaller. */
	bool is_spread, fills_up, is_flattened;
	double fit; /* how large parts are drawn in a picture of its shape, beside what they're set to */
} Frame;

static Frame frame_of(const Maker *m) {
	const int style = m->p->variant;
	Frame f = {.along = fmax(m->w, m->h), .across = fmin(m->w, m->h), .stands = m->h > m->w, .fills_up = style == GUILLOCHE_FRIEZES,
		.is_flattened = style == GUILLOCHE_WAVES, .is_spread = style == GUILLOCHE_LACE || style == GUILLOCHE_WAVES || style == GUILLOCHE_FRIEZES};
	double long_by = f.along / f.across, least = style == GUILLOCHE_BANKNOTE ? 0.82 : style == GUILLOCHE_LACE ? 0.84 : f.is_flattened ? 0.62 : 1;
	f.fit = f.fills_up ? long_by / COMPOSED_FOR : lerp(least, 1, clamp((long_by - 1) / (COMPOSED_FOR - 1), 0, 1));
	return f;
}

static Vec place_in(const Frame *f, double x, double y) {
	double long_by = f->along / f->across, wanted = x * COMPOSED_FOR, end = COMPOSED_FOR - HELD_AT_ENDS;
	if (f->is_spread) x *= long_by;
	else if (wanted <= HELD_AT_ENDS) x = wanted;
	else if (wanted >= end) x = long_by - (COMPOSED_FOR - wanted);
	else x = HELD_AT_ENDS + (wanted - HELD_AT_ENDS) * (long_by - 2 * HELD_AT_ENDS) / (end - HELD_AT_ENDS);
	return (Vec){x * f->across, (f->is_flattened ? 0.5 + (y - 0.5) * f->fit : y) * f->across};
}

static Vec on_page(bool stands, Vec at) { return stands ? (Vec){at.y, at.x} : at; }

/* --- What lines are laid on --- */

double lay_length(const Lay *lay, double v) { return lay->on == ON_DISK ? TAU * v * lay->width : lay->length; }

static Lay lay_rosette(const LacePart *part, const Frame *f) {
	double turn = part->own[ROSETTE_TURN] * TAU / 360, wide = sqrt(part->own[ROSETTE_STRETCH]);
	Vec at = on_page(f->stands, place_in(f, part->own[ROSETTE_X], part->own[ROSETTE_Y]));
	Vec x = on_page(f->stands, (Vec){cos(turn) * wide, sin(turn) * wide}), y = on_page(f->stands, (Vec){-sin(turn) / wide, cos(turn) / wide});
	return (Lay){.on = ON_DISK, .closed = true, .stands = f->stands, .width = part->own[ROSETTE_SIZE] * f->fit * f->across / 2,
		.a = x.x, .b = x.y, .c = y.x, .d = y.y, .e = at.x, .f = at.y};
}

/* All round the picture, from the middle of its top on clockwise; `v` runs from its inside out. */
static Lay lay_border(const LacePart *part, const Frame *f) {
	double width = part->own[BAND_WIDTH] * f->across, inset = part->own[BORDER_INSET] * f->across;
	Lay lay = {.on = ON_BORDER, .closed = true, .stands = f->stands, .width = width, .middle = {f->along / 2, f->across / 2}};
	/* The line it runs along is the middle of the band. */
	lay.half_wide = fmax(lay.middle.x - inset - width / 2, 1);
	lay.half_tall = fmax(lay.middle.y - inset - width / 2, 1);
	double least = fmin(fmin(width * 0.75, lay.half_wide), lay.half_tall);
	lay.radius = lerp(least, fmin(lay.half_wide, lay.half_tall), part->own[BORDER_ROUNDNESS]);
	lay.flat_wide = lay.half_wide - lay.radius;
	lay.flat_tall = lay.half_tall - lay.radius;
	lay.quarter = lay.flat_wide + TAU / 4 * lay.radius + lay.flat_tall;
	lay.length = lay.quarter * 4;
	return lay;
}

static Vec border_at(const Lay *lay, double u, double v) {
	double along = fmod(fmod(u, 1) + 1, 1) * 4;
	int part = (int)along;
	/* How far along the first quarter, from the middle of the top to that of the right. */
	double s = (part % 2 ? 1 - along + part : along - part) * lay->quarter, arc = TAU / 4 * lay->radius;
	double right = part < 2 ? 1 : -1, down = part == 0 || part == 3 ? 1 : -1, off = (v - 0.5) * lay->width;
	if (s <= lay->flat_wide) return (Vec){lay->middle.x + right * s, lay->middle.y - down * (lay->half_tall + off)};
	if (s >= lay->flat_wide + arc)
		return (Vec){lay->middle.x + right * (lay->half_wide + off), lay->middle.y + down * (s - lay->flat_wide - arc - lay->flat_tall)};
	double round = (s - lay->flat_wide) / lay->radius;
	return (Vec){lay->middle.x + right * (lay->flat_wide + sin(round) * (lay->radius + off)),
		lay->middle.y - down * (lay->flat_tall + cos(round) * (lay->radius + off))};
}

/* The corners of the cubic B-spline that runs exactly through some places, in place of them. Each place is a sixth of
 * the corner before it, four of its own and one of the next, the ends their own: solved in one go down the row and one
 * back up. */
static void corners_through(Vec *places, int count) {
	double shares[13] = {0};
	for (int i = 1; i < count - 1; i++) {
		double own = 4 - shares[i - 1];
		shares[i] = 1 / own;
		places[i] = (Vec){(places[i].x * 6 - places[i - 1].x) / own, (places[i].y * 6 - places[i - 1].y) / own};
	}
	for (int i = count - 2; i > 0; i--)
		places[i] = (Vec){places[i].x - shares[i] * places[i + 1].x, places[i].y - shares[i] * places[i + 1].y};
}

#define STILL 1e-6 /* slower than this a line stands still: what's left of its speed is rounding */
#define STEPS_EACH 48 /* places along each piece of a ribbon that its length is measured at */

/* Where a ribbon's line is, and which way it runs there: it bends evenly all along, with no sudden turn for the band to
 * fold at. */
static Vec spline_at(const Lay *lay, double t, Vec *way) {
	double along = t * lay->pieces;
	int i = (int)fmin(fmax(floor(along), 0), lay->pieces - 1);
	double s = along - i, r = 1 - s;
	const double w[4] = {r * r * r / 6, (3 * s * s * s - 6 * s * s + 4) / 6, (-3 * s * s * s + 3 * s * s + 3 * s + 1) / 6, s * s * s / 6};
	const double d[4] = {-r * r / 2, (3 * s * s - 4 * s) / 2, (-3 * s * s + 2 * s + 1) / 2, s * s / 2};
	Vec at = {0, 0};
	*way = at;
	for (int k = 0; k < 4; k++) {
		Vec p = lay->corners[i + k];
		at = (Vec){at.x + p.x * w[k], at.y + p.y * w[k]};
		*way = (Vec){way->x + p.x * d[k], way->y + p.y * d[k]};
	}
	return at;
}

static double speed_at(const Lay *lay, double t) {
	Vec way;
	spline_at(lay, t, &way);
	double speed = hypot(way.x, way.y) * lay->pieces;
	return speed < STILL ? 0 : speed;
}

/* Along a smooth line through a ribbon's places. */
static Lay lay_ribbon(Arena *arena, const Laces *laces, const LacePart *part, const Frame *f) {
	const int count = part->points.count, steps = STEPS_EACH * (count - 1);
	const double *places = &laces->numbers[part->points.first];
	Vec *all = arena_alloc(arena, ((size_t)count + 2) * sizeof(Vec)), *spots = all + 1;
	for (int i = 0; i < count; i++) spots[i] = place_in(f, places[i * 2], places[i * 2 + 1]);
	corners_through(spots, count);
	all[0] = (Vec){2 * spots[0].x - spots[1].x, 2 * spots[0].y - spots[1].y};
	spots[count] = (Vec){2 * spots[count - 1].x - spots[count - 2].x, 2 * spots[count - 1].y - spots[count - 2].y};
	double *lengths = arena_alloc(arena, 2 * ((size_t)steps + 1) * sizeof(double)), *speeds = lengths + steps + 1;
	Lay lay = {.on = ON_RIBBON, .stands = f->stands, .width = part->own[BAND_WIDTH] * f->fit * f->across, .corners = all, .pieces = count - 1,
		.lengths = lengths, .speeds = speeds};
	for (int i = 0; i <= steps; i++) {
		speeds[i] = speed_at(&lay, (double)i / steps);
		if (speeds[i] == 0) speeds[i] = 1;
		if (i > 0) lengths[i] = lengths[i - 1] + (speeds[i - 1] + 4 * speed_at(&lay, (i - 0.5) / steps) + speeds[i]) / 6 / steps;
	}
	lay.length = lengths[steps];
	return lay;
}

static Vec ribbon_at(const Lay *lay, double u, double v) {
	const int steps = STEPS_EACH * lay->pieces;
	const double wanted = u * lay->length;
	double t;
	if (wanted <= 0) t = wanted / lay->speeds[0];
	else if (wanted >= lay->length) t = 1 + (wanted - lay->length) / lay->speeds[steps];
	else {
		int low = 0, high = steps;
		while (high - low > 1) {
			int half = (low + high) / 2;
			*(lay->lengths[half] <= wanted ? &low : &high) = half;
		}
		/* A curve between the two, as fast at each as it goes there, so nothing drawn along it has a kink. */
		double room = lay->lengths[high] - lay->lengths[low], s = (wanted - lay->lengths[low]) / room, r = 1 - s;
		t = (low + s * s * (3 - 2 * s)) / steps + (r * r * s * (room / lay->speeds[low]) - r * s * s * (room / lay->speeds[high]));
	}
	/* Where it hardly moves, a little way past an end or between two places is no end of its own speed: never further than
	 * its length again, which is more than any line of a usual one goes. */
	Vec way, at = spline_at(lay, clamp(t, -1, 2), &way);
	double speed = sqrt(way.x * way.x + way.y * way.y), off = speed < STILL ? 0 : (v - 0.5) * lay->width / speed;
	return (Vec){at.x + way.y * off, at.y - way.x * off};
}

/* How far along a picture is, and how far across, for lines that run at an angle. */
static Vec across_at(double angle, const Frame *f) {
	double turn = angle * TAU / 360, c = fabs(cos(turn)), s = fabs(sin(turn));
	return (Vec){c * f->along + s * f->across, s * f->along + c * f->across};
}

/* Straight across the whole picture at an angle, so long, and past its edges. */
static Lay lay_field(const LacePart *part, const Frame *f, double length, double past) {
	double turn = part->own[FIELD_ANGLE] * TAU / 360;
	return (Lay){.on = ON_FIELD, .stands = f->stands, .length = length, .width = across_at(part->own[FIELD_ANGLE], f).y + past * 2,
		.middle = {f->along / 2, f->across / 2}, .cos = cos(turn), .sin = sin(turn)};
}

Vec lay_at(const Lay *lay, double u, double v) {
	if (lay->on == ON_DISK) return (Vec){sin(TAU * u) * v * lay->width, -cos(TAU * u) * v * lay->width};
	if (lay->on == ON_BORDER) return on_page(lay->stands, border_at(lay, u, v));
	if (lay->on == ON_RIBBON) return on_page(lay->stands, ribbon_at(lay, u, v));
	double x = (u - 0.5) * lay->length, y = (v - 0.5) * lay->width;
	return on_page(lay->stands, (Vec){lay->middle.x + x * lay->cos - y * lay->sin, lay->middle.y + x * lay->sin + y * lay->cos});
}

/* --- Inks --- */

/* The pattern's colours as its parts take them, however far they've turned. */
typedef struct {
	const Pattern *p;
	const Laces *laces; /* that the inks are in */
	bool is_dark;
	double gone;
} Inks;

/* Some inks, or all of the colours: as a loop, each a whole number from the next. */
typedef struct {
	Rgba own[MOST_COLORS];
	int count, stops; /* `stops` is how many there are at rest */
	double start;
} Loop;

static Loop loop_of(const Inks *inks, const Laces *laces, Span16 span) {
	const Rgba *marks = mark_colors(inks->p);
	const int all = mark_count(inks->p);
	Loop loop = {.count = span.count ? span.count : all};
	loop.stops = loop.count;
	/* One ink alone goes round among all of them, from its own place there. */
	const bool goes_round = span.count == 1 && inks->gone > 0;
	if (goes_round) loop.count = all;
	for (int i = 0; i < loop.count; i++)
		loop.own[i] = span.count && !goes_round ? mark_ramp(inks->p, laces->numbers[span.first + i]) : marks[i];
	loop.start = inks->gone * loop.count + (goes_round ? laces->numbers[span.first] * (all - 1) : 0);
	return loop;
}

/* What comes round so far along it, printed as strongly as a part is. */
static Rgba printed(const Inks *inks, const Loop *loop, double at, double strength) {
	double place = mod(at, loop->count);
	int i = (int)fmin(floor(place), loop->count - 1);
	Rgba color = color_mix(loop->own[i], loop->own[(i + 1) % loop->count], place - i);
	/* On a dark ground a colour has to be this much stronger to look as faint as it does on paper. */
	return color_mix(inks->p->colors[0], color, inks->is_dark ? pow(strength, 0.62) : strength);
}

/* All of them, along a gradient: a window as wide as they are at rest slides along the loop, with a stop wherever a
 * colour is whole. */
static int printed_stops(const Inks *inks, const Loop *loop, double strength, Stop *stops) {
	const double start = loop->start, wide = loop->stops - 1;
	int count = 0;
	stops[count++] = (Stop){0, printed(inks, loop, start, strength)};
	if (loop->stops == 1) return count;
	double first = ceil(start + 1e-6);
	for (int i = 0; i < loop->stops; i++)
		if (first + i < start + wide - 1e-6) stops[count++] = (Stop){(first + i - start) / wide, printed(inks, loop, first + i, strength)};
	stops[count++] = (Stop){1, printed(inks, loop, start + wide, strength)};
	return count;
}

/* --- What's drawn --- */

/* A part and where it's laid. */
typedef struct {
	const LacePart *part;
	const Laces *laces; /* that its rings are in */
	Span16 rings;
	Lay lay;
	Vec from;       /* where its colours run out from, and how far */
	double reach;
	double line_width;
	Woven *woven;   /* a ring after another */
	int woven_count;
} Laid;

/* What a paint is laid across. */
typedef struct {
	double left, top, right, bottom;
} Reach;
static const Reach NOWHERE = {INFINITY, INFINITY, -INFINITY, -INFINITY};

static void reach_to(Reach *reach, double x, double y) {
	*reach = (Reach){fmin(reach->left, x), fmin(reach->top, y), fmax(reach->right, x), fmax(reach->bottom, y)};
}

/* Lines that share their inks and their width are drawn as one. */
typedef struct Printed Printed;
struct Printed {
	Stop stops[MOST_COLORS + 2];
	int stop_count;
	double width;
	Item even, swelling; /* lines as wide all along, and the outlines of others */
	int room;
	double length; /* of the even ones, about */
	Reach points, whole; /* its points, and with two thirds of its handles */
	Printed *next;
};

typedef struct {
	Maker *m;
	Arena *arena; /* for what's worked out on the way to one part */
	Printed *first;
	double *pieces; /* that the whole picture's curves have been cut into */
	double *dashes;
} Printing;

/* In thousandths, a hair more than it is: a place on a round page falls on the very middle between two of them. */
static double kept(double x) { return js_round(x * 1000 + 1e-6) / 1000 + 0.0; }
static Vec kept_at(Vec at) { return (Vec){kept(at.x), kept(at.y)}; }

/* From one of a line's points to the next, as it's kept. */
static Curve curve_from(const Printing *to, const LaceLine *line, int i) {
	const LacePoint *a = &line->points[i], *b = &line->points[(i + 1) % line->count];
	Vec from = kept_at(a->at), end = kept_at(b->at);
	const Curve straight = {{from, from, end, end}};
	if (line->straight) return straight;
	Vec out = kept_at(a->out), into = kept_at(b->into);
	const Curve curve = {{from, {from.x + out.x, from.y + out.y}, {end.x + into.x, end.y + into.y}, end}};
	/* As many as path_curve cuts it into, which are more the nearer it's seen; and a crop has a copy of them all. */
	const Vec *p = curve.p;
	*to->pieces += (1 + sqrt(15 * fmax(hypot(p[0].x - 2 * p[1].x + p[2].x, p[0].y - 2 * p[1].y + p[2].y),
		hypot(p[1].x - 2 * p[2].x + p[3].x, p[1].y - 2 * p[2].y + p[3].y)) * to->m->zoom)) * (crop_is_whole(&to->m->p->crop) ? 1 : 2);
	return *to->pieces > MOST_PIECES ? straight : curve;
}

static bool is_straight(const Vec *p) { return p[0].x == p[1].x && p[0].y == p[1].y && p[2].x == p[3].x && p[2].y == p[3].y; }

static void path_curves(Maker *m, Path *path, const Curve *curves, int count) {
	for (int i = 0; i < count; i++) {
		const Vec *p = curves[i].p;
		if (is_straight(p)) path_add(m, path, p[0]);
		else path_curve(m, path, p[0], p[1], p[2], p[3]);
	}
}

/* Whether the box round a stretch of a line, handles and all, reaches the picture. */
static bool is_seen(const Maker *m, const LacePoint *a, const LacePoint *b, double past) {
	const double x[] = {a->at.x, a->at.x + a->out.x, b->at.x, b->at.x + b->into.x}, y[] = {a->at.y, a->at.y + a->out.y, b->at.y, b->at.y + b->into.y};
	double left = x[0], right = x[0], top = y[0], bottom = y[0];
	for (int i = 1; i < 4; i++) left = fmin(left, x[i]), right = fmax(right, x[i]), top = fmin(top, y[i]), bottom = fmax(bottom, y[i]);
	return right >= -past && left <= m->w + past && bottom >= -past && top <= m->h + past;
}

/* A stretch of a line, `count` curves long, round to its start again if that's all of a closed one. */
static void add_stretch(Printing *to, Printed *ink, const LaceLine *line, int from, int count) {
	const bool closed = line->closed && count == line->count;
	Curve *curves = arena_alloc(to->arena, (size_t)count * sizeof *curves);
	double *shares = arena_alloc(to->arena, ((size_t)count + 1) * sizeof *shares);
	bool is_even = true;
	for (int i = 0; i <= count; i++) {
		shares[i] = line->has_shares ? kept(line->points[(from + i) % line->count].share) : 1;
		is_even &= shares[i] == 1;
		if (i == count) break;
		curves[i] = curve_from(to, line, (from + i) % line->count);
		const Vec *p = curves[i].p;
		for (int k = 0; k < 4; k += 3) reach_to(&ink->points, p[k].x, p[k].y), reach_to(&ink->whole, p[k].x, p[k].y);
		if (line->straight) continue;
		reach_to(&ink->whole, p[0].x + (p[1].x - p[0].x) / 1.5, p[0].y + (p[1].y - p[0].y) / 1.5);
		reach_to(&ink->whole, p[3].x + (p[2].x - p[3].x) / 1.5, p[3].y + (p[2].y - p[3].y) / 1.5);
	}
	if (!is_even) {
		const Item *as = &ink->even;
		add_strand(to->m, to->arena, &ink->swelling, &(Strand){curves, shares, count, closed, as->dash, as->gap, as->dash_from}, ink->width / 2, as->cap, false);
		return;
	}
	for (int i = 0; i < count; i++) {
		const Vec *p = curves[i].p;
		ink->length += distance(p[0], p[1]) + distance(p[1], p[2]) + distance(p[2], p[3]);
	}
	Path path = {0};
	path_curves(to->m, &path, curves, count);
	if (!closed) path_add(to->m, &path, curves[count - 1].p[3]);
	if (ink->even.chain_count == ink->room) {
		Chain *grown = arena_alloc(to->m->arena, (size_t)(ink->room = ink->room ? ink->room * 2 : 32) * sizeof *grown);
		for (int i = 0; i < ink->even.chain_count; i++) grown[i] = ink->even.chains[i];
		ink->even.chains = grown;
	}
	((Chain *)ink->even.chains)[ink->even.chain_count++] = (Chain){path.p, path.n, closed};
}

/* The stretches of a line that can be seen. */
static void add_seen(Printing *to, Printed *ink, const LaceLine *line) {
	const int curves = line->closed ? line->count : line->count - 1;
	/* Dashes are measured from where a line starts, so a dashed one stays whole. */
	const bool is_whole = to->m->p->line != L_SOLID;
	bool *seen = arena_alloc(to->arena, (size_t)curves * sizeof *seen);
	int start = 0;
	for (int i = 0; i < curves; i++) seen[i] = is_whole || is_seen(to->m, &line->points[i], &line->points[(i + 1) % line->count], ink->width / 2);
	/* One that comes round goes on past where it started: from the first that isn't seen. */
	while (line->closed && start < curves && seen[start]) start++;
	if (start == curves) {
		add_stretch(to, ink, line, 0, curves);
		return;
	}
	for (int i = 0; i < curves; i++) {
		int from = i;
		while (i < curves && seen[(start + i) % curves]) i++;
		if (i > from) add_stretch(to, ink, line, (start + from) % curves, i - from);
	}
}

static Printed *ink_of(Printing *to, const Stop *stops, int count, double width) {
	Printed **at = &to->first;
	for (; *at; at = &(*at)->next) {
		bool same = (*at)->stop_count == count && (*at)->width == width;
		for (int i = 0; same && i < count; i++)
			same = (*at)->stops[i].offset == stops[i].offset && memcmp(&(*at)->stops[i].color, &stops[i].color, sizeof(Rgba)) == 0;
		if (same) return *at;
	}
	Printed *made = arena_alloc(to->arena, sizeof *made);
	*made = (Printed){.stop_count = count, .width = width, .points = NOWHERE, .whole = NOWHERE, .even = {.type = I_LINE, .opacity = 1},
		.swelling = {.type = I_FILL, .opacity = 1}};
	memcpy(made->stops, stops, (size_t)count * sizeof *stops);
	set_stroke(&made->even, to->m->p, width);
	*at = made;
	return made;
}

static Rgba faded(Rgba color, double opacity) {
	if (opacity < 0.999) color.a = (uint8_t)js_round(opacity * 255);
	return color;
}

/* The paint of lines that take several inks: out from a place, or along the picture's longer side. It's laid across
 * the points, and then drawn across all there is, as Linjal does. */
static const Paint *paint_of(const Maker *m, const Printed *ink, const Laid *laid) {
	const Reach *points = &ink->points, *whole = &ink->whole;
	double wide = points->right - points->left, tall = points->bottom - points->top;
	if (wide == 0) wide = 1;
	if (tall == 0) tall = 1;
	const double by_x = (whole->right - whole->left) / wide, by_y = (whole->bottom - whole->top) / tall;
	const bool is_tall = m->h > m->w, radial = laid->part->coloring == INKS_OUTWARD;
	Vec ends[2] = {is_tall ? (Vec){m->w * 0.38, 0} : (Vec){0, m->h * 0.38}, is_tall ? (Vec){m->w * 0.62, m->h} : (Vec){m->w, m->h * 0.62}};
	if (radial) ends[0] = laid->from;
	for (int i = 0; i < 2; i++)
		ends[i] = (Vec){whole->left + by_x * (ends[i].x - points->left), whole->top + by_y * (ends[i].y - points->top)};
	Paint *paint = arena_alloc(m->arena, sizeof *paint);
	Stop *stops = arena_alloc(m->arena, (size_t)ink->stop_count * sizeof *stops);
	for (int i = 0; i < ink->stop_count; i++) stops[i] = (Stop){ink->stops[i].offset, faded(ink->stops[i].color, m->p->finish.line_opacity)};
	*paint = (Paint){radial, ends[0], ends[1], 0, stops, ink->stop_count};
	if (radial) paint->radius = fmax(fmax(whole->right - whole->left, whole->bottom - whole->top) * clamp(laid->reach / fmax(wide, tall), 0.01, 4), 0.01);
	return paint;
}

/* An outline the ground fills. Whichever way it runs, the ground inside it goes one way round and a hole the other. */
static void add_loop(Maker *m, Item *item, Path *path, bool is_hole) {
	if ((poly_signed_area((Poly){path->p, path->n}) < 0) != is_hole)
		for (int i = 0, k = path->n - 1; i < k; i++, k--) {
			Vec at = path->p[i];
			path->p[i] = path->p[k];
			path->p[k] = at;
		}
	add_outline(m, item, path);
}

static void path_line(const Printing *to, Path *path, const LaceLine *line) {
	Maker own = {.arena = to->arena, .zoom = to->m->zoom};
	const int count = line->closed ? line->count : line->count - 1;
	for (int i = 0; i < count; i++) {
		Curve curve = curve_from(to, line, i);
		path_curves(&own, path, &curve, 1);
	}
	if (!line->closed) path_add(&own, path, kept_at(line->points[count].at));
}

/* The ground under a part, a little larger than its lines. */
static void add_ground(Printing *to, const Laid *laid) {
	Maker own = {.arena = to->arena, .zoom = to->m->zoom};
	const Pattern *p = to->m->p;
	const LineRing *rings = &laid->laces->rings[laid->rings.first];
	const int which[2] = {1, 0}; /* the outer edge of the outermost, and the inner one of the innermost */
	int ends[2] = {0, 0};
	for (int i = 1; i < laid->rings.count; i++) {
		if (rings[i].at[1] > rings[ends[0]].at[1]) ends[0] = i;
		if (rings[i].at[0] < rings[ends[1]].at[0]) ends[1] = i;
	}
	Path paths[2] = {{0}, {0}};
	const double grown = p->size / laid->lay.width;
	for (int k = 0; k < (laid->lay.on == ON_DISK ? 1 : 2); k++) {
		const LineRing *ring = &rings[ends[k]];
		/* Gone as far along as the ring's lines. */
		double gone = 0;
		for (int i = laid->woven_count - 1; i >= 0; i--)
			if (laid->woven[i].ring == ring) gone = laid->woven[i].gone;
		LaceLine line = edge_line(to->arena, laid->laces, ring, which[k], &laid->lay, gone, p->guilloche.relief, k ? -grown : grown);
		path_line(to, &paths[k], &line);
	}
	Item *item = add_item(to->m, I_FILL, p->colors[0]);
	if (laid->lay.on == ON_RIBBON) {
		/* Its two sides are one outline: down one and back up the other. */
		while (paths[1].n) path_add(&own, &paths[0], paths[1].p[--paths[1].n]);
	}
	add_loop(to->m, item, &paths[0], false);
	if (paths[1].n) add_loop(to->m, item, &paths[1], true);
}

/* What covers what's under a part, and then its lines. */
static void add_laid(Printing *whole, const Laid *laid, const Inks *inks) {
	Maker *m = whole->m;
	Printing to = {m, arena_new(), NULL, whole->pieces, whole->dashes};
	const LacePart *part = laid->part;
	const Pattern *p = m->p;
	if (part->is_backed && laid->lay.on != ON_FIELD && laid->rings.count) add_ground(&to, laid);
	const LineRing *before = NULL;
	for (int i = 0, ring = -1, nth = 0; i < laid->woven_count; i++, nth++) {
		const Woven *w = &laid->woven[i];
		if (w->ring != before) nth = 0;
		before = w->ring;
		ring = (int)(w->ring - &laid->laces->rings[laid->rings.first]);
		/* Its own inks, or the ring's, or the part's. */
		const Laces *from = laid->laces;
		Span16 span = w->weave->inks.count ? w->weave->inks : w->ring->inks;
		if (!span.count) span = part->inks, from = &p->guilloche.laces;
		Loop loop = loop_of(inks, from, span);
		Stop stops[MOST_COLORS + 2];
		Printed *ink = NULL;
		int count = 1;
		if (part->coloring >= INKS_OUTWARD) count = printed_stops(inks, &loop, part->strength, stops);
		for (int k = 0; k < w->count; k++) {
			LaceLine line;
			if (!woven_line(to.arena, w, k, &line)) continue;
			if (!ink || part->coloring == INKS_STRANDS) {
				if (part->coloring < INKS_OUTWARD)
					stops[0] = (Stop){0, printed(inks, &loop, loop.start + (part->coloring == INKS_STRANDS ? k : ring) + nth, part->strength)};
				ink = ink_of(&to, stops, count, laid->line_width * w->weave->line_scale);
			}
			add_seen(&to, ink, &line);
		}
	}
	for (Printed *ink = to.first; ink; ink = ink->next) {
		if (ink->even.dash > 0 && (*to.dashes += ink->length / (ink->even.dash + ink->even.gap)) > MOST_DASHES) ink->even.dash = ink->even.gap = 0;
		const Paint *paint = ink->stop_count > 1 && !p->finish.has_line_color && (ink->swelling.shape.n || ink->even.chain_count) ? paint_of(m, ink, laid) : NULL;
		const Item *const drawn[] = {&ink->swelling, &ink->even};
		for (int i = 0; i < 2; i++) {
			if (!drawn[i]->shape.n && !drawn[i]->chain_count) continue;
			Item *item = add_item(m, drawn[i]->type, (Rgba){0});
			const double opacity = p->finish.line_opacity;
			*item = *drawn[i];
			item->paint = paint;
			item->color = faded(own_line(p, ink->stops[0].color), opacity);
			/* How far lines are seen through is in their colours: what's left is for dashes too fine to see. */
			if (i) item->opacity = opacity > 0 ? item->opacity / opacity : 1;
		}
	}
	arena_free(to.arena);
}

/* The ground over what's outside a border, up to the picture's edge and a little past it. */
static void add_outside(Printing *to, const LacePart *border, const Frame *f) {
	static const LineRing WHOLE = {.at = {0.5, 1}, .pace = 1};
	Maker *m = to->m, own = {.arena = to->arena};
	Lay lay = lay_border(border, f);
	/* Half as far out as the border's own ground, so the two overlap and no hairline shows between them. */
	LaceLine side = edge_line(to->arena, &m->p->guilloche.laces, &WHOLE, 1, &lay, 0, 1, m->p->size / 2 / lay.width);
	Path box = {0}, hole = {0};
	for (int i = 0; i < 4; i++) path_add(&own, &box, (Vec){i == 1 || i == 2 ? m->w + 2 : -2, i > 1 ? m->h + 2 : -2});
	path_line(to, &hole, &side);
	Item *item = add_item(m, I_FILL, m->p->colors[0]);
	add_loop(m, item, &box, false);
	add_loop(m, item, &hole, true);
}

/* A light across the picture. On a dark ground it's white that brightens what's bright and leaves the dark nearly as it
 * is, so the lines gleam as cut metal does; on paper it's the paper's own colour, which the ink pales into. As it leaves
 * at one edge the next comes in at the other. */
static void add_shine(Maker *m, const LaceShine *shine, double flow, bool is_dark) {
	enum { STEPS = 10, MOST = 3 * (STEPS + 1) + 2 };
	const double most = shine->strength * (is_dark ? 1 : 0.8), turn = shine->angle * TAU / 360, c = cos(turn), s = sin(turn);
	const double reach = fabs(c) * m->w + fabs(s) * m->h, round = fmax(1, shine->width), middle = mod(shine->place + flow * round, round);
	Item *item = add_item(m, I_FILL, is_dark ? (Rgba){255, 255, 255, 255} : m->p->colors[0]);
	add_outline(m, item, &(Path){(Vec[]){{0, 0}, {m->w, 0}, {m->w, m->h}, {0, m->h}}, 4, 4});
	item->overlays = is_dark;
	Paint *paint = arena_alloc(m->arena, sizeof *paint);
	Stop *stops = arena_alloc(m->arena, MOST * sizeof *stops);
	/* A place on each of three rounds of it, in their order: they don't reach into each other. */
	double offsets[MOST];
	int count = 0;
	offsets[count++] = 0;
	for (int lap = -1; lap <= 1; lap++)
		for (int k = 0; k <= STEPS; k++) {
			double at = middle + lap * round + ((double)k / STEPS - 0.5) * shine->width;
			if (at > 0 && at < 1) offsets[count++] = at;
		}
	offsets[count++] = 1;
	for (int i = 0; i < count; i++) {
		for (int k = i; k > 0 && offsets[k] < offsets[k - 1]; k--) {
			double at = offsets[k];
			offsets[k] = offsets[k - 1];
			offsets[k - 1] = at;
		}
	}
	for (int i = 0; i < count; i++) {
		double away = fabs(mod(offsets[i] - middle + round / 2, round) - round / 2) / (shine->width / 2);
		stops[i] = (Stop){offsets[i], faded(item->color, away < 1 ? most * (0.5 + 0.5 * cos(away * M_PI)) : 0)};
	}
	Vec ends[2];
	for (int i = 0; i < 2; i++) {
		double side = i ? 1 : -1;
		ends[i] = (Vec){js_round((0.5 + side * c * reach / m->w / 2) * 1e6) / 1e6 * m->w, js_round((0.5 + side * s * reach / m->h / 2) * 1e6) / 1e6 * m->h};
	}
	*paint = (Paint){false, ends[0], ends[1], 0, stops, count};
	item->paint = paint;
}

/* How many waves of a part's own length go once along it, none shorter than `finest`: a closed one's four quarters alike. */
static int waves_along(const Lay *lay, double wave_length, double finest) {
	double wanted = lay->length / fmax(wave_length, finest);
	return (int)(lay->closed ? fmax(js_round(wanted / 4), 1) * 4 : fmax(js_round(wanted), 1));
}

/* Every weave of a part, its lines `coarser` times as far apart as asked for: how many points they take. */
static double weave_part(Arena *arena, const Pattern *p, Laid *laid, double flow, double coarser) {
	const LacePart *part = laid->part;
	double points = 0;
	int count = 0;
	for (int i = 0; i < laid->rings.count; i++) count += laid->laces->rings[laid->rings.first + i].weaves.count;
	laid->woven = arena_alloc(arena, ((size_t)count + 1) * sizeof(Woven));
	laid->woven_count = 0;
	for (int i = 0; i < laid->rings.count; i++) {
		const LineRing *ring = &laid->laces->rings[laid->rings.first + i];
		int inks = ring->inks.count ? ring->inks.count : part->inks.count ? part->inks.count : mark_count(p);
		const Weaving by = {p->size * coarser / part->density, laid->line_width, flow, part->coloring == INKS_STRANDS ? inks : 1, part->loop,
			p->guilloche.swell, p->guilloche.relief};
		for (int k = 0; k < ring->weaves.count; k++) {
			Woven *w = &laid->woven[laid->woven_count++];
			*w = woven_make(laid->laces, ring, &laid->laces->weaves[ring->weaves.first + k], &laid->lay, &by);
			points += w->points;
		}
	}
	return points;
}

void add_guilloche(Maker *m) {
	const Pattern *p = m->p;
	const Guilloche *g = &p->guilloche;
	const Frame frame = frame_of(m);
	/* Once round is where it started, line for line. */
	const double flow = mod(p->finish.flow_shift, 1), light = color_lightness(p->colors[0]);
	add_backdrop(m);
	if (!(m->w > 1 && m->h > 1)) return;
	Arena *arena = arena_new();
	Laid laid[MOST_PARTS];
	int count = 0, under_borders = 0;
	/* Rosettes behind the rest, then the rest in its order, and the other rosettes over it. */
	const int firsts[PART_SORTS] = {0, g->counts[FIELDS], g->counts[FIELDS] + g->counts[RIBBONS],
		g->counts[FIELDS] + g->counts[RIBBONS] + g->counts[ROSETTES]};
	static const uint8_t ORDER[] = {ROSETTES, FIELDS, RIBBONS, BORDERS, ROSETTES};
	for (int turn = 0; turn < 5; turn++) {
		const int sort = ORDER[turn];
		if (sort == BORDERS) under_borders = count;
		for (int i = 0; i < g->counts[sort]; i++) {
			const LacePart *part = &g->parts[firsts[sort] + i];
			if (sort == ROSETTES && part->is_behind != (turn == 0)) continue;
			Laid *one = &laid[count++];
			*one = (Laid){.part = part, .from = {m->w / 2, m->h / 2}, .reach = hypot(frame.along, frame.across) / 2};
			/* A dial is cut in metal: printed on paper its lines need this much more ink to be seen as well. */
			one->line_width = p->line_width * part->line_scale * (sort == ROSETTES && part->design == ROSETTE_WHEEL && light >= 0.5 ? 1.35 : 1);
			if (sort == ROSETTES) {
				one->lay = lay_rosette(part, &frame);
				one->from = (Vec){one->lay.e, one->lay.f};
				one->reach = one->lay.width;
				one->rings = rosette_rings(arena, p, part, &one->laces);
			} else if (sort == FIELDS) {
				/* A whole number of waves, each as long as asked for: past the picture's edges where they don't fit. */
				double wave = fmax(part->own[WAVE_LENGTH] * frame.across, p->size * 2);
				int waves = (int)ceil(across_at(part->own[FIELD_ANGLE], &frame).x / wave);
				one->lay = lay_field(part, &frame, waves * wave, p->size * 8);
				one->rings = field_rings(arena, p, part, waves, one->lay.width / p->size, &one->laces);
			} else {
				one->lay = sort == RIBBONS ? lay_ribbon(arena, &g->laces, part, &frame) : lay_border(part, &frame);
				one->rings = band_rings(arena, p, part, waves_along(&one->lay, part->own[WAVE_LENGTH] * one->lay.width, p->size * 2), &one->laces);
			}
		}
	}
	double points = 0, drawn = 0, pieces = 0, dashes = 0;
	Printing to = {m, arena, NULL, &pieces, &dashes};
	for (int i = 0; i < count; i++) points += weave_part(arena, p, &laid[i], flow, 1);
	for (int i = 0; i < count && points > MOST_POINTS; i++) weave_part(arena, p, &laid[i], flow, points / MOST_POINTS);
	const Inks inks = {p, &g->laces, light < 0.5, mod(p->finish.color_offset, 1)};
	for (int i = 0; i < count; i++) {
		if (i == under_borders)
			for (int k = 0; k < g->counts[BORDERS]; k++)
				if (g->parts[firsts[BORDERS] + k].is_behind) add_outside(&to, &g->parts[firsts[BORDERS] + k], &frame);
		for (int k = 0; k < laid[i].woven_count; k++)
			if ((drawn += laid[i].woven[k].points) > MOST_DRAWN) laid[i].woven[k].count = 0;
		add_laid(&to, &laid[i], &inks);
	}
	arena_free(arena);
	for (int i = 0; i < g->shine_count; i++)
		if (g->shines[i].strength > 0) add_shine(m, &g->shines[i], flow, light < 0.5);
}
