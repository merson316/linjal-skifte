#include <stdlib.h>
#include <string.h>

#include "wireframe_parts.h"

/* Solids, land and tunnels drawn in lines, with what's behind them hidden or shining through, as Linjal's wireframe/wireframe.ts and
 * room.ts. */

enum {
	MOST_PIECES = 9000, /* of line in all, and with more everything gets fewer */
	USUAL_COUNT = 20,   /* the count at which each shape has the lines it asks for */
	MOST_LINES = 1200,  /* that a thing starts with, before it gets fewer: only a link asks for more */
	LEVELS = 10,        /* a line is one of so many strengths */
	RAMP = 10,          /* and a colour that runs through the set one of so many */
};

/* A thing as it stands in the picture. */
typedef struct {
	const WireThing *thing;
	Mesh mesh;
	Place *placed; /* its corners, in px from the middle of the picture, z towards you */
	uint32_t key;  /* tells it from the rest, for what's thrown for its lines */
} Stood;

typedef struct {
	Maker *m;
	Wireframe own; /* turned as it drifts */
	const WireThing *things;
	int count;
	double short_side, eye, nearest, drift, near_w, far_w, thin, wide, heaviest, shakes;
	Place light;
	Room window;
	Rgba ground, paints[MOST_COLORS > RAMP ? MOST_COLORS : RAMP];
	int paint_count, dot_sizes;
	Vec asides[MOST_COLORS > RAMP ? MOST_COLORS : RAMP]; /* each ink is printed a little aside */
	bool varies;
	Hiding hiding;
	Pen pen;
} Shot;

static double clamped(double value, double least, double most) { return fmin(fmax(value, least), most); }
static bool runs_itself(int shape) { return shape == WIRE_TUNNEL || shape == WIRE_LAND || shape == WIRE_RIPPLES || shape == WIRE_SUN || shape == WIRE_HYPERCUBE; }
/* Past the picture's edges, so it can't be a ball or be wrung. */
static bool goes_on(int shape) { return shape == WIRE_TUNNEL || shape == WIRE_LAND; }

/* --- A thing as it stands, about its own middle --- */

static void turn_all(Mesh *mesh, double angle, int one, int other) {
	const double across = cos(angle), up = sin(angle);
	for (int i = 0; angle != 0 && i < mesh->spot_count; i++) {
		double *v = mesh->spots[i].v;
		const double a = v[one] * across - v[other] * up, b = v[one] * up + v[other] * across;
		v[one] = a, v[other] = b;
	}
}

static double wave(double a, double b, double off, double drift) { return sin(a * 2.3 + off + drift) * cos(b * 1.9 - off * 1.7 + sin(drift) * 0.8); }

static Place middle_of(const int *face, int count, const Place *spots) {
	Place sum = {{0, 0, 0}};
	for (int i = 0; i < count; i++)
		for (int k = 0; k < 3; k++) sum.v[k] += spots[face[i]].v[k];
	for (int k = 0; k < 3; k++) sum.v[k] /= count;
	return sum;
}

/* Its faces by themselves, each a little smaller and a little further out. */
static Mesh burst_of(Arena *arena, const Mesh *mesh, double by) {
	const double less = 1 - fmin(by, 1) * 0.35, out = by * 0.45;
	Mesh made = {.spots = arena_alloc(arena, (size_t)mesh->faces.used * sizeof(Place)), .rolls = mesh->rolls};
	made.rolls.by_face = true;
	for (int f = 0; f < mesh->faces.count; f++) {
		const int from = corners_from(&mesh->faces, f), count = mesh->faces.ends[f] - from, first = made.spot_count;
		const int *face = &mesh->faces.at[from];
		const Place middle = middle_of(face, count, mesh->spots), normal = face_normal(face, count, mesh->spots);
		for (int i = 0; i < count; i++) {
			for (int k = 0; k < 3; k++) made.spots[first + i].v[k] = middle.v[k] + (mesh->spots[face[i]].v[k] - middle.v[k]) * less + normal.v[k] * out;
			corners_add(arena, &made.ways, first + i), corners_add(arena, &made.faces, first + i);
		}
		corners_add(arena, &made.ways, first);
		corners_end(arena, &made.ways), corners_end(arena, &made.faces);
		made.spot_count += count;
	}
	return made;
}

/* Faces turned so the outside is out, in what has an inside. */
static void face_out(Mesh *mesh) {
	double inside = 0;
	for (int f = 0; f < mesh->faces.count; f++) {
		const int from = corners_from(&mesh->faces, f), count = mesh->faces.ends[f] - from;
		inside += place_dot(middle_of(&mesh->faces.at[from], count, mesh->spots), face_normal(&mesh->faces.at[from], count, mesh->spots));
	}
	for (int f = 0; inside < 0 && f < mesh->faces.count; f++)
		for (int a = corners_from(&mesh->faces, f), b = mesh->faces.ends[f] - 1; a < b; a++, b--) {
			const int held = mesh->faces.at[a];
			mesh->faces.at[a] = mesh->faces.at[b], mesh->faces.at[b] = held;
		}
}

static Mesh standing(const Shot *s, Arena *arena, const WireThing *thing, double fineness, double further) {
	const Wireframe *own = &s->own;
	const Pattern *p = s->m->p;
	const double whole = p->finish.flow_shift - floor(p->finish.flow_shift), drift = s->drift * TAU;
	const bool runs = runs_itself(thing->shape);
	Mesh mesh = wire_shape(arena, thing->shape, (MadeBy){.lines = (int)clamped(js_round(thing->line_count * fineness), 1, MOST_LINES), .form = thing->form,
		.flow = runs ? whole * thing->spin : 0, .seed = p->seed + own_place(thing->id) * 7.0});
	for (int i = 0; i < mesh.spot_count; i++) {
		double *v = mesh.spots[i].v;
		if (own->roundness > 0 && !goes_on(thing->shape) && thing->shape != WIRE_SUN) {
			const double by = 1 + (1 / place_long(mesh.spots[i]) - 1) * own->roundness;
			for (int k = 0; k < 3; k++) v[k] *= by;
		}
		v[1] *= thing->tallness;
		if (thing->twist != 0) {
			/* The tunnel is wrung along the way through it, everything else about its axis. */
			const bool is_tunnel = thing->shape == WIRE_TUNNEL;
			const double far = is_tunnel ? v[2] / 8 : thing->shape == WIRE_SUN ? 0 : v[1] / 2, angle = far * thing->twist * TAU;
			double *other = &v[is_tunnel ? 1 : 2];
			const double a = v[0] * cos(angle) - *other * sin(angle), b = v[0] * sin(angle) + *other * cos(angle);
			v[0] = a, *other = b;
		}
		if (own->melt > 0) {
			/* Bent out of shape by slow waves, which come back to where they were as the drift goes round once. */
			const double x = v[0], y = v[1], z = v[2];
			v[0] = x + wave(y, z, 0.4, drift) * own->melt * 0.55, v[1] = y + wave(z, x, 2.1, drift) * own->melt * 0.55;
			v[2] = z + wave(x, y, 4.2, drift) * own->melt * 0.55;
		}
	}
	if (mesh.is_closed) face_out(&mesh);
	if (own->burst > 0 && mesh.faces.count) mesh = burst_of(arena, &mesh, own->burst);
	turn_all(&mesh, (thing->turn + own->turn + further + (runs ? 0 : whole * thing->spin * 360)) * M_PI / 180, 0,
		thing->shape == WIRE_SUN || thing->shape == WIRE_TUNNEL ? 1 : 2);
	turn_all(&mesh, -(thing->tilt + own->tilt) * M_PI / 180, 1, 2);
	turn_all(&mesh, thing->roll * M_PI / 180, 0, 1);
	return mesh;
}

static void place_all(const Shot *s, Arena *arena, double fineness, double further, Stood *out) {
	for (int i = 0; i < s->count; i++) {
		const WireThing *thing = &s->things[i];
		const double half = thing->size * s->short_side / 2;
		const double at[] = {(thing->x - 0.5) * s->m->w, (thing->y - 0.5) * s->m->h, thing->nearness * s->short_side};
		Stood *one = &out[i];
		*one = (Stood){.thing = thing, .mesh = standing(s, arena, thing, fineness, further), .key = (uint32_t)(int64_t)(s->m->p->seed * 131.0 + i * 9176)};
		one->placed = one->mesh.spots;
		for (int k = 0; k < one->mesh.spot_count; k++)
			for (int axis = 0; axis < 3; axis++) one->placed[k].v[axis] = at[axis] + one->placed[k].v[axis] * half;
	}
}

/* How many pieces of line there'd be. Each thing is made by itself for that, so no link can fill the memory. */
static double pieces_at(const Shot *s, double fineness) {
	double sum = 0;
	for (int i = 0; i < s->count; i++) {
		Arena *arena = arena_new();
		const Mesh mesh = standing(s, arena, &s->things[i], fineness, 0);
		sum += mesh.ways.used - mesh.ways.count;
		arena_free(arena);
	}
	return sum;
}

/* --- How it's seen --- */

static Place seen_at(const Shot *s, Place at, Vec aside) {
	const double w = s->eye / (s->eye - at.v[2]);
	return (Place){{s->m->w / 2 + at.v[0] * w * s->own.zoom + aside.x, s->m->h / 2 + at.v[1] * w * s->own.zoom + aside.y, w}};
}
static bool sees_front(const Shot *s, const Place *placed, const int *face, int count) {
	const double *at = placed[face[0]].v;
	return place_dot(face_normal(face, count, placed), (Place){{-at[0], -at[1], s->eye - at[2]}}) > 0;
}

/* The part of a line in front of you, where it goes past your eye. */
static bool before_eye(Place a, Place b, double nearest, double *from, double *to) {
	const bool one = a.v[2] > nearest, other = b.v[2] > nearest;
	const double share = one == other ? 0 : (nearest - a.v[2]) / (b.v[2] - a.v[2]);
	*from = one ? share : 0, *to = !one && other ? share : 1;
	return !one || !other;
}

static void hide_behind(Shot *s, const Stood *one) {
	const Corners *faces = &one->mesh.faces;
	for (int f = 0; f < faces->count; f++) {
		const int from = corners_from(faces, f), count = faces->ends[f] - from, *face = &faces->at[from];
		if (one->mesh.is_closed && !sees_front(s, one->placed, face, count)) continue;
		/* A face that goes past your eye is cut off before it. */
		Place first = {{0}}, last = {{0}};
		int n = 0;
		for (int i = 0; i < count; i++) {
			const Place a = one->placed[face[i]], b = one->placed[face[(i + 1) % count]];
			double part[2];
			if (!before_eye(a, b, s->nearest, &part[0], &part[1])) continue;
			for (int k = 0; k < 1 + (part[1] < 1); k++) {
				const Place seen = seen_at(s, place_between(a, b, part[k]), (Vec){0, 0});
				if (n > 1) hiding_add(&s->hiding, first, last, seen);
				if (!n++) first = seen;
				last = seen;
			}
		}
	}
}

/* What the faces beside each line are like: how many are turned this way and away, and how lit they are. */
typedef struct {
	int front, back;
	double lit;
} Beside;
typedef struct {
	Known known;
	Beside *all;
	int count;
	Corners folds; /* the bends in faces that don't lie flat, seen from their side: outlines too */
	int *fold_faces;
} Edging;

static Beside *beside(Edging *sides, int a, int b, bool adds) {
	const int at = known_as(&sides->known, a < b ? a : b, a < b ? b : a, 0, adds ? sides->count : -1);
	if (at < 0) return NULL;
	if (at == sides->count) sides->all[sides->count++] = (Beside){0, 0, 0};
	return &sides->all[at];
}

static Edging sides_of(const Shot *s, Arena *arena, const Stood *one) {
	const Corners *faces = &one->mesh.faces;
	Edging sides = {.known.arena = arena, .all = arena_alloc(arena, (size_t)(faces->used + faces->count + 1) * sizeof(Beside)),
		.fold_faces = arena_alloc(arena, (size_t)(faces->count + 1) * sizeof(int))};
	for (int f = 0; f < faces->count; f++) {
		const int from = corners_from(faces, f), count = faces->ends[f] - from, *face = &faces->at[from];
		const bool is_front = sees_front(s, one->placed, face, count);
		const double lit = place_dot(face_normal(face, count, one->placed), s->light) * (is_front || one->mesh.is_closed ? 1 : -1);
		for (int i = 0; i < count; i++) {
			Beside *by = beside(&sides, face[i], face[(i + 1) % count], true);
			by->front += is_front, by->back += !is_front, by->lit += lit;
		}
		if (one->mesh.is_closed || count != 4) continue;
		if (sees_front(s, one->placed, face, 3) == sees_front(s, one->placed, (int[]){face[0], face[2], face[3]}, 3)) continue;
		sides.fold_faces[sides.folds.count] = f;
		corners_add(arena, &sides.folds, face[0]), corners_add(arena, &sides.folds, face[2]);
		corners_end(arena, &sides.folds);
		*beside(&sides, face[0], face[2], true) = (Beside){1, 1, lit * 2};
	}
	return sides;
}

/* What a line goes by whichever row it has come to, and where along it a place is. */
typedef struct {
	int line, piece, turn; /* after how many places it's the same again, if it moves along itself */
	double along;
	bool is_end;
} Name;

static int now_at(const Mesh *mesh, int row) {
	const int again = mesh->rolls.again;
	return ((row + (int)floor(mesh->rolls.gone)) % again + again) % again;
}
static Name name_of_line(const Mesh *mesh, int way, int place) {
	const int count = mesh->ways.count, face = mesh->rolls.by_face ? way % count : way - count;
	Name name = {.line = way, .piece = place, .along = place};
	if (!mesh->rolls.any) return name;
	/* What's at either end is always there, for the others to come out of and go into. */
	if (!mesh->rolls.by_face && (way == 0 || way == mesh->rolls.rows)) {
		name.line = 0, name.is_end = true;
	} else if (face >= 0) {
		name.line = count + now_at(mesh, face / mesh->rolls.across) * mesh->rolls.across + face % mesh->rolls.across;
	} else if (way <= mesh->rolls.rows) {
		name.line = now_at(mesh, way);
	} else {
		name.piece = now_at(mesh, place), name.along = name.piece, name.turn = mesh->rolls.again;
	}
	return name;
}

/* A pace of waves along a line, a whole number of them where the line is the same again. */
static double whole_waves(double pace, int turn) { return turn ? js_round(pace * turn / TAU) * TAU / turn : pace; }

static double far_of(const Shot *s, double w) { return clamped((s->near_w - w) / fmax(s->near_w - s->far_w, 1e-9), 0, 1); }
static int level_of(const Shot *s, double strength) { return s->varies ? (int)clamped(js_round(strength * LEVELS), 0, LEVELS) : LEVELS; }
static Rgba color_at(const Shot *s, int paint, int level) {
	return level >= LEVELS ? s->paints[paint] : color_mix(s->ground, s->paints[paint], level / (double)LEVELS);
}
static int paint_at(const Shot *s, const WireThing *thing, Place seen) {
	if (s->own.colored_by == WIRE_BY_DEPTH) return (int)js_round(far_of(s, seen.v[2]) * (RAMP - 1));
	if (s->own.colored_by == WIRE_BY_HEIGHT) return (int)js_round(clamped(seen.v[1] / s->m->h, 0, 1) * (RAMP - 1));
	return (int)fmax(thing->color_number - 2, 0) % s->paint_count;
}

/* A sun is far away and still bright. */
static double dims_of(const WireThing *thing) { return thing->shape == WIRE_SUN ? 0.45 : 0.94; }

/* Which part of a line is in the window. */
static bool inside_of(Place a, Place b, const Room *window, double *from, double *to) {
	const double least[] = {window->x, window->y}, most[] = {window->x + window->width, window->y + window->height};
	*from = 0, *to = 1;
	for (int k = 0; k < 2; k++) {
		const double step = b.v[k] - a.v[k];
		if (fabs(step) < 1e-9) {
			if (a.v[k] < least[k] || a.v[k] > most[k]) return false;
			continue;
		}
		const double one = (least[k] - a.v[k]) / step, other = (most[k] - a.v[k]) / step;
		*from = fmax(*from, fmin(one, other)), *to = fmin(*to, fmax(one, other));
	}
	return *from <= *to;
}

/* A line being drawn, for as long as it's one colour and one strength. */
typedef struct {
	Vec *spots;
	double *shares, dry_at, off, share, heavy, dims;
	int count, room, level, paint, corners;
	bool is_dry;
	Arena *arena;
	Name name;
	const WireThing *thing;
	Place a, b;
} Run;

static void put_run(Shot *s, Run *run) {
	bool thins = false;
	for (int i = 0; i < run->count; i++) {
		thins |= run->shares[i] < 0.995;
		run->shares[i] = js_round(run->shares[i] * 1000) / 1000;
	}
	const Rgba color = color_at(s, run->paint, run->level);
	if (run->count > 1 && thins) pen_curve(&s->pen, run->spots, run->count, &(PenLine){.color = color, .width = s->wide, .shares = run->shares, .how = PEN_ROUND});
	else if (run->count > 1) pen_line(&s->pen, run->spots, run->count, color, s->wide, 0, PEN_ROUND);
	run->count = 0;
}

static void add_point(const Shot *s, Run *run, double t) {
	const Wireframe *own = &s->own;
	const Place at = place_between(run->a, run->b, t);
	if (run->count == run->room) {
		const Run old = *run;
		run->room = old.room ? old.room * 2 : 128;
		run->spots = arena_alloc(run->arena, (size_t)run->room * sizeof *run->spots), run->shares = arena_alloc(run->arena, (size_t)run->room * sizeof *run->shares);
		if (old.count) memcpy(run->spots, old.spots, (size_t)old.count * sizeof *old.spots), memcpy(run->shares, old.shares, (size_t)old.count * sizeof *old.shares);
	}
	const double along = run->name.along - 1 + t, from = fabs(along / (run->name.turn ? run->name.turn : run->corners - 1) - run->dry_at);
	const double dry = run->is_dry ? clamped((run->name.turn ? fmin(from, 1 - from) : from) * 3.2, LERP(0.6, 0.1, own->wear), 1) : 1;
	const double worn = (1 - own->wear * 0.45 * run->off) * dry;
	const double across = along * whole_waves(3.91, run->name.turn) + run->off * 40, down = along * whole_waves(2.99, run->name.turn) + run->off * 40;
	run->shares[run->count] = clamped(run->heavy * worn * (1 - own->thinning * 0.88 * far_of(s, at.v[2])), 0.02, 1);
	run->spots[run->count++] = (Vec){at.v[0] + s->asides[run->paint].x + sin(across) * s->shakes,
		at.v[1] + s->asides[run->paint].y + cos(down + run->dry_at * 9) * s->shakes};
}

/* A piece of the line from `run->a` to `run->b`, between two shares of the way along it. */
static void stretch(Shot *s, Run *run, double low, double high, double strength) {
	const Wireframe *own = &s->own;
	if (high - low < 1e-6 || strength <= 0) {
		put_run(s, run);
		return;
	}
	const Place first = place_between(run->a, run->b, low), last = place_between(run->a, run->b, high);
	const double length = js_hypot(last.v[0] - first.v[0], last.v[1] - first.v[1]);
	const double pieces = clamped(ceil(fmax(fmax(s->shakes > 0 || run->is_dry ? length / (s->short_side * 0.03) : 1,
		fabs(far_of(s, first.v[2]) - far_of(s, last.v[2])) * LEVELS * own->fade),
		own->colored_by == WIRE_BY_HEIGHT ? fabs(first.v[1] - last.v[1]) / s->m->h * RAMP : 1)), 1, 60);
	for (int k = 0; k < pieces; k++) {
		const double t0 = LERP(low, high, k / pieces), t1 = LERP(low, high, (k + 1) / pieces);
		const Place middle = place_between(run->a, run->b, (t0 + t1) / 2);
		const int level = level_of(s, strength * (1 - own->fade * run->dims * pow(far_of(s, middle.v[2]), 1.25))), paint = paint_at(s, run->thing, middle);
		if (!level) {
			put_run(s, run);
			continue;
		}
		if (!run->count || run->level != level || run->paint != paint) {
			put_run(s, run);
			run->level = level, run->paint = paint;
			add_point(s, run, t0);
		}
		add_point(s, run, t1);
	}
}

static void draw_way(Shot *s, Arena *arena, const Stood *one, Edging *sides, const int *way, int count, int number, double share, int echo, const Place *seen, Vec aside) {
	const Wireframe *own = &s->own;
	const int line = name_of_line(&one->mesh, number, 0).line;
	Run run = {.arena = arena, .corners = count, .thing = one->thing, .dims = dims_of(one->thing)};
	/* Here and there the pen runs dry, always in the same place of the same line. */
	run.dry_at = throw_at(line * 5 + 1, 11, one->key), run.is_dry = throw_at(line * 5 + 2, 11, one->key) < own->wear * 0.85, run.off = throw_at(line * 5 + 3, 11, one->key);
	for (int i = 1; i < count; i++) {
		const Place from = one->placed[way[i - 1]], to = one->placed[way[i]];
		double part[2], shown[2];
		run.name = name_of_line(&one->mesh, number, i);
		const bool is_there = before_eye(from, to, s->nearest, &part[0], &part[1]) &&
			(run.name.is_end || own->loss <= 0 || throw_at(run.name.line, run.name.piece, one->key) >= own->loss);
		const bool is_whole = part[0] == 0 && part[1] == 1;
		if (is_there) {
			run.a = is_whole ? seen[way[i - 1]] : seen_at(s, place_between(from, to, part[0]), aside);
			run.b = is_whole ? seen[way[i]] : seen_at(s, place_between(from, to, part[1]), aside);
		}
		if (!is_there || !inside_of(run.a, run.b, &s->window, &shown[0], &shown[1])) {
			put_run(s, &run);
			continue;
		}
		const Beside *by = beside(sides, way[i - 1], way[i], false);
		const double lit = by ? by->lit / (by->front + by->back) : 0;
		run.heavy = (by && by->front && by->back ? own->outline_width : 1) * LERP(1, clamped(0.95 - lit * 1.15, 0.12, 1.8), own->shade) / s->heaviest;
		/* Echoes lie behind all of it. */
		int hidden;
		if (!echo && one->mesh.is_closed && by && !by->front) hidden = -1;
		else hidden = hidden_in(&s->hiding, echo ? (Place){{run.a.v[0], run.a.v[1], 1e-6}} : run.a, echo ? (Place){{run.b.v[0], run.b.v[1], 1e-6}} : run.b);
		double at = 0;
		for (int k = 0; k < abs(hidden); k++) {
			const Vec gone = hidden < 0 ? (Vec){0, 1} : s->hiding.found[k];
			if (gone.x > at) stretch(s, &run, fmax(at, shown[0]), fmin(gone.x, shown[1]), share);
			stretch(s, &run, fmax(gone.x, shown[0]), fmin(gone.y, shown[1]), share * own->behind);
			at = gone.y;
		}
		if (at < 1) stretch(s, &run, fmax(at, shown[0]), shown[1], share);
		if (!is_whole) put_run(s, &run);
	}
	put_run(s, &run);
}

static void draw_dot(Shot *s, const Stood *one, Place seen, double share, int echo) {
	const Wireframe *own = &s->own;
	const bool hides = is_hidden(&s->hiding, echo ? (Place){{seen.v[0], seen.v[1], 1e-6}} : seen);
	const double far = far_of(s, seen.v[2]);
	const int level = level_of(s, share * (hides ? own->behind : 1) * (1 - own->fade * dims_of(one->thing) * pow(far, 1.25)));
	const int paint = paint_at(s, one->thing, seen);
	if (level) pen_dot(&s->pen, (Vec){seen.v[0] + s->asides[paint].x, seen.v[1] + s->asides[paint].y}, fmax(1 - own->thinning * 0.88 * far, 1.0 / s->dot_sizes),
		color_at(s, paint, level), fmax(own->point_size * s->thin, 0.5), s->dot_sizes);
}

static void draw_in(Shot *s, const Stood *all, int echo) {
	const Wireframe *own = &s->own;
	const double share = echo ? own->echo_strength * pow(1 - (echo - 1) / own->echo_count, 1.2) : 1, angle = own->echo_angle * M_PI / 180;
	const double by = echo * own->echo_shift * s->short_side * 0.12;
	const Vec aside = {cos(angle) * by, sin(angle) * by};
	for (int i = 0; i < s->count; i++) {
		const Stood *one = &all[i];
		const Mesh *mesh = &one->mesh;
		Arena *arena = arena_new();
		s->pen.scratch = arena_new();
		Edging sides = sides_of(s, arena, one);
		Place *seen = arena_alloc(arena, ((size_t)mesh->spot_count + 1) * sizeof *seen);
		for (int k = 0; k < mesh->spot_count; k++) seen[k] = seen_at(s, one->placed[k], aside);
		for (int k = 0; k < mesh->ways.count + sides.folds.count; k++) {
			const bool folds = k >= mesh->ways.count;
			const Corners *of = folds ? &sides.folds : &mesh->ways;
			const int w = folds ? k - mesh->ways.count : k, from = corners_from(of, w);
			Arena *run = arena_new();
			draw_way(s, run, one, &sides, &of->at[from], of->ends[w] - from, folds ? mesh->ways.count + sides.fold_faces[w] : k, share, echo, seen, aside);
			arena_free(run);
		}
		bool *used = arena_alloc(arena, (size_t)mesh->spot_count + 1);
		memset(used, 0, (size_t)mesh->spot_count + 1);
		for (int k = 0; own->point_size > 0 && k < mesh->ways.used; k++) {
			const int at = mesh->ways.at[k];
			if (!used[at] && one->placed[at].v[2] < s->nearest) draw_dot(s, one, seen[at], share, echo);
			used[at] = true;
		}
		arena_free(s->pen.scratch), arena_free(arena);
	}
}

static void draw_stars(Shot *s, Rgba ink) {
	const Room *window = s->pen.window;
	Rng rng = rng_make(s->m->p->seed * 613.0 + 9);
	const Rgba color = color_mix(s->ground, ink, color_lightness(s->ground) > 0.6 ? 0.6 : 0.75);
	s->pen.window = NULL;
	for (int i = 0; i < s->own.star_count; i++) {
		if (!i) pen_dots(&s->pen, color, s->short_side * 0.0042, 4);
		const double x = rng_next(&rng) * s->m->w, y = rng_next(&rng) * s->m->h, share = ceil(pow(rng_next(&rng), 3) * 4) / 4;
		if (!is_hidden(&s->hiding, (Place){{x, y, 1e-6}})) pen_dot(&s->pen, (Vec){x, y}, share, color, s->short_side * 0.0042, 4);
	}
	s->pen.window = window;
}

void add_wireframe(Maker *m) {
	const Pattern *p = m->p;
	Shot shot = {.m = m, .own = p->wireframe, .short_side = fmin(m->w, m->h)}, *s = &shot;
	Wireframe *own = &s->own;
	WireThing dealt[MOST_WIRE_THINGS];
	s->things = own->things, s->count = own->thing_count;
	if (own->deals_things) s->things = dealt, s->count = wire_deal(p, m->w / m->h, dealt);
	s->drift = p->finish.field_shift - js_round(p->finish.field_shift);
	/* Drifting, it's seen from one side and then the other. */
	own->turn += sin(s->drift * TAU) * p->finish.field_reach * 50;
	own->tilt += (1 - cos(s->drift * TAU)) * p->finish.field_reach * 12;
	const double beside = s->short_side, angle = own->light_angle * M_PI / 180;
	const Rgba *marks = mark_colors(p);
	const int ink_count = mark_count(p);
	Rgba inks[MOST_COLORS];
	s->ground = color_mix(p->colors[0], marks[0], own->washed * 0.14);
	for (int i = 0; i < ink_count; i++) inks[i] = color_mix(marks[i], s->ground, own->washed * 0.45);
	/* Where you look from: the nearer, the stronger the perspective. */
	s->eye = beside * 1.2 / fmax(own->perspective, 0.012), s->nearest = s->eye * 0.93;
	s->light = place_unit((Place){{cos(angle), sin(angle), 0.55}});
	const double most = MOST_PIECES / (1 + own->echo_count);
	double fineness = p->count / (double)USUAL_COUNT;
	for (int tries = 0; tries < 6; tries++) {
		const double pieces = pieces_at(s, fineness);
		if (pieces <= most) break;
		fineness *= fmin(sqrt(most / pieces), 0.94);
	}
	/* From the nearest to the furthest that anything can be however it's turned, so nothing flickers. */
	s->near_w = 1e-6, s->far_w = 1e6;
	for (int i = 0; i < s->count; i++) {
		const WireThing *t = &s->things[i];
		const double half = t->size * beside / 2, reach = half * (goes_on(t->shape) ? 1 : fmax(t->tallness, 1) * (1 + own->burst * 0.3));
		const double ends[] = {t->nearness * beside + reach, t->nearness * beside - (goes_on(t->shape) ? half * 13 : reach)};
		for (int k = 0; k < 2; k++) {
			const double w = s->eye / (s->eye - fmin(ends[k], s->nearest));
			s->near_w = fmax(s->near_w, w), s->far_w = fmin(s->far_w, w);
		}
	}
	const double margin = beside * 0.01;
	s->window = (Room){-margin, -margin, m->w + margin * 2, m->h + margin * 2};
	Arena *arena = arena_new();
	Stood stood[MOST_WIRE_THINGS];
	place_all(s, arena, fineness, 0, stood);
	s->hiding = (Hiding){.least_x = -margin, .least_y = -margin, .most_x = m->w + margin, .most_y = m->h + margin, .clearly = beside * 0.003 / s->eye, .arena = arena};
	for (int i = 0; i < s->count; i++) hide_behind(s, &stood[i]);
	hiding_ready(&s->hiding);

	const bool is_ramp = own->colored_by != WIRE_BY_THING;
	s->thin = beside * 0.0026 * own->line_width, s->heaviest = fmax(own->outline_width, 1) * (1 + own->shade * 0.8), s->wide = s->thin * s->heaviest;
	s->paint_count = is_ramp ? RAMP : ink_count, s->dot_sizes = own->thinning > 0 && !is_ramp ? 3 : 1;
	s->varies = own->fade > 0 || own->behind > 0 || own->echo_count > 0, s->shakes = own->shake * beside * 0.005;
	Rng places = rng_make(p->seed * 17.0 + 2);
	for (int i = 0; i < s->paint_count; i++) {
		const double way = rng_next(&places) * TAU, by = own->misprint * beside * 0.016;
		s->paints[i] = is_ramp ? color_ramp(inks, ink_count, i / (RAMP - 1.0)) : inks[i];
		s->asides[i] = (Vec){cos(way) * by, sin(way) * by};
	}
	add_backdrop(m);
	m->scene.items[0].color = s->ground;
	s->pen = (Pen){.m = m, .window = &s->window, .scratch = arena};
	if (own->star_count > 0) draw_stars(s, inks[ink_count - 1]);
	/* Faint ones first, so strong ones are drawn over them, and each is there in every frame. */
	for (int level = s->varies ? 1 : LEVELS; level <= LEVELS; level++)
		for (int paint = 0; paint < s->paint_count; paint++) {
			pen_line(&s->pen, NULL, 0, color_at(s, paint, level), s->wide, 0, PEN_ROUND);
			if (own->point_size > 0) pen_dots(&s->pen, color_at(s, paint, level), fmax(own->point_size * s->thin, 0.5), s->dot_sizes);
		}
	for (int echo = (int)own->echo_count; echo > 0; echo--) {
		Arena *behind = arena_new();
		Stood further[MOST_WIRE_THINGS];
		place_all(s, behind, fineness, own->echo_turn * echo, further);
		draw_in(s, further, echo);
		arena_free(behind);
	}
	draw_in(s, stood, 0);
	pen_end(&s->pen, 0, 0);
	arena_free(arena);
}
