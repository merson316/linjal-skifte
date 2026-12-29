#include <stdlib.h>
#include <string.h>

#include "folded_parts.h"

/* Strips of see-through panels, folded and stood on end, as Linjal's folded/folded.ts. */

enum {
	MOST_LINES = 5200, /* more in all, and every panel gets fewer */
	MOST_FINE = 1100,  /* places along a line: an arch has 18 sides, and a panel's edge 60 to each of four */
	MOST_FOLDED = 9600, /* panels with their copies, more than any style comes to: a link that asks for more gets fewer copies */
	MOST_ACROSS = 20000, /* lines across those: a link that asks for more gets fewer on each */
};

/* A panel as it stands in the picture. */
typedef struct {
	const FoldedScreen *screen;
	PlanPanel plan;
	double tall, near; /* how near it is, for what's drawn over what */
	Vec flat;          /* how long and how tall it's laid flat, in px */
	const Filling *filling;
	int index, key, number;
} Panel;

typedef struct {
	Maker *m;
	const Folded *own;
	double short_side, rise, stands, sways, thin, apart;
	const Filling *fillings;
	const FoldedScreen *screens;
	int screen_count, filling_count, ink_count, middle_count;
	Vec asides[MOST_COLORS], by; /* each ink is printed a little aside */
	Rgba inks[MOST_COLORS];
	Arena *scratch;
} Table;

static Vec on_panel(const Table *t, const Panel *panel, Vec at) {
	const PlanPanel *plan = &panel->plan;
	const double x = part_way(plan->from.x, plan->to.x, at.x), z = part_way(plan->from.y, plan->to.y, at.x), beside = t->short_side;
	const double near = 1 / fmax(1 - t->own->perspective * z * 0.7, 0.25);
	return (Vec){panel->screen->x * t->m->w + x * beside * near,
		panel->screen->y * t->m->h + z * beside * t->rise * near - (at.y - 0.5) * panel->tall * near - plan->lift * beside * near};
}

static int by_nearness(const void *a, const void *b) {
	const Panel *one = a, *other = b;
	return one->near != other->near ? (one->near < other->near ? -1 : 1) : one->number - other->number;
}

/* What each panel is filled with, shared out by how often each is wanted. */
static const Filling *deal_filling(const Table *t, Rng *rng, double sum) {
	double left = rng_next(rng) * sum;
	if (sum == 0) return NULL;
	for (int i = 0; i < t->filling_count; i++) {
		left -= t->fillings[i].share;
		if (left <= 0 && t->fillings[i].share > 0) return &t->fillings[i];
	}
	return NULL;
}

static int panels_of(const Table *t, double fold, Panel *out) {
	const Pattern *p = t->m->p;
	double sum = 0;
	int count = 0;
	for (int i = 0; i < t->filling_count; i++) sum += t->fillings[i].share;
	for (int k = 0; k < t->screen_count; k++) {
		const FoldedScreen *screen = &t->screens[k];
		FoldedScreen turned = *screen;
		turned.turn += t->sways;
		PlanPanel plan[MOST_PANELS];
		const int many = plan_of(&turned, p->seed * 101.0 + k * 37 + 3, fmax(t->own->folded + fold, 0), p->finish.flow_shift - js_round(p->finish.flow_shift),
			t->own->open_reach, plan);
		Rng rng = rng_make(p->seed * 53.0 + k * 19 + 1);
		for (int i = 0; i < many; i++, count++)
			out[count] = (Panel){screen, plan[i], screen->height * t->short_side * t->stands,
				screen->y * t->m->h / t->short_side + (plan[i].from.y + plan[i].to.y) / 2, {plan[i].length * t->short_side, screen->height * t->short_side},
				deal_filling(t, &rng, sum), i, k * 200 + i, count + 1};
	}
	/* From the far ones to the near ones, where one hides another: see-through, any order looks the same. */
	if (t->own->solidity > 0) qsort(out, (size_t)count, sizeof *out, by_nearness);
	return count;
}

/* One end of a line that much nearer the next place on it, or further out below 0. */
static Vec moved_towards(Vec at, Vec next, double by) {
	const double far = js_hypot(next.x - at.x, next.y - at.y), share = far > 0 ? fmin(by / far, 0.45) : 0;
	return (Vec){part_way(at.x, next.x, share), part_way(at.y, next.y, share)};
}

/* A line on a panel as a pen that's worn and a hand that shakes would draw it. The places are on the panel, so it's in as many pieces
 * however that's folded. */
static void draw_line(const Table *t, Pen *pen, const Panel *panel, const Vec *places, int count, int ink, Rng *rng, Rgba color, double width, bool is_edge) {
	const Folded *own = t->own;
	const double beside = t->short_side, step = beside * 0.035, by = own->shake * beside * 0.0042, past = own->overrun * beside * 0.045;
	const double sort = rng_next(rng), start = rng_next(rng) * TAU, gone = rng_next(rng), from = rng_next(rng);
	const Vec aside = {t->asides[ink].x + t->by.x, t->asides[ink].y + t->by.y};
	const bool is_plain = by == 0 && own->wear == 0 && own->taper == 0;
	Vec fine[MOST_FINE];
	int n = 0;
	for (int i = 0; i < count; i++) {
		const Vec a = places[i], b = places[i + 1 < count ? i + 1 : i];
		const int pieces = i + 1 == count || is_plain ? 1 :
			(int)between(ceil(js_hypot((b.x - a.x) * panel->flat.x, (b.y - a.y) * panel->flat.y) / step), 1, 60);
		for (int k = 0; k < pieces; k++) fine[n++] = (Vec){part_way(a.x, b.x, (double)k / pieces), part_way(a.y, b.y, (double)k / pieces)};
	}
	/* It thins out towards one end, and here and there the pen runs dry. */
	const double last = fmax(n - 1, 1), middle = from * last;
	const bool is_dry = gone < own->wear * 0.8;
	double shares[MOST_FINE];
	for (int i = 0; i < n; i++) {
		const Vec at = on_panel(t, panel, fine[i]);
		fine[i] = (Vec){at.x + aside.x, at.y + aside.y};
		if (is_plain) continue;
		fine[i].x += sin(start + i * 1.7 + sort * 5) * by, fine[i].y += cos(start * 1.3 + i * 1.3) * by;
		const double along = i / last, thins = 1 - own->taper * (is_edge ? 0.6 : 0.94) * (sort < 0.5 ? along : 1 - along);
		const double dries = is_dry ? between(fabs(i - middle) / (last * 0.4 + 0.01), is_edge ? 0.4 : 0.12, 1) : 1;
		shares[i] = js_round(thins * (1 - own->wear * 0.45 * sort) * dries * 1000) / 1000;
	}
	/* A line's round ends stay inside its panel; an edge's meet at the corners. */
	const double inset = is_edge ? 0 : width / 2;
	const Vec first = moved_towards(fine[0], fine[1], inset - past * sort), end = moved_towards(fine[n - 1], fine[n - 2], inset - past * gone);
	fine[0] = first, fine[n - 1] = end;
	if (is_plain) pen_line(pen, fine, n, color, width, 0, PEN_ROUND);
	else pen_curve(pen, fine, n, &(PenLine){.color = color, .width = width, .shares = shares, .how = PEN_ROUND});
}

/* How many lines a panel is filled with, in each of up to two ways, and how those lie. */
typedef struct {
	int uprights, levels, others; /* counts */
	double wide, tall;
	enum FillingKind kind;
} Fill;

static Fill fill_of(const Table *t, const Panel *panel) {
	Fill f = {.wide = panel->flat.x, .tall = panel->flat.y, .kind = panel->filling ? panel->filling->kind : FILLING_NONE};
	if (f.kind == FILLING_NONE || f.kind == FILLING_DOTS) return f;
	const double gap = t->apart / panel->filling->closeness, all = f.wide + f.tall;
	if (f.kind == FILLING_UPRIGHTS || f.kind == FILLING_GRID) f.uprights = (int)fmax(js_round(f.wide / gap), 1) - 1;
	if (f.kind == FILLING_LEVELS || f.kind == FILLING_GRID) f.levels = (int)fmax(js_round(f.tall / gap), 1) - 1;
	if (f.kind == FILLING_DIAGONALS) f.others = (int)fmax(js_round(all / (gap * 1.3)), 2) - 1;
	if (f.kind == FILLING_FAN) f.others = (int)fmax(js_round(all / (gap * 1.5)), 2) - 1;
	if (f.kind == FILLING_ARCHES) f.others = (int)fmax(js_round(f.wide / 2 / gap), 1);
	return f;
}

/* The places of one of them on its panel: how many. */
static int line_of(const Fill *f, int i, Vec out[19]) {
	if (i < f->uprights + f->levels) {
		const bool is_upright = i < f->uprights;
		const double share = is_upright ? (double)(i + 1) / (f->uprights + 1) : (double)(i - f->uprights + 1) / (f->levels + 1);
		out[0] = is_upright ? (Vec){share, 0} : (Vec){0, share}, out[1] = is_upright ? (Vec){share, 1} : (Vec){1, share};
		return 2;
	}
	const double share = (double)(i + 1) / (f->others + 1);
	if (f->kind == FILLING_DIAGONALS) {
		const double slant = f->wide / f->tall, start = share * (1 + slant) - 1, low = fmax(-start, 0), high = fmin(slant - start, 1);
		out[0] = (Vec){(start + low) / slant, low}, out[1] = (Vec){(start + high) / slant, high};
		return 2;
	}
	if (f->kind == FILLING_FAN) {
		const double far = share * (f->wide + f->tall);
		out[0] = (Vec){0, 0}, out[1] = far < f->tall ? (Vec){1, far / f->tall} : (Vec){1 - (far - f->tall) / f->wide, 1};
		return 2;
	}
	const double half = f->wide / 2, reach = (i + 0.5) / f->others, shoulder = fmax(1 - half / f->tall, 0), rise = fmin(half / f->tall, 1);
	out[0] = (Vec){0.5 - reach / 2, 0}, out[18] = (Vec){0.5 + reach / 2, 0};
	for (int k = 0; k <= 16; k++) {
		const double angle = M_PI * (1 - k / 16.0);
		out[k + 1] = (Vec){0.5 + cos(angle) * reach / 2, shoulder + sin(angle) * reach * rise};
	}
	return 19;
}

static Rgba see_through(Rgba color, double alpha) {
	color.a = (uint8_t)js_round(between(alpha, 0, 1) * 255);
	return color;
}

static void draw_panel(const Table *t, Pen *pen, const Panel *panel, double fades, Rgba nothing, Rgba ground, bool is_solid) {
	static const Vec CORNERS[] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 0}};
	const Folded *own = t->own;
	const Filling *filling = panel->filling;
	const bool is_filled = filling && filling->kind != FILLING_NONE;
	const int ink = filling ? (int)fmax(filling->color_number - 2, 0) % t->ink_count : 0;
	const Rgba color = fades == 1 ? t->inks[ink] : color_mix(nothing, t->inks[ink], fades);
	Rng rng = rng_make(t->m->p->seed * 311.0 + panel->key * 13 + 7);
	for (int i = is_solid ? 0 : 1; i < 1 + (own->tint > 0 && is_filled); i++) {
		const int of = i ? ink : 0;
		Vec outline[4];
		for (int k = 0; k < 4; k++) {
			const Vec at = on_panel(t, panel, CORNERS[k]);
			outline[k] = (Vec){at.x + t->asides[of].x + t->by.x, at.y + t->asides[of].y + t->by.y};
		}
		pen_area(pen, i ? see_through(color, own->tint * 0.8) : see_through(ground, own->solidity));
		if (!i) pen->drawn.v[0].how |= PEN_OVER;
		pen_outline(pen, outline, 4);
	}
	if (is_filled) {
		const Fill fill = fill_of(t, panel);
		const double wide = fmin(t->apart / filling->closeness, t->thin * 5) * 0.42 * own->fill_width;
		for (int i = 0; i < fill.uprights + fill.levels + fill.others; i++) {
			Vec places[19];
			draw_line(t, pen, panel, places, line_of(&fill, i, places), ink, &rng, color, wide * filling->thickness, false);
		}
		if (filling->kind == FILLING_DOTS) {
			const double gap = t->apart / filling->closeness, most = gap * 0.42 * filling->thickness * own->fill_width;
			const int across = (int)between(js_round(panel->flat.x / gap), 1, 60), up = (int)between(js_round(panel->flat.y / gap), 1, 60);
			for (int i = 0; i < across * up; i++) {
				const Vec at = on_panel(t, panel, (Vec){(i % across + 0.5) / across, (i / across + 0.5) / up});
				pen_dot(pen, (Vec){at.x + t->asides[ink].x + t->by.x, at.y + t->asides[ink].y + t->by.y}, 1, color, most, 1);
			}
		}
	}
	for (int i = 0; own->middle_strength > 0 && i < t->middle_count; i++) {
		const double up = (i + 1) / (t->middle_count + 1.0), strength = fades * own->middle_strength;
		const int of = (panel->index + i + 1) % t->ink_count;
		draw_line(t, pen, panel, (Vec[]){{0, up}, {1, up}}, 2, of, &rng, strength == 1 ? t->inks[of] : color_mix(nothing, t->inks[of], strength), t->thin * 1.2,
			false);
	}
	if (own->edge_width > 0)
		draw_line(t, pen, panel, CORNERS, 5, 0, &rng, fades == 1 ? t->inks[0] : color_mix(nothing, t->inks[0], fades), t->thin * own->edge_width, true);
}

void add_folded(Maker *m) {
	const Pattern *p = m->p;
	const Folded *own = &p->folded;
	const bool is_paper = color_lightness(p->colors[0]) > 0.62;
	const Rgba nothing = is_paper ? (Rgba){255, 255, 255, 255} : (Rgba){0, 0, 0, 255}, *marks = mark_colors(p), ground = color_mix(p->colors[0], marks[0], own->washed * 0.12);
	const double beside = fmin(m->w, m->h), drift = (p->finish.field_shift - js_round(p->finish.field_shift)) * TAU;
	const double above = between(own->above + (cos(drift) - 1) * p->finish.field_reach * 0.25, 0, 1);
	Filling fillings[MOST_FILLINGS];
	FoldedScreen screens[MOST_SCREENS];
	Table t = {.m = m, .own = own, .short_side = beside, .rise = sin(above * 1.35), .stands = cos(above * 1.1), .sways = sin(drift) * p->finish.field_reach * 80,
		.thin = beside * 0.0032, .fillings = own->fillings, .screens = own->screens, .screen_count = own->screen_count, .filling_count = own->filling_count,
		.ink_count = mark_count(p)};
	if (own->deals_fillings) t.fillings = fillings, t.filling_count = fillings_deal(p, fillings);
	if (own->deals_screens) t.screens = screens, t.screen_count = folded_deal(p, m->w / m->h, screens);
	Rng places = rng_make(p->seed * 17.0 + 2);
	bool is_black = true;
	for (int i = 0; i < t.ink_count; i++) {
		const double angle = rng_next(&places) * TAU;
		t.inks[i] = color_mix(marks[i], ground, own->washed * 0.5);
		t.asides[i] = (Vec){cos(angle) * own->misprint * beside * 0.02, sin(angle) * own->misprint * beside * 0.02};
		const Rgba black = is_paper ? (Rgba){0, 0, 0, 255} : (Rgba){255, 255, 255, 255};
		is_black &= memcmp(&t.inks[i], &black, sizeof black) == 0;
	}
	/* Black on paper comes out the same however it's mixed, and is drawn quicker as it is. */
	const enum Blend blend = is_black ? BLEND_OVER : is_paper ? BLEND_MULTIPLY : BLEND_SCREEN;
	int room = 1;
	for (int i = 0; i < t.screen_count; i++) room += (int)fmax(t.screens[i].panel_count, 3);
	Panel *panels = arena_alloc(m->arena, (size_t)room * sizeof *panels);
	int count = panels_of(&t, 0, panels);
	double wanted = 0;
	for (int i = 0; i < count; i++)
		if (panels[i].filling) wanted += (panels[i].flat.x + panels[i].flat.y * 0.7) / p->size * panels[i].filling->closeness;
	t.apart = p->size * fmax(wanted * (1 + own->echo_count) / MOST_LINES, 1);
	add_backdrop(m);
	m->scene.items[0].color = ground;
	const Room whole = {0, 0, m->w, m->h};
	Pen shared = {.m = m, .window = &whole, .blend = blend, .scratch = arena_new()};
	const double way = own->echo_angle * M_PI / 180;
	double drawn = 0;
	const int echoes = (int)fmin(own->echo_count, fmax(floor(MOST_FOLDED / fmax(count, 1)) - 1, 0));
	t.middle_count = (int)fmin(own->middle_count, floor(MOST_ACROSS / fmax(count * (1.0 + echoes), 1)));
	for (int echo = echoes; echo >= 0; echo--) {
		const double fades = echo == 0 ? 1 : own->echo_strength * pow(1 - (echo - 1) / own->echo_count, 1.2);
		const bool is_solid = own->solidity > 0 && echo == 0;
		t.by = (Vec){cos(way) * echo * own->echo_shift * beside * 0.5, sin(way) * echo * own->echo_shift * beside * 0.5};
		count = panels_of(&t, echo * own->echo_fold * 0.25, panels);
		if (is_solid) pen_end(&shared, 0, 0);
		for (int i = 0; i < count; i++) {
			if (is_solid) shared = (Pen){.m = m, .window = &whole, .blend = blend, .scratch = shared.scratch};
			draw_panel(&t, &shared, &panels[i], fades, nothing, ground, is_solid);
			if (is_solid) pen_end(&shared, 0, 0);
			if (shared.work - drawn < 50000 && !is_solid) continue;
			if (is_solid && i % 32) continue;
			drawn = shared.work;
			arena_free(shared.scratch), shared.scratch = arena_new();
		}
	}
	if (own->solidity <= 0) pen_end(&shared, 0, 0);
	arena_free(shared.scratch);
}
