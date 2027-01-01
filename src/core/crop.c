#include "crop.h"

#include <math.h>

#include "cutout.h"

/* Everything is laid out for the whole picture as ever, and what's drawn is moved afterwards: so it's the very same pattern,
 * and as sharp however near. */

bool crop_is_whole(const Crop *crop) { return crop->zoom <= 1 && fmod(crop->rotation, 360) == 0; }

Cropping cropping_of(const Crop *crop, double w, double h) {
	if (crop_is_whole(crop)) return (Cropping){.zoom = 1, .turned = {1, 0}};
	double angle = crop->rotation * (M_PI / 180), c = cos(angle), s = sin(angle);
	/* How far the turned picture reaches from its middle, and how near the pattern has to be to cover that. */
	double across = (w * fabs(c) + h * fabs(s)) / 2, down = (w * fabs(s) + h * fabs(c)) / 2;
	double zoom = fmax(fmax(crop->zoom, 1), fmax(across * 2 / w, down * 2 / h));
	across /= zoom, down /= zoom;
	Vec middle = {across + crop->x * fmax(w - across * 2, 0), down + crop->y * fmax(h - down * 2, 0)}, turned = {c * zoom, s * zoom};
	return (Cropping){.crops = true, .zoom = zoom, .turned = turned,
		.from = {w / 2 - middle.x * turned.x + middle.y * turned.y, h / 2 - middle.x * turned.y - middle.y * turned.x}};
}

static Vec *places(Arena *arena, const Cropping *to, const Vec *p, int count) {
	Vec *out = arena_alloc(arena, ((size_t)count + 1) * sizeof(Vec));
	for (int i = 0; i < count; i++) out[i] = place_seen(to, p[i]);
	return out;
}

static Polys outlines(Arena *arena, const Cropping *to, const Polys *from) {
	Polys out = {arena_alloc(arena, ((size_t)from->n + 1) * sizeof(Poly)), from->n, from->n};
	for (int i = 0; i < from->n; i++) out.v[i] = (Poly){places(arena, to, from->v[i].p, from->v[i].n), from->v[i].n};
	return out;
}

static const Polys *kept_outlines(Arena *arena, const Cropping *to, const Polys *from) {
	Polys *out = arena_alloc(arena, sizeof *out);
	*out = outlines(arena, to, from);
	return out;
}

Paint paint_of_ramp(Arena *arena, const Item *item, double w, double h) {
	double angle = item->ramp_angle * M_PI / 180, c = cos(angle), s = sin(angle), reach = (fabs(c) * w + fabs(s) * h) / 2;
	Stop *stops = arena_alloc(arena, (size_t)item->ramp_count * sizeof *stops);
	for (int i = 0; i < item->ramp_count; i++) {
		stops[i] = (Stop){(double)i / (item->ramp_count - 1), item->ramp[i]};
		stops[i].color.a = 255;
	}
	return (Paint){.from = {w / 2 - c * reach, h / 2 - s * reach}, .to = {w / 2 + c * reach, h / 2 + s * reach},
		.stops = stops, .count = item->ramp_count};
}

static void crop_item(Arena *arena, const Cropping *to, Item *item, double w, double h) {
	const double zoom = to->zoom;
	if (item->type != I_DOTS) item->shape = outlines(arena, to, &item->shape); /* a mark is turned where it's drawn */
	if (item->within) item->within = kept_outlines(arena, to, item->within);
	Chain *chains = arena_alloc(arena, ((size_t)item->chain_count + 1) * sizeof(Chain));
	for (int i = 0; i < item->chain_count; i++) {
		chains[i] = item->chains[i];
		chains[i].p = places(arena, to, chains[i].p, chains[i].n);
	}
	item->chains = chains;
	item->width *= zoom;
	item->dash *= zoom;
	item->gap *= zoom;
	item->dash_from *= zoom;
	if (item->ramp_count > 1 || item->paint) {
		Paint *paint = arena_alloc(arena, sizeof *paint);
		*paint = item->paint ? *item->paint : paint_of_ramp(arena, item, w, h);
		paint->from = place_seen(to, paint->from);
		paint->to = place_seen(to, paint->to);
		paint->radius *= zoom;
		item->paint = paint;
		item->ramp_count = 0;
	}
	if (item->grain) {
		Grain *grain = arena_alloc(arena, sizeof *grain);
		*grain = *item->grain;
		grain->from = place_seen(to, grain->from);
		grain->turned = to->turned;
		item->grain = grain;
	}
	if (item->cut) item->cut = cutout_seen(arena, to, item->cut, h);
	if (item->spots) item->spots = places(arena, to, item->spots, item->spot_count);
	if (item->specks) {
		Speck *specks = arena_alloc(arena, ((size_t)item->spot_count + 1) * sizeof *specks);
		for (int i = 0; i < item->spot_count; i++)
			specks[i] = (Speck){place_seen(to, item->specks[i].from), place_seen(to, item->specks[i].to), item->specks[i].width * zoom};
		item->specks = specks;
	}
	item->center = place_seen(to, item->grid ? (Vec){item->grid->left, item->grid->top} : item->center);
	item->radius *= zoom;
	item->turned = to->turned;
}

static Item *crop_items(Arena *arena, const Cropping *to, const Scene *scene, int first, int count) {
	Item *items = arena_alloc(arena, ((size_t)count + 1) * sizeof(Item));
	for (int i = 0; i < count; i++) {
		items[i] = scene->items[first + i];
		crop_item(arena, to, &items[i], scene->w, scene->h);
	}
	return items;
}

void crop_scene(Arena *arena, const Cropping *to, Scene *scene) {
	for (int i = 0; i < scene->layer_count; i++) {
		Layer *layer = &scene->layers[i];
		if (layer->clip) layer->clip = kept_outlines(arena, to, layer->clip);
		layer->glow_radius *= to->zoom;
		if (layer->glow_radius <= 0 || layer->glow_strength <= 0) continue;
		/* What's just outside the picture glows into it. */
		Cropping wider = *to;
		layer->beside = layer->glow_radius * 1.6;
		wider.from = (Vec){to->from.x + layer->beside, to->from.y + layer->beside};
		layer->glowing = crop_items(arena, &wider, scene, layer->first, layer->count);
	}
	scene->items = crop_items(arena, to, scene, 0, scene->count);
	scene->crops = true;
}
