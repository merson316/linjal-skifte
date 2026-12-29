#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "cards.h"
#include "oneline_parts.h"

static double rounded(double x) { return js_round(x * 1000) / 1000 + 0.0; }

/* What's like it already, or a new one at the end. */
static Gathered *gathered(Pen *pen, Gatherings *in, const Gathered *like) {
	for (int i = in->n - 1; i >= 0 && in->v[i].areas == like->areas; i--) {
		Gathered *one = &in->v[i];
		if (one->what == like->what && one->how == like->how && one->size == like->size && one->dash == like->dash && one->gap == like->gap && one->letter == like->letter && one->turn == like->turn &&
			memcmp(&one->color, &like->color, sizeof(Rgba)) == 0) return one;
	}
	if (in->n == in->room) {
		Gathered *grown = arena_alloc(pen->m->arena, (size_t)(in->room = in->room ? in->room * 2 : 64) * sizeof *grown);
		if (in->n) memcpy(grown, in->v, (size_t)in->n * sizeof *grown);
		in->v = grown;
	}
	in->v[in->n] = *like;
	return &in->v[in->n++];
}

static Vec bent(const Bend *bend, Vec at) {
	const Bends *own = &bend->by;
	Vec p = at;
	for (int i = 0; own->wobble > 0 && i < 5; i++) {
		const double by = sin((at.x * bend->shakes[i].cos + at.y * bend->shakes[i].sin) * bend->shakes[i].often + bend->shakes[i].from);
		p.x += bend->shakes[i].across * by, p.y += bend->shakes[i].down * by;
	}
	if (own->twist != 0 || own->bulge != 0) {
		const double dx = p.x - bend->middle.x, dy = p.y - bend->middle.y, far = fmin(hypot(dx, dy) / bend->reach, 1);
		const double by = own->twist * (1 - far) * (1 - far) * M_PI;
		/* What's by the rim stays there; what's inside is drawn out from the middle, or in to it. */
		const double grown = own->bulge == 0 ? 1 : pow(fmax(far, 1e-6), -own->bulge * 0.45 * (1 - far)), c = cos(by) * grown, s = sin(by) * grown;
		p = (Vec){bend->middle.x + dx * c - dy * s, bend->middle.y + dx * s + dy * c};
	}
	if (own->sliced != 0) {
		const double strip = floor(((p.y - bend->middle.y) / bend->reach / 2 + 0.5) * own->slice_count);
		p.x += bend->slices[(int)between(strip, 0, own->slice_count - 1)] * own->sliced * bend->reach;
	}
	if (own->stepped > 0) {
		p.x = bend->middle.x + js_round((p.x - bend->middle.x) / bend->step) * bend->step;
		p.y = bend->middle.y + js_round((p.y - bend->middle.y) / bend->step) * bend->step;
	}
	return p;
}

static Vec bent_by(const Pen *pen, Vec at) { return pen->melt ? pen->melt(pen->melted, at) : pen->bend ? bent(pen->bend, at) : at; }

/* What's drawn as it's bent, in as many pieces as that needs to show. */
static void bend_spots(Pen *pen, const Vec **spots, int *count, bool closed) {
	if (!pen->bend && !pen->melt) return;
	Path *path = &pen->bent;
	path->n = 0;
	for (int i = 0; i < *count - !closed; i++) {
		const Vec a = (*spots)[i], b = (*spots)[(i + 1) % *count];
		const int pieces = (int)between(ceil(hypot(b.x - a.x, b.y - a.y) / 7), 1, 200);
		for (int k = 0; k < pieces; k++)
			path_add(pen->m, path, bent_by(pen, (Vec){part_way(a.x, b.x, (double)k / pieces), part_way(a.y, b.y, (double)k / pieces)}));
	}
	if (!closed) path_add(pen->m, path, bent_by(pen, (*spots)[*count - 1]));
	*spots = path->p, *count = path->n;
}

static Vec turned(const Turned *by, Vec at) {
	const double x = at.x - by->middle.x, y = at.y - by->middle.y, c = by->cos * by->scale, s = by->sin * by->scale;
	return (Vec){by->middle.x + x * c - y * s, by->middle.y + x * s + y * c};
}

/* Where it lies on the paper: turned with it, and then bent. */
static void lay_spots(Pen *pen, const Vec **spots, int *count, bool closed) {
	if (pen->turned) {
		pen->laid.n = 0;
		for (int i = 0; i < *count; i++) path_add(pen->m, &pen->laid, turned(pen->turned, (*spots)[i]));
		*spots = pen->laid.p;
	}
	bend_spots(pen, spots, count, closed);
	pen->work += *count;
}

static bool is_shown(const Room *w, Vec at, double reach) {
	return !w || (at.x >= w->x + reach && at.x <= w->x + w->width - reach && at.y >= w->y + reach && at.y <= w->y + w->height - reach);
}

static void put_chain(Pen *pen, Gathered *into, const Vec *spots, int count, bool closed) {
	Arena *arena = pen->m->arena;
	if (into->chain_count == into->chain_room) {
		Chain *grown = arena_alloc(arena, (size_t)(into->chain_room = into->chain_room ? into->chain_room * 2 : 16) * sizeof *grown);
		if (into->chain_count) memcpy(grown, into->chains, (size_t)into->chain_count * sizeof *grown);
		into->chains = grown;
	}
	Vec *kept = arena_alloc(arena, (size_t)count * sizeof *kept);
	for (int i = 0; i < count; i++) kept[i] = (Vec){rounded(spots[i].x), rounded(spots[i].y)};
	into->chains[into->chain_count++] = (Chain){kept, count, closed && count > 2};
}

/* The part of a straight line inside a room, as shares of the way along it: false for none. */
static bool inside_of(Vec a, Vec b, const Room *w, double *from, double *to) {
	const double starts[] = {a.x, a.y}, steps[] = {b.x - a.x, b.y - a.y}, least[] = {w->x, w->y}, most[] = {w->x + w->width, w->y + w->height};
	*from = 0, *to = 1;
	for (int i = 0; i < 2; i++) {
		if (fabs(steps[i]) < 1e-9) {
			if (starts[i] < least[i] || starts[i] > most[i]) return false;
			continue;
		}
		const double one = (least[i] - starts[i]) / steps[i], other = (most[i] - starts[i]) / steps[i];
		*from = fmax(*from, fmin(one, other)), *to = fmin(*to, fmax(one, other));
	}
	return *from <= *to;
}

void pen_line(Pen *pen, const Vec *spots, int count, Rgba color, double width, double dash, int how) {
	width = fmin(width, 200);
	Gathered *into = gathered(pen, &pen->drawn, &(Gathered){.what = GATHERED_LINES, .areas = pen->areas, .how = how & ~PEN_CLOSED, .color = color,
		.size = rounded(width), .dash = rounded((pen->dash ? pen->dash : dash) * width), .gap = rounded((pen->gap ? pen->gap : dash) * width)});
	pen_line_into(pen, into, spots, count, how & PEN_CLOSED);
}

/* A part of a line that shows, and where to look for the next: at 0 to begin with, and below it when there's none. */
typedef struct {
	const Vec *p;
	int n, from;
	bool closed;
} Shown;

static bool next_shown(Pen *pen, const Vec *spots, int count, bool closed, Shown *part) {
	const Room *w = pen->window;
	const int start = part->from;
	bool whole = start == 0;
	for (int i = 0; i < count && whole; i++) whole = is_shown(w, spots[i], 0);
	*part = (Shown){spots, count, -1, closed};
	if (whole || start < 0) return whole && count;
	Path *run = &pen->run;
	run->n = 0;
	for (int i = start; i < count - !closed; i++) {
		const Vec a = spots[i], b = spots[(i + 1) % count];
		double from, to;
		const bool inside = inside_of(a, b, w, &from, &to);
		if (inside && !run->n) path_add(pen->m, run, (Vec){part_way(a.x, b.x, from), part_way(a.y, b.y, from)});
		if (inside) path_add(pen->m, run, (Vec){part_way(a.x, b.x, to), part_way(a.y, b.y, to)});
		if (inside && to >= 1) continue;
		part->from = i + 1;
		if (run->n > 1) break;
		part->from = -1, run->n = 0;
	}
	part->p = run->p, part->n = run->n, part->closed = false;
	return run->n > 1;
}

void pen_line_into(Pen *pen, Gathered *into, const Vec *spots, int count, bool closed) {
	if (!count) return;
	lay_spots(pen, &spots, &count, closed);
	for (Shown part = {0}; next_shown(pen, spots, count, closed, &part);) put_chain(pen, into, part.p, part.n, part.closed);
}

/* The two handles of the side from place `i` to the next. */
static Curve side_of(const Vec *spots, int count, bool closed, int i) {
	const int next = (i + 1) % count;
	Vec handles[2];
	for (int k = 0; k < 2; k++) {
		const int at = k ? next : i, last = count - 1, before = at ? at - 1 : closed ? last : 0, after = at < last ? at + 1 : closed ? 0 : last;
		const Vec from = spots[at], to = spots[k ? i : next];
		const double dx = spots[after].x - spots[before].x, dy = spots[after].y - spots[before].y, ex = to.x - from.x, ey = to.y - from.y;
		const double across = sqrt(dx * dx + dy * dy), by = sqrt(ex * ex + ey * ey) / 3 / (across ? across : 1) * (k ? -1 : 1);
		handles[k] = (Vec){rounded(from.x) + rounded(dx * by), rounded(from.y) + rounded(dy * by)};
	}
	return (Curve){{{rounded(spots[i].x), rounded(spots[i].y)}, handles[0], handles[1], {rounded(spots[next].x), rounded(spots[next].y)}}};
}

static void curve_through(Pen *pen, const Vec **spots, int *count, bool closed) {
	Path *path = &pen->laid;
	path->n = 0;
	for (int i = 0; i < *count - !closed; i++) {
		const Curve side = side_of(*spots, *count, closed, i);
		path_curve(pen->m, path, side.p[0], side.p[1], side.p[2], side.p[3]);
	}
	if (!closed) path_add(pen->m, path, (*spots)[*count - 1]);
	*spots = path->p, *count = path->n;
	pen->work += *count;
}

void pen_curve(Pen *pen, const Vec *spots, int count, const PenLine *as) {
	const double width = fmin(as->width, 200);
	Gathered *into = gathered(pen, &pen->drawn, &(Gathered){.what = GATHERED_LINES, .areas = pen->areas, .how = as->how & (PEN_ROUND | PEN_OWN), .color = as->color,
		.size = rounded(width), .dash = rounded(as->dash * width), .gap = rounded(as->gap * width)});
	const bool closed = as->how & PEN_CLOSED && count > 2;
	if (count < 2) return;
	for (Shown part = {0}; as->shares && next_shown(pen, spots, count, false, &part);) {
		bool changes = false;
		for (int i = 0; i < part.n && !changes; i++) changes = as->shares[i] != 1;
		if (!changes && !(as->how & PEN_SMOOTH)) {
			put_chain(pen, into, part.p, part.n, false);
			continue;
		}
		Curve *curves = arena_alloc(pen->scratch, (size_t)part.n * sizeof *curves);
		for (int i = 0; i < part.n - 1; i++) {
			const Vec a = {rounded(part.p[i].x), rounded(part.p[i].y)}, b = {rounded(part.p[i + 1].x), rounded(part.p[i + 1].y)};
			curves[i] = as->how & PEN_SMOOTH ? side_of(part.p, part.n, false, i) : (Curve){{a, a, b, b}};
		}
		Item outline = {.shape = into->outlines};
		add_strand(pen->m, pen->scratch, &outline, &(Strand){.curves = curves, .shares = as->shares, .count = part.n - 1}, into->size / 2,
			as->how & PEN_ROUND ? CAP_ROUND : CAP_BUTT, false);
		into->outlines = outline.shape;
		pen->work += part.n * 8;
	}
	if (as->shares) return;
	if (as->how & PEN_SMOOTH) curve_through(pen, &spots, &count, closed);
	else pen->work += count;
	put_chain(pen, into, spots, count, closed);
}

void pen_rimmed_area(Pen *pen, Rgba color, Rgba rim, double width) {
	pen->areas++;
	gathered(pen, &pen->drawn, &(Gathered){.what = GATHERED_AREA, .areas = pen->areas, .color = color, .rim = rim, .size = rounded(width)});
}
void pen_area(Pen *pen, Rgba color) { pen_rimmed_area(pen, color, color, 0); }

void pen_two(Pen *pen, double x1, double y1, double x2, double y2, Rgba color, double width) {
	pen_line(pen, (Vec[]){{x1, y1}, {x2, y2}}, 2, color, width, 0, 0);
}

/* Holes run the other way round. */
static void add_side(Pen *pen, const Vec *spots, int count, bool is_hole) {
	lay_spots(pen, &spots, &count, true);
	/* A cut copies what it's given, so that may be anyone's. */
	Poly left = {(Vec *)(uintptr_t)spots, count};
	const Room *w = pen->window;
	if (w) {
		const Vec on[] = {{w->x, w->y}, {w->x + w->width, w->y}, {w->x, w->y}, {w->x, w->y + w->height}}, normal[] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
		for (int i = 0; i < 4 && left.n; i++) left = poly_clip(pen->m->arena, left, on[i], normal[i]);
	}
	if (left.n < 3) return;
	Polys *outlines = &pen->drawn.v[pen->drawn.n - 1].outlines;
	polys_add(pen->m->arena, outlines, left.p, left.n);
	Vec *kept = outlines->v[outlines->n - 1].p;
	const bool turns = (poly_signed_area(left) < 0) != is_hole;
	for (int i = 0; i < left.n; i++) {
		const Vec at = left.p[turns ? left.n - 1 - i : i];
		kept[i] = (Vec){rounded(at.x), rounded(at.y)};
	}
}
void pen_outline(Pen *pen, const Vec *spots, int count) { add_side(pen, spots, count, false); }
void pen_hole(Pen *pen, const Vec *spots, int count) { add_side(pen, spots, count, true); }
void pen_curved_outline(Pen *pen, const Vec *spots, int count, bool is_hole) {
	if (count < 3) return;
	curve_through(pen, &spots, &count, true);
	add_side(pen, spots, count, is_hole);
}

static Gathered *dots_of(Pen *pen, Rgba color, double most, int step, int steps) {
	return gathered(pen, &pen->drawn, &(Gathered){.what = GATHERED_DOTS, .areas = pen->areas, .how = pen->draws_squares ? PEN_SQUARES : 0, .color = color,
		.size = fmax(rounded(most * (step + 1) / steps), 0.5)});
}

void pen_dots(Pen *pen, Rgba color, double most, int steps) {
	for (int i = 0; i < steps; i++) dots_of(pen, color, most, i, steps);
}

void pen_dot(Pen *pen, Vec at, double share, Rgba color, double most, int steps) {
	pen_dots(pen, color, most, steps);
	const int step = (int)js_round(share * steps) - 1;
	if (pen->turned) at = turned(pen->turned, at);
	at = bent_by(pen, at);
	if (step < 0 || !is_shown(pen->window, at, most * share / 2)) return;
	path_add(pen->m, &dots_of(pen, color, most, step < steps ? step : steps - 1, steps)->spots, (Vec){rounded(at.x), rounded(at.y)});
}

static Gathered *type_of(Pen *pen, char letter, Rgba color, double size, bool is_bold) {
	return gathered(pen, &pen->typed, &(Gathered){.what = GATHERED_DOTS, .how = is_bold ? GLYPH_BOLD : 0, .color = color, .letter = letter,
		.size = fmax(rounded(size), 0.5)});
}

void pen_text(Pen *pen, const char *words, Vec at, Rgba color, double size, int align, bool is_bold, bool is_live) {
	if (pen->is_mute) return;
	const double step = size * CHARACTER_WIDTH, start = at.x - (double)strlen(words) * align / 2 * step;
	/* A reading that changes has every digit's place in the order from the start. */
	for (const char *digit = "0123456789.-"; is_live && *digit; digit++) type_of(pen, *digit, color, size, is_bold);
	for (int i = 0; words[i]; i++)
		if (words[i] != ' ') path_add(pen->m, &type_of(pen, words[i], color, size, is_bold)->spots, (Vec){rounded(start + (i + 0.5) * step), rounded(at.y)});
}

static Gathered *letter_of(Pen *pen, Gatherings *in, char letter, Rgba color, const PenType *as) {
	return gathered(pen, in, &(Gathered){.what = GATHERED_DOTS, .how = (as->is_bold ? GLYPH_BOLD : 0) + as->face * PEN_FACE, .color = color,
		.letter = letter, .size = fmax(rounded(as->size), 0.5), .turn = as->turn});
}

void pen_ready(Pen *pen, const PenType *as, const char *letters) {
	for (; *letters; letters++) {
		letter_of(pen, &pen->typed, *letters, as->color, as);
		if (as->halo.a) letter_of(pen, &pen->halos, *letters, as->halo, as);
	}
}

double type_width(const char *words, double size, int face, double spacing) {
	double wide = 0;
	for (; *words; words++) wide += (letter_width(*words, face) + spacing) * size;
	return wide - spacing * size;
}

void pen_type(Pen *pen, const char *words, Vec at, const PenType *as) {
	const double size = as->size, turn = as->turn / 180 * M_PI, c = cos(turn), s = sin(turn), by = size * 0.085;
	double along = -type_width(words, size, as->face, as->spacing) * as->align / 2;
	for (; *words; along += (letter_width(*words++, as->face) + as->spacing) * size) {
		if (*words == ' ') continue;
		const double middle = along + letter_width(*words, as->face) * size * 0.5;
		for (int i = as->halo.a ? 0 : 4; i < 5; i++) {
			const double x = i == 4 ? middle : middle + (i & 1 ? by : -by), y = i == 4 ? 0 : i & 2 ? by : -by;
			Gathered *into = i == 4 ? letter_of(pen, &pen->typed, *words, as->color, as) : letter_of(pen, &pen->halos, *words, as->halo, as);
			path_add(pen->m, &into->spots, (Vec){rounded(at.x + x * c - y * s), rounded(at.y + x * s + y * c)});
		}
	}
}

/* The letters of a face, turned as they're written. */
static Polys letters_shape(Maker *m, const Gathered *one) {
	Polys shape = letter_outline(m, one->letter, one->how / PEN_FACE, one->how & GLYPH_BOLD, one->size);
	const double turn = one->turn / 180 * M_PI, c = cos(turn), s = sin(turn);
	for (int i = 0; i < shape.n && one->turn != 0; i++)
		for (int k = 0; k < shape.v[i].n; k++) {
			const Vec at = shape.v[i].p[k];
			shape.v[i].p[k] = (Vec){at.x * c - at.y * s, at.x * s + at.y * c};
		}
	return shape;
}

static void add_rim(Maker *m, const Gathered *one) {
	Item *item = add_item(m, I_LINE, one->rim);
	Chain *chains = arena_alloc(m->arena, (size_t)one->outlines.n * sizeof *chains);
	for (int i = 0; i < one->outlines.n; i++) chains[i] = (Chain){one->outlines.v[i].p, one->outlines.v[i].n, true};
	item->chains = chains, item->chain_count = one->outlines.n, item->width = one->size, item->cap = CAP_ROUND;
}

void pen_end(Pen *pen, double glow, double glow_radius) {
	Maker *m = pen->m;
	const Gatherings *const all[] = {&pen->drawn, &pen->halos, &pen->typed};
	for (int in = 0, k = 0; in < 3; k++) {
		if (k == all[in]->n) {
			in++, k = -1;
			continue;
		}
		const Gathered *one = &all[in]->v[k];
		if (!one->chain_count && !one->spots.n && !one->outlines.n) continue;
		const bool glows = one->how & PEN_GLOWS && glow > 0;
		if (glows) {
			Layer *layer = add_layer(m);
			layer->glow_radius = glow_radius, layer->glow_strength = glow;
		}
		if (one->what == GATHERED_AREA && m->p->has_lines && m->p->kind != K_MAP && m->p->kind < K_FLUX) {
			add_outlined(m, &(Item){.type = I_FILL, .color = one->color, .opacity = 1, .shape = one->outlines});
			continue;
		}
		/* Dots are mixed with what's under them as one. */
		const enum Blend blend = one->how & PEN_OVER ? BLEND_OVER : pen->blend;
		const bool apart = blend && one->what == GATHERED_DOTS;
		if (apart) add_layer(m)->blend = blend;
		Item *item = add_item(m, one->outlines.n ? I_FILL : one->what == GATHERED_LINES ? I_LINE : I_DOTS, one->color);
		if (!apart) item->blend = blend;
		if (one->outlines.n) item->shape = one->outlines, item->paint = one->paint;
		if (one->outlines.n && one->chain_count) item = add_item(m, I_LINE, one->color), item->blend = blend; /* those as wide all along */
		if (one->chain_count) {
			item->chains = one->chains, item->chain_count = one->chain_count;
			item->width = one->size, item->dash = one->dash, item->gap = one->gap;
			item->cap = one->how & PEN_ROUND ? CAP_ROUND : CAP_BUTT;
			if (one->how & PEN_OWN) set_stroke(item, m->p, one->size);
		} else if (one->what == GATHERED_DOTS) {
			item->mark = one->letter ? M_CHARACTER : one->how & PEN_SQUARES ? M_SQUARE : M_CIRCLE;
			item->size = one->size;
			item->spots = one->spots.p, item->spot_count = one->spots.n;
			if (one->letter) item->shape = letters_shape(m, one);
		}
		if (one->what == GATHERED_AREA && one->size > 0) add_rim(m, one);
		if (glows || apart) end_layer(m);
	}
}

int arc_of(Vec *out, Vec at, double rx, double ry, double from, double to, int pieces) {
	if (!pieces) pieces = (int)between(ceil(fmax(rx, ry) * fabs(to - from) / 5), 10, 160);
	const int count = pieces + (fabs(to - from) < TAU - 1e-9);
	for (int i = 0; i < count; i++) {
		const double angle = part_way(from, to, (double)i / pieces);
		out[i] = (Vec){at.x + cos(angle) * rx, at.y + sin(angle) * ry};
	}
	return count;
}

void say(Fact *fact, const char *label, const char *format, ...) {
	va_list values;
	va_start(values, format);
	const bool is_live = *format == '!'; /* it changes as the instrument moves */
	vsnprintf(fact->value, sizeof fact->value, format + is_live, values);
	va_end(values);
	fact->label = label, fact->is_live = is_live;
}
