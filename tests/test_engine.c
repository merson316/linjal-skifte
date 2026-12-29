/* What the pictures compared with Linjal's don't show: rays that leave no holes, and links that ask for so much
 * that it could take minutes, or gigabytes. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "check.h"
#include "core/link.h"
#include "core/mesh.h"
#include "core/raster.h"
#include "core/scene.h"

/* How much of the box the cells take up together: 1 if they fill it and none lies on another. */
static double filled(const Pattern *pattern, int percent) {
	double w, h, area = 0;
	Pattern p = layout_of(pattern, percent, 1920, 1080, &w, &h);
	Arena *arena = arena_new();
	Tiling t = mesh_tiling(arena, &p, w, h);
	for (int i = 0; i < t.cells.n; i++) area += poly_area(t.cells.v[i]);
	arena_free(arena);
	return area / (w * h);
}

static void rays_fill_the_picture(void) {
	/* Twisted ones whose outline comes by a corner twice, and straight ones wider than half a turn. */
	const struct { uint32_t seed; int percent; } hard[] = {{2177, 100}, {1675, 100}, {763, 150}, {2362, 200}};
	for (int i = 0; i < 4; i++) {
		Pattern p = pattern_random_of(hard[i].seed, K_RAYS);
		double share = filled(&p, hard[i].percent);
		if (fabs(share - 1) > 0.001) printf("rays %u at %d%%: %.3f\n", hard[i].seed, hard[i].percent, share);
		CHECK(fabs(share - 1) <= 0.001);
	}
	/* As many rays as there are colours without a share. */
	for (int twist = 0; twist < 2; twist++) {
		Pattern p = pattern_random_of(1, K_RAYS);
		p.count = 3;
		p.color_count = p.share_count = 4;
		p.twist = twist * 0.5;
		memcpy(p.shares, (uint8_t[]){0, 0, 0, 5}, 4);
		CHECK(fabs(filled(&p, 100) - 1) <= 0.001);
	}
}

static void keeps_chevrons_few(void) {
	Pattern p = pattern_random_of(1, K_CHEVRONS);
	p.variant = V_UP;
	p.count = 800;
	p.size = 6;
	double w, h;
	Pattern sized = layout_of(&p, 50, 3840, 2160, &w, &h);
	Arena *arena = arena_new();
	int cells = mesh_tiling(arena, &sized, w, h).cells.n;
	if (cells > 50000) printf("chevrons: %d\n", cells);
	CHECK(cells <= 50000 && fabs(filled(&p, 100) - 1) <= 0.001);
	arena_free(arena);
}

/* Dots closer than a pixel are drawn as a line as faint as they'd make it. */
static void joins_the_finest_dots(void) {
	Pattern p = pattern_random_of(1, K_SCALES);
	p.has_lines = true;
	p.line = L_DOTTED;
	p.line_width = 0.1;
	p.finish.gap_scale = 0.25;
	Arena *arena = arena_new();
	Scene scene = scene_make(arena, &p, 1920, 1080);
	int lines = 0;
	for (int i = 0; i < scene.count; i++) {
		const Item *item = &scene.items[i];
		if (item->type != I_LINE) continue;
		lines++;
		CHECK(item->dash == 0 || item->dash + item->gap >= 1);
		CHECK(item->opacity > 0 && item->opacity <= 1);
	}
	CHECK(lines > 0);
	arena_free(arena);
}

/* Halves of squares lap a hair: they'd take from each other there if some ran the other way round. */
static void halves_run_one_way(void) {
	Pattern p = pattern_random_of(1, K_DITHER);
	p.mark = M_HALF;
	Arena *arena = arena_new();
	Scene scene = scene_make(arena, &p, 1920, 1080);
	int halves = 0, back = 0;
	for (int i = 1; i < scene.count; i++)
		for (int k = 0; scene.items[i].type == I_FILL && k < scene.items[i].shape.n; k++)
			halves++, back += poly_signed_area(scene.items[i].shape.v[k]) < 0;
	CHECK(halves > 20 && back == 0);
	arena_free(arena);
}

/* A link of as many figures as there can be, in the finest lines and the shortest pieces, is still drawn in seconds. */
static void splits_no_colour_for_ever(void) {
	Pattern p = pattern_random_of(1, K_SPLIT_COLOR);
	SplitColor *s = &p.split;
	s->deals_figures = false, s->own_count = MOST_SPLIT_FIGURES;
	s->loose_share = 1, s->piece_length = 0.3, s->piece_loss = 0, s->turn_lag = 5, s->slip_distance = 1, s->slip_count = 40;
	for (int i = 0; i < MOST_SPLIT_FIGURES; i++) {
		s->figures[i] = USUAL_SPLIT_FIGURE;
		s->figures[i].figure = SPLIT_RING + i % (SPLIT_KINDS - 1);
		s->figures[i].line_scale = 0.2;
	}
	p.size = 4;
	for (int style = SPLIT_SCRIBBLE; style <= SPLIT_MESH; style++) {
		p.variant = style;
		Arena *arena = arena_new();
		clock_t start = clock();
		Scene scene = scene_make(arena, &p, 1920, 1080);
		double seconds = (double)(clock() - start) / CLOCKS_PER_SEC;
		if (seconds > SLOWEST) printf("split colour %d: %.1f s\n", style, seconds);
		CHECK(scene.count > 1 && seconds <= SLOWEST);
		arena_free(arena);
	}
}

/* As many pieces of glass as there can be, each with all its copies and as large as can be, is still drawn in seconds. */
static void lights_no_glass_for_ever(void) {
	Pattern p = pattern_random_of(1, K_GLASS_LIGHTS);
	GlassLights *g = &p.glass_lights;
	g->deals_pieces = false, g->piece_count = MOST_GLASS_PIECES;
	g->trail_count = 8, g->trail_step = 0.1, g->echo_count = MOST_GLASS_ECHOES, g->glow = 1, g->film = 1, g->spark_amount = 1, g->scale = 1.6;
	for (int i = 0; i < MOST_GLASS_PIECES; i++) {
		g->pieces[i] = USUAL_GLASS_PIECE;
		g->pieces[i].shape = 1 + i % GLASS_SHAPES;
		g->pieces[i].size = 3;
	}
	Arena *arena = arena_new();
	clock_t start = clock();
	Scene scene = scene_make(arena, &p, 1920, 1080);
	double seconds = (double)(clock() - start) / CLOCKS_PER_SEC;
	if (seconds > SLOWEST) printf("glass lights: %.1f s\n", seconds);
	CHECK(scene.count > 10000 && seconds <= SLOWEST);
	arena_free(arena);
}

/* As many busts as there can be scenes, in the smallest characters, are still drawn in seconds. */
static void types_nothing_for_ever(void) {
	Pattern p = pattern_random_of(1, K_ASCII);
	Ascii *a = &p.ascii;
	a->deals_scenes = false, a->scene_count = MOST_ASCII_SCENES;
	a->edge_strength = 1, a->swell = 2, a->color_by = COLORED_CHANCE, a->dust = 1;
	for (int i = 0; i < MOST_ASCII_SCENES; i++) {
		a->scenes[i] = USUAL_ASCII_PART;
		a->scenes[i].scene = ASCII_HEAD;
		a->scenes[i].size = 0.5 + i * 0.1;
	}
	p.size = 2;
	Arena *arena = arena_new();
	clock_t start = clock();
	Scene scene = scene_make(arena, &p, 1920, 1080);
	double seconds = (double)(clock() - start) / CLOCKS_PER_SEC;
	if (seconds > SLOWEST) printf("ascii: %.1f s\n", seconds);
	int typed = 0;
	for (int i = 0; i < scene.count; i++) typed += scene.items[i].mark == M_CHARACTER ? scene.items[i].spot_count : 0;
	CHECK(typed > 20000 && typed < 27000 && seconds <= SLOWEST);
	arena_free(arena);
}

/* Every set in both weights has characters that ink something and stay by their cell, the darker sets' last more than their first. */
static void every_character_is_drawn(void) {
	for (int set = 0; set < ASCII_SETS; set++)
		for (int bold = 0; bold < 2; bold++) {
			Pattern p = pattern_random_of(1, K_ASCII);
			p.variant = ASCII_CLOUDS;
			p.ascii.characters = set, p.ascii.is_bold = bold, p.ascii.picked_by = PICKED_CHANCE, p.ascii.dust = 1;
			Arena *arena = arena_new();
			Scene scene = scene_make(arena, &p, 1920, 1080);
			double least = INFINITY, most = 0, reach = 0;
			for (int i = 0; i < scene.count; i++) {
				const Item *item = &scene.items[i];
				if (item->mark != M_CHARACTER) continue;
				double ink = 0;
				for (int k = 0; k < item->shape.n; k++) {
					ink += poly_signed_area(item->shape.v[k]);
					for (int at = 0; at < item->shape.v[k].n; at++)
						reach = fmax(reach, fmax(fabs(item->shape.v[k].p[at].x), fabs(item->shape.v[k].p[at].y)) / item->size);
				}
				ink = fabs(ink) / (item->size * item->size);
				least = fmin(least, ink), most = fmax(most, ink);
			}
			CHECK(least > 0.01 && most <= 0.6 + 1e-9 && reach > 0.1 && reach < 0.6);
			arena_free(arena);
		}
}

/* As many cards as there can be, each full, bent, with as many echoes as a link may have and another instrument under it, are still drawn in seconds. */
static void reads_nothing_for_ever(void) {
	for (int instrument = 0; instrument < INSTRUMENTS; instrument++) {
		Pattern p = pattern_random_of(1, K_READOUTS);
		Readouts *r = &p.readouts;
		r->deals_cards = false, r->card_count = MOST_CARDS;
		r->detail = r->overlap = r->wobble = r->stepped = r->bulge = r->grid_strength = 1, r->captions = 0, r->echo_count = 2, r->echo_step = 0.05, r->zoom = 1;
		for (int i = 0; i < MOST_CARDS; i++) {
			r->cards[i] = USUAL_CARD;
			r->cards[i].instrument = instrument, r->cards[i].reading = i;
			r->cards[i].x = r->cards[i].y = 0.5, r->cards[i].width = r->cards[i].height = 1;
		}
		Arena *arena = arena_new();
		clock_t start = clock();
		Scene scene = scene_make(arena, &p, 1920, 1080);
		double seconds = (double)(clock() - start) / CLOCKS_PER_SEC;
		if (seconds > SLOWEST) printf("readouts %d: %.1f s\n", instrument, seconds);
		CHECK(scene.count > 2 && seconds <= SLOWEST);
		arena_free(arena);
	}
}

/* Nor cards so thin that each has a great many marks, from a link or dealt. */
static void reads_no_slivers_for_ever(void) {
	for (int i = 0; i < 2 * INSTRUMENTS; i++) {
		Pattern p = pattern_random_of(1, K_READOUTS);
		Readouts *r = &p.readouts;
		r->deals_cards = i % 2, r->instrument = i / 2 + 1, r->card_count = i % 2 ? 0 : MOST_CARDS;
		p.variant = V_CARD_STRIP, p.count = 100;
		r->detail = r->overlap = r->zoom = 1, r->captions = r->gap = r->padding = 0, r->echo_count = 12;
		for (int k = 0; k < r->card_count; k++) {
			r->cards[k] = USUAL_CARD;
			r->cards[k].instrument = i / 2, r->cards[k].reading = k, r->cards[k].width = 2, r->cards[k].height = 0.03;
		}
		Arena *arena = arena_new();
		Scene scene = scene_make(arena, &p, 1920, 1080);
		double marks = 0;
		for (int k = 0; k < scene.count; k++) marks += scene.items[k].spot_count;
		if (marks > 12e6) printf("slivers of %d: %.0f marks\n", i / 2, marks);
		CHECK(scene.count > 1 && marks <= 12e6);
		arena_free(arena);
	}
}

/* As many figures with copies as a link may have, as large and as bent as can be, are still drawn in seconds. */
static void figures_nothing_for_ever(void) {
	for (int i = 0; i < 2 * FIGURE_KINDS; i++) {
		Pattern p = pattern_random_of(1, K_FIGURES);
		Figures *f = &p.figures;
		f->deals_cards = i % 2, f->card_count = MOST_FIGURE_CARDS, p.count = 100, p.variant = i / 2, f->layout = 1;
		f->density = f->bend = f->swell = f->wobble = f->stepped = f->bulge = f->sliced = 1, f->twist = 2, f->hole = 0, f->lobe_count = 24, f->slice_count = 40;
		f->copy_count = i % 2 ? 12 : 1, f->copy_scale = i % 2 ? 1.6 : 1, f->gap = f->padding = 0, f->size = 4;
		for (int k = 0; k < MOST_FIGURE_CARDS; k++) {
			f->cards[k] = USUAL_FIGURE_CARD;
			f->cards[k].figure = i / 2, f->cards[k].reading = k, f->cards[k].width = f->cards[k].height = 1, f->cards[k].size = 4;
		}
		Arena *arena = arena_new();
		clock_t start = clock();
		Scene scene = scene_make(arena, &p, 1920, 1080);
		double seconds = (double)(clock() - start) / CLOCKS_PER_SEC;
		if (seconds > SLOWEST) printf("figure %d: %.1f s\n", i, seconds);
		CHECK(scene.count > 1 && seconds <= SLOWEST);
		arena_free(arena);
	}
}

/* Nor do the thickest reef and the busiest maps that a link may ask for. */
static void grows_and_maps_nothing_for_ever(void) {
	for (int i = 0; i < 13 + 2 * MAP_STYLES; i++) {
		const bool is_coral = i < 13, is_small = i % 2;
		Pattern p = pattern_random_of(1, is_coral ? K_CORAL : K_MAP);
		p.variant = is_coral ? i : (i - 13) / 2, p.has_lines = true, p.count = 100, p.size = is_coral ? 1 : is_small ? 10 : 300;
		if (is_coral) {
			Coral *c = &p.coral;
			c->grown = 1, c->reach = 1.5, c->crowding = 1, c->growth_bias = 0, c->current = 1, c->layer_count = 9, c->layer_gap = 0.02;
			c->bristle_length = 3, c->bristle_spacing = 1, c->relief = c->ripple = 1, c->sway = 3, c->mirror = 3, c->inset = -0.5, c->fatness = 1;
		} else {
			Map *m = &p.map;
			for (int k = 0; k < MAP_SHARES; k++) m->shares[k] = 2;
			m->rain = m->roughness = m->terraces = m->swirl = m->lift = m->clouds = m->folds = m->misprint = 1;
			m->sea_level = -0.3, m->letter_size = 0.4, m->grid_spacing = 0.25, m->has_frame = true, p.finish.heavy_every = 1;
			for (m->piece_count = 0; m->piece_count < MOST_MAP_PIECES; m->piece_count++)
				m->pieces[m->piece_count] = (MapPiece){.kind = m->piece_count % 12, .x = 0.5, .y = 0.5, .size = 0.6, .height = 1};
		}
		Arena *arena = arena_new();
		clock_t start = clock();
		Scene scene = scene_make(arena, &p, 1920, 1080);
		double seconds = (double)(clock() - start) / CLOCKS_PER_SEC;
		if (seconds > SLOWEST) printf("coral or map %d: %.1f s\n", i, seconds);
		CHECK(scene.count > 1 && seconds <= SLOWEST);
		arena_free(arena);
	}
}

static uint64_t bits(int count, const enum Kind *kinds) {
	uint64_t all = 0;
	for (int i = 0; i < count; i++) all |= (uint64_t)1 << kinds[i];
	return all;
}

static void every_pattern_has_a_style(void) {
	const uint64_t scenes = bits(4, (enum Kind[]){K_CITY, K_PIXEL_LAND, K_BOTANICAL, K_BLACK_HOLE});
	const uint64_t graphic = bits(14, (enum Kind[]){K_OP_ART, K_DITHER, K_INDUSTRIAL, K_HEATMAP, K_ENGRAVING, K_SPECTROGRAM, K_SCANLINES, K_SPLIT_COLOR, K_ASCII, K_READOUTS, K_FIGURES, K_CIRCUIT, K_MAP,
		K_WIREFRAME});
	const uint64_t fabric = bits(9, (enum Kind[]){K_BRICKS, K_HERRINGBONE, K_CHEVRONS, K_QUILT, K_PLAID, K_SCALES,
		K_ARCHES, K_WEAVE, K_SASHIKO});
	CHECK(kinds_of_style(STYLE_SCENES) == scenes);
	CHECK(kinds_of_style(STYLE_GRAPHIC) == graphic);
	CHECK(kinds_of_style(STYLE_FABRIC) == fabric);
	CHECK(kinds_of_style(STYLE_ABSTRACT) == (((uint64_t)1 << KIND_COUNT) - 1) - scenes - graphic - fabric);
}

int main(void) {
	every_pattern_has_a_style();
	halves_run_one_way();
	splits_no_colour_for_ever();
	lights_no_glass_for_ever();
	types_nothing_for_ever();
	every_character_is_drawn();
	reads_nothing_for_ever();
	reads_no_slivers_for_ever();
	figures_nothing_for_ever();
	grows_and_maps_nothing_for_ever();
	rays_fill_the_picture();
	keeps_chevrons_few();
	joins_the_finest_dots();
	CHECK_DONE();
}
