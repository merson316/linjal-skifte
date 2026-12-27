#include "scene_parts.h"

/* Linjal's Light bars: one shape many times over, each a step further on, and all of them light. Every copy holds the same row
 * of colours, slid a little further along than in the one before, so where they overlap their colours add up and a glow runs
 * slantwise through the row. On a pale ground they add up as inks do. */

/* One copy on the page. */
typedef struct {
	Vec foot;
	double turn, sin, cos; /* which way it points, from straight up */
	double length, width;
	double along;   /* from 0 at the row's first to 1 at its last */
	double overlap; /* how many copies lie over each other about here */
	double slid;    /* how far on in the row its colours are, from -0.5 to 0.5 */
	double kept;    /* how much of its light it keeps so near the row's end */
} Copy;

static double clamp(double x, double low, double high) { return fmin(fmax(x, low), high); }
static double lerp(double a, double b, double t) { return a + (b - a) * t; }
static double smooth(double t) {
	double at = clamp(t, 0, 1);
	return at * at * (3 - 2 * at);
}

/* --- The shapes: from the foot at 0 up to minus the length --- */

static Vec copy_place(const Copy *c, double x, double y) { return (Vec){c->foot.x + x * c->cos - y * c->sin, c->foot.y + x * c->sin + y * c->cos}; }

typedef struct {
	Maker *m;
	const Copy *copy;
	Path path;
} Drawn;

/* To a thousandth, as Linjal has them. */
static void go_to(Drawn *d, double x, double y) {
	Vec at = copy_place(d->copy, x, y);
	path_add(d->m, &d->path, (Vec){js_round(at.x * 1000) / 1000, js_round(at.y * 1000) / 1000});
}

/* Places along part of an ellipse, from one turn to another. */
static void go_round(Drawn *d, Vec at, double rx, double ry, double from, double to, int count, int first) {
	for (int i = first; i <= count; i++) {
		double turn = from + (to - from) * i / count;
		go_to(d, at.x + cos(turn) * rx, at.y + sin(turn) * ry);
	}
}

/* Up one side and down the other: a petal, or a winding strip. */
static void go_sides(Drawn *d, bool winds) {
	const double wide = d->copy->width, tall = d->copy->length;
	const int steps = winds ? 28 : 20;
	for (int way = 1; way >= -1; way -= 2)
		for (int i = 0; i < steps + winds; i++) {
			double share = (double)i / steps, along = way > 0 ? share : 1 - share;
			go_to(d, winds ? sin(along * TAU) * wide * 0.45 + way * wide / 4 : way * wide * sin(pow(along, 0.8) * M_PI) / 2, -tall * along);
		}
}

static Polys outlines_of(Maker *m, enum LightShape shape, const Copy *copy) {
	const double wide = copy->width, tall = copy->length, half = wide / 2, less = fmin(wide, tall);
	Drawn d = {m, copy, {0}};
	Polys made = {0};
	switch (shape) {
	case BARS_PETAL: go_sides(&d, false); break;
	case BARS_CURVE: go_sides(&d, true); break;
	case BARS_CIRCLE: go_round(&d, (Vec){0, -tall / 2}, half, tall / 2, 0, TAU, 56, 1); break;
	case BARS_HOOP: {
		const double rim = less * 0.17;
		go_round(&d, (Vec){0, -tall / 2}, half, tall / 2, 0, TAU, 56, 1);
		polys_add(m->arena, &made, d.path.p, d.path.n);
		d.path = (Path){0};
		/* The same way round: its middle is lit too, and only its edge shows where that begins. */
		go_round(&d, (Vec){0, -tall / 2}, half - rim, tall / 2 - rim, 0, TAU, 56, 1);
		break;
	}
	case BARS_ARCH: {
		const double reach = fmin(half, tall);
		go_to(&d, half, 0);
		go_to(&d, -half, 0);
		go_round(&d, (Vec){0, -tall + reach}, half, reach, M_PI, TAU, 24, 0);
		break;
	}
	case BARS_BLOCK: {
		const double reach = less * 0.14, across = half - reach, far = -tall + reach;
		const Vec corners[4] = {{-across, far}, {across, far}, {across, -reach}, {-across, -reach}};
		static const double TURNS[4] = {M_PI, M_PI * 1.5, 0, M_PI / 2};
		for (int i = 0; i < 4; i++) go_round(&d, corners[i], reach, reach, TURNS[i], TURNS[i] + TAU / 4, 6, 0);
		break;
	}
	case BARS_DIAMOND:
	case BARS_TRIANGLE:
		go_to(&d, 0, 0);
		go_to(&d, -half, shape == BARS_DIAMOND ? -tall / 2 : -tall);
		if (shape == BARS_DIAMOND) go_to(&d, 0, -tall);
		go_to(&d, half, shape == BARS_DIAMOND ? -tall / 2 : -tall);
		break;
	case BARS_DROP: {
		const double reach = fmin(half, tall / 2);
		go_to(&d, 0, 0);
		go_round(&d, (Vec){0, -tall + reach}, half, reach, M_PI - 0.35, TAU + 0.35, 30, 0);
		break;
	}
	default: {
		const double reach = less / 2;
		go_round(&d, (Vec){0, -tall + reach}, half, reach, M_PI, TAU, 18, 0);
		go_round(&d, (Vec){0, -reach}, half, reach, 0, M_PI, 18, 0);
	}
	}
	polys_add(m->arena, &made, d.path.p, d.path.n);
	return made;
}

/* --- The rows --- */

/* A row as it's best by itself. */
static LightRow new_row(int layout, int shape) {
	/* How long and wide a copy is, how far the row goes and how far in it begins, in hundredths. */
	static const uint8_t FITS[LIGHT_LAYOUTS][4] = {{78, 20, 105, 0}, {78, 17, 86, 12}, {40, 20, 200, 5}, {94, 94, 90, 0}, {46, 17, 150, 0}, {40, 24, 100, 30}};
	const uint8_t *fit = FITS[layout];
	LightRow row = USUAL_LIGHT_ROW;
	row.layout = layout, row.shape = shape;
	row.length = fit[0] / 100.0, row.width = fit[1] / 100.0, row.spread = fit[2] / 100.0, row.inset = fit[3] / 100.0;
	/* What's as wide as it's long takes a room of its own where it'd be slim. */
	if (layout != BARS_NESTED && (shape == BARS_CIRCLE || shape == BARS_HOOP || shape == BARS_DIAMOND || shape == BARS_BLOCK))
		row.length = row.width = row.length * 0.8;
	else if (layout == BARS_NESTED && shape == BARS_BAR) row.width *= 0.5;
	if (layout == BARS_SPIRAL) row.count_scale = 2;
	if (layout == BARS_FAN) row.y = 0.98;
	return row;
}

/* The rows that the seed deals for the style. */
static int deal_rows(const Maker *m, LightRow *rows) {
	/* The shapes that suit each layout. */
	static const struct {
		uint8_t count, shapes[6];
	} DEALT[LIGHT_LAYOUTS] = {
		{6, {BARS_BAR, BARS_BAR, BARS_ARCH, BARS_PETAL, BARS_CURVE, BARS_BLOCK}},
		{5, {BARS_BAR, BARS_BAR, BARS_PETAL, BARS_DROP, BARS_TRIANGLE}},
		{5, {BARS_PETAL, BARS_BAR, BARS_CIRCLE, BARS_DROP, BARS_HOOP}},
		{5, {BARS_CIRCLE, BARS_ARCH, BARS_DIAMOND, BARS_BLOCK, BARS_BAR}},
		{4, {BARS_BAR, BARS_CIRCLE, BARS_HOOP, BARS_PETAL}},
		{5, {BARS_PETAL, BARS_CIRCLE, BARS_DROP, BARS_BAR, BARS_DIAMOND}},
	};
	const Pattern *p = m->p;
	const LightBars *own = &p->light_bars;
	const int layout = p->variant, count = (int)own->row_count;
	Rng rng = rng_make((double)p->seed * 9173 + 11);
	int shape = DEALT[layout].shapes[p->seed == 1 ? 0 : (int)(rng_next(&rng) * DEALT[layout].count)];
	if (own->shape != BARS_ANY) shape = own->shape;
	for (int i = 0; i < count; i++) {
		LightRow *row = &rows[i];
		*row = new_row(layout, shape);
		double turned = rng_next(&rng), shifted = rng_next(&rng);
		if (i) row->color_shift = shifted;
		if (count == 1) break;
		if (layout == BARS_FAN) {
			/* From the foot and from the head of the picture by turns, or from its sides. */
			if (count > 2 && i) row->x = 0.5 + (i % 2 ? 1 : -1) * ((i + 1) / 2) * 0.5;
			row->y = i % 2 ? 0.02 : 0.98;
			row->angle = i % 2 ? 180 : 0;
			row->length *= i % 2 ? 0.62 : 0.86;
		} else if (layout == BARS_SIDE || layout == BARS_WAVE) {
			/* They lie across each other, so each gives less, or the middle would be white. */
			row->angle = js_round(i * 180.0 / count);
			row->strength = js_round(100 / pow(count, 0.75)) / 100;
		} else {
			/* Beside each other along the picture's longer side. */
			double shorter = fmin(m->w, m->h), step = fmin(0.62, fmax(m->w, m->h) / shorter * 0.62 / (count - 1));
			double away = ((double)i / (count - 1) - 0.5) * (count - 1), size = 1 - 0.16 * (count - 1);
			if (m->w >= m->h) row->x = 0.5 + away * (step * shorter / m->w);
			else row->y = 0.5 + away * (step * shorter / m->h);
			row->length *= size, row->width *= size, row->inset *= size;
			row->angle = js_round(turned * 40);
		}
	}
	return count;
}

/* --- Where each copy of a row is --- */

static Copy copy_of(const Maker *m, const LightRow *row, int i, int copies) {
	const Pattern *p = m->p;
	const LightBars *own = &p->light_bars;
	const double shorter = fmin(m->w, m->h), lean = (row->angle + p->angle) / 360 * TAU, turned = p->angle / 180 * M_PI;
	const double spread = row->spread * own->spread;
	/* How nearly a bloom goes all the way round, so its last meets its first: 1 when it does. */
	const double closed = row->layout == BARS_BLOOM ? smooth(1 - fabs(spread - 2) / 0.4) : 0;
	const double along = copies == 1 ? 0.5 : i / lerp(copies - 1, copies, closed), away = along - 0.5;
	const double size = own->taper >= 0 ? 1 - own->taper * (1 - along) : 1 + own->taper * along;
	const double wave = 0.5 - 0.5 * cos((along * own->wave_count - p->finish.flow_shift) * TAU);
	double tall = row->length * own->length * shorter * size * (1 - own->wave_depth * wave), wide = row->width * own->width * shorter * size;
	/* Its middle in the row's room, up being -1, and which way it points there. */
	double x = 0, y = 0, turn = 0, overlap = 1;
	const double out = row->inset * shorter + tall / 2;
	switch (row->layout) {
	case BARS_FAN:
	case BARS_BLOOM:
		turn = away * spread * M_PI;
		x = sin(turn) * out, y = -cos(turn) * out;
		overlap = wide / fmax(spread * M_PI * out / copies, 1);
		break;
	case BARS_NESTED: {
		const double scale = lerp(1 - fmin(spread, 1) * 0.96, 1, along);
		tall *= scale, wide *= scale;
		overlap = copies * 0.85;
		break;
	}
	case BARS_SPIRAL: {
		/* Each a golden angle on from the last, as seeds lie in a sunflower. */
		turn = i * TAU * 0.381966;
		const double from = sqrt((i + 0.5) / copies) * row->inset * shorter * spread, grown = 0.45 + 0.75 * sqrt(along);
		tall *= grown, wide *= grown;
		x = sin(turn) * (from + tall / 2), y = -cos(turn) * (from + tall / 2);
		const double reach = row->inset * shorter * spread + tall;
		overlap = copies * wide * tall * 0.55 / (M_PI * reach * reach);
		break;
	}
	default:
		x = away * spread * shorter;
		y = row->layout == BARS_WAVE ? sin(along * TAU * 1.25) * shorter * 0.2 : 0;
		overlap = wide / fmax(spread * shorter / fmax(copies - 1, 1), 1);
	}
	const double push = (own->climb * away + own->stagger * (i % 2 ? 0.5 : -0.5)) * tall;
	x += sin(turn) * push, y -= cos(turn) * push;
	Copy c = {.turn = lean + turn + own->twist / 360 * TAU * away, .length = tall, .width = wide, .along = along, .overlap = fmax(overlap, 1),
		/* All the way round there's no first and last, so the colours slide out and back. */
		.slid = lerp(away, -cos(along * TAU) / 2, closed)};
	c.sin = sin(c.turn), c.cos = cos(c.turn);
	const double fades = row->layout == BARS_NESTED || row->layout == BARS_SPIRAL ? 0 : 1 - closed;
	c.kept = lerp(1, smooth(pow(fmax(sin(clamp(along, 0, 1) * M_PI), 0), 0.9) + 0.04), own->side_fade * fades);
	/* The pattern's angle turns all of it round the picture's middle, so no row leaves it. */
	const double dx = (row->x - 0.5) * m->w, dy = (row->y - 0.5) * m->h;
	const Vec middle = {m->w / 2 + dx * cos(turned) - dy * sin(turned), m->h / 2 + dx * sin(turned) + dy * cos(turned)};
	c.foot = (Vec){middle.x + x * cos(lean) - y * sin(lean) - c.sin * tall / 2, middle.y + x * sin(lean) + y * cos(lean) + c.cos * tall / 2};
	return c;
}

/* --- Its light --- */

/* How far into its turn something is, a whole turn being none, whatever its last digits. */
static double turn_share(double turns) {
	double at = js_round((turns - floor(turns)) * 1e6) / 1e6;
	return at == 1 ? 0 : at;
}

/* The light a share of the way round the colours, with how much of it there is. */
static Rgba light_at(const Pattern *p, double share, double *much) {
	const double at = turn_share(share), dark = p->light_bars.dark_share, from = dark / 2;
	if (dark < 0.02) {
		/* No dark between them: the last goes over to the first. */
		Rgba round[MOST_COLORS + 1];
		const int count = mark_count(p);
		for (int i = 0; i <= count; i++) round[i] = mark_colors(p)[i % count];
		*much = 1;
		return color_ramp(round, count + 1, at);
	}
	*much = smooth(fmin(at - from * 0.4, 1 - from * 0.4 - at) / fmin(0.2, dark + 0.05));
	return mark_ramp(p, clamp((at - from) / (1 - dark), 0, 1));
}

/* Specks that are random, softened with their neighbours, and then spread evenly from 0 to 1 and squared: most are faint. */
static const float *grain_strengths(Arena *arena, int seed) {
	enum { ALL = GRAIN_TILE * GRAIN_TILE, LAST = GRAIN_TILE - 1, STEPS = 1 << 16 };
	Rng rng = rng_make(seed * 2654435761.0 + 1);
	float *raw = arena_alloc(arena, ALL * sizeof(float)), *made = arena_alloc(arena, ALL * sizeof(float));
	int *below = arena_alloc(arena, (STEPS + 1) * sizeof(int)); /* how many are fainter than each step */
	for (int i = 0; i < ALL; i++) raw[i] = (float)rng_next(&rng);
	for (int i = 0; i < ALL; i++) {
		float sum = 0;
		for (int k = 0; k < 9; k++) {
			const int x = (i + k % 3 - 1) & LAST, y = (i / GRAIN_TILE + k / 3 - 1) & LAST;
			sum += (float)((k % 3 == 1 ? 2 : 1) * (k / 3 == 1 ? 2 : 1)) * raw[y * GRAIN_TILE + x];
		}
		made[i] = sum / 16;
		below[(int)(made[i] * (STEPS - 1)) + 1]++;
	}
	for (int i = 0; i < STEPS; i++) below[i + 1] += below[i];
	for (int i = 0; i < ALL; i++) {
		float share = (float)below[(int)(made[i] * (STEPS - 1))] / (ALL - 1);
		made[i] = share * share;
	}
	return made;
}

static Paint *paint_of(Maker *m, const LightRow *row, const Copy *copy, bool is_edge, bool is_light) {
	const Pattern *p = m->p;
	const LightBars *own = &p->light_bars;
	const double shift = p->finish.flow_shift * row->pace, slid = own->slide * copy->slid + row->color_shift + shift;
	/* So that a few that overlap come to full light, and many don't come to white. */
	const double strength = is_edge ? own->edge_strength * copy->kept * fmin(own->brightness, 1.5) * row->strength :
		(is_light ? 1.25 : 1.4) * own->brightness * row->strength * copy->kept / pow(copy->overlap, 0.9);
	const int pieces = own->cut_share > 0 ? (int)own->cut_count * 14 : 18; /* how finely the colours are written out along it */
	Stop *stops = arena_alloc(m->arena, (size_t)(pieces + 1) * sizeof *stops);
	for (int i = 0; i <= pieces; i++) {
		const double offset = (double)i / pieces, near = fmin(offset, 1 - offset) * 2;
		double much, uncut = 1; /* `uncut` is how much is left there by the bands cut out of it */
		Rgba color = light_at(p, 0.5 + (offset - 0.5) / own->color_span - slid, &much);
		if (own->cut_share != 0) {
			const double from = fabs(turn_share(offset * own->cut_count + own->cut_step * copy->along - shift) - 0.5) * 2;
			uncut = clamp((1 - own->cut_share - from) * 7 + 0.5, 0, 1);
		}
		if (is_edge && is_light) color = color_mix(color, (Rgba){255, 255, 255, 255}, 0.35);
		color.a = (uint8_t)js_round(clamp(much * lerp(1, smooth(near / 0.9 + 0.02), own->end_fade) * uncut * strength, 0, 1) * 255);
		stops[i] = (Stop){offset, color};
	}
	Paint *paint = arena_alloc(m->arena, sizeof *paint);
	*paint = (Paint){.from = copy_place(copy, 0, 0), .to = copy_place(copy, 0, -copy->length), .stops = stops, .count = pieces + 1};
	return paint;
}

/* A shape laid as light or as ink, with a line of its own round it if lines are asked for: then as one. */
void add_blended(Maker *m, const Item *filled, enum Blend blend) {
	if (!m->p->has_lines) {
		Item *item = add_item(m, I_FILL, (Rgba){0});
		*item = *filled;
		item->blend = blend;
		return;
	}
	add_layer(m)->blend = blend;
	add_outlined(m, filled);
	end_layer(m);
}

void add_grain(Maker *m, Rgba color, double strength, double size, int seed, enum Blend blend) {
	Grain *grain = arena_alloc(m->arena, sizeof *grain);
	*grain = (Grain){.size = size, .strengths = grain_strengths(m->arena, seed), .turned = {1, 0}};
	Item *all = arena_alloc(m->arena, sizeof *all);
	*all = (Item){.type = I_FILL, .color = color, .opacity = strength, .grain = grain};
	polys_add(m->arena, &all->shape, (Vec[]){{0, 0}, {m->w, 0}, {m->w, m->h}, {0, m->h}}, 4);
	add_blended(m, all, blend);
}

/* As light on a dark ground, unless somebody has said. */
bool adds_light(const Pattern *p, int mixing) { return mixing == MIXED_AUTO ? color_lightness(p->colors[0]) < 0.55 : mixing == MIXED_LIGHT; }

void add_light_bars(Maker *m) {
	const Pattern *p = m->p;
	const LightBars *own = &p->light_bars;
	const bool is_light = adds_light(p, own->mixing);
	const enum Blend blend = is_light ? BLEND_ADD : BLEND_MULTIPLY;
	LightRow dealt[4];
	const LightRow *rows = own->deals_rows ? dealt : own->rows;
	const int row_count = own->deals_rows ? deal_rows(m, dealt) : own->own_count;
	add_backdrop(m);
	for (int k = 0; k < row_count; k++) {
		const LightRow *row = &rows[k];
		const int copies = (int)clamp(js_round(p->count * row->count_scale), 1, 90);
		for (int i = 0; i < copies; i++) {
			const Copy copy = copy_of(m, row, i, copies);
			Item *filled = arena_alloc(m->arena, sizeof *filled);
			*filled = (Item){.type = I_FILL, .opacity = 1, .shape = outlines_of(m, row->shape, &copy), .paint = paint_of(m, row, &copy, false, is_light)};
			add_blended(m, filled, blend);
			if (own->edge_strength <= 0) continue;
			Item *edge = add_item(m, I_LINE, (Rgba){0});
			Chain *chains = arena_alloc(m->arena, (size_t)filled->shape.n * sizeof *chains);
			for (int n = 0; n < filled->shape.n; n++) chains[n] = (Chain){filled->shape.v[n].p, filled->shape.v[n].n, true};
			edge->chains = chains;
			edge->chain_count = filled->shape.n;
			edge->width = p->line_width;
			edge->cap = CAP_ROUND;
			edge->blend = blend;
			edge->paint = paint_of(m, row, &copy, true, is_light);
		}
	}
	if (own->grain_strength <= 0) return;
	add_grain(m, is_light ? (Rgba){255, 255, 255, 255} : (Rgba){0x1d, 0x16, 0x26, 255}, own->grain_strength * 0.32, own->grain_size, 1, blend);
}
