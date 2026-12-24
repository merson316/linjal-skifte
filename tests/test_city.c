/* What links can ask of an Isometric city that the fixtures don't reach: its lists as long as they go, all of its settings at
 * their ends, and boxes of odd shapes. */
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
		const Polys *shape = &scene.items[i].shape;
		for (int k = 0; k < shape->n; k++) {
			corners += shape->v[k].n;
			for (int at = 0; at < shape->v[k].n; at++) sound &= isfinite(shape->v[k].p[at].x) && isfinite(shape->v[k].p[at].y);
		}
	}
	arena_free(arena);
	return sound && corners < 3000000;
}

/* Every list full, each thing as much, as large and as far as it goes, or as little. */
static void fill(City *c, bool most) {
	double x = 0;
	c->fullness = c->detail = c->greenery = c->shadow_strength = most;
	c->block_size = most ? 8 : 2, c->street_width = most ? 3 : 0.2, c->tilt = most ? 0.85 : 0.3, c->contrast = most ? 1.5 : 0;
	c->place_count = MOST_CITY_PLACES;
	for (int i = 0; i < MOST_CITY_PLACES; i++, x = fmod(x + 0.618, 1))
		c->places[i] = (CityPlace){.id = {'p', (char)('a' + i)}, .kind = (uint8_t)(i % 4), .top = (uint8_t)(i / 4 % 4),
			.style = (uint8_t)(i / 4 % 4),
			.x = x, .y = i / 23.0, .height = i % 3 - 1, .reach = most && i % 4 != PLACE_LAKE ? 2 : 0.02};
	static const int counts[] = {[CITY_TREES] = 8, [CITY_TRAFFIC] = 8, [CITY_LIGHTS] = 12, [CITY_CLOUDS] = 6};
	for (int list = 0; list < CITY_LISTS; list++) {
		c->sorts[list].count = counts[list];
		for (int i = 0; i < counts[list]; i++)
			c->sorts[list].at[i] = (CitySort){.id = {'s', (char)('a' + i)}, .kind = (uint8_t)(list == CITY_CLOUDS ? 0 : i % 3), .has_color = i % 2,
				.color = {200, 40, (uint8_t)(i * 20), 255}, .amount = most, .size = most ? 2 : 0.4};
	}
	c->set_count = MOST_CITY_SETS;
	for (int i = 0; i < MOST_CITY_SETS; i++) {
		c->sets[i] = (CityColors){.id = {'c', (char)('a' + i)}, .covers = (uint8_t)(i % 3), .color_count = 1,
			.colors = {{(uint8_t)(i * 20), 90, 160, 255}}, .share = most};
		if (i % 2) strcpy(c->sets[i].place_id, c->places[i].id);
	}
}

int main(void) {
	uint8_t *pixels = malloc(320 * 180 * 4);
	for (int style = CITY_METROPOLIS; style <= CITY_OLD_TOWN; style++) {
		for (int most = 0; most < 2; most++) {
			for (int tall = 0; tall < 2; tall++) {
				Pattern p = pattern_random_of(3, K_CITY);
				p.variant = style;
				p.size = 5; /* as small as it goes */
				p.height = p.stray = tall;
				fill(&p.city, most);
				p.city.hour = tall ? 17 : 21;
				CHECK(is_sound(&p, 480, 270));
				p.size = 400;
				CHECK(is_sound(&p, 480, 270));
			}
		}
		Pattern p = pattern_random_of(3, K_CITY);
		p.variant = style;
		CHECK(is_sound(&p, 1, 1) && is_sound(&p, 4096, 10) && is_sound(&p, 10, 4096));
		for (int hour = 0; hour <= 240; hour += 17) {
			p.city.hour = hour;
			CHECK(is_sound(&p, 320, 180));
		}
		p.color_count = 1; /* houses, ground and light all have to come from it */
		CHECK(draw_pattern(&p, 320, 180, pixels));
		p.city.place_count = p.city.set_count = 0;
		for (int list = 0; list < CITY_LISTS; list++) p.city.sorts[list].count = 0;
		CHECK(draw_pattern(&p, 320, 180, pixels));
	}
	/* A lake all over, with nothing to stand round it. */
	Pattern p = pattern_random_of(5, K_CITY);
	p.city.place_count = 1;
	p.city.places[0] = (CityPlace){.id = "l", .kind = PLACE_LAKE, .x = 0.5, .y = 0.5, .height = 0.8, .reach = 2};
	CHECK(is_sound(&p, 480, 270));
	/* In the colours of a set it keeps to those. */
	for (uint32_t seed = 0; seed < 300; seed++) {
		Pattern one = pattern_in_set(seed);
		if (one.kind == K_CITY) CHECK(one.set < SET_COUNT && one.color_count > 0);
	}
	free(pixels);
	CHECK_DONE();
}
