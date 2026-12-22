#include <stdlib.h>
#include <string.h>

#include "mesh_parts.h"
#include "table.h"

/* Linjal's newer tilings. */

/* A place turned by an angle about another. */
static Vec turned(Vec at, Vec about, double turn) {
	double c = cos(turn), s = sin(turn), dx = at.x - about.x, dy = at.y - about.y;
	return (Vec){about.x + dx * c - dy * s, about.y + dx * s + dy * c};
}

/* --- Corners that lie on another cell's side --- */

#define BUCKET 32

typedef struct {
	double t;
	Vec at;
} Found;

static int bucket_of(double x, int count) {
	int at = (int)floor(x / BUCKET);
	return at < 0 ? 0 : at >= count ? count - 1 : at;
}

/* Gives a side that another cell's corner lies on that corner too (as where a joint meets the
 * middle of the brick above), so neighbours share every side exactly. */
static void join_at_corners(Mesh *m, Polys *cells) {
	const double closest = 0.02;
	int across = (int)(m->w / BUCKET) + 1, down = (int)(m->h / BUCKET) + 1, corners = 0;
	int *first = arena_alloc(m->arena, ((size_t)across * down + 2) * sizeof(int));
	for (int i = 0; i < cells->n; i++) {
		for (int k = 0; k < cells->v[i].n; k++) {
			Vec at = cells->v[i].p[k];
			first[bucket_of(at.x, across) * down + bucket_of(at.y, down) + 2]++;
		}
		corners += cells->v[i].n;
	}
	for (int i = 2; i < across * down + 2; i++) first[i] += first[i - 1];
	Vec *spots = arena_alloc(m->arena, ((size_t)corners + 1) * sizeof(Vec));
	for (int i = 0; i < cells->n; i++)
		for (int k = 0; k < cells->v[i].n; k++) {
			Vec at = cells->v[i].p[k];
			spots[first[bucket_of(at.x, across) * down + bucket_of(at.y, down) + 1]++] = at;
		}
	/* A side is cut at most once for each corner there is; many times fewer in fact. */
	Found *found = arena_alloc(m->arena, ((size_t)corners + 1) * sizeof(Found));
	Vec *grown = arena_alloc(m->arena, ((size_t)corners * 2 + 1) * sizeof(Vec));
	for (int i = 0; i < cells->n; i++) {
		Poly *cell = &cells->v[i];
		int n = 0;
		for (int k = 0; k < cell->n; k++) {
			Vec from = cell->p[k], to = cell->p[(k + 1) % cell->n];
			double length = hypot(to.x - from.x, to.y - from.y);
			int count = 0;
			grown[n++] = from;
			if (length < closest * 4) continue;
			Vec along = {(to.x - from.x) / length, (to.y - from.y) / length};
			int right = bucket_of(fmax(from.x, to.x), across), low = bucket_of(fmax(from.y, to.y), down);
			for (int bx = bucket_of(fmin(from.x, to.x), across); bx <= right; bx++) {
				for (int by = bucket_of(fmin(from.y, to.y), down); by <= low; by++) {
					for (int s = first[bx * down + by]; s < first[bx * down + by + 1]; s++) {
						Vec at = spots[s];
						double dx = at.x - from.x, dy = at.y - from.y, t = dx * along.x + dy * along.y;
						if (t <= closest || t >= length - closest) continue;
						if (fabs(dx * -along.y + dy * along.x) > closest) continue;
						bool known = false;
						for (int f = 0; f < count && !known; f++)
							known = js_round(found[f].at.x * 50) == js_round(at.x * 50) &&
								js_round(found[f].at.y * 50) == js_round(at.y * 50);
						if (known) continue;
						int place = count++;
						for (; place > 0 && found[place - 1].t > t; place--) found[place] = found[place - 1];
						found[place] = (Found){t, at};
					}
				}
			}
			for (int f = 0; f < count; f++) grown[n++] = found[f].at;
		}
		if (n == cell->n) continue;
		cell->p = arena_alloc(m->arena, (size_t)n * sizeof(Vec));
		memcpy(cell->p, grown, (size_t)n * sizeof(Vec));
		cell->n = n;
	}
}

static void put_rectangle(Mesh *m, Tiling *t, Vec at, double w, double h, double turn, int place) {
	Vec corners[8] = {at, {at.x + w, at.y}, {at.x + w, at.y + h}, {at.x, at.y + h}};
	if (turn != 0)
		for (int i = 0; i < 4; i++) corners[i] = turned(corners[i], (Vec){m->w / 2, m->h / 2}, turn);
	tiling_cut(m, t, corners, 4, place);
}

/* --- The tilings --- */

/* Cells round points thrown about the box, each everything nearer its own than any other's. */
Tiling tiling_cells(Mesh *m) {
	Rng rng = rng_make(m->p->seed);
	double side = size_for(m, m->p->size, 1.1);
	int columns = parts(m->w, side), rows = parts(m->h, side);
	double across = m->w / columns, down = m->h / rows;
	/* Never quite a grid, which would be squares. */
	double reach = 0.08 + m->p->stray * 0.42;
	Vec *sites = arena_alloc(m->arena, (size_t)rows * columns * sizeof(Vec));
	for (int row = 0; row < rows; row++) {
		for (int c = 0; c < columns; c++) {
			Vec *at = &sites[row * columns + c];
			at->x = (c + 0.5 + (rng_next(&rng) - 0.5) * 2 * reach) * across;
			at->y = (row + 0.5 + (rng_next(&rng) - 0.5) * 2 * reach) * down;
		}
	}
	Tiling t = {0};
	for (int row = 0; row < rows; row++) {
		for (int c = 0; c < columns; c++) {
			Vec site = sites[row * columns + c];
			Vec cell[64] = {{0, 0}, {m->w, 0}, {m->w, m->h}, {0, m->h}};
			int n = 4;
			/* Points stray at most half a cell, so the nearest are within two rows and columns. */
			for (int dr = -2; dr <= 2; dr++) {
				for (int dc = -2; dc <= 2; dc++) {
					int r = row + dr, k = c + dc;
					if (r < 0 || r >= rows || k < 0 || k >= columns || (!dr && !dc)) continue;
					Vec other = sites[r * columns + k];
					n = corners_clip(cell, n, (Vec){(site.x + other.x) / 2, (site.y + other.y) / 2},
						(Vec){other.x - site.x, other.y - site.y});
				}
			}
			n = corners_tidy(cell, n);
			if (n >= 3 && poly_area((Poly){cell, n}) > 0.5) tiling_put(m, &t, cell, n, 0);
		}
	}
	return t;
}

/* Cubes seen from a corner, stacked without gaps: each hexagon a top and two sides. */
Tiling tiling_cubes(Mesh *m) {
	const double shades[3] = {0.14, 0, -0.16};
	double across = size_for(m, m->p->size, 2.6), radius = across / sqrt(3);
	Tiling t = {0};
	for (int row = -1; (row - 1) * radius * 1.5 < m->h; row++) {
		double shift = row % 2 ? across / 2 : 0;
		for (int c = -1; (c - 1) * across < m->w; c++) {
			Vec middle = {c * across + shift, row * radius * 1.5}, corner[6];
			for (int k = 0; k < 6; k++) {
				double angle = (-90 + 60 * k) * TAU / 360;
				corner[k] = (Vec){middle.x + cos(angle) * radius, middle.y + sin(angle) * radius};
			}
			const int faces[3][3] = {{5, 0, 1}, {3, 4, 5}, {1, 2, 3}};
			for (int face = 0; face < 3; face++) {
				const int *k = faces[face];
				tiling_cut(m, &t, (Vec[]){middle, corner[k[0]], corner[k[1]], corner[k[2]]}, 4, face);
			}
		}
	}
	t.shade = arena_alloc(m->arena, ((size_t)t.cells.n + 1) * sizeof(double));
	for (int i = 0; i < t.cells.n; i++) {
		t.shade[i] = shades[t.tile[i]];
		/* The top takes the last colour, the lightest. */
		int tile = m->p->color_count - 1 - t.tile[i];
		t.tile[i] = tile < 0 ? 0 : tile;
	}
	return t;
}

/* Bricks in rows, each row half a brick along; or stacked; or woven in pairs like a basket. */
Tiling tiling_bricks(Mesh *m) {
	/* `size` is a brick's height; a brick is twice as long. */
	double tall = size_for(m, m->p->size, 0.5), wide = tall * 2;
	Tiling t = {0};
	if (m->p->variant == V_BASKET) {
		for (int row = 0; row * wide < m->h; row++)
			for (int c = 0; c * wide < m->w; c++)
				for (int pair = 0; pair < 2; pair++) {
					Vec at = {c * wide, row * wide};
					if ((row + c) % 2 == 0)
						put_rectangle(m, &t, (Vec){at.x, at.y + pair * tall}, wide, tall, 0, 0);
					else put_rectangle(m, &t, (Vec){at.x + pair * tall, at.y}, tall, wide, 0, 1);
				}
	} else {
		for (int row = 0; row * tall < m->h; row++) {
			double shift = m->p->variant == V_STACKED || row % 2 == 0 ? 0 : wide / 2;
			for (double x = -shift; x < m->w; x += wide)
				put_rectangle(m, &t, (Vec){x, row * tall}, wide, tall, 0, 0);
		}
	}
	join_at_corners(m, &t.cells);
	return t;
}

/* Bricks that each meet the side of the next at a right angle, in zigzags along the angle. */
Tiling tiling_herringbone(Mesh *m) {
	double unit = size_for(m, m->p->size, 0.5), turn = (m->p->angle - 45) * TAU / 360;
	Vec middle = {m->w / 2, m->h / 2};
	const Vec corners[4] = {{0, 0}, {m->w, 0}, {m->w, m->h}, {0, m->h}};
	/* The box, unturned, that covers the whole one once it's turned. */
	Vec least = {INFINITY, INFINITY}, most = {-INFINITY, -INFINITY};
	for (int i = 0; i < 4; i++) {
		Vec at = turned(corners[i], middle, -turn);
		least = (Vec){fmin(least.x, at.x), fmin(least.y, at.y)};
		most = (Vec){fmax(most.x, at.x), fmax(most.y, at.y)};
	}
	double low_x = (least.x - middle.x) / unit - 3, high_x = (most.x - middle.x) / unit + 1;
	double low_y = (least.y - middle.y) / unit - 3, high_y = (most.y - middle.y) / unit + 1;
	int colors = m->p->color_count;
	Tiling t = {0};
	/* A brick lying along at (a + 2b, a - 2b) and one standing up beside it, in units. */
	for (int a = (int)floor((low_x + low_y) / 2) - 2; a <= ceil((high_x + high_y) / 2) + 2; a++) {
		for (int b = (int)floor((low_x - high_y) / 4) - 2; b <= ceil((high_x - low_y) / 4) + 2; b++) {
			double x = a + 2 * b, y = a - 2 * b;
			if (x < low_x || x > high_x || y < low_y || y > high_y) continue;
			int pair = colors >= 4 ? mod(a, 2) * 2 : 0;
			put_rectangle(m, &t, (Vec){middle.x + x * unit, middle.y + y * unit}, unit * 2, unit, turn, pair);
			put_rectangle(m, &t, (Vec){middle.x + (x + 2) * unit, middle.y + (y - 1) * unit}, unit,
				unit * 2, turn, pair + 1);
		}
	}
	join_at_corners(m, &t.cells);
	return t;
}

/* As Skifte 1.0 had them: they turn as often as their size says. */
static Tiling classic_chevrons(Mesh *m) {
	double band = size_for(m, m->p->size, 1), run = band * 1.25, rise = run * m->p->height * 2;
	int turns = parts(m->w, run), lowest = -(int)ceil(rise / band) - 1;
	double step = m->w / turns;
	Tiling t = {0};
	for (int k = lowest; k * band < m->h + band; k++) {
		for (int i = 0; i < turns; i++) {
			double left = i % 2 ? rise : 0, right = i % 2 ? 0 : rise;
			Vec piece[4] = {{i * step, k * band - left}, {(i + 1) * step, k * band - right},
				{(i + 1) * step, (k + 1) * band - right}, {i * step, (k + 1) * band - left}};
			tiling_cut(m, &t, piece, 4, k - lowest);
		}
	}
	return t;
}

/* Zigzag bands, one under the next, each cut into the slanted pieces of its zigzag. */
Tiling tiling_chevrons(Mesh *m) {
	if (m->p->variant == V_CLASSIC) return classic_chevrons(m);
	double band = size_for(m, m->p->size, 1);
	/* So many across, each a rise and a fall, and band 0 at the top: every line comes up to where
	 * it starts, so nothing shows above that one. */
	int turns = (m->p->count < 1 ? 1 : m->p->count) * 2, raised = m->p->variant != V_DOWN;
	double step = m->w / turns, rise = step * m->p->height * 2;
	/* Only a link asks for more pieces than this: seeds give less than 3000. */
	band = fmax(band, turns * (m->h + rise) / 20000);
	Tiling t = {0};
	for (int k = 0; band_start(m->p, k, band) - rise < m->h && k < MOST_CELLS; k++) {
		double top = band_start(m->p, k, band), low = band_start(m->p, k + 1, band);
		for (int i = 0; i < turns; i++) {
			double left = i % 2 == raised ? rise : 0, right = i % 2 == raised ? 0 : rise;
			Vec piece[4] = {{i * step, top - left}, {(i + 1) * step, top - right},
				{(i + 1) * step, low - right}, {i * step, low - left}};
			tiling_cut(m, &t, piece, 4, k);
		}
	}
	return t;
}

/* Squares each cut on a diagonal, a dark half and a light: turning in pinwheels four at a time, or
 * any way as it gets irregular. */
Tiling tiling_quilt(Mesh *m) {
	const int pinwheel[2][2] = {{1, 2}, {0, 3}};
	Rng rng = rng_make(m->p->seed);
	double side = size_for(m, m->p->size, 2);
	int columns = parts(m->w, side), rows = parts(m->h, side), colors = m->p->color_count;
	Tiling t = {0};
	for (int row = 0; row < rows; row++) {
		for (int c = 0; c < columns; c++) {
			double x0 = c * m->w / columns, x1 = (c + 1) * m->w / columns;
			double y0 = row * m->h / rows, y1 = (row + 1) * m->h / rows;
			const Vec at[4] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
			/* The corner its dark half holds. */
			int dark = rng_next(&rng) < m->p->stray ? (int)(rng_next(&rng) * 4) : pinwheel[row % 2][c % 2];
			int block = row / 2 + c / 2;
			tiling_put(m, &t, (Vec[]){at[(dark + 3) % 4], at[dark], at[(dark + 1) % 4]}, 3,
				colors < 3 ? 0 : block % (colors - 1));
			tiling_put(m, &t, (Vec[]){at[(dark + 1) % 4], at[(dark + 2) % 4], at[(dark + 3) % 4]}, 3,
				colors - 1);
		}
	}
	return t;
}

typedef struct {
	int kind;
	Vec a, b, c;
} Triangle;

static Vec toward(Vec from, Vec to, double share) {
	return (Vec){from.x + (to.x - from.x) * share, from.y + (to.y - from.y) * share};
}

static bool reaches(const Mesh *m, const Triangle *t) {
	return fmax(fmax(t->a.x, t->b.x), t->c.x) >= 0 && fmin(fmin(t->a.x, t->b.x), t->c.x) <= m->w &&
		fmax(fmax(t->a.y, t->b.y), t->c.y) >= 0 && fmin(fmin(t->a.y, t->b.y), t->c.y) <= m->h;
}

static int64_t place_of(Vec at) {
	return (int64_t)js_round(at.x * 20) * ((int64_t)1 << 32) + (int64_t)js_round(at.y * 20);
}

/* Thick and thin rhombs that never repeat: ten triangles round the middle halved again and again
 * in the golden ratio, and each two that share a long side made one rhomb. */
Tiling tiling_penrose(Mesh *m) {
	const double golden = (1 + sqrt(5)) / 2;
	Vec middle = center_of(m);
	/* The ten make a decagon, whose sides come closer than its corners. */
	double far = farthest(m->w, m->h, middle) / cos(M_PI / 10) * 1.02;
	double edge = size_for(m, m->p->size, 1.6), turn = m->p->angle * TAU / 360;
	int halvings = (int)fmin(fmax(ceil(log(far / edge) / log(golden)), 1), 11), count = 10;
	Triangle *now = malloc(10 * sizeof *now);
	if (!now) exit(3);
	for (int i = 0; i < 10; i++) {
		double before = turn + (2 * i - 1) * M_PI / 10, after = turn + (2 * i + 1) * M_PI / 10;
		Vec b = {middle.x + cos(before) * far, middle.y + sin(before) * far};
		Vec c = {middle.x + cos(after) * far, middle.y + sin(after) * far};
		now[i] = i % 2 ? (Triangle){0, middle, b, c} : (Triangle){0, middle, c, b};
	}
	for (int pass = 0; pass < halvings; pass++) {
		Triangle *next = malloc((size_t)count * 3 * sizeof *next);
		if (!next) exit(3);
		int n = 0;
		for (int i = 0; i < count; i++) {
			Triangle t = now[i], made[3];
			int parts = 0;
			if (t.kind == 0) {
				Vec p = toward(t.a, t.b, 1 / golden);
				made[parts++] = (Triangle){0, t.c, p, t.b};
				made[parts++] = (Triangle){1, p, t.c, t.a};
			} else {
				Vec q = toward(t.b, t.a, 1 / golden), r = toward(t.b, t.c, 1 / golden);
				made[parts++] = (Triangle){1, r, t.c, t.a};
				made[parts++] = (Triangle){1, q, r, t.b};
				made[parts++] = (Triangle){0, r, q, t.a};
			}
			for (int k = 0; k < parts; k++)
				if (reaches(m, &made[k])) next[n++] = made[k];
		}
		free(now);
		now = next;
		count = n;
	}
	/* Two triangles on the same long side are one rhomb. */
	Table sides = table_new(m->arena, count);
	int *other = arena_alloc(m->arena, ((size_t)count + 1) * sizeof(int));
	int *first = arena_alloc(m->arena, ((size_t)count + 1) * sizeof(int)), rhombs = 0;
	for (int i = 0; i < count; i++) {
		int64_t b = place_of(now[i].b), c = place_of(now[i].c);
		int at = table_get(&sides, b < c ? b : c, b < c ? c : b, rhombs);
		if (at == rhombs) first[rhombs++] = i;
		else if (!other[at]) other[at] = i;
	}
	int colors = m->p->color_count;
	Tiling t = {0};
	for (int i = 0; i < rhombs; i++) {
		Triangle one = now[first[i]];
		int tile = colors < 3 ? one.kind : one.kind == 0 ? colors - 1 : colors / 2;
		if (other[i]) tiling_cut(m, &t, (Vec[]){one.a, one.b, now[other[i]].a, one.c}, 4, tile);
		else tiling_cut(m, &t, (Vec[]){one.a, one.b, one.c}, 3, tile);
	}
	free(now);
	join_at_corners(m, &t.cells);
	return t;
}
