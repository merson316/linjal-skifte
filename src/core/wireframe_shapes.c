#include <string.h>

#include "wireframe_parts.h"

/* The things Wireframe draws, each two across and about its own middle, as Linjal's wireframe/solids.ts and surfaces.ts. */

#define GOLD ((1 + sqrt(5)) / 2) /* all there is to a dodecahedron and an icosahedron */

static double smoothly(double from, double to, double value) {
	const double t = fmin(fmax((value - from) / (to - from), 0), 1);
	return t * t * (3 - 2 * t);
}

/* --- Solids --- */

/* A flat face of three corners, each of its sides in so many pieces. */
static Mesh triangle_of(Arena *arena, const Place *of, int pieces) {
	Mesh mesh = {.spots = arena_alloc(arena, (size_t)(pieces + 1) * (size_t)(pieces + 2) / 2 * sizeof(Place)), .is_closed = true};
	for (int row = 0; row <= pieces; row++) {
		const Place from = place_between(of[0], of[1], row / (double)pieces), to = place_between(of[0], of[2], row / (double)pieces);
		for (int place = 0; place <= row; place++) mesh.spots[mesh.spot_count++] = row ? place_between(from, to, place / (double)row) : of[0];
	}
#define AT(row, place) ((row) * ((row) + 1) / 2 + (place))
	for (int i = 0; i < pieces; i++) {
		for (int k = 0; k <= i + 1; k++) corners_add(arena, &mesh.ways, AT(i + 1, k));
		corners_end(arena, &mesh.ways);
		for (int k = 0; k <= pieces - i; k++) corners_add(arena, &mesh.ways, AT(i + k, i));
		corners_end(arena, &mesh.ways);
		for (int k = 0; k <= pieces - i; k++) corners_add(arena, &mesh.ways, AT(i + k, k));
		corners_end(arena, &mesh.ways);
		for (int k = 0; k < 2 * i + 1; k++, corners_end(arena, &mesh.faces)) {
			const int at = k <= i ? k : k - i - 1;
			corners_add(arena, &mesh.faces, AT(i, at)), corners_add(arena, &mesh.faces, AT(i + 1, at + (k > i)));
			corners_add(arena, &mesh.faces, k <= i ? AT(i + 1, at + 1) : AT(i, at + 1));
		}
	}
	return mesh;
}

typedef struct {
	const Place *corners;
	Place middle;
	int pieces;
} Facet;

static Place in_square(const void *of, int row, int place) {
	const Facet *f = of;
	const double along = place / (double)f->pieces;
	return place_between(place_between(f->corners[0], f->corners[1], along), place_between(f->corners[3], f->corners[2], along), row / (double)f->pieces);
}
static Place in_rings(const void *of, int row, int place) {
	const Facet *f = of;
	return place_between(f->corners[place], f->middle, row / (double)f->pieces);
}

/* A flat face of any number of corners, with so many smaller ones of its kind inside. */
static Mesh ringed_face(Arena *arena, const Place *corners, int count, int pieces) {
	Facet f = {corners, {{0, 0, 0}}, pieces};
	for (int i = 0; i < count; i++)
		for (int k = 0; k < 3; k++) f.middle.v[k] += corners[i].v[k];
	for (int k = 0; k < 3; k++) f.middle.v[k] /= count;
	Mesh mesh = mesh_grid(arena, pieces - 1, count, in_rings, &f, WRAPS_ACROSS);
	for (int i = 0; i < count; i++) corners_add(arena, &mesh.faces, (pieces - 1) * count + i);
	corners_end(arena, &mesh.faces);
	mesh.is_closed = true;
	return mesh;
}

enum { MOST_CORNERS = 20 };

static int cube_corners(Place *out) {
	for (int i = 0; i < 8; i++) out[i] = (Place){{i & 4 ? 1 : -1, i & 2 ? 1 : -1, i & 1 ? 1 : -1}};
	return 8;
}
static int octahedron_corners(Place *out) {
	for (int i = 0; i < 6; i++) out[i] = (Place){{0, 0, 0}}, out[i].v[(3 - i % 3) % 3] = i < 3 ? -1 : 1;
	return 6;
}
/* Three at a time, each the one before with its places moved along. */
static int turned_thrice(Place *out, double a, double b) {
	for (int i = 0; i < 12; i++) {
		const double of[] = {0, i < 6 ? -a : a, i / 3 % 2 ? b : -b};
		for (int k = 0; k < 3; k++) out[i].v[k] = of[(k + i % 3) % 3];
	}
	return 12;
}
static int solid_corners(enum WireShape shape, Place *out) {
	if (shape == WIRE_CUBE) return cube_corners(out);
	if (shape == WIRE_OCTAHEDRON) return octahedron_corners(out);
	if (shape == WIRE_ICOSAHEDRON) return turned_thrice(out, 1, GOLD);
	return cube_corners(out), turned_thrice(&out[8], GOLD, 1 / GOLD), MOST_CORNERS;
}

/* The corners of a solid that lie on one side of it together, in order round each face. The sides are where another solid's corners are. */
static Mesh solid_of(Arena *arena, enum WireShape shape, enum WireShape sides, int pieces) {
	Place corners[MOST_CORNERS], normals[MOST_CORNERS];
	const int count = solid_corners(shape, corners), faces = solid_corners(sides, normals);
	Mesh all = {.is_closed = true};
	for (int i = 0; i < count && shape != WIRE_OCTAHEDRON; i++) corners[i] = place_unit(corners[i]);
	for (int i = 0; i < faces; i++) {
		const double length = place_long(normals[i]);
		const Place up = place_unit(normals[i]);
		double top = -INFINITY, angles[MOST_CORNERS];
		for (int k = 0; k < count; k++) top = fmax(top, place_dot(corners[k], normals[i]));
		Place on[MOST_CORNERS], middle, first = {{0}}, side = {{0}};
		for (int k = 0; k < 3; k++) middle.v[k] = up.v[k] * top / length;
		int n = 0;
		for (int k = 0; k < count; k++) {
			if (place_dot(corners[k], normals[i]) <= top - 1e-6) continue;
			const Place from = {{corners[k].v[0] - middle.v[0], corners[k].v[1] - middle.v[1], corners[k].v[2] - middle.v[2]}};
			if (!n) {
				first = place_unit(from);
				side = (Place){{up.v[1] * first.v[2] - up.v[2] * first.v[1], up.v[2] * first.v[0] - up.v[0] * first.v[2], up.v[0] * first.v[1] - up.v[1] * first.v[0]}};
			}
			const double angle = atan2(place_dot(from, side), place_dot(from, first));
			int at = n++;
			for (; at > 0 && angles[at - 1] > angle; at--) angles[at] = angles[at - 1], on[at] = on[at - 1];
			angles[at] = angle, on[at] = corners[k];
		}
		Mesh face = n == 3 ? triangle_of(arena, on, pieces) : n == 4 ? mesh_grid(arena, pieces, pieces, in_square, &(Facet){.corners = on, .pieces = pieces}, 0) :
			ringed_face(arena, on, n, pieces);
		face.is_closed = true;
		mesh_join(arena, &all, &face);
	}
	return mesh_weld(arena, &all);
}

/* --- Turned about the axis --- */

typedef struct {
	const Vec *outline; /* how far out and how far down, from the top */
	int sides;
} Lathe;

static Place on_lathe(const void *of, int row, int place) {
	const Lathe *l = of;
	const double angle = place / (double)l->sides * TAU;
	return (Place){{cos(angle) * l->outline[row].x, l->outline[row].y, sin(angle) * l->outline[row].x}};
}

static Mesh turned_outline(Arena *arena, const Vec *outline, int count, int sides) {
	const Mesh grid = mesh_grid(arena, count - 1, sides, on_lathe, &(Lathe){outline, sides}, WRAPS_ACROSS);
	Mesh mesh = mesh_weld(arena, &grid);
	mesh.is_closed = outline[0].x == 0 && outline[count - 1].x == 0;
	return mesh;
}

static Mesh pyramid(Arena *arena, int sides) {
	Mesh mesh = turned_outline(arena, (Vec[]){{0, -0.95}, {0.9, 0.65}}, 2, sides);
	Mesh base = {.spots = arena_alloc(arena, (size_t)sides * sizeof(Place)), .spot_count = sides, .is_closed = true};
	for (int i = 0; i < sides; i++) {
		const double angle = -i / (double)sides * TAU;
		base.spots[i] = (Place){{cos(angle) * 0.9, 0.65, sin(angle) * 0.9}};
		corners_add(arena, &base.faces, i);
	}
	corners_end(arena, &base.faces);
	mesh_join(arena, &mesh, &base);
	return mesh_weld(arena, &mesh);
}

/* A stone cut to a point at both ends; the form is how long its waist is. */
static Mesh crystal(Arena *arena, int sides, double form) {
	const double waist = form * 0.75;
	if (waist > 0) return turned_outline(arena, (Vec[]){{0, -1}, {0.5, -waist}, {0.5, waist}, {0, 1}}, 4, sides);
	return turned_outline(arena, (Vec[]){{0, -1}, {0.5, 0}, {0, 1}}, 3, sides);
}

static Mesh globe(Arena *arena, int lines, double form) {
	const int rows = (int)fmax(js_round(lines / 2.0), 2);
	const double flat = LERP(0.35, 1.65, form);
	Vec *outline = arena_alloc(arena, (size_t)(rows + 1) * sizeof *outline);
	for (int i = 0; i <= rows; i++) {
		const double angle = i / (double)rows * M_PI;
		outline[i] = (Vec){i == 0 || i == rows ? 0 : sin(angle), -cos(angle) * flat};
	}
	return turned_outline(arena, outline, rows + 1, lines);
}

static Vec through_all(const Vec *spots, int count, double share) {
	const double at = fmin(fmax(share, 0), 1) * (count - 1);
	const int i = (int)fmin(floor(at), count - 2);
	const double t = at - i;
	const Vec a = spots[i > 0 ? i - 1 : 0], b = spots[i], c = spots[i + 1], d = spots[i + 2 < count ? i + 2 : count - 1];
#define MIXED(v) (0.5 * (2 * b.v + (c.v - a.v) * t + (2 * a.v - 5 * b.v + 4 * c.v - d.v) * t * t + (3 * b.v - a.v - 3 * c.v + d.v) * t * t * t))
	return (Vec){fmax(MIXED(x), 0.08), MIXED(y)};
}

static Mesh vase(Arena *arena, const MadeBy *by) {
	/* A few cups and vases in hundredths, from the rim down. */
	static const signed char OUTLINES[][2] = {{72, -100}, {70, -70}, {55, -35}, {24, -8}, {14, 10}, {17, 28}, {13, 45}, {14, 72}, {34, 90}, {60, 100},
		{36, -100}, {26, -82}, {30, -62}, {68, -25}, {76, 10}, {62, 50}, {36, 82}, {40, 100},
		{95, -70}, {88, -35}, {62, 0}, {28, 22}, {18, 36}, {30, 52}, {46, 62},
		{20, -100}, {17, -70}, {22, -40}, {50, -5}, {70, 35}, {66, 75}, {42, 100}};
	static const unsigned char FROM[] = {0, 10, 18, 25, 32};
	const int of = (int)fmod(fabs(by->seed), 4), count = FROM[of + 1] - FROM[of], rows = (int)fmax(js_round(by->lines * 1.1), 3);
	const double wide = LERP(0.55, 1.45, by->form);
	Vec spots[10], *outline = arena_alloc(arena, (size_t)(rows + 1) * sizeof *outline);
	for (int i = 0; i < count; i++) spots[i] = (Vec){OUTLINES[FROM[of] + i][0] / 100.0, OUTLINES[FROM[of] + i][1] / 100.0};
	for (int i = 0; i <= rows; i++) outline[i] = through_all(spots, count, i / (double)rows), outline[i].x *= wide;
	return turned_outline(arena, outline, rows + 1, by->lines > 3 ? by->lines : 3);
}

/* --- Surfaces, each by where a corner of it is --- */

typedef struct {
	const MadeBy *by;
	int rows, across, turns, laps;
	double radius, into, gone, step;
} Sheet;

static Place on_line(const Sheet *s, double share) {
	if (!s->turns) return (Place){{cos(share * TAU) * (1 - s->radius), 0, sin(share * TAU) * (1 - s->radius)}};
	const double angle = share * TAU * s->turns, out = 0.62 + 0.3 * cos(share * TAU * s->laps);
	return (Place){{cos(angle) * out, sin(share * TAU * s->laps) * 0.34, sin(angle) * out}};
}
static Place crossed(Place a, Place b) {
	return (Place){{a.v[1] * b.v[2] - a.v[2] * b.v[1], a.v[2] * b.v[0] - a.v[0] * b.v[2], a.v[0] * b.v[1] - a.v[1] * b.v[0]}};
}
/* A tube round a line that closes on itself. Out is from the middle, which is never along the line, so it's never wrung. */
static Place on_tube(const void *of, int row, int place) {
	const Sheet *s = of;
	const double share = row / (double)s->rows;
	const Place at = on_line(s, share), before = on_line(s, share - 1e-4), after = on_line(s, share + 1e-4);
	const Place way = place_unit((Place){{after.v[0] - before.v[0], after.v[1] - before.v[1], after.v[2] - before.v[2]}});
	const Place side = place_unit(crossed(way, at)), out = crossed(side, way);
	const double angle = place / (double)s->across * TAU, across = cos(angle) * s->radius, up = sin(angle) * s->radius;
	Place made;
	for (int k = 0; k < 3; k++) made.v[k] = at.v[k] + out.v[k] * across + side.v[k] * up;
	return made;
}

static Place on_band(const void *of, int row, int place) {
	const Sheet *s = of;
	const double angle = row / (double)s->rows * TAU, off = (place / (double)s->across - 0.5) * 2 * LERP(0.1, 0.55, s->by->form);
	const double lean = angle / 2 + s->by->flow * M_PI, out = 0.72 + off * cos(lean) * 0.8;
	return (Place){{cos(angle) * out, off * sin(lean), sin(angle) * out}};
}

/* A horn that winds about itself and widens as it goes. Each coil just touches the one before it, however fast they grow. */
static Place on_shell(const void *of, int row, int place) {
	const Sheet *s = of;
	const double turns = LERP(1.6, 4.2, s->by->form), grows = log(26) / turns, rises = 0.43 * ((exp(grows) + 1) / (exp(grows) - 1));
	const double far = row / (double)s->rows * turns, large = exp(grows * (far - turns)), angle = far * TAU, mouth = place / (double)s->across * TAU;
	const double out = large * (0.56 + 0.42 * cos(mouth));
	return (Place){{cos(angle) * out, large * (rises + 0.44 * sin(mouth)) - 0.72, sin(angle) * out}};
}

static Place on_disc(const void *of, int row, int place) {
	const Sheet *s = of;
	const double angle = place / (double)s->across * TAU, out = LERP(LERP(0.04, 0.94, s->by->form), 1, row / (double)s->rows);
	return (Place){{cos(angle) * out, 0, sin(angle) * out}};
}

static Place on_spiral(const void *of, int row, int place) {
	const Sheet *s = of;
	const double along = row / (double)s->rows, angle = along * 2 * TAU, out = LERP(LERP(0.9, 0.06, s->by->form), 1, place / (double)s->across) * 0.62;
	return (Place){{cos(angle) * out, 1 - along * 2, sin(angle) * out}};
}

/* A sheet that sinks into a hole in its middle. Rings are closer together the further down they are, as squares on it would be. */
static Place on_funnel(const void *of, int row, int place) {
	const Sheet *s = of;
	const double narrow = 0.045, deep = LERP(0.05, 2.2, s->by->form), angle = place / (double)s->across * TAU;
	const double out = narrow * pow(1 / narrow, 1 - row / (double)s->rows), down = deep * pow(narrow / out, 0.55) * 1.6;
	return (Place){{cos(angle) * out, down - deep * 0.3, sin(angle) * out}};
}

/* The first and last rows of a tunnel and of land stay at its ends, or they'd blink out while they're in view. */
static double rolled(const Sheet *s, double nearest, int row) {
	return fmin(fmax(nearest - (row - s->into) * s->step, nearest - (s->rows - 1) * s->step), nearest);
}

static Place on_tunnel(const void *of, int row, int place) {
	const Sheet *s = of;
	const double form = s->by->form, far = rolled(s, 3.4, row), angle = place / (double)s->across * TAU, winds = form * fmin(far - 1.5, 0) * 0.5;
	return (Place){{cos(angle) + sin(winds * 0.9) * form * 2.2, sin(angle) + (1 - cos(winds * 0.7)) * form * 1.4, far}};
}

enum { LAND_AGAIN = 9 };
#define LAND_NEAR 2.6

/* How high rolling land is, the same again each LAND_AGAIN away from you. */
static double height_of(double x, double z, double seed) {
	double height = 0, strong = 0.62;
	for (int octave = 0; octave < 3; octave++, strong *= 0.45) {
		const double cell = 3 / (double)(1 << octave), u = x / cell, v = z / cell, i = floor(u), j = floor(v), s = smoothly(0, 1, u - i), t = smoothly(0, 1, v - j);
		const int again = (int)js_round(LAND_AGAIN / cell);
		const uint32_t thrown = (uint32_t)(int64_t)(seed * 31 + octave * 977);
		double at[4];
		for (int k = 0; k < 4; k++) at[k] = throw_at((int)i + k % 2, (((int)j + k / 2) % again + again) % again, thrown);
		height += LERP(LERP(at[0], at[1], s), LERP(at[2], at[3], s), t) * strong;
	}
	return height;
}

static Place on_land(const void *of, int row, int place) {
	const Sheet *s = of;
	const double x = (place - s->across / 2) * s->step, z = rolled(s, LAND_NEAR + s->step, row);
	const double rises = smoothly(0.25, 3.4, fabs(x)) * 0.95 + 0.05;
	return (Place){{x, -fmax(height_of(x, z - s->gone * s->step, s->by->seed) - 0.22, 0) * rises * s->by->form * 7.5, z}};
}

/* Water that something fell into; the form is how high its rings stand. */
static Place on_ripples(const void *of, int row, int place) {
	const Sheet *s = of;
	const double x = place / (double)s->across * 2 - 1, z = 1 - row / (double)s->rows * 2, out = js_hypot(x, z);
	return (Place){{x, -(cos((out * 3.2 - s->by->flow) * TAU) * exp(-out * 1.9)) * s->by->form * 0.6, z}};
}

/* --- What's put together --- */

typedef struct {
	double x, z, wide, deep, high, up;
	int floors;
} Block;

static Place on_block(const void *of, int row, int place) {
	const Block *b = of;
	return (Place){{b->x + (place == 1 || place == 2 ? 1 : -1) * b->wide, -b->high * (1 - row / (double)b->floors) - b->up, b->z + (place > 1 ? 1 : -1) * b->deep}};
}
static void add_block(Arena *arena, Mesh *to, const Block *b) {
	Mesh mesh = mesh_grid(arena, b->floors, 4, on_block, b, WRAPS_ACROSS);
	for (int i = 0; i < 4; i++) corners_add(arena, &mesh.faces, 3 - i);
	corners_end(arena, &mesh.faces);
	for (int i = 0; i < 4; i++) corners_add(arena, &mesh.faces, i + b->floors * 4);
	corners_end(arena, &mesh.faces);
	mesh_join(arena, to, &mesh);
}
static Place on_plate(const void *of, int row, int place) {
	const double step = *(const double *)of;
	return (Place){{place * step - 1, 0, row * step - 1}};
}

/* Blocks of houses on a plate; the form is how high they get. */
static Mesh city(Arena *arena, const MadeBy *by) {
	const int across = by->lines > 2 ? by->lines : 2;
	const double step = 2.0 / across;
	const uint32_t seed = (uint32_t)(int64_t)(by->seed * 17 + 5);
	Mesh all = mesh_grid(arena, across, across, on_plate, &step, 0);
	for (int i = 0; i < across * across; i++) {
		const int row = i / across, place = i % across;
#define THROWN(nth) throw_at(row * 7 + (nth) * 131, place, seed)
		const double x = (place + 0.5) * step - 1, z = (row + 0.5) * step - 1, middling = exp(-(x * x + z * z) * 2.4);
		const double high = (0.05 + middling * pow(THROWN(1), 1.6) * 1.7 + THROWN(2) * 0.12) * by->form * 1.5;
		if (THROWN(3) < 0.16 || high < 0.01) continue;
		const Block low = {x, z, step * LERP(0.28, 0.42, THROWN(4)), step * LERP(0.28, 0.42, THROWN(5)), high, 0, (int)fmax(js_round(high / 0.16), 1)};
		add_block(arena, &all, &low);
		/* A tall one has a narrower one on top. */
		if (high > 0.5 && THROWN(6) < 0.6) add_block(arena, &all, &(Block){x, z, low.wide * 0.55, low.deep * 0.55, high * 0.35, high, 2});
	}
	return all;
}

typedef struct {
	const MadeBy *by;
	int one, other, sides;
} Hyperface;

static Place on_hypercube(const void *of, int row, int place) {
	const Hyperface *f = of;
	const double angle = (f->by->flow + f->by->form * 0.25) * TAU;
	double at[4];
	for (int axis = 0, k = 0; axis < 4; axis++)
		at[axis] = axis == f->one ? place / (double)f->by->lines * 2 - 1 : axis == f->other ? row / (double)f->by->lines * 2 - 1 : f->sides >> (k++ ? 0 : 1) & 1 ? 1 : -1;
	const double a = at[0] * cos(angle) - at[3] * sin(angle), near = 1 / (2.6 - (at[0] * sin(angle) + at[3] * cos(angle)));
	return (Place){{a * near * 0.92, at[1] * near * 0.92, at[2] * near * 0.92}};
}

/* A cube in four directions, seen in three. It's a frame: faces that hid others would leave a plain box. */
static Mesh hypercube(Arena *arena, const MadeBy *by) {
	Mesh all = {.is_closed = true};
	for (Hyperface f = {.by = by}; f.one < 4; f.one++)
		for (f.other = f.one + 1; f.other < 4; f.other++)
			for (f.sides = 0; f.sides < 4; f.sides++) {
				Mesh grid = mesh_grid(arena, by->lines, by->lines, on_hypercube, &f, 0);
				grid.faces = (Corners){0};
				mesh_join(arena, &all, &grid);
			}
	return mesh_weld(arena, &all);
}

/* A sun of level bars, narrower the lower they are; the form is how much of it is open. */
static Mesh sun(Arena *arena, const MadeBy *by) {
	enum { ROUND = 96 };
	const int many = by->lines > 2 ? by->lines : 2;
	const double into = by->flow - floor(by->flow);
	Mesh mesh = {.spots = arena_alloc(arena, (size_t)(many * 2 + ROUND) * sizeof(Place))};
	for (int i = 0; i < many; i++, corners_end(arena, &mesh.ways)) {
		const double down = pow((i + into) / many, LERP(1, 0.55, by->form)) * 2 - 1, half = sqrt(fmax(1 - down * down, 0));
		for (int k = -1; k < 2; k += 2) corners_add(arena, &mesh.ways, mesh.spot_count), mesh.spots[mesh.spot_count++] = (Place){{half * k, down, 0}};
	}
	for (int i = 0; i <= ROUND; i++) {
		const double angle = i / (double)ROUND * TAU;
		corners_add(arena, &mesh.ways, many * 2 + i % ROUND);
		if (i == ROUND) break;
		corners_add(arena, &mesh.faces, many * 2 + i);
		mesh.spots[mesh.spot_count++] = (Place){{cos(angle), sin(angle), 0}};
	}
	corners_end(arena, &mesh.ways), corners_end(arena, &mesh.faces);
	return mesh;
}

Mesh wire_shape(Arena *arena, enum WireShape shape, MadeBy by) {
	const int pieces = by.lines < 24 ? by.lines : 24, three = by.lines > 3 ? by.lines : 3;
	const double form = by.form, whole = by.flow - floor(by.flow);
	Sheet s = {.by = &by};
	PlaceAt *at = NULL;
	int wraps = 0;
	switch (shape) {
	case WIRE_CUBE: return solid_of(arena, shape, WIRE_OCTAHEDRON, pieces);
	case WIRE_OCTAHEDRON: return solid_of(arena, shape, WIRE_CUBE, pieces);
	case WIRE_ICOSAHEDRON: return solid_of(arena, shape, WIRE_DODECAHEDRON, pieces);
	case WIRE_DODECAHEDRON: return solid_of(arena, shape, WIRE_ICOSAHEDRON, pieces);
	case WIRE_PYRAMID: return pyramid(arena, three);
	case WIRE_CRYSTAL: return crystal(arena, three, form);
	case WIRE_GLOBE: return globe(arena, three, form);
	case WIRE_VASE: return vase(arena, &by);
	case WIRE_CITY:
		by.lines = by.lines < 26 ? by.lines : 26;
		return city(arena, &by);
	case WIRE_HYPERCUBE:
		by.lines = by.lines < 12 ? by.lines : 12;
		return hypercube(arena, &by);
	case WIRE_SUN: return sun(arena, &by);
	case WIRE_RING:
		s.rows = three, s.radius = LERP(0.04, 0.5, form), s.across = (int)fmax(js_round(three * LERP(0.25, 0.6, form)), 3);
		at = on_tube, wraps = WRAPS_ROWS | WRAPS_ACROSS;
		break;
	case WIRE_KNOT: {
		static const unsigned char TURNS[][2] = {{2, 3}, {3, 2}, {2, 5}, {3, 4}};
		const int lines = by.lines > 4 ? by.lines : 4, of = (int)fmod(fabs(by.seed), 4);
		s.turns = TURNS[of][0], s.laps = TURNS[of][1];
		s.rows = lines * 3, s.radius = LERP(0.03, 0.27, form), s.across = (int)fmax(js_round(lines * LERP(0.15, 0.4, form)), 3);
		at = on_tube, wraps = WRAPS_ROWS | WRAPS_ACROSS;
		break;
	}
	case WIRE_BAND: s.rows = three * 2, s.across = (int)fmax(js_round(by.lines * form * 0.3), 1), at = on_band; break;
	case WIRE_SHELL: {
		const int lines = by.lines > 5 ? by.lines : 5;
		s.rows = (int)fmax(js_round(lines * LERP(1.6, 4.2, form) * 0.75), 6), s.across = (int)fmax(js_round(lines * 0.5), 3);
		at = on_shell, wraps = WRAPS_ACROSS;
		break;
	}
	case WIRE_DISC:
		s.rows = (int)fmax(js_round(by.lines * 0.35 * (1 - LERP(0.04, 0.94, form))), 1), s.across = three * 2, at = on_disc, wraps = WRAPS_ACROSS;
		break;
	case WIRE_SPIRAL: s.rows = three * 2, s.across = (int)fmax(js_round(by.lines * 0.12 * form), 1), at = on_spiral; break;
	case WIRE_FUNNEL: s.rows = (int)fmax(js_round(by.lines * 0.7), 2), s.across = three, at = on_funnel, wraps = WRAPS_ACROSS; break;
	case WIRE_TUNNEL: case WIRE_LAND: {
		const bool is_land = shape == WIRE_LAND;
		/* They come nearer by whole steps, so the last frame is the first. */
		int again = (int)fmax(js_round(by.lines / 2.0), 3);
		if (is_land) {
			s.step = LAND_AGAIN / (double)again, s.rows = (int)fmin(ceil((LAND_NEAR + 15.4) / s.step), 150) + 1, s.across = (int)fmin(ceil(10 / s.step), 60) * 2;
		} else {
			s.step = fmin(fmax(TAU / three, 0.12), 1.2), s.rows = (int)fmin(js_round(16 / s.step), 110) + 1, s.across = three;
			again = (int)fmax(js_round(3 / s.step), 1);
		}
		s.gone = again * whole, s.into = s.gone - floor(s.gone);
		Mesh mesh = mesh_grid(arena, s.rows, s.across, is_land ? on_land : on_tunnel, &s, is_land ? 0 : WRAPS_ACROSS);
		mesh.rolls.gone = s.gone, mesh.rolls.again = again, mesh.rolls.rows = s.rows, mesh.rolls.across = s.across, mesh.rolls.any = true;
		return mesh;
	}
	default: s.rows = s.across = by.lines > 2 ? by.lines : 2, at = on_ripples;
	}
	return mesh_grid(arena, s.rows, s.across, at, &s, wraps);
}
