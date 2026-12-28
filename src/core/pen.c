#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "cards.h"

static double rounded(double x) { return js_round(x * 1000) / 1000 + 0.0; }

/* What's like it already, or a new one at the end. */
static Gathered *gathered(Pen *pen, Gatherings *in, const Gathered *like) {
	for (int i = in->n - 1; i >= 0 && in->v[i].areas == like->areas; i--) {
		Gathered *one = &in->v[i];
		if (one->what == like->what && one->how == like->how && one->size == like->size && one->dash == like->dash && one->gap == like->gap && one->letter == like->letter &&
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
	const bool closed = how & PEN_CLOSED;
	const Room *w = pen->window;
	if (!count) return;
	lay_spots(pen, &spots, &count, closed);
	bool whole = true;
	for (int i = 0; i < count && whole; i++) whole = is_shown(w, spots[i], 0);
	if (whole) {
		put_chain(pen, into, spots, count, closed);
		return;
	}
	Path *run = &pen->run;
	run->n = 0;
	for (int i = 0; i < count - !closed; i++) {
		const Vec a = spots[i], b = spots[(i + 1) % count];
		double from, to;
		const bool inside = inside_of(a, b, w, &from, &to);
		if (inside && !run->n) path_add(pen->m, run, (Vec){part_way(a.x, b.x, from), part_way(a.y, b.y, from)});
		if (inside) path_add(pen->m, run, (Vec){part_way(a.x, b.x, to), part_way(a.y, b.y, to)});
		if (inside && to >= 1) continue;
		if (run->n > 1) put_chain(pen, into, run->p, run->n, false);
		run->n = 0;
	}
	if (run->n > 1) put_chain(pen, into, run->p, run->n, false);
}

void pen_area(Pen *pen, Rgba color) {
	pen->areas++;
	gathered(pen, &pen->drawn, &(Gathered){.what = GATHERED_AREA, .areas = pen->areas, .color = color});
}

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

void pen_end(Pen *pen, double glow, double glow_radius) {
	Maker *m = pen->m;
	for (int k = 0; k < pen->drawn.n + pen->typed.n; k++) {
		const Gathered *one = k < pen->drawn.n ? &pen->drawn.v[k] : &pen->typed.v[k - pen->drawn.n];
		if (!one->chain_count && !one->spots.n && !one->outlines.n) continue;
		const bool glows = one->how & PEN_GLOWS && glow > 0;
		if (glows) {
			Layer *layer = add_layer(m);
			layer->glow_radius = glow_radius, layer->glow_strength = glow;
		}
		if (one->what == GATHERED_AREA && m->p->has_lines) {
			add_outlined(m, &(Item){.type = I_FILL, .color = one->color, .opacity = 1, .shape = one->outlines});
			continue;
		}
		Item *item = add_item(m, one->what == GATHERED_LINES ? I_LINE : one->what == GATHERED_AREA ? I_FILL : I_DOTS, one->color);
		if (one->what == GATHERED_LINES) {
			item->chains = one->chains, item->chain_count = one->chain_count;
			item->width = one->size, item->dash = one->dash, item->gap = one->gap;
			item->cap = one->how & PEN_ROUND ? CAP_ROUND : CAP_BUTT;
		} else if (one->what == GATHERED_AREA) item->shape = one->outlines;
		else {
			item->mark = one->letter ? M_CHARACTER : one->how & PEN_SQUARES ? M_SQUARE : M_CIRCLE;
			item->size = one->size;
			item->spots = one->spots.p, item->spot_count = one->spots.n;
			if (one->letter) item->shape = character_outline(m, one->letter, one->how & GLYPH_BOLD, one->size);
		}
		if (glows) end_layer(m);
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
