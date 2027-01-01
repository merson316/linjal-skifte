/* Which random patterns look out of place as a wallpaper, by what was marked by hand: 4,000 wallpapers good or bad, and then what
 * was found of each kind right or wrong (docs/following-linjal.md). */
#include <math.h>
#include <stdlib.h>

#include "color.h"
#include "midcentury_parts.h"
#include "scanlines_parts.h"
#include "worth.h"

static double light(Rgba c) { return (0.299 * c.r + 0.587 * c.g + 0.114 * c.b) / 255; }
static double ground(const Pattern *p) { return light(p->colors[0]); }

static bool is_middle(double at) { return fabs(at - 0.5) < 0.005; }
static bool has_dashes(const Pattern *p, double width) { return p->has_lines && p->line == L_DASHED && p->line_width >= width; }

/* The greatest part that one colour has of the whole. */
static double leading(const Pattern *p) {
	double most = 0;
	for (int i = 0; i < p->share_count; i++) most = fmax(most, pattern_share(p, i));
	return most;
}

/* How much there is of things strewn over an empty ground. */
static double strewn(const Pattern *p) { return p->count * p->size * p->size; }

/* Whether its colours go round the very middle, as a glow or a dark hole. Most of those were marked bad, and hardly any that
 * are to one side. */
static bool glows_from_middle(const Pattern *p) {
	return KINDS[p->kind].family == F_MESH && p->coloring == C_GRADIENT && p->shape == G_RADIAL && is_middle(p->center_x) && is_middle(p->center_y);
}

/* Shades of one colour, as of wood. */
static bool is_alike(const Pattern *p) {
	const Rgba a = p->colors[0];
	for (int i = 1; i < p->color_count; i++) {
		const Rgba b = p->colors[i];
		if (abs(a.r - b.r) > 50 || abs(a.g - b.g) > 50 || abs(a.b - b.b) > 50) return false;
	}
	return true;
}

static bool odd_mosaic(const Pattern *p) {
	const bool palette = p->coloring == C_PALETTE, tiled = p->coloring == C_TILED;
	/* A spiral shows more than the cells that it's made of. */
	if (p->coloring == C_GRADIENT && p->shape == G_SPIRAL && p->kind != K_STRIPES && p->kind != K_RAYS) return true;
	/* One pale colour runs out into blank paper, unless lines hold it. */
	if (p->coloring == C_FACETS && p->kind != K_STRIPES && !p->has_lines && ground(p) > 0.8) return true;
	switch (p->kind) {
	case K_TRIANGLES:
		if (glows_from_middle(p) || (has_dashes(p, 3) && p->size < 40)) return true;
		/* fall through */
	case K_SHARDS: return palette && !p->has_lines && leading(p) >= 0.5; /* the rest are scraps on a plain ground */
	case K_SPLINTERS:
		if (glows_from_middle(p)) return true;
		/* fall through */
	case K_CELLS: return palette && !p->has_lines; /* camouflage */
	case K_CUBES: return has_dashes(p, 2) && p->size < 50;
	case K_QUILT: return glows_from_middle(p) || (has_dashes(p, 2) && p->size < 40);
	case K_SQUARES: return glows_from_middle(p) || palette || tiled;
	case K_HEXAGONS: return tiled || (palette && leading(p) >= 0.5);
	case K_STRIPES: return palette && p->has_lines && p->line != L_SOLID && p->line_width >= 2;
	case K_RAYS: return fabs(p->twist) >= 0.9 || has_dashes(p, 3) || (palette && p->count <= 10 && fabs(p->twist) < 0.1);
	case K_BRICKS: return glows_from_middle(p) || (palette && !p->has_lines) || (tiled && (p->size < 33 || p->variant != V_RUNNING));
	case K_HERRINGBONE: return glows_from_middle(p) || (palette && !(p->has_lines && is_alike(p))) || tiled;
	case K_PENROSE: return tiled || (p->coloring == C_GRADIENT && p->has_lines && p->line == L_SOLID && p->line_width >= 3 && p->size < 55);
	default: return false;
	}
}

/* Waves, ridges and steps that are few and steep, or narrow and tall. */
static bool odd_layers(const Pattern *p) {
	const double steep = p->height / p->size;
	const bool lines = p->variant == V_LINES;
	if (p->kind == K_STEPS) return steep > (lines ? 0.016 : 0.02) || (lines && ground(p) > 0.35 && ground(p) < 0.85);
	if (lines) return p->kind == K_PEAKS && steep > 0.0125;
	return p->height > p->count * 0.163 || steep > (p->count < 6 ? 0.012 : 0.015);
}

static bool odd_ascii(const Pattern *p) {
	const Ascii *a = &p->ascii;
	switch (p->variant) {
	case ASCII_LAVA: return true;
	case ASCII_TUNNEL: return a->picked_by == PICKED_CHANCE || a->color_by != COLORED_BRIGHTNESS || a->characters == TYPED_BLOCKS || a->mirror_count > 0;
	case ASCII_RAIN:
	case ASCII_CLOUDS:
	case ASCII_RIPPLES:
	case ASCII_GALAXY: return a->mirror_count > 0;
	case ASCII_HEART:
		if (ground(p) > 0.5) return true;
		break;
	default: break;
	}
	const bool tall = p->variant == ASCII_HEAD || p->variant == ASCII_HEART, wide = p->variant == ASCII_CUBE || p->variant == ASCII_LINKS;
	return a->mirror_count > 0 || fabs(a->twist) > 0.5 || a->wave > 0.4 || a->loss > 0 || ((tall || wide) && p->center_y < (tall ? 0.35 : 0.3));
}

static bool odd_coral(const Pattern *p) {
	const Coral *c = &p->coral;
	const int v = p->variant;
	const bool group = v == CORAL_COLONY || v == CORAL_BEADS;
	return (c->grows_at == GROWS_IN_PATCHES && (group || v == CORAL_FRAME || v == CORAL_REEF || v == CORAL_RING || v == CORAL_HEART)) ||
		(v == CORAL_REEF && fabs(c->twist) > 0.3) || (c->grown < 0.55 && group) || (v == CORAL_HEART && fabs(p->angle) >= 90 && !c->mirror) ||
		(c->current > 0 && v != CORAL_RIPPLES) || c->boxiness > 0.85 || (c->mirror && (group || v == CORAL_REEF)) ||
		(c->fatness < -0.65 && c->crowding > 0.8 && !group && v != CORAL_RIPPLES && v != CORAL_FRAME && v != CORAL_POLYPS);
}

static bool odd_dither(const Pattern *p) {
	const Dither *d = &p->dither;
	if (p->mark == M_SPLIT) return true;
	switch (p->variant) {
	case V_SPIRAL: return (d->warp < 0.1 && p->count >= 4) || (d->warp > 0.4 && p->count >= 5) || (d->glitch > 0.12 && p->mark != M_HALF);
	case V_RIPPLES: return d->glitch > 0.12 && p->mark != M_HALF;
	case V_BALLS: return d->warp > 0.3 || (d->inverts && d->edge_fade > 0.3);
	case V_SEA: return d->warp < 0.2 && p->count >= 6;
	default: return false;
	}
}

static bool odd_land(const Pattern *p) {
	const Ridgelines *r = &p->ridgelines;
	if (r->room_beside >= 0.1) return true; /* a slab of land with nothing on either side */
	if (p->variant == LAND_ISLANDS && r->spread < 0.4) return true;
	if (p->variant == LAND_MASSIF && r->land_fill == LAND_UNFILLED && r->sharpness > 0.55 && r->tremble > 0.1) return true;
	if (p->variant == LAND_RANGE && r->land_fill == LAND_UNFILLED && p->line != L_SOLID && r->sharpness > 0.65 && r->tremble > 0.1) return true;
	return r->land_fill == LAND_FLAT && p->color_count == 2 && ground(p) > 0.7 && light(p->colors[1]) < 0.3 && p->finish.line_opacity == 0 &&
		p->variant != LAND_DUNES && p->variant != LAND_MASSIF;
}

static bool odd_marbling(const Pattern *p) {
	const Marbling *m = &p->marbling;
	const double paint = strewn(p) * (1 - m->bare_share);
	if (m->sliced > 0) return true;
	switch (p->variant) {
	case WHIRL:
	case HEARTS:
	case BLOOMS:
	case AGATE: return true;
	case NONPAREIL: return m->comb_gap < 0.45;
	case BOUQUET:
	case COMBED:
	case MARBLED_CHEVRONS:
	case CURLS: return false;
	case MARBLED_WAVES:
		if (paint < 520000) return true;
		break;
	case RINGS_ON_WATER:
		if (paint < 215000) return true;
		break;
	default: break;
	}
	return m->fold_strength > 0 && ground(p) > 0.6;
}

static bool odd_hole(const Pattern *p) {
	const BlackHole *b = &p->black_hole;
	const int v = p->variant;
	return (b->sky >= HOLE_STRIPES && b->sky <= HOLE_CHECKS) || b->lost_rows > 0 || b->slip > 0 || (v == HOLE_LENS && b->sky_scale > 1.35) ||
		(b->coloring == HOLE_BY_SIDE && p->coloring != C_GRADIENT && (b->drawn_with == HOLE_SCAN || b->drawn_with == HOLE_DOTS) &&
			(v == HOLE_SWARM || v == HOLE_STORM || v == HOLE_TORN));
}

static bool odd_weave(const Pattern *p) {
	const Weave *w = &p->weave;
	const bool turns = p->variant == WEAVE_HERRINGBONE || p->variant == WEAVE_DIAMOND;
	return (w->warp_order == ORDER_FADE && turns) || (w->warp_order == ORDER_SINGLE && w->streaks_count && w->streaks[0].share > 0) ||
		(w->warp_order == ORDER_MIXED && (turns || p->variant == WEAVE_TWILL) && p->size < 36 && p->angle != 0 && !w->splits_colors);
}

/* All but grey. */
static bool is_dull(Rgba c) { return fmax(fmax(c.r, c.g), c.b) - fmin(fmin(c.r, c.g), c.b) < 90; }

static bool odd_glass(const Pattern *p) {
	if (ground(p) <= 0.5) return false;
	for (int i = 0; i < p->color_count; i++)
		if (!is_dull(p->colors[i])) return false;
	return true;
}

/* Ink that's hardly to be told from what's behind it, both dark or both light. */
static bool is_faint(const Pattern *p, double least, double dark, double pale) {
	const double a = ground(p), b = light(p->colors[1]);
	return fabs(a - b) < least && (fmax(a, b) < dark || fmin(a, b) > pale);
}

static bool odd_wires(const Pattern *p) {
	const Wireframe *w = &p->wireframe;
	const int v = p->variant;
	const bool many = v == WIRE_NESTED || v == WIRE_SWARM || v == WIRE_PLANET || v == WIRE_RINGED || v == WIRE_GYROSCOPE || v == WIRE_ROWS;
	return (w->burst > 0 && (v == WIRE_NESTED || v == WIRE_RIPPLING || (v == WIRE_KNOTTED && w->burst > 0.5))) ||
		(v == WIRE_RIPPLING && w->outline_width > 2) || (w->colored_by == WIRE_BY_THING && p->coloring != C_GRADIENT && !many && is_faint(p, 0.2, 0.4, 0.78));
}

static bool rolls_a_ball(const Pattern *p) {
	ScreenPicture dealt[MOST_DEALT];
	for (int i = scanlines_deal(p, dealt); i--;)
		if (dealt[i].kind == SHOWN_BALL) return true;
	return false;
}

/* Cut into strips, melted, or with bands that no longer follow their shape: what's in order has the most to lose by it. */
static bool odd_mid_century(const Pattern *p) {
	const MidCentury *c = &p->mid_century;
	if (c->strip_slide != 0) return true;
	switch (p->variant) {
	case MID_ARCHES: return c->band_turn != 0 || !mid_century_has_row(p);
	case MID_RIBBONS: return c->band_turn != 0;
	case MID_TOTEM: return c->band_turn != 0 || c->swirl != 0 || (c->wobble > 0 && p->count > 5);
	case MID_MIX: return c->swirl != 0 || p->color_count == 2;
	case MID_ATOMIC: return c->swirl != 0 || c->band_count > 1 || p->color_count == 2;
	default: return false;
	}
}

/* A few blooms of which the one in front is seen through; and coloured arms that come apart into a chequerboard further out, as
 * there are too few of them for how large the petals are and how far off the furthest corner is. */
static bool odd_petals(const Pattern *p) {
	const Petals *o = &p->petals;
	const int v = p->variant;
	if (o->bloom_count > 1) {
		const double covers = o->length * o->width;
		return (v == PETALS_SUNFLOWER && covers < 1.1) || ((v == PETALS_BEADS || v == PETALS_MOSAIC) && covers < 1.2 && (ground(p) > 0.5 || o->colors_by == PETALS_SPIRALS));
	}
	if (o->colors_by != PETALS_SPIRALS || (v != PETALS_PINECONE && v != PETALS_DAHLIA) || !o->bloom_count || o->arm_count >= 34) return false;
	const double x = o->blooms[0].x, y = o->blooms[0].y, reach = hypot(fmax(x, 1 - x), 0.566 * fmax(y, 1 - y)), arms = o->arm_count * p->size;
	return arms > 900 * reach && arms < (v == PETALS_DAHLIA ? 1700 : 1900) * reach;
}

/* Two lines on an empty page, names all over it, shapes behind it that outshine it, or lines that aren't straight. */
static bool odd_metro(const Pattern *p) {
	const Metro *o = &p->metro;
	return p->count <= 2 || o->name_share > 0 || o->zone_count > 0 || o->slip > 0 || o->melt > 0 || (o->unravel > 0 && p->variant == METRO_GRID);
}

bool pattern_is_odd(const Pattern *p) {
	if (KINDS[p->kind].family == F_MESH) return odd_mosaic(p);
	const int v = p->variant;
	switch (p->kind) {
	case K_WAVES:
	case K_PEAKS:
	case K_STEPS: return odd_layers(p);
	case K_RINGS: return p->count <= 5 && (p->mark == M_STAR || p->mark == M_SQUARE) && (fabs(p->center_x - 0.5) > 0.15 || fabs(p->center_y - 0.5) > 0.15);
	case K_BUBBLES:
	case K_CONFETTI: return has_dashes(p, 2);
	case K_WASH: return strewn(p) < 16000;
	case K_SCALES: return v == V_FLAT && p->color_count <= 3; /* two colours line up into stripes */
	case K_ARCHES: return v == V_CORNERS && (p->size >= 90 ? p->gap >= 0.15 : p->size < 70 && p->count >= 5);
	case K_CONTOURS: return v != V_CONTOUR_LINES && (p->gap * p->height > 0.125 || (p->size < 65 && p->stray > 0.65));
	case K_TRUCHET: return v == V_HALVES || (p->line == L_DASHED && p->size < p->line_width * 6.5);
	case K_HEATMAP:
		if (v == V_ORBITS) return p->count <= 5 && p->size < 35;
		return p->height < 0.7 && (p->count <= 4 || (v == V_STREETS && p->heat.reach > 0.035 && p->heat.grounds[0].style == GROUND_BANDS &&
			p->heat.grounds[0].strength > 0.5));
	case K_DITHER: return odd_dither(p);
	case K_INDUSTRIAL:
		return v == V_ICONS || (v == V_SHEET && p->industrial.fullness < 0.15 && p->industrial.heroes[0].subject == SUBJECT_NONE) ||
			(v == V_PANELS && p->size < 100 && p->industrial.icon_share > 0.8);
	case K_SASHIKO: return p->sashiko.patch_count <= 1 && p->sashiko.mends_count && p->sashiko.mends[0].count >= 5;
	case K_RIDGELINES: return odd_land(p);
	case K_WEAVE: return odd_weave(p);
	case K_ONE_LINE:
		if (v == V_COILED) return p->one_line.coloring == ALONG_BANDS;
		return p->one_line.focus_count && p->one_line.focuses[0].shape == SHAPE_BALL && p->one_line.focuses[0].detail > 0 && p->size < 26 &&
			p->one_line.focuses[0].size >= 0.84;
	case K_OP_ART:
		if (v == OP_TUNNEL && p->op_art.tunnel_count > 2) return true;
		return p->op_art.inks_in_turn && p->color_count > 2 && (v == OP_TUNNEL ? p->op_art.tunnel_count > 1 :
			v == OP_CHECKS && p->op_art.warp_count && p->op_art.warps[0].kind == WARP_TWIRL);
	case K_CITY: return p->city.fullness < 0.55;
	case K_PIXEL_LAND: return p->color_count <= 4 && (v == PIXEL_DESERT || p->size >= 10);
	case K_ENGRAVING: return is_faint(p, 0.172, 0.35, 0.7);
	case K_GLASS_LIGHTS: return odd_glass(p);
	case K_BOTANICAL: return v == BOTANICAL_WREATH;
	case K_SPECTROGRAM:
		if (v == SPECTROGRAM_BIRDSONG && ground(p) > 0.5) return true;
		return (p->spectrogram.is_round && (v == SPECTROGRAM_BIRDSONG || v == SPECTROGRAM_DRUMS)) ||
			(p->spectrogram.cell_stretch >= 2 && (v == SPECTROGRAM_BIRDSONG || v == SPECTROGRAM_VOICE));
	case K_SCANLINES: return v == SCANLINES_CLOSEUP || (v == SCANLINES_ROLLING && rolls_a_ball(p));
	case K_GROWTH:
		return !p->growth.is_mirrored && ((v == GROWTH_MISTY && p->growth.shade_count < 10 && p->growth.rod_amount < 0.3) ||
			(fabs(p->growth.gradient_tilt) > 22 && p->growth.gradient_hold > 0.5 && p->growth.grows_from <= FROM_BOTTOM));
	case K_SPLIT_COLOR: return p->split.slip_distance >= 0.13 || p->split.ripple_depth > 0.4 || (p->split.finer_by > 0 && p->split.loose_share > 0.3 && v != SPLIT_MESH);
	case K_ASCII: return odd_ascii(p);
	case K_READOUTS: return p->readouts.stepped > 0.45 || fabs(p->readouts.twist) > 0.3;
	case K_FIGURES: return p->figures.sliced > 0 || p->figures.stepped > 0.45 || (p->figures.copy_count > 0 && (v == FIG_EMBLEM || v == FIG_PLEATS || v == FIG_BLOCKS));
	case K_TURING:
		return (v == TURING_FADE && p->turing.turns == TURNS_HEX) || (v == TURING_CIRCUIT && p->turing.ink_drift != 0) ||
			(p->turing.drawn_as == INK_DOTS && (v == TURING_SPOTS || v == TURING_ROSETTES));
	case K_CIRCUIT: return v == BOARD_MODULES || v == BOARD_WINDINGS || p->circuit.melt > 0 || (v == BOARD_CALM && p->circuit.fullness < 0.6);
	case K_CORAL: return odd_coral(p);
	case K_MAP: {
		const bool heights = v == MAP_RELIEF || v == MAP_CUT_PAPER;
		return p->map.folds > 0 || (p->map.clouds > 0 && (heights || p->color_count < 6)) || (heights && p->map.land == GROUND_VOLCANO) ||
			(fabs(p->map.swirl) > 0.5 && (heights || v == MAP_LASER_SCAN || v == MAP_GEOLOGY || v == MAP_OLD_WORLD));
	}
	case K_FLUX: return v == FLUX_BROKEN || p->flux.slip > 0;
	case K_CARVED: return p->carved.coloring == CARVED_BY_WALLS && (v == CARVED_BOWL || v == CARVED_ISLANDS || v == CARVED_DUNES) && p->carved.depth < 0.35;
	case K_BLACK_HOLE: return odd_hole(p);
	case K_FOLDED:
		return p->folded.solidity < 0.4 && (v == FOLDED_BOOK ? p->color_count < 3 || p->folded.tint > 0.4 || p->folded.echo_count > 3 :
			p->folded.echo_count > 3 && (v == FOLDED_CROSSING || v == FOLDED_SCROLL));
	case K_WIREFRAME: return odd_wires(p);
	case K_MARBLING: return odd_marbling(p);
	case K_MID_CENTURY: return odd_mid_century(p);
	case K_PETALS: return odd_petals(p);
	case K_METRO: return odd_metro(p);
	default: return false;
	}
}

bool pattern_is_scarce(const Pattern *p) {
	const int v = p->variant;
	switch (p->kind) {
	case K_BUBBLES: return strewn(p) < 10000;
	case K_BLOBS:
	case K_CONFETTI: return strewn(p) < 20000;
	case K_INDUSTRIAL: return v == V_PANELS || v == V_TAPE;
	case K_PIXEL_LAND: return v == PIXEL_LAKE && p->color_count <= 4 && p->pixel_land.hour >= 18 && p->pixel_land.mist >= 0.27;
	case K_ASCII: /* one thing in the middle of nothing, and not in the middle */
		return (v == ASCII_PLANET || v == ASCII_DONUT || v == ASCII_LINKS || v == ASCII_CUBE || v == ASCII_GEM || v == ASCII_HEART || v == ASCII_EYE ||
			v == ASCII_HEAD) && (fabs(p->center_x - 0.5) > 0.15 || fabs(p->center_y - 0.5) > 0.15);
	default: return glows_from_middle(p);
	}
}
