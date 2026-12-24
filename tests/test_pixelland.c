/* What links can ask of a Pixel land that the fixtures don't reach: its lists as long as they go, everything as large and as many
 * as it goes, a colour alone, and boxes of odd shapes. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "core/link.h"
#include "core/raster.h"

/* Whether the screen covers the box and all that's on it has a colour. */
static bool is_sound(const Pattern *p, double w, double h) {
	Arena *arena = arena_new();
	Scene scene = scene_make(arena, p, w, h);
	const PixelGrid *grid = scene.items[scene.count - 1].grid;
	bool sound = scene.count == 2 && grid && grid->columns * grid->rows <= 180000 && grid->left <= 0 && grid->top < grid->cell &&
		grid->left + grid->columns * grid->cell >= w - 1e-3;
	for (int i = 0; sound && i < grid->columns * grid->rows; i++) sound = grid->at[i] < grid->color_count;
	arena_free(arena);
	return sound;
}

/* A land full of one sort of thing, all of it at its limits. */
static Pattern full_of(int style, int sort, int look, bool is_least) {
	Pattern p = pattern_random_of(3, K_PIXEL_LAND);
	PixelLand *land = &p.pixel_land;
	double most = is_least ? 0 : 1;
	p.variant = style;
	p.size = is_least ? 6 : 12;
	p.height = p.stray = most;
	p.finish.flow_shift = is_least ? 0 : 0.37;
	land->hour = is_least ? 24 : 9;
	land->day_shift = is_least ? 0 : 0.4;
	land->horizon = is_least ? 0.1 : 0.5;
	land->mist = land->snow_cover = land->star_amount = land->growth = land->water_stir = land->clearness = most;
	for (int i = 0; i < PIXEL_PAINTS; i++) land->own[i] = (Rgba){(uint8_t)(i * 60), 120, 90, 255};
	land->grid = (style + sort) % 5;
	land->fall_count = land->deck_count = MOST_PIXEL_DECKS;
	for (int i = 0; i < MOST_PIXEL_DECKS; i++) {
		land->falls[i] = (PixelFall){.sort = i % 2 ? FALL_RAIN : FALL_SNOW, .amount = 1};
		land->decks[i] = (PixelDeck){.cover = 1, .layering = most};
		land->falls[i].id[0] = land->decks[i].id[0] = (char)('a' + i);
	}
	land->deals_things = false;
	land->thing_count = MOST_PIXEL_THINGS;
	for (int i = 0; i < MOST_PIXEL_THINGS; i++) {
		PixelThing *thing = &land->things[i];
		*thing = (PixelThing){.sort = (uint8_t)sort, .look = (uint8_t)look, .x = i % 8 / 7.0, .y = i / 39.0, .size = is_least ? 0.01 : 1.5,
			.count = is_least ? 1 : 24, .people = is_least ? 0 : 4, .moss = most, .growth = -1, .snow_cover = most, .roughness = most,
			.is_flipped = i % 2, .is_calm = i % 3 == 0, .flower_count = MOST_LOTS};
		snprintf(thing->id, sizeof thing->id, "t%d", i);
		for (int k = 0; k < MOST_LOTS; k++) thing->flowers[k] = (PixelFlower){.id = {(char)('a' + k)}, .amount = 1};
	}
	return p;
}

int main(void) {
	uint8_t *pixels = malloc(320 * 180 * 4);
	/* Every sort of thing in every way it can look, large and small. */
	for (int sort = 0; sort < THING_SORTS; sort++)
		for (int look = 0; look < LOOKS_COUNT; look++) {
			Pattern p = full_of((sort + look) % 7, sort, look, look % 3 == 0);
			if (look % 3) p.pixel_land.thing_count = 6;
			CHECK(is_sound(&p, 640, 360));
		}
	for (int sort = 0; sort < THING_SORTS; sort++) {
		Pattern p = full_of(PIXEL_ALPINE, sort, LOOKS_AUTO, false);
		CHECK(is_sound(&p, 480, 270));
	}
	for (int style = PIXEL_LAKE; style <= PIXEL_SHORE; style++) {
		Pattern p = pattern_random_of(style + 1, K_PIXEL_LAND);
		p.variant = style;
		CHECK(is_sound(&p, 1, 1) && is_sound(&p, 4096, 10) && is_sound(&p, 10, 4096));
		/* As many hills as a count goes to, and pixels as small and as large as they go. */
		p.count = 800;
		CHECK(is_sound(&p, 640, 360));
		p.size = 2;
		CHECK(is_sound(&p, 7680, 4320));
		p.size = 400;
		CHECK(is_sound(&p, 640, 360));
		p.color_count = 1;
		p.pixel_land.day_shift = -99.5;
		CHECK(draw_pattern(&p, 320, 180, pixels));
	}
	/* One with everything there's room for is read back from its own link as it was. */
	static char link[LINK_ROOM], again[LINK_ROOM];
	Pattern p = full_of(PIXEL_SHORE, THING_UNDERGROWTH, LOOKS_AUTO, false), read;
	for (; p.share_count < p.color_count; p.share_count++) p.shares[p.share_count] = 1;
	for (int i = 0; i < MOST_PIXEL_THINGS; i++) {
		PixelThing *thing = &p.pixel_land.things[i];
		snprintf(thing->id, sizeof thing->id, "%0*d", (int)sizeof thing->id - 1, i);
		thing->growth = thing->snow_cover = thing->roughness = thing->moss = 0.123;
		thing->x = thing->y = 0.4567;
		thing->color = thing->own[PAINT_ROCK] = thing->own[PAINT_TREE] = thing->own[PAINT_GROUND] = (Rgba){10, 20, 30, 255};
		for (int k = 0; k < MOST_LOTS; k++) thing->flowers[k].color = (Rgba){200, 20, 30, 255}, thing->flowers[k].amount = 0.123;
	}
	CHECK(link_make(&p, 100, 1920, 1080, link));
	CHECK(link_read(link, &read) && link_make(&read, 100, 1920, 1080, again));
	CHECK(strcmp(link, again) == 0);
	free(pixels);
	CHECK_DONE();
}
