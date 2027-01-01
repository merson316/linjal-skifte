#include <stdio.h>
#include <string.h>

#include "metro_parts.h"

/* The names of a Metro's stations, made up and only where there's room for them: Linjal's metroNames.ts. */

static const char STARTS[46][6] = {"Avi", "Belu", "Bru", "Cela", "Cori", "Dova", "Dru", "Eri", "Esta", "Fau", "Fio", "Gli", "Gova", "Hava", "Hesti", "Ilo", "Ista", "Jula", "Jore", "Kelu", "Kiro",
	"Lau", "Lume", "Meri", "Mola", "Neri", "Nuva", "Obe", "Olve", "Pela", "Pria", "Quo", "Resi", "Rova", "Sela", "Sori", "Tavi", "Tolu", "Ume", "Ula", "Vali", "Vesu", "Wena", "Yara", "Zeli", "Zova"};
static const char ENDS[24][6] = {"lune", "ress", "vane", "torr", "dell", "mond", "quil", "sund", "thal", "vorn", "wyn", "zett", "bram", "crest", "fenn", "garde", "holt", "karn", "lind", "marsh",
	"nell", "pont", "rill", "stad"};
static const char AFTER[8][7] = {"Cross", "Gate", "Park", "Square", "Hill", "Quay", "Green", "Arch"};

static double hash_of(const char *what, double a, double b, double c) {
	char words[80];
	snprintf(words, sizeof words, "%s %.0f %.0f %.0f", what, a, b, c);
	return hash_unit(words);
}

int tick_side(const Rails *o, int line, int way) { return hash_of("tick", o->seed, line, way) < 0.5 ? -1 : 1; }

static Vec key_of(const Rails *o, Vec at) { return (Vec){js_round(at.x / o->step * 10 + HAIR) + 0.0, js_round(at.y / o->step * 10 + HAIR) + 0.0}; }

static double deal(const Rails *o, Vec at) {
	char words[80];
	const Vec key = key_of(o, at);
	snprintf(words, sizeof words, "named %.0f %.0f,%.0f", o->seed, key.x, key.y);
	return hash_unit(words);
}

static void name_for(const Rails *o, Vec at, char out[NAME_ROOM]) {
	const Vec key = key_of(o, at);
	const int start = (int)(hash_of("start", o->seed, key.x, key.y) * 46), end = (int)(hash_of("end", o->seed, key.x, key.y) * 24);
	const bool is_long = hash_of("long", key.x, key.y, o->seed) < 0.16;
	snprintf(out, NAME_ROOM, "%s%s%s%s", STARTS[start], ENDS[end], is_long ? " " : "", is_long ? AFTER[(int)(hash_of("after", o->seed, key.x, key.y) * 8)] : "");
}

/* What a name stands for. */
typedef struct {
	MetroName as;
	double reach; /* of its marks */
	Vec towards;  /* the side a name had best be on */
	bool is_named;
} Named;

static double furthest(const TrackHere *here) { return fmax(fabs(here->slots[0].slot), fabs(here->slots[here->n - 1].slot)); }

static bool is_unnamed(const Rails *o, Node at) {
	for (int i = 0; i < o->hub_count; i++) {
		if (rails_between(o, o->hubs[i].at, at)) continue;
		for (int k = 0; k < o->own->hub_count; k++)
			if (o->hubs[i].ids >> k & 1 && o->own->hubs[k].is_labelled) return false;
		return o->hubs[i].ids;
	}
	return false;
}

/* Names as they're looked at while there's a place to find for one: along them and across. */
typedef struct {
	const Rails *o;
	const Path *lines;
	const Named *marks;
	const MetroName *placed;
	int mark_count, placed_count;
	double c, s, room, width;
} Placing;

static Vec seen(const Placing *g, Vec at, Vec middle) {
	const double x = at.x - middle.x, y = at.y - middle.y;
	return (Vec){x * g->c + y * g->s, y * g->c - x * g->s};
}

static bool has_room(const Placing *g, Vec middle, Vec half) {
	const double w = g->o->m->w, h = g->o->m->h, room = g->room;
	for (int i = 0; i < 4; i++) {
		const double u = i & 1 ? half.x : -half.x, v = i & 2 ? half.y : -half.y, x = middle.x + u * g->c - v * g->s, y = middle.y + u * g->s + v * g->c;
		if (!(x > room && x < w - room && y > room && y < h - room)) return false;
	}
	/* All names run the same way, so two are apart as two upright boxes are. */
	for (int i = 0; i < g->placed_count; i++) {
		const Vec at = seen(g, g->placed[i].middle, middle), other = g->placed[i].half;
		if (!(fabs(at.x) > half.x + other.x + room * 2 || fabs(at.y) > half.y + other.y + room)) return false;
	}
	for (int i = 0; i < g->mark_count; i++) {
		const Vec at = seen(g, g->marks[i].as.at, middle);
		const double x = fmax(fabs(at.x) - half.x, 0), y = fmax(fabs(at.y) - half.y, 0);
		if (!(x * x + y * y > g->marks[i].reach * g->marks[i].reach * 0.98)) return false;
	}
	const double by = g->width / 2 + room * 0.5;
	const Room wall = {-half.x - by, -half.y - by, (half.x + by) * 2, (half.y + by) * 2};
	for (int i = 0; i < g->o->line_count; i++) {
		Vec before = {0, 0};
		for (int k = 0; k < g->lines[i].n; k++) {
			const Vec at = seen(g, g->lines[i].p[k], middle);
			double from, to;
			if (k && line_in_room(before, at, &wall, &from, &to)) return false;
			before = at;
		}
	}
	return true;
}

static double sign(double x) { return (x > 0) - (x < 0); }

MetroName *rails_names(const Rails *o, double size, int *count) {
	/* Going round from its right. */
	static const int8_t SIDES[8][2] = {{10, 0}, {7, -7}, {0, -10}, {-7, -7}, {-10, 0}, {-7, 7}, {0, 10}, {7, 7}};
	const Metro *own = o->own;
	const double pitch = o->room_pitch, width = pitch * o->width / o->pitch, mark = width * own->station_size, slanted = own->name_turn ? sqrt(0.5) : 0;
	const int all = o->station_count + o->stop_count;
	Named *marks = arena_alloc(o->m->arena, (size_t)(all + 1) * sizeof *marks);
	MetroName *placed = arena_alloc(o->m->arena, (size_t)(all + 1) * sizeof *placed);
	/* Interchanges come first, then where lines end, then their stops. */
	int n = 0;
	for (int i = 0; i < o->station_count * 2; i++) {
		const Station *station = &o->stations[i % o->station_count];
		if (station->is_met != (i < o->station_count)) continue;
		double off = 0;
		for (int k = 0; k < station->track_count; k++) off = fmax(off, furthest(&station->tracks[k]) * pitch);
		Named *one = &marks[n++];
		*one = (Named){.as = {.at = rail_at(o, station->at.c, station->at.r), .station = station}, .towards = {1, 0}, .is_named = !is_unnamed(o, station->at)};
		one->reach = station->is_met ? (off * 1.5 + width * 1.5) * fmax(own->interchange_size * rail_hub_size(o, station->at), 0.6) : off + width * 0.5 + mark;
		one->as.rank = station->is_met ? deal(o, one->as.at) * 0.3 : 0.3 + deal(o, one->as.at) * 0.15;
	}
	for (int i = 0; i < o->stop_count; i++) {
		const MetroStop *stop = &o->stops[i];
		const Vec right = rail_right(o, stop->here->way);
		const int side = tick_side(o, stop->here->slots[0].line, stop->here->way);
		marks[n++] = (Named){{.at = stop->at, .here = stop->here, .rank = 0.45 + deal(o, stop->at) * 0.55},
			(furthest(stop->here) * pitch + width * 0.5) * (1 + o->unravel * 1.6) + mark * 0.9, {right.x * side, right.y * side}, true};
	}
	Placing g = {.o = o, .lines = rail_lines(o, pitch), .marks = marks, .placed = placed, .mark_count = n, .c = slanted ? slanted : 1, .s = -slanted, .room = size * 0.16, .width = width};
	for (int i = 0; i < n; i++) {
		const Named *one = &marks[i];
		if (!one->is_named) continue;
		MetroName *name = &placed[g.placed_count];
		*name = one->as;
		name_for(o, name->at, name->text);
		bool is_new = true;
		for (int k = 0; k < g.placed_count; k++) is_new &= strcmp(placed[k].text, name->text) != 0;
		if (!is_new) continue;
		name->half = (Vec){type_width(name->text, size, FACE_PLAIN, 0) / 2, size * 0.5};
		const Vec wanted = {one->towards.x * g.c + one->towards.y * g.s, one->towards.y * g.c - one->towards.x * g.s};
		for (int tried = 0, done = 0; tried < 8; tried++) {
			/* The nearest to the side it wants that hasn't been tried. */
			int best = -1;
			double nearest = 0;
			for (int k = 0; k < 8; k++) {
				const double near = js_round((SIDES[k][0] / 10.0 * wanted.x + SIDES[k][1] / 10.0 * wanted.y) * 100);
				if (!(done >> k & 1) && (best < 0 || near > nearest)) best = k, nearest = near;
			}
			done |= 1 << best;
			const double x = SIDES[best][0] / 10.0, y = SIDES[best][1] / 10.0, u = x * (one->reach + g.room) + sign(x) * name->half.x, v = y * (one->reach + g.room) + sign(y) * name->half.y;
			name->middle = (Vec){name->at.x + u * g.c - v * g.s, name->at.y + u * g.s + v * g.c};
			if (!has_room(&g, name->middle, name->half)) continue;
			g.placed_count++;
			break;
		}
	}
	*count = g.placed_count;
	return placed;
}
