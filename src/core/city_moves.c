#include "city_parts.h"

/* What moves in an Isometric city: cars on its streets, boats on its lakes and clouds over it, each where it is at a moment
 * of the flow, which comes back to where it was at every whole turn.
 *
 * Cars go by lights. At each crossing the two streets take turns, and in its turn a car goes from its place before that
 * crossing to the same place before the next one. So cars on two streets are never in one crossing at once, and none runs
 * into the one ahead of it. Where a street ends at a park, they turn round. */

#define ROUNDS 3 /* how often the lights change in one turn of the flow */
#define APART 0.52 /* how far apart cars wait, in plots */

static const struct {
	double length, width, height, cabin_from, cabin_to, cabin_height;
} BODIES[] = {[GOES_CARS] = {0.36, 0.17, 0.1, -0.32, 0.18, 0.17}, [GOES_BUSES] = {0.5, 0.18, 0.12, -0.48, 0.47, 0.2}};

/* A stretch of a street between two crossings, and how wide those are. */
typedef struct {
	int index;
	double from, to, before, after;
} Leg;

/* A street as far as cars can go on it without turning round. */
typedef struct {
	const Track *track;
	bool along_i, ends_before, ends_after; /* whether it ends there, at a park or a lake, and doesn't just leave the picture */
	Leg *legs;
	int count;
} Road;

/* A stretch gone along one way, on or back, and which it is on that way. */
typedef struct {
	const Leg *leg;
	bool goes_on;
	int step;
} Lane;

/* Where something is on the plan and which way it heads, as a step of length 1; its shade, and which sort it is. */
typedef struct {
	double i, j, hi, hj, shade, deal;
} Mover;

typedef struct {
	Town *t;
	Mover *cars;
	int count;
	double amount;
} Traffic;

static double wrapped(double x, double by) { return fmod(fmod(x, by) + by, by); }

/* When the lights of a crossing change, as a share of their round: near ones change nearly together. */
static double light_at(double seed, double i, double j) { return 0.17 * sin(i * 0.55 + seed * 1.7) + 0.17 * sin(j * 0.55 + seed * 2.9); }

/* When they let a car out of a stretch. */
static double let_out_at(const Town *t, const Road *road, const Lane *lane) {
	int crossing = lane->goes_on ? lane->leg->index : lane->leg->index - 1;
	return road->along_i ? light_at(t->seed, crossing, road->track->index) : light_at(t->seed, road->track->index, crossing) + 0.5;
}

/* Where one waits: so many cars from the crossing, and a little off in every other street. */
static double waits_at(const Town *t, const Road *road, const Lane *lane, int place) {
	Rng own = own_random(t->seed, lane->leg->index, road->track->index, lane->goes_on ? 21 : 22);
	double off = 0.32 + place * APART + rng_next(&own) * 0.2;
	return lane->goes_on ? lane->leg->to - off : lane->leg->from + off;
}

/* Cars keep to the right: the lane that goes on is the nearer one along `i`, the farther along `j`. */
static double lane_at(const Road *road, bool goes_on) {
	return road->track->from + (road->track->to - road->track->from) * (goes_on == road->along_i ? 0.76 : 0.24);
}

static void put_car(Traffic *all, const Road *road, double at, double over, double along, double across, double shade, double deal) {
	const Town *t = all->t;
	Mover car = road->along_i ? (Mover){at, over, along, across, shade, deal} : (Mover){over, at, across, along, shade, deal};
	Vec on = view_at(&t->view, car.i, car.j, 0);
	double room = t->view.half_w;
	if (on.x > -room && on.x < t->w + room && on.y > -room && on.y < t->h + room) ADD(t->arena, all->cars, all->count, car);
}

/* One on its way from its place in the lane before to the one here, `gone` of the way there. */
static void drive(Traffic *all, const Road *road, const Lane *before, const Lane *here, int place, double gone, double shade, double deal) {
	double from = waits_at(all->t, road, before, place), to = waits_at(all->t, road, here, place);
	double start = lane_at(road, before->goes_on), end = lane_at(road, here->goes_on), out = before->goes_on ? 1 : -1;
	if (before->goes_on == here->goes_on) {
		put_car(all, road, from + (to - from) * gone, end, out, 0, shade, deal);
		return;
	}
	/* Round at the end of the street: on into the crossing, half a circle, and back. */
	double radius = fabs(end - start) / 2, edge = before->goes_on ? here->leg->to : here->leg->from;
	double middle = edge + out * fmax((before->goes_on ? here->leg->after : here->leg->before) / 2 - radius, 0.05);
	double there = fabs(middle - from), arc = M_PI * radius, at = gone * (there + arc + fabs(middle - to));
	if (at < there) {
		put_car(all, road, from + out * at, start, out, 0, shade, deal);
	} else if (at > there + arc) {
		put_car(all, road, middle - out * (at - there - arc), end, -out, 0, shade, deal);
	} else {
		double angle = (at - there) / radius, side = end > start ? 1 : -1;
		put_car(all, road, middle + out * sin(angle) * radius, (start + end) / 2 - side * cos(angle) * radius, out * cos(angle), side * sin(angle),
			shade, deal);
	}
}

/* Every car of a street at this moment. */
static void drive_on(Traffic *all, const Road *road) {
	const Town *t = all->t;
	const int first = road->count ? road->legs[0].index : 0, last = first + road->count - 1, lane_count = 2 * road->count;
	const int waiting = (int)fmin(3, floor((fmax(js_round(t->city->block_size * 0.7), 2) - 0.55) / APART));
	/* The way there and the way back are one way round where they're joined at an end. */
	const bool is_joined = road->ends_after || road->ends_before;
	const int round = road->ends_after && road->ends_before ? lane_count : 0;
	/* How many cars on it's the same one again: all the places, or as many as a short way round allows. */
	const int again = round % ROUNDS == 0 ? ROUNDS : 1;
	const double passed = t->flow * ROUNDS, share = all->amount * (road->track->is_avenue ? 1 : 0.6);
	Lane *lanes = arena_alloc(t->arena, ((size_t)lane_count + 1) * sizeof *lanes);
	for (int k = 0; k < lane_count; k++) {
		const Leg *leg = &road->legs[k / 2];
		bool on = k % 2 == 0;
		lanes[k] = (Lane){leg, on, on ? leg->index : road->ends_after ? 2 * last + 1 - leg->index :
			road->ends_before ? 2 * first - 1 - leg->index : -leg->index};
	}
	for (int k = 0; k < lane_count; k++) {
		const Lane *here = &lanes[k], *before = NULL;
		for (int i = lane_count - 1; i >= 0 && !before; i--) {
			int apart = here->step - 1 - lanes[i].step;
			if ((round ? apart % round == 0 : apart == 0) && (is_joined || lanes[i].goes_on == here->goes_on)) before = &lanes[i];
		}
		double leaves = let_out_at(t, road, here), came = before ? let_out_at(t, road, before) : leaves;
		/* Those that have come through the lights before this stretch and not yet through those after it. */
		int latest = (int)floor(passed - came + 1);
		for (int turn = (int)floor(passed - leaves) + 1; turn <= latest; turn++) {
			double since = passed - came + 1 - turn;
			int dealt = (int)wrapped(here->step - turn, again);
			for (int place = 0; place < waiting; place++) {
				Rng rng = own_random(t->seed, road->track->index * 8 + !road->along_i + (is_joined || here->goes_on ? 0 : 2),
					(is_joined ? first * 97 : 0) + dealt * 8 + place, 20);
				double is_in = rng_next(&rng), shade = rng_next(&rng), deal = rng_next(&rng), drives = (since - place * 0.03) / 0.41;
				if (is_in >= share) continue;
				if (before) drive(all, road, before, here, place, smoothly(0, 1, drives), shade, deal);
				else if (drives >= 1) put_car(all, road, waits_at(t, road, here, place), lane_at(road, here->goes_on), here->goes_on ? 1 : -1,
					0, shade, deal);
			}
		}
	}
}

/* Along every street with room for cars. */
static void fill_roads(Traffic *all) {
	const Town *t = all->t;
	for (int way = 0; way < 2; way++) {
		const Tracks *along = way ? &t->along_j : &t->along_i, *over = way ? &t->along_i : &t->along_j;
		for (int k = 0; k < over->n; k++) {
			const Track *track = &over->v[k];
			if (!track->is_street || track->to - track->from < 0.45) continue;
			Road road = {.track = track, .along_i = !way};
			for (int at = 0; at < along->n; at++) {
				const Track *block = &along->v[at];
				if (block->is_street) continue;
				if (park_over(t, way ? k : at, way ? at : k) >= 0) {
					road.ends_after = true;
					drive_on(all, &road);
					road = (Road){.track = track, .along_i = !way, .ends_before = true};
					continue;
				}
				ADD(t->arena, road.legs, road.count, (Leg){block->index, block->from, block->to, at ? block[-1].to - block[-1].from : 0,
					at + 1 < along->n ? block[1].to - block[1].from : 0});
			}
			drive_on(all, &road);
		}
	}
}

/* --- Drawing them --- */

/* What stands before a place on the plan. */
static const Horizon *front_of(const Town *t, double i, double j) {
	int a = 0, b = 0;
	while (a < t->along_i.n && !(i >= t->along_i.v[a].from && i < t->along_i.v[a].to)) a++;
	while (b < t->along_j.n && !(j >= t->along_j.v[b].from && j < t->along_j.v[b].to)) b++;
	return a < t->along_i.n && b < t->along_j.n ? t->fronts[a * t->along_j.n + b] : NULL;
}

/* The same to be taken up again. */
static Horizon again(const Horizon *front) { return horizon_part(front, front->min_x, front->max_x); }

/* A place given along a heading and to its right. */
static Vec along(const Mover *m, double on, double aside) { return (Vec){m->i + on * m->hi - aside * m->hj, m->j + on * m->hj + aside * m->hi}; }

/* Something with upright sides, by its corners on the ground, clockwise from above: puts those of its sides that can be
 * seen, and gives them, the top the last. */
static int put_block(Town *t, Horizon *h, int level, Part light, Part shade, const Vec *corners, int count, double z0, double z1, Face faces[6]) {
	Vec top[5];
	int sides = 0;
	for (int k = 0; k < count; k++) {
		Vec at = corners[k], next = corners[(k + 1) % count];
		double left = at.x - next.x, right = next.y - at.y;
		top[k] = view_at(&t->view, at.x, at.y, z1);
		if (left + right <= 1e-6) continue;
		faces[sides] = face_of((Vec[]){view_at(&t->view, at.x, at.y, z0), top[k], view_at(&t->view, next.x, next.y, z1),
			view_at(&t->view, next.x, next.y, z0)}, 4);
		put_seen(t, h, MOVING, level, left > right ? light : shade, &faces[sides++]);
	}
	faces[sides] = face_of(top, count);
	return sides + 1;
}

static void cover_all(Horizon *h, const Face *faces, int count) {
	for (int i = 0; i < count; i++) horizon_cover(h, &faces[i]);
}

#define PLAIN_PART(kind) PART(kind, 0, 0, 0, 0)

static void draw_car(Town *t, Horizon *h, const Mover *car) {
	const CitySorts *sorts = &t->city->sorts[CITY_TRAFFIC];
	int at = sort_dealt(sorts, KIND(GOES_CARS) | KIND(GOES_BUSES), car->deal), shade = SHADES + 1 + (int)js_round(car->shade * (CAR_SHADES - 1));
	if (at < 0) return;
	Part painted[3];
	for (int facing = UP; facing <= SHADE; facing++) painted[facing] = sorts->at[at].has_color ? PART(P_VEHICLE, at, facing, 0, 0) :
		FACE(shade, facing, 0, 0);
	const double length = BODIES[sorts->at[at].kind].length, wide = BODIES[sorts->at[at].kind].width / 2,
		height = BODIES[sorts->at[at].kind].height;
	const double back = length * BODIES[sorts->at[at].kind].cabin_from, front = length * BODIES[sorts->at[at].kind].cabin_to, half = length / 2;
	Face body[6], cabin[6];
	const Vec corners[4] = {along(car, -half, -wide), along(car, half, -wide), along(car, half, wide), along(car, -half, wide)};
	int count = put_block(t, h, ON_TRAFFIC, painted[LIGHT], painted[SHADE], corners, 4, 0.02, height, body);
	put_seen(t, h, MOVING, ON_TRAFFIC, painted[UP], &body[count - 1]);
	if (BODIES[GOES_CARS].width * t->view.half_w > t->unit * 4) {
		const double in = wide * 0.82;
		const Vec over[4] = {along(car, back, -in), along(car, front, -in), along(car, front, in), along(car, back, in)};
		int sides = put_block(t, h, ON_TRAFFIC + 50, PLAIN_PART(P_GLASS), PLAIN_PART(P_GLASS), over, 4, height,
			BODIES[sorts->at[at].kind].cabin_height, cabin);
		put_seen(t, h, MOVING, ON_TRAFFIC + 50, painted[UP], &cabin[sides - 1]);
		cover_all(h, cabin, sides);
	}
	cover_all(h, body, count);
	if (t->hues.light.night > 0.25) {
		const double side = wide * 2;
		put_flat(t, MOVING, ON_LAMP + 20, PLAIN_PART(P_BEAM), (Vec[]){along(car, half, -side * 0.35), along(car, half + 0.42, -side * 0.8),
			along(car, half + 0.42, side * 0.8), along(car, half, side * 0.35)}, 4);
	}
}

/* Every shape cars can come to has its place, whichever comes first. */
static void keep_room(Town *t) {
	const CitySorts *sorts = &t->city->sorts[CITY_TRAFFIC];
	static const uint8_t facings[] = {LIGHT, SHADE, UP};
	for (int i = 0; i < sorts->count + CAR_SHADES; i++) {
		bool is_sort = i < sorts->count;
		if (is_sort && (!sorts->at[i].has_color || sorts->at[i].kind == GOES_BOATS)) continue;
		for (int k = 0; k < 4; k++) {
			int facing = facings[k < 3 ? k : 2];
			put_loop(t, MOVING, ON_TRAFFIC + (k == 3) * 50, is_sort ? PART(P_VEHICLE, i, facing, 0, 0) :
				FACE(SHADES + 1 + i - sorts->count, facing, 0, 0), NULL, 0);
		}
	}
}

/* A car's own shadow, where the houses don't leave the street in shade already. */
static void shade_car(Town *t, const Mover *car) {
	const double width = BODIES[GOES_CARS].width, more = BODIES[GOES_CARS].length - width, reach = 0.14 * t->hues.light.shadow_length;
	double on = (width + more * fabs(car->hi)) / 2, down = (width + more * fabs(car->hj)) / 2;
	const Plot whole = {car->i - on + fmin(reach, 0), car->j - down, car->i + on + fmax(reach, 0), car->j + down};
	Plots left = {0}, near = {0};
	plot_add(t->arena, &left, &whole);
	for (int k = 0; k < t->shades.n; k++) {
		const Plot s = t->shades.v[k];
		if (s.i0 < whole.i1 && s.i1 > whole.i0 && s.j0 < whole.j1 && s.j1 > whole.j0) plot_add(t->arena, &near, &s);
	}
	/* What's left of it with those taken out, in the order of the squares of the plan they come to. */
	for (double i = floor(whole.i0); i <= floor(whole.i1); i++) {
		for (double j = floor(whole.j0); j <= floor(whole.j1); j++) {
			for (int k = 0; k < near.n; k++) {
				const Plot s = near.v[k];
				if (i < floor(s.i0) || i > floor(s.i1) || j < floor(s.j0) || j > floor(s.j1)) continue;
				near.v[k] = (Plot){INFINITY, INFINITY, -INFINITY, -INFINITY};
				Plots kept = {0};
				for (int n = 0; n < left.n; n++) {
					const Plot one = left.v[n];
					bool is_apart = s.i0 >= one.i1 || s.i1 <= one.i0 || s.j0 >= one.j1 || s.j1 <= one.j0;
					double from = fmax(one.j0, s.j0), to = fmin(one.j1, s.j1);
					const Plot parts[4] = {{one.i0, one.j0, one.i1, from}, {one.i0, to, one.i1, one.j1}, {one.i0, from, s.i0, to},
						{s.i1, from, one.i1, to}};
					for (int part = 0; part < 4 && !is_apart; part++)
						if (parts[part].i1 - parts[part].i0 > 1e-3 && parts[part].j1 - parts[part].j0 > 1e-3) plot_add(t->arena, &kept,
							&parts[part]);
					if (is_apart) plot_add(t->arena, &kept, &one);
				}
				left = kept;
			}
		}
	}
	for (int n = 0; n < left.n; n++) put_plot(t, MOVING, ON_SHADOW, PLAIN_PART(P_SHADOW), &left.v[n]);
}

static void lay_cars(Town *t) {
	Traffic all = {.t = t, .amount = fmin(sorts_total(&t->city->sorts[CITY_TRAFFIC], KIND(GOES_CARS) | KIND(GOES_BUSES)), 1)};
	if (all.amount == 0 || BODIES[GOES_CARS].width * t->view.half_w < t->unit * 3) return;
	fill_roads(&all);
	if (!all.count) return;
	keep_room(t);
	Ordered *order = arena_alloc(t->arena, (size_t)all.count * sizeof *order);
	const Horizon **fronts = arena_alloc(t->arena, (size_t)all.count * sizeof *fronts);
	bool *is_drawn = arena_alloc(t->arena, (size_t)all.count);
	for (int i = 0; i < all.count; i++) {
		const Mover *car = &all.cars[i];
		/* What's in front of its far end is in front of all of it. */
		fronts[i] = front_of(t, car->i - (fabs(car->hi) > 0.7 ? 0.25 : 0.09), car->j - (fabs(car->hj) > 0.7 ? 0.25 : 0.09));
		order[i] = (Ordered){-car->i - car->j, i};
	}
	order_up(order, all.count);
	/* Those with the same things in front of them hide one another, the nearest first. */
	for (int k = 0; k < all.count; k++) {
		const Horizon *front = fronts[order[k].at];
		if (!front || is_drawn[order[k].at]) continue;
		Horizon h = again(front);
		for (int i = k; i < all.count; i++) {
			if (fronts[order[i].at] != front) continue;
			is_drawn[order[i].at] = true;
			draw_car(t, &h, &all.cars[order[i].at]);
		}
	}
	if (t->view.half_w * 0.1 >= t->unit * 1.5)
		for (int i = 0; i < all.count; i++) shade_car(t, &all.cars[i]);
}

/* A boat: its hull, a sail out to one side, and what it leaves on the water behind it. */
static void draw_boat(Town *t, const Mover *boat, int sort) {
	const Horizon *front = front_of(t, boat->i, boat->j);
	const View *v = &t->view;
	if (!front) return;
	Horizon h = again(front);
	Face hull[6];
	const Vec corners[5] = {along(boat, -0.27, -0.09), along(boat, 0.08, -0.11), along(boat, 0.33, 0), along(boat, 0.08, 0.11),
		along(boat, -0.27, 0.09)};
	int count = put_block(t, &h, ON_TRAFFIC, PLAIN_PART(P_HULL), PLAIN_PART(P_HULL), corners, 5, 0, 0.09, hull);
	put_seen(t, &h, MOVING, ON_TRAFFIC, PART(P_VEHICLE, sort, SHADE, 0, 0), &hull[count - 1]);
	const Vec mast = along(boat, 0.06, 0), boom = along(boat, -0.27, 0.13), bow = along(boat, 0.3, 0.01);
	const Vec foot = view_at(v, mast.x, mast.y, 0.15);
	Face sail = face_of((Vec[]){view_at(v, mast.x, mast.y, 0.92), foot, view_at(v, boom.x, boom.y, 0.17)}, 3);
	Face jib = face_of((Vec[]){view_at(v, mast.x, mast.y, 0.8), foot, view_at(v, bow.x, bow.y, 0.13)}, 3);
	put_seen(t, &h, MOVING, ON_TRAFFIC + 100, PART(P_VEHICLE, sort, UP, 0, 0), &sail);
	put_seen(t, &h, MOVING, ON_TRAFFIC + 100, PART(P_VEHICLE, sort, SHADE, 0, 0), &jib);
	for (int side = -1; side <= 1; side += 2)
		put_flat(t, MOVING, ON_WATER + 15, PLAIN_PART(P_RIPPLE), (Vec[]){along(boat, -0.27, side * 0.07), along(boat, -0.27, side * 0.1),
			along(boat, -1, side * 0.3), along(boat, -1, side * 0.28)}, 4);
}

/* A boat's round is an oval in one block of a lake, where that's wide enough for one and no tower stands in it. */
static void lay_boats(Town *t) {
	const CitySorts *sorts = &t->city->sorts[CITY_TRAFFIC];
	double amount = fmin(sorts_total(sorts, KIND(GOES_BOATS)), 1);
	for (int k = 0; k < t->cell_count; k++) {
		const Cell *cell = &t->cells[k];
		const Track *across = &t->along_i.v[cell->a], *down = &t->along_j.v[cell->b];
		if (!cell->is_open || cell->count || across->is_street || down->is_street) continue;
		double reach_i = (across->to - across->from) / 2 - 0.55, reach_j = (down->to - down->from) / 2 - 0.55, own[8];
		Rng rng = own_random(t->seed, across->index, down->index, 13);
		for (int i = 0; i < 8; i++) own[i] = rng_next(&rng);
		if (fmin(across->to - across->from, down->to - down->from) < 1.9 || own[0] >= amount) continue;
		double wide = reach_i * (0.35 + own[3] * 0.4), deep = reach_j * (0.35 + own[4] * 0.4), way = own[6] < 0.5 ? 1 : -1;
		double angle = TAU * (own[5] + way * t->flow), hi = -sin(angle) * wide * way, hj = cos(angle) * deep * way, length = hypot(hi, hj);
		if (length == 0) length = 1;
		const Mover boat = {(across->from + across->to) / 2 + (own[1] * 2 - 1) * (reach_i - wide) + cos(angle) * wide,
			(down->from + down->to) / 2 + (own[2] * 2 - 1) * (reach_j - deep) + sin(angle) * deep, hi / length, hj / length, 0, 0};
		draw_boat(t, &boat, sort_dealt(sorts, KIND(GOES_BOATS), own[7]));
	}
}

void moves_lay(Town *t) {
	lay_cars(t);
	lay_boats(t);
}

/* --- Clouds --- */

/* The heaps one is made of, and in how many steps across its outline is drawn. */
#define HEAPS 5
#define STEPS 44

/* Of a size, so far down, and its heaps: where each is, how tall and how wide. All numbers, to go from one to the next. */
typedef struct {
	double size, y, heaps[HEAPS][3];
} Cloud;

static Cloud cloud_at(double seed, int row, int place, double amount) {
	Rng rng = own_random(seed, place, row, 41);
	Cloud c;
	double is_in = rng_next(&rng), large = rng_next(&rng);
	/* Those there grow with how many there are, so none is suddenly in the picture. */
	c.size = held((amount * 1.1 - is_in) * 6, 0, 1) * lerp(0.11, 0.2, large);
	c.y = (rng_next(&rng) - 0.5) * 0.16;
	for (int k = 0; k < HEAPS; k++) {
		double at = (double)k / (HEAPS - 1) * 2 - 1;
		c.heaps[k][0] = at * 0.72 + (rng_next(&rng) - 0.5) * 0.16;
		/* Higher in the middle, low at both ends. */
		c.heaps[k][1] = (1 - at * at * 0.62) * (0.62 + rng_next(&rng) * 0.5);
		c.heaps[k][2] = 0.3 + rng_next(&rng) * 0.16;
	}
	return c;
}

/* How high its top is at a place across it, with every heap so much smaller. */
static double cloud_top(const Cloud *c, double x, double by) {
	double top = 0;
	for (int k = 0; k < HEAPS; k++) {
		double off = (x - c->heaps[k][0]) / (c->heaps[k][2] * by);
		if (fabs(off) < 1) top = fmax(top, c->heaps[k][1] * by * sqrt(1 - off * off));
	}
	return top;
}

static void put_cloud(Town *t, int level, Part part, const Vec *corners, Vec drop) {
	Vec moved[2 * STEPS];
	for (int i = 0; i < 2 * STEPS; i++) moved[i] = (Vec){corners[i].x + drop.x, corners[i].y + drop.y};
	Poly outline = in_picture(t, moved, 2 * STEPS);
	put_loop(t, MOVING, level, part, outline.p, outline.n);
}

/* A row of them, so far down the picture. In one turn of the flow each comes to the next one's place, and has turned into it
 * on the way. */
static void lay_row(Town *t, int at, int row, double down) {
	const CitySort *sort = &t->city->sorts[CITY_CLOUDS].at[at];
	const double seed = t->seed + own_place(sort->id) * 977.0, shorter = fmin(t->w, t->h);
	/* Large ones have more room between them, so they don't lie on each other. */
	const double step = 0.86 * shorter * fmax(sort->size, 0.6), turned = smoothly(0.3, 0.7, t->flow);
	Rng rng = own_random(seed, row, 0, 42);
	const double start = (rng_next(&rng) - 1) * step;
	/* A cloud's shadow falls well below it, over whatever is there. */
	const Vec drop = {t->hues.light.shadow_length * 0.05 * shorter, 0.17 * shorter};
	for (int place = -1; start + (place - 0.5) * step < t->w; place++) {
		Cloud c = cloud_at(seed, row, place, sort->amount), next = cloud_at(seed, row, place + 1, sort->amount);
		double *from_one = &c.size, *from_next = &next.size;
		for (size_t i = 0; i < sizeof c / sizeof(double); i++) from_one[i] = lerp(from_one[i], from_next[i], turned);
		double wide = c.size * sort->size * shorter, from = INFINITY, to = -INFINITY;
		if (wide < shorter * 0.012) continue;
		const Vec middle = {start + (place + t->flow) * step, (down + c.y) * t->h};
		for (int k = 0; k < HEAPS; k++) from = fmin(from, c.heaps[k][0] - c.heaps[k][2]), to = fmax(to, c.heaps[k][0] + c.heaps[k][2]);
		Vec outline[2 * STEPS], shade[2 * STEPS];
		for (int k = 0; k < 2 * STEPS; k++) {
			/* Over the top, and back along its underside from the right: flat but for rounded ends. */
			double x = lerp(from, to, (double)(k <= STEPS ? k : 2 * STEPS - k) / STEPS), top = cloud_top(&c, x, 1), under = top;
			if (k <= STEPS) {
				under = fmin(cloud_top(&c, x - 0.1, 0.62) - 0.12, top);
			} else {
				double end = fmin(x - from, to - x) / 0.22;
				top = under = -(end >= 1 ? 0.24 : 0.24 * sqrt(fmax(1 - (1 - end) * (1 - end), 0)));
			}
			outline[k] = (Vec){middle.x + x * wide, middle.y - top * wide * 0.5};
			shade[k] = (Vec){outline[k].x, middle.y - under * wide * 0.5};
		}
		put_cloud(t, ON_SKY, PLAIN_PART(P_CLOUD_SHADOW), outline, drop);
		put_cloud(t, ON_SKY + 1000 + at * 2000, PART(P_CLOUD, at, LIGHT, 0, 0), outline, (Vec){0, 0});
		put_cloud(t, ON_SKY + 2000 + at * 2000, PART(P_CLOUD, at, SHADE, 0, 0), shade, (Vec){0, 0});
	}
}

void clouds_lay(Town *t) {
	static const uint8_t rows[] = {10, 40, 68, 97};
	const CitySorts *clouds = &t->city->sorts[CITY_CLOUDS];
	for (int at = 0; at < clouds->count; at++)
		for (int row = 0; row < 4 && clouds->at[at].amount > 0; row++) lay_row(t, at, row, rows[row] / 100.0);
}
