/* What links can ask of Op art that the fixtures don't reach: its lists as long as they go, all of it as strong and as fine
 * as it goes, and boxes of odd shapes. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "core/link.h"
#include "core/raster.h"

/* Whether all that's drawn is somewhere, and isn't more than there's any use for. */
static bool is_sound(const Pattern *p, double w, double h) {
	Arena *arena = arena_new();
	Scene scene = scene_make(arena, p, w, h);
	bool sound = scene.count > 0;
	long corners = 0;
	for (int i = 0; i < scene.count; i++) {
		const Item *item = &scene.items[i];
		for (int k = 0; k < item->shape.n; k++) {
			corners += item->shape.v[k].n;
			for (int at = 0; at < item->shape.v[k].n; at++) sound &= isfinite(item->shape.v[k].p[at].x) && isfinite(item->shape.v[k].p[at].y);
		}
		for (int k = 0; item->paint && k < item->paint->count; k++) sound &= isfinite(item->paint->stops[k].offset);
		if (item->paint) sound &= isfinite(item->paint->from.x + item->paint->from.y + item->paint->to.x + item->paint->to.y);
	}
	arena_free(arena);
	return sound && corners < 3000000;
}

int main(void) {
	uint8_t *pixels = malloc(320 * 180 * 4);
	for (int style = OP_CHECKS; style <= OP_TUNNEL; style++) {
		for (int kind = WARP_BULGE; kind <= WARP_WAVE; kind++) {
			for (int sign = -1; sign <= 1; sign += 2) {
				Pattern p = pattern_random_of(3, K_OP_ART);
				p.variant = style;
				p.size = style == OP_TUNNEL ? 16 : 8;
				p.op_art.overall_strength = 2;
				p.op_art.ink_share = sign < 0 ? 0.1 : 0.9;
				p.op_art.warp_count = MOST_WARPS;
				for (int i = 0; i < MOST_WARPS; i++)
					p.op_art.warps[i] = (OpWarp){.kind = (enum WarpKind)kind, .x = i % 4 / 3.0, .y = i / 11.0, .size = 3, .strength = sign,
						.rim = i % 2, .angle = i * 30, .wave_count = 12, .accent_strength = 1, .tone = 1};
				p.op_art.tunnel_count = MOST_TUNNELS;
				for (int i = 0; i < MOST_TUNNELS; i++)
					p.op_art.tunnels[i] = (OpTunnel){.x = kind == WARP_ROLL ? 0.5 : i / 5.0, .y = 0.5, .twist = sign, .accent_strength = 1};
				p.op_art.lights[0].strength = 1;
				CHECK(is_sound(&p, 480, 270));
			}
		}
		Pattern p = pattern_random_of(3, K_OP_ART);
		p.variant = style;
		CHECK(is_sound(&p, 1, 1) && is_sound(&p, 4096, 10) && is_sound(&p, 10, 4096));
		p.color_count = 1; /* nothing to tell the ink from the ground by */
		p.op_art.inks_in_turn = true;
		CHECK(draw_pattern(&p, 320, 180, pixels));
		p.op_art.warp_count = p.op_art.tunnel_count = p.op_art.light_count = 0;
		CHECK(draw_pattern(&p, 320, 180, pixels));
	}
	/* In the colours of a set it keeps to those, darkest on lightest or the other way round. */
	for (uint32_t seed = 0; seed < 300; seed++) {
		Pattern p = pattern_in_set(seed);
		if (p.kind != K_OP_ART) continue;
		CHECK(p.set < SET_COUNT);
		CHECK(p.color_count >= 3 && memcmp(&p.colors[0], &p.colors[1], sizeof p.colors[0]) != 0);
	}
	free(pixels);
	CHECK_DONE();
}
