#include <string.h>

#include "engraving_parts.h"

/* Engraving: a picture of solid, lit things made only of lines, as an old steel or copper plate is. Linjal's
 * patternEngraving.ts; engraving_parts.h says which file does what. */

#define MOST_LINES 440.0  /* how fine lines go: so many across a square as large as the picture, however large that is */
#define LEAST_ROUND 0.35 /* the least way round for a light near the picture's middle, in shares of half the picture */

/* Halves go up, also those a last digit short of one. */
static double hundredths(double value) { return js_round(value * 100 + HAIR) / 100; }

static void add_lights(Plate *plate) {
	const int style = plate->m->p->variant;
	const double gone = style == ENGRAVING_SPHERES || style == ENGRAVING_SHELLS ? TAU * plate->flow : 0, c = cos(gone), s = sin(gone);
	for (int i = 0; i < plate->e->light_count; i++) {
		const EngravedLight *own = &plate->e->lights[i];
		/* Round the picture's middle, as wide as the picture is, so shadows swing all the way round: or round a place
		 * beside it, for one so near the middle that it would hardly move. */
		const double ax = own->x * 2 - 1, ay = own->y * 2 - 1, far = hypot(ax, ay), on = fmax(far, LEAST_ROUND);
		const double ux = far > 0 ? ax / far * on : 0, uy = far > 0 ? ay / far * on : -on;
		plate->lights[plate->light_count++] = (Light){plate->w * own->x + (ux * c - uy * s - ux) * plate->w / 2,
			plate->h * own->y + (ux * s + uy * c - uy) * plate->h / 2, own->height * plate->unit, own->strength};
	}
}

/* How far an edge is turned from the lights, and so how wide it is, in line spacings: a hair in the light, and it swells
 * into the dark. */
void outline_add(const Press *press, Spot at, Spot facing, double swell) {
	const Plate *plate = press->plate;
	double lit = 0;
	for (int i = 0; i < plate->light_count; i++) {
		const Light *light = &plate->lights[i];
		const double dx = light->x - at.x, dy = light->y - at.y, dz = light->z - at.z, far = sqrt(dx * dx + dy * dy + dz * dz);
		lit += (dx * facing.x + dy * facing.y + dz * facing.z) / (far > 0 ? far : 1) * light->strength;
	}
	const double turned = clamp(0.55 - lit * 0.9, 0, 1), shade = plate->is_pale ? 1 - turned : turned;
	const double width = plate->e->outline_strength * plate->size * swell * (0.07 + 0.42 * shade * shade * (3 - 2 * shade));
	cut_add(press->plate, (Place){at.x, at.y, width, at.z + 0.5, 0, 1});
}

/* Where lines of a hatch are gathered that are printed in one ink. */
static Ink *ink_of(Plate *plate, int hatch, double tone) {
	const double own = plate->e->hatches[hatch].tone;
	const Rgba color = mark_ramp(plate->m->p, own != 0 ? own : tone);
	Ink *ink = plate->inks;
	while (ink < plate->inks + plate->ink_count && (ink->hatch != hatch || memcmp(&ink->color, &color, sizeof color))) ink++;
	if (ink == plate->inks + plate->ink_count) {
		plate->ink_count++;
		ink->hatch = hatch;
		ink->color = color;
	}
	return ink;
}

/* Every line of one ink, each knot with its share of the widest line's width. */
static void print_ink(Maker *m, const Ink *ink) {
	double widest = 0.1;
	int most = 1;
	for (int i = 0; i < ink->knot_count; i++) widest = fmax(widest, ink->knots[i].width);
	widest = hundredths(widest + 0.005);
	for (int i = 0, from = 0; i < ink->count; from = ink->ends[i++])
		if (ink->ends[i] - from > most) most = ink->ends[i] - from;
	Arena *kept = arena_new();
	Curve *curves = arena_alloc(kept, (size_t)most * sizeof(Curve));
	double *shares = arena_alloc(kept, (size_t)most * sizeof(double));
	Item *item = NULL;
	Arena *scratch = arena_new();
	for (int i = 0, from = 0; i < ink->count; from = ink->ends[i++]) {
		const int count = ink->ends[i] - from;
		for (int k = 0; k < count; k++) {
			const Knot *knot = &ink->knots[from + k];
			const Vec at = {hundredths(clamp(knot->at.x, 0, m->w)), hundredths(clamp(knot->at.y, 0, m->h))};
			shares[k] = js_round(fmin(knot->width / widest, 1) * 1e4 + HAIR) / 1e4;
			curves[k].p[0] = at;
			curves[k].p[1] = (Vec){at.x + hundredths(knot->out.x), at.y + hundredths(knot->out.y)};
			if (k == 0) continue;
			curves[k - 1].p[2] = (Vec){at.x + hundredths(knot->into.x), at.y + hundredths(knot->into.y)};
			curves[k - 1].p[3] = at;
		}
		if (!item) item = add_item(m, I_FILL, ink->color);
		add_strand(m, scratch, item, &(Strand){.curves = curves, .shares = shares, .count = count - 1}, widest / 2, CAP_BUTT, false);
		if (i % 64 < 63) continue;
		arena_free(scratch);
		scratch = arena_new();
	}
	arena_free(scratch);
	arena_free(kept);
}

/* One hatch, laid over all there is. */
static void lay_hatch(Plate *plate, int which, const Lit *lit, const Drape *cloth, const Sea *sea) {
	const Engraving *e = plate->e;
	const EngravedHatch *own = &e->hatches[which];
	const Hatch hatch = {plate->size * own->spacing, own->weight * e->line_strength, own->starts_at, 0.02 + e->flicks * 0.22};
	const double angle = radians(own->angle);
	const Press ground = {.plate = plate, .hatch = &hatch, .dx = own->shift_x * plate->size, .dy = own->shift_y * plate->size,
		.has_forms = true, .over = 0.6, .to = 0.3};
	Press press = ground;
	if (cloth || sea || (which == 0 && plate->light_count > 0)) press.ink = ink_of(plate, which, 0);
	if (cloth) drape_cut(&press, cloth, angle);
	if (sea) {
		press.sea = sea;
		press.is_water = true;
		sea_cut(&press, sea, angle);
		press.sea = NULL;
		press.is_water = false;
		if (which == 0 && e->outline_strength > 0) sea_crests(&press, sea, e->outline_strength * plate->size * (plate->is_pale ? 0.16 : 0.3));
		press.sea = sea;
	}
	if (plate->is_outdoors && plate->light_count > 0 && which == 0) {
		sky_cut(&press, horizon_of(plate));
		/* On a dark ground the light itself is what there's most ink on: rings close together. */
		for (int i = 0; plate->is_pale && i < plate->light_count; i++) disk_cut(&press, &plate->lights[i]);
	}
	for (int k = 0; k < plate->form_count; k++) {
		Form *form = &plate->forms[k];
		press = ground;
		press.ink = ink_of(plate, which, form->own->tone);
		press.but = press.ends = form->heap ? form : NULL;
		form_cut(&press, form, &lit[k], form->turn + angle);
		if (which > 0 || e->outline_strength == 0) continue;
		press.outlined = form;
		press.ends = NULL;
		press.over = 1.6, press.to = 0;
		press.shortest = plate->size;
		form_outline(&press, form);
	}
}

void add_engraving(Maker *m) {
	const Pattern *p = m->p;
	const Engraving *e = &p->engraving;
	add_backdrop(m);
	Arena *arena = arena_new();
	Plate *plate = arena_alloc(arena, sizeof(Plate));
	*plate = (Plate){.m = m, .e = e, .arena = arena, .w = m->w, .h = m->h, .unit = fmin(m->w, m->h), .seed = p->seed};
	plate->work = arena_alloc(arena, sizeof(double));
	plate->size = fmax(p->size, sqrt(m->w * m->h) / MOST_LINES);
	/* A whole turn is no turn: the same lines, not only the same picture. */
	const double turned = p->finish.flow_shift - floor(p->finish.flow_shift + HAIR);
	plate->flow = turned < HAIR ? 0 : turned;
	plate->is_pale = color_lightness(mark_colors(p)[0]) > color_lightness(p->colors[0]);
	plate->is_outdoors = p->variant == ENGRAVING_CLOUDS || p->variant == ENGRAVING_SEA;
	add_lights(plate);
	double widest = 1;
	for (int i = 0; i < e->hatch_count; i++) widest = fmax(widest, e->hatches[i].spacing);
	plate->forms = arena_alloc(arena, (size_t)(e->form_count + 1) * sizeof(Form));
	Lit *lit = arena_alloc(arena, (size_t)(e->form_count + 1) * sizeof(Lit));
	for (int i = 0; i < e->form_count; i++) {
		plate->forms[i] = form_make(plate, &e->forms[i]);
		plate->shade_count += plate->forms[i].shade_count;
		cover_make(plate, &plate->forms[i], plate->size * widest);
	}
	plate->form_count = e->form_count;
	for (int i = 0; i < e->form_count; i++) lit[i] = lit_form(plate, &plate->forms[i]);
	Drape cloth;
	if (!plate->is_outdoors) cloth = drape_make(plate);
	const Sea *sea = p->variant == ENGRAVING_SEA ? sea_make(plate) : NULL;
	for (int i = 0; i < e->hatch_count; i++) lay_hatch(plate, i, lit, plate->is_outdoors ? NULL : &cloth, sea);
	for (const Ink *ink = plate->inks; ink < plate->inks + plate->ink_count; ink++) print_ink(m, ink);
	arena_free(arena);
}
