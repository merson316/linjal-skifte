#include "city_parts.h"

/* A city seen from above at an angle, from edge to edge. */
void add_city(Maker *m) {
	const Pattern *p = m->p;
	Town *t = arena_alloc(m->arena, sizeof *t);
	*t = (Town){.m = m, .arena = m->arena, .p = p, .city = &p->city, .seed = p->seed, .w = m->w, .h = m->h, .unit = fmin(m->w, m->h) / 1080,
		.flow = p->finish.flow_shift - floor(p->finish.flow_shift), .hues = hues_of(p, city_light(p->city.hour))};
	t->shadow_length = js_round(t->hues.light.shadow_length * 1000) / 1000;
	plan_make(t);
	city_build(t);
	water_lay(t);
	moves_lay(t);
	clouds_lay(t);
	add_backdrop(m);
	m->scene.items[0].color = hue_of(&t->hues, PART(P_GROUND, 0, 0, 0, 0));
	/* Its streets are outlined with the rest. */
	m->has_backdrop = false;
	Ordered *order = arena_alloc(m->arena, ((size_t)t->lot_count + 1) * sizeof *order);
	for (int i = 0; i < t->lot_count; i++) order[i] = (Ordered){t->lots[i].level * 4.0 + t->lots[i].section, i};
	order_up(order, t->lot_count);
	for (int i = 0; i < t->lot_count; i++) {
		const Lot *lot = &t->lots[order[i].at];
		if (lot->loops.n) add_item(m, I_FILL, lot->color)->shape = lot->loops;
	}
}
