#include "ridgelines_parts.h"

/* What colours the land, and the lines drawn over it. */

Rgba tint_color(Tint tint) {
	uint8_t v[3];
	for (int k = 0; k < 3; k++) v[k] = (uint8_t)js_round(clamped(tint.v[k], 0, 255));
	return (Rgba){v[0], v[1], v[2], 255};
}

static void run_make(ColorRun *run, const Rgba *colors, int count) {
	for (int i = 0; i <= RUN_STEPS; i++) run->steps[i] = tint_of(color_ramp(colors, count, (double)i / RUN_STEPS));
}

static Tint run_at(const ColorRun *run, double share) {
	double at = clamped(share, 0, 1) * RUN_STEPS;
	int from = (int)fmin(floor(at), RUN_STEPS - 1);
	return tint_mix(run->steps[from], run->steps[from + 1], at - from);
}

/* The bands from the lowest, those as high in their own order. */
static void find_bands(Looks *looks) {
	const Ridgelines *r = looks->r;
	for (int i = 0; i < r->band_count; i++) {
		int at = i;
		for (; at > 0 && looks->bands[at - 1].from > r->peak_bands[i].from; at--) looks->bands[at] = looks->bands[at - 1];
		looks->bands[at].from = r->peak_bands[i].from;
		looks->bands[at].color = run_at(&looks->all, r->peak_bands[i].tone);
	}
}

static void find_lights(Looks *looks, double w) {
	const Ridgelines *r = looks->r;
	for (int i = 0; i < r->light_count; i++) {
		const SideLight *one = &r->lights[i];
		if (one->strength == 0) continue;
		Tint color = one->tint > 0 ? tint_mix(looks->lit, run_at(&looks->all, one->tone), one->tint) : looks->lit;
		looks->lights[looks->light_count++] = (Light){.strength = one->strength, .color = color};
	}
	for (int i = 0; i < r->orb_count; i++) {
		const Orb *orb = &r->orbs[i];
		double at = orb->x * w;
		Tint color = run_at(&looks->all, orb->tone);
		if (orb->shine > 0) looks->shining[looks->shining_count++] = (Shine){at, orb->size, orb->shine, color};
		/* Light can't shine on paper: there it's the paper that shows. */
		Tint light = looks->is_dark ? tint_mix(color, looks->lit, 0.35) : looks->lit;
		if (orb->slope_light > 0) looks->lights[looks->light_count++] = (Light){true, orb->slope_light, at, light};
	}
}

Looks *looks_make(Maker *m, const Places *places) {
	const Pattern *p = m->p;
	const Rgba *marks = mark_colors(p);
	int count = mark_count(p);
	Looks *looks = arena_alloc(m->arena, sizeof *looks);
	looks->r = &p->ridgelines;
	looks->places = places;
	looks->shorter = fmin(m->w, m->h);
	looks->ground = tint_of(p->colors[0]);
	looks->horizon = tint_of(horizon_color(p));
	looks->last = tint_of(marks[count - 1]);
	looks->has_own = p->finish.has_line_color;
	looks->own = tint_of(p->finish.line_color);
	run_make(&looks->all, marks, count);
	run_make(&looks->below, marks, count > 1 ? count - 1 : 1);
	looks->is_dark = color_lightness(p->colors[0]) < 0.6;
	Rgba lightest = marks[0];
	for (int i = 1; i < count; i++)
		if (color_lightness(marks[i]) > color_lightness(lightest)) lightest = marks[i];
	looks->lit = looks->is_dark ? tint_of(color_mix(lightest, (Rgba){255, 255, 255, 255}, 0.5)) : looks->ground;
	looks->is_filled = looks->r->land_fill != LAND_UNFILLED;
	looks->reach = (int)fmax(js_round(places->finest * 2.5 / places->step), 1);
	find_bands(looks);
	find_lights(looks, m->w);
	bool is_even = looks->r->colors_by == LAND_BY_LINE || looks->r->colors_by == LAND_IN_ONE;
	bool is_lit = looks->light_count > 0 || looks->shining_count > 0;
	looks->line_plain = (is_even || looks->has_own || looks->r->land_fill == LAND_FLAT) && !is_lit;
	looks->land_plain = is_even && !is_lit;
	return looks;
}

Tint air_at(const Looks *looks, const Ridge *line) { return tint_mix(looks->horizon, looks->ground, line->along); }

static Tint hazed(const Looks *looks, const Ridge *line, Tint color) {
	double haze = looks->r->haze;
	return haze > 0 ? tint_mix(color, air_at(looks, line), haze * pow(1 - line->along, 1.3)) : color;
}

static Tint bare_land(const Looks *looks, const Ridge *line, double height) {
	const Ridgelines *r = looks->r;
	if (r->colors_by == LAND_IN_ONE) return looks->last;
	if (r->colors_by == LAND_BY_HEIGHT) return run_at(&looks->all, height / r->peak_line);
	if (r->colors_by == LAND_BY_LINE) return run_at(&looks->all, line->along);
	Tint color = run_at(&looks->below, line->along);
	for (int i = 0; i < r->band_count; i++) {
		double from = looks->bands[i].from;
		/* Snow on filled land thins out: with an edge, each strip's would be a step of its own. */
		if (looks->is_filled) color = tint_mix(color, looks->bands[i].color, smoothly(from - 0.08, from + 0.08, height));
		else if (height > from) color = looks->bands[i].color;
	}
	return color;
}

static Tint bare_line(const Looks *looks, const Ridge *line, double height) {
	if (looks->has_own) return looks->own;
	if (!looks->is_filled) return bare_land(looks, line, height);
	/* Over filled land the line sets each strip off from the one behind it. */
	if (looks->r->land_fill == LAND_FLAT) return looks->ground;
	/* A lit edge, and a darker one where the land is about as light as the light itself. */
	Tint color = bare_land(looks, line, height);
	double off = 0;
	for (int k = 0; k < 3; k++) off = fmax(off, fabs(color.v[k] - looks->lit.v[k]));
	return tint_mix(tint_mix(color, looks->ground, 0.45), tint_mix(color, looks->lit, 0.4), smoothly(40, 110, off));
}

/* The land's own slope, over a little way: a line's trembling isn't lit. */
static double slope_at(const Looks *looks, const Ridge *line, double at) {
	int i = (int)js_round(at), last = looks->places->count;
	int before = i - looks->reach > 0 ? i - looks->reach : 0, after = i + looks->reach < last ? i + looks->reach : last;
	return (line->heights[after] - line->heights[before]) * line->rise / ((after - before) * looks->places->step);
}

static Tint lit(const Looks *looks, const Ridge *line, double at, double height, Tint color) {
	double x = looks->places->xs[0] + at * looks->places->step;
	if (looks->light_count > 0) {
		/* What one light leaves in shade is lit as far as another reaches it. */
		double slope = slope_at(looks, line, at), shade = 0;
		for (int i = 0; i < looks->light_count; i++) {
			const Light *light = &looks->lights[i];
			/* Right under an orb neither side faces it. */
			double from = light->is_orb ? light->strength * clamped((light->at - x) / (looks->shorter * 0.3), -1, 1) : light->strength;
			double way = from > 0 ? 1 : from < 0 ? -1 : 0, towards = clamped(-slope * way * 1.1, -1, 1) * fabs(from);
			shade -= towards;
			if (towards > 0) color = tint_mix(color, light->color, towards * 0.75);
		}
		if (shade > 0) color = tint_mix(color, looks->is_dark ? looks->ground : looks->last, fmin(shade, 1) * 0.8);
	}
	for (int i = 0; i < looks->shining_count; i++) {
		const Shine *orb = &looks->shining[i];
		double wide = orb->size * looks->shorter * 0.5 * (0.35 + line->along * 0.9), off = (x - orb->at) / wide;
		double flat = 1 - clamped(height * 2.2, 0, 0.85);
		color = tint_mix(color, orb->color, exp(-(off * off) * 1.6) * flat * orb->strength);
	}
	return color;
}

Tint land_color(const Looks *looks, const Ridge *line, double height) {
	return hazed(looks, line, bare_land(looks, line, height));
}

Tint lit_land_color(const Looks *looks, const Ridge *line, double at, double height) {
	return hazed(looks, line, lit(looks, line, at, height, bare_land(looks, line, height)));
}

Tint line_color(const Looks *looks, const Ridge *line, double at, double height) {
	return hazed(looks, line, lit(looks, line, at, height, bare_line(looks, line, height)));
}
