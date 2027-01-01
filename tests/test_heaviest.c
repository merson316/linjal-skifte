/* That no link can ask the newer kinds for so much that it takes minutes. */
#include <stdio.h>
#include <time.h>

#include "check.h"
#include "core/pattern.h"
#include "core/scene.h"

/* Flux, Carved, Black hole, Folded, Wireframe, Marbling, Mid-century, Petals and Metro with as much of everything as a link may ask for. */
static void heavy_flux(Flux *f, int which) {
	f->deals_parts = false, f->part_count = 1, f->thickness = 1, f->ghost_count = 6, f->ghost_strength = 1.5, f->slip = 1, f->slip_count = 60;
	f->wear = 1, f->wear_length = 0.1, f->twist = 3, f->wind_strength = 1, f->wind_roughness = 3, f->dust = 1;
	f->parts[0] = USUAL_FLUX_PART, f->parts[0].kind = which % FLUX_KINDS, f->parts[0].lines = 2000, f->parts[0].size = 1;
	f->parts[0].turns = 40, f->parts[0].spread = 360, f->parts[0].bend = 720, f->parts[0].uneven = 1;
}

static void heavy_carved(Carved *c, bool large) {
	c->deals_pillars = false, c->pillar_count = MOST_PILLARS, c->scale = large ? 0.2 : 1, c->winding = 2, c->roughness = c->wear = 1;
	c->wear_size = 0.1, c->shadow_strength = c->shadow_length = c->rim_strength = c->depth = 1, c->bunch_count = 8, c->angularity = 0;
	for (int i = 0; i < MOST_PILLARS; i++) {
		c->pillars[i] = USUAL_PILLAR;
		c->pillars[i].kind = i % PILLAR_KINDS, c->pillars[i].size = large ? 3 : 0.3, c->pillars[i].height = c->pillars[i].ring_count = 8;
	}
}

static void heavy_hole(BlackHole *b, int which, bool large) {
	b->deals_holes = false, b->hole_count = MOST_HOLES, b->drawn_with = which % 5, b->sky = which % HOLE_SKIES, b->ring_count = 80;
	b->sky_strength = b->ring_strength = b->slip = b->ghost_strength = b->noise = b->streaks = 1, b->haze = 2, b->arm_count = 12;
	for (int i = 0; i < MOST_HOLES; i++) {
		b->holes[i] = USUAL_HOLE;
		b->holes[i].size = large ? 3 : 0.3, b->holes[i].x = 0.3 + i * 0.04, b->holes[i].outer = 20, b->holes[i].jet_strength = 3;
	}
}

static void heavy_folded(Folded *d, int which, bool large) {
	d->deals_screens = d->deals_fillings = false, d->screen_count = MOST_SCREENS, d->filling_count = 1, d->echo_count = d->middle_count = 12;
	d->echo_strength = d->wear = d->shake = d->overrun = d->middle_strength = d->misprint = d->taper = 1, d->solidity = large;
	for (int i = 0; i < MOST_SCREENS; i++) {
		d->screens[i] = USUAL_SCREEN;
		d->screens[i].panel_count = 120, d->screens[i].fold = i % FOLD_KINDS, d->screens[i].width = large ? 1 : 5, d->screens[i].height = large ? 0.5 : 4;
	}
	d->fillings[0] = USUAL_FILLING, d->fillings[0].kind = which % FILLING_KINDS, d->fillings[0].share = 1, d->fillings[0].closeness = 8;
}

static void heavy_wires(Wireframe *w, int which, bool large) {
	w->deals_things = false, w->thing_count = MOST_WIRE_THINGS, w->behind = 0.5, w->shade = 1, w->echo_count = 12, w->echo_strength = 1;
	w->wear = w->shake = w->misprint = w->thinning = w->fade = 1, w->burst = w->melt = w->roundness = large, w->outline_width = 8;
	for (int i = 0; i < MOST_WIRE_THINGS; i++) {
		w->things[i] = USUAL_WIRE_THING;
		w->things[i].shape = which % WIRE_SHAPES, w->things[i].line_count = 120, w->things[i].size = large ? 5 : 0.7, w->things[i].form = 1;
	}
}

static void heavy_marbling(Marbling *m, bool large) {
	m->ring_count = 0, m->swirl_count = 80, m->swirl_size = large ? 6 : 1, m->stroke_count = 40, m->stroke_width = large ? 6 : 0.05, m->stir = 3;
	m->speck_count = 600, m->speck_size = large ? 8 : 1, m->rim_strength = m->rim_width = m->relief = m->relief_width = m->unevenness = m->thinning = 1;
	m->comb_gap = 0.15, m->cross_pull = 4, m->comb_sway = 4, m->touch_count = MOST_TOUCHES, m->bleed = large;
	for (int i = 0; i < MOST_TOUCHES; i++) {
		m->touches[i] = USUAL_TOUCH;
		m->touches[i].kind = TOUCH_BLOOM, m->touches[i].parts = 24, m->touches[i].size = large ? 4 : 0.2, m->touches[i].x = i / 32.0;
	}
}

static void heavy_mid_century(MidCentury *c, int which, bool large) {
	c->deals_pieces = c->deals_cuts = false, c->piece_count = MOST_MID_PIECES, c->cut_count = MOST_MID_CUTS, c->band_count = 12, c->blends = which & 2;
	c->wobble = c->ripple = 1, c->ripple_count = 12, c->swirl = 360, c->strip_count = 24, c->strip_slide = 1, c->strip_angle = 45, c->lean = 1;
	for (int i = 0; i < MOST_MID_PIECES; i++) {
		c->pieces[i] = USUAL_MID_PIECE;
		c->pieces[i].shape = which % PIECE_SHAPES, c->pieces[i].size = large ? 3 : 0.3, c->pieces[i].turn = i * 9, c->pieces[i].x = i / 40.0;
		snprintf(c->pieces[i].id, sizeof c->pieces[i].id, "p%d", i);
	}
	for (int i = 0; i < MOST_MID_CUTS; i++) c->cuts[i] = USUAL_MID_CUT, c->cuts[i].turn = i * 30, c->cuts[i].slide = 0.1;
}

static void heavy_petals(Petals *o, bool large) {
	o->bloom_count = MOST_BLOOMS, o->length = large ? 4 : 0.2, o->width = large ? 3 : 0.2, o->depth = o->crease = o->light = o->tide = 1, o->growth = 0;
	for (int i = 0; i < MOST_BLOOMS; i++) o->blooms[i] = (PetalBloom){"b", 0.5, i / 24.0, 8, 0};
}

static void heavy_metro(Metro *o, int which, bool large) {
	o->line_width = large ? 1 : 0.02, o->bundle_gap = 0.02, o->most_together = MOST_TOGETHER, o->togetherness = large, o->loop_count = 4, o->zone_count = 8, o->zone_strength = 1;
	o->line_style = which % 4, o->styled_share = o->station_share = o->name_share = o->train_share = o->glow = 1, o->name_size = large ? 3 : 0.3, o->crossings = o->name_turn = 1;
	o->train_length = 0.5, o->bulge = o->melt = o->slip = o->unravel = o->relief = 1, o->river_count = MOST_METRO_RIVERS, o->deals_hubs = which & 2;
	for (int i = 0; i < MOST_METRO_RIVERS; i++) snprintf(o->rivers[i].id, sizeof o->rivers[i].id, "r%d", i), o->rivers[i].x = i / 6.0, o->rivers[i].y = 0.5, o->rivers[i].width = o->rivers[i].bend = 1;
	o->hub_count = MOST_METRO_HUBS, o->line_count = large ? MOST_METRO_LINES : 0;
	for (int i = 0; i < MOST_METRO_HUBS; i++) snprintf(o->hubs[i].id, sizeof o->hubs[i].id, "h%d", i), o->hubs[i].x = i * 5 % 16 / 15.0, o->hubs[i].y = i / 15.0, o->hubs[i].size = 4, o->hubs[i].is_labelled = true;
	for (int i = 0; i < MOST_METRO_LINES; i++) {
		MetroLine *line = &o->lines[i];
		*line = (MetroLine){.width = 1, .is_loop = true, .hub_count = MOST_METRO_HUBS};
		snprintf(line->id, sizeof line->id, "l%d", i);
		for (int k = 0; k < MOST_METRO_HUBS; k++) line->hubs[k] = (uint8_t)((k * (2 * i + 1) + i) % MOST_METRO_HUBS);
	}
}

/* These kinds' options share their place in a pattern. */
static Pattern heaviest(enum Kind kind, int which) {
	Pattern p = pattern_random_of(1, kind);
	const bool large = which % 2;
	p.count = 800, p.size = 1;
	if (kind == K_FLUX) heavy_flux(&p.flux, which);
	if (kind == K_CARVED) heavy_carved(&p.carved, large), p.variant = which;
	if (kind == K_BLACK_HOLE) heavy_hole(&p.black_hole, which, large);
	if (kind == K_FOLDED) heavy_folded(&p.folded, which, large);
	if (kind == K_WIREFRAME) heavy_wires(&p.wireframe, which, large);
	if (kind == K_MARBLING) heavy_marbling(&p.marbling, large), p.variant = which / 2;
	if (kind == K_MID_CENTURY) heavy_mid_century(&p.mid_century, which, large), p.has_lines = true;
	if (kind == K_PETALS) heavy_petals(&p.petals, large), p.variant = which / 2;
	if (kind == K_METRO) heavy_metro(&p.metro, which, large), p.variant = which / 2;
	return p;
}

static void is_made_in_seconds(enum Kind kind, int count) {
	for (int i = 0; i < count; i++) {
		Pattern p = heaviest(kind, i);
		Arena *arena = arena_new();
		clock_t start = clock();
		Scene scene = scene_make(arena, &p, 1920, 1080);
		double seconds = (double)(clock() - start) / CLOCKS_PER_SEC;
		if (seconds > SLOWEST) printf("%s %d: %.1f s\n", KINDS[kind].name, i, seconds);
		CHECK(scene.count > 0 && seconds <= SLOWEST);
		arena_free(arena);
	}
}

int main(void) {
	is_made_in_seconds(K_FLUX, FLUX_KINDS);
	is_made_in_seconds(K_CARVED, KINDS[K_CARVED].variant_count);
	is_made_in_seconds(K_BLACK_HOLE, 2 * HOLE_SKIES);
	is_made_in_seconds(K_FOLDED, 2 * FILLING_KINDS);
	is_made_in_seconds(K_WIREFRAME, WIRE_SHAPES);
	is_made_in_seconds(K_MARBLING, 2 * MARBLING_STYLES);
	is_made_in_seconds(K_MID_CENTURY, PIECE_SHAPES);
	is_made_in_seconds(K_PETALS, 2 * PETAL_STYLES);
	is_made_in_seconds(K_METRO, 2 * METRO_STYLES);
	CHECK_DONE();
}
