/* What the pictures compared with Linjal's don't show: rays that leave no holes, and links that ask for so much
 * that it could take minutes, or gigabytes. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static uint64_t bits(int count, const enum Kind *kinds) {
	uint64_t all = 0;
	for (int i = 0; i < count; i++) all |= (uint64_t)1 << kinds[i];
	return all;
}

static void every_pattern_has_a_style(void) {
	const uint64_t scenes = bits(3, (enum Kind[]){K_CITY, K_PIXEL_LAND, K_BOTANICAL});
	const uint64_t graphic = bits(7, (enum Kind[]){K_OP_ART, K_DITHER, K_INDUSTRIAL, K_HEATMAP, K_ENGRAVING, K_SPECTROGRAM, K_SCANLINES});
	const uint64_t fabric = bits(9, (enum Kind[]){K_BRICKS, K_HERRINGBONE, K_CHEVRONS, K_QUILT, K_PLAID, K_SCALES,
		K_ARCHES, K_WEAVE, K_SASHIKO});
	CHECK(kinds_of_style(STYLE_SCENES) == scenes);
	CHECK(kinds_of_style(STYLE_GRAPHIC) == graphic);
	CHECK(kinds_of_style(STYLE_FABRIC) == fabric);
	CHECK(kinds_of_style(STYLE_ABSTRACT) == (((uint64_t)1 << KIND_COUNT) - 1) - scenes - graphic - fabric);
}

int main(void) {
	every_pattern_has_a_style();
	rays_fill_the_picture();
	keeps_chevrons_few();
	joins_the_finest_dots();
	CHECK_DONE();
}
