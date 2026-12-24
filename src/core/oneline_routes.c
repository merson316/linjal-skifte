#include <stdlib.h>
#include <string.h>

#include "oneline_parts.h"

/* Ways through a grid that come by every square once and never cross themselves, Linjal's
 * patternOneLineRoutes.ts. Each is worked out for the very grid it's asked for, so nothing is cut off at the
 * edges, which would leave the line in pieces. The random numbers are drawn in Linjal's order. */

typedef struct {
	int x, y;
} Cell;

typedef struct {
	Rng rng;
	Cell *v;
	int n, room;
	double stray, largest;
} Walk;

static int least_of(int a, int b) { return a < b ? a : b; }
static int most_of(int a, int b) { return a > b ? a : b; }
static int sign_of(int x) { return (x > 0) - (x < 0); }

static void step_on(Walk *w, int x, int y) {
	if (w->n < w->room) w->v[w->n++] = (Cell){x, y};
}

/* --- Folded --- */

/* An even share of a side, halfway unless it strays. */
static int split_of(Walk *w, int side) {
	double thrown = rng_next(&w->rng) - 0.5, moved = side / 2.0 + thrown * side * 0.72 * w->stray;
	return (int)clamp(js_round(moved / 2) * 2, 2, most_of((side + 1) / 2 * 2 - 2, 2));
}

/* The folding curve for a rectangle: walks a part from a corner, `along` one side (its long way to go) by
 * `across` the other. Each is walked by three or two smaller ones, the first and last turned on their side,
 * split at even numbers so that every one can be walked from corner to corner. */
static void walk_folds(Walk *w, Cell at, Cell along, Cell across) {
	int length = abs(along.x + along.y), wide = abs(across.x + across.y);
	Cell a = {sign_of(along.x), sign_of(along.y)}, b = {sign_of(across.x), sign_of(across.y)};
	if (wide <= 1 || length <= 1) {
		Cell step = wide == 1 ? a : b;
		int count = wide == 1 ? length : wide;
		for (int i = 0; i < count; i++) step_on(w, at.x + step.x * i, at.y + step.y * i);
		return;
	}
	if (length * 2 > wide * 3) {
		int first = split_of(w, length), rest = length - first;
		walk_folds(w, at, (Cell){a.x * first, a.y * first}, across);
		walk_folds(w, (Cell){at.x + a.x * first, at.y + a.y * first}, (Cell){a.x * rest, a.y * rest}, across);
		return;
	}
	int up = wide > 2 ? split_of(w, wide) : 1, near = length / 2, far = length - near;
	walk_folds(w, at, (Cell){b.x * up, b.y * up}, (Cell){a.x * near, a.y * near});
	walk_folds(w, (Cell){at.x + b.x * up, at.y + b.y * up}, along, (Cell){b.x * (wide - up), b.y * (wide - up)});
	walk_folds(w, (Cell){at.x + a.x * (length - 1) + b.x * (up - 1), at.y + a.y * (length - 1) + b.y * (up - 1)},
		(Cell){-b.x * up, -b.y * up}, (Cell){-a.x * far, -a.y * far});
}

/* --- Switchback --- */

static int odd_near(double value, int most) { return (int)clamp(js_round((value - 1) / 2) * 2 + 1, 1, most); }

static double third_thrown(Walk *w) { return 1 + (rng_next(&w->rng) - 0.5) * 0.9 * fmin(w->stray * 1.5, 1); }

/* Back and forth, in patches: one patch is plain rows, and as it strays the picture is split into more and
 * smaller ones, each its own way round. Every side is odd, so a patch walked either way ends at the corner
 * across from its start, where the next one begins. */
static void walk_rows(Walk *w, Cell from, Cell to) {
	int wide = abs(to.x - from.x) + 1, tall = abs(to.y - from.y) + 1;
	int dx = to.x >= from.x ? 1 : -1, dy = to.y >= from.y ? 1 : -1;
	double limit = w->largest * (0.75 + rng_next(&w->rng) * 0.6), turned = rng_next(&w->rng);
	bool splits_across = wide >= tall;
	int side = splits_across ? wide : tall;
	if (side > fmax(limit, 3) && w->stray > 0) {
		int first = odd_near(side / 3.0 * third_thrown(w), side - 2);
		int second = odd_near((side - first) / 2.0 * third_thrown(w), side - first - 1);
		const int ends[4] = {0, first, first + second, side};
		for (int part = 0; part < 3; part++) {
			/* Up one part and down the next: each starts beside where the last one ended. */
			bool back = part == 1;
			int low = ends[part], high = ends[part + 1] - 1;
			if (splits_across)
				walk_rows(w, (Cell){from.x + dx * low, back ? to.y : from.y}, (Cell){from.x + dx * high, back ? from.y : to.y});
			else walk_rows(w, (Cell){back ? to.x : from.x, from.y + dy * low}, (Cell){back ? from.x : to.x, from.y + dy * high});
		}
		return;
	}
	/* A narrow patch runs along itself oftener than not: long runs beside short ones. */
	bool down = w->stray > 0 && turned < (tall > wide ? 0.7 : wide > tall ? 0.3 : 0.5);
	int lines = down ? wide : tall, length = down ? tall : wide;
	for (int line = 0; line < lines; line++)
		for (int i = 0; i < length; i++) {
			int along = line % 2 ? length - 1 - i : i;
			step_on(w, from.x + dx * (down ? line : along), from.y + dy * (down ? along : line));
		}
}

/* --- Spiral --- */

/* Round and round from a corner in to the middle. */
static void walk_spiral(Walk *w, int columns, int rows) {
	int left = 0, top = 0, right = columns - 1, bottom = rows - 1;
	for (; left <= right && top <= bottom; left++, top++, right--, bottom--) {
		for (int x = left; x <= right; x++) step_on(w, x, top);
		for (int y = top + 1; y <= bottom; y++) step_on(w, right, y);
		for (int x = right - 1; top < bottom && x >= left; x--) step_on(w, x, bottom);
		for (int y = bottom - 1; left < right && y > top; y--) step_on(w, left, y);
	}
}

/* --- Round a tree --- */

/* Which squares of a coarse grid are joined to the one on their right, and to the one below. */
typedef struct {
	int columns, rows;
	bool *to_right, *below;
} Tree;

static Tree tree_make(Arena *arena, int columns, int rows) {
	size_t squares = (size_t)columns * rows;
	return (Tree){columns, rows, arena_alloc(arena, squares), arena_alloc(arena, squares)};
}

static void join(Tree *tree, Cell a, Cell b) {
	int at = least_of(a.y, b.y) * tree->columns + least_of(a.x, b.x);
	(a.y == b.y ? tree->to_right : tree->below)[at] = true;
}

static bool is_joined(const Tree *tree, const bool *list, int x, int y) {
	return x >= 0 && y >= 0 && list[y * tree->columns + x];
}

/* The line round a tree that joins every square of a coarse grid: along one side of it and back along the
 * other, four times as many squares. A tree has no rings in it, so it's always one line, and it ends where it
 * began. */
static void walk_round(Walk *w, const Tree *tree) {
	int x = 0, y = 0;
	do {
		step_on(w, x, y);
		int column = x >> 1, row = y >> 1;
		bool right = x & 1, low = y & 1;
		/* With the tree on its right: out along a branch where there's one, else round the corner. */
		if (!right && !low) {
			if (is_joined(tree, tree->below, column, row - 1)) y--;
			else x++;
		} else if (right && !low) {
			if (is_joined(tree, tree->to_right, column, row)) x++;
			else y++;
		} else if (right) {
			if (is_joined(tree, tree->below, column, row)) y++;
			else x--;
		} else if (is_joined(tree, tree->to_right, column - 1, row)) x--;
		else y--;
	} while ((x || y) && w->n < w->room);
}

static const Cell WAYS[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};

/* A line that wanders: round a tree grown at random, the gladder to turn the more it strays. */
static void walk_wander(Arena *arena, Walk *w, int columns, int rows) {
	typedef struct {
		Cell at;
		int way; /* it came by */
	} Open;
	const int across = columns / 2, down = rows / 2;
	Rng *rng = &w->rng;
	Tree tree = tree_make(arena, across, down);
	bool *seen = arena_alloc(arena, (size_t)across * down);
	Open *open = arena_alloc(arena, (size_t)across * down * sizeof(Open));
	Cell first;
	first.x = (int)(rng_next(rng) * across);
	first.y = (int)(rng_next(rng) * down);
	seen[first.y * across + first.x] = true;
	int count = 1;
	open[0] = (Open){first, (int)(rng_next(rng) * 4)};
	const double straightness = pow(14, 1 - w->stray * 1.6);
	while (count > 0) {
		/* Now and then it leaves the way it's on for a place it has been. */
		double leaves = rng_next(rng), which = rng_next(rng), turns = rng_next(rng);
		int index = leaves < 0.03 ? (int)(which * count) : count - 1, ways[4], n = 0;
		Open from = open[index];
		double whole = 0;
		for (int next = 0; next < 4; next++) {
			int x = from.at.x + WAYS[next].x, y = from.at.y + WAYS[next].y;
			if (x < 0 || y < 0 || x >= across || y >= down || seen[y * across + x]) continue;
			ways[n++] = next;
			whole += next == from.way ? straightness : 1;
		}
		if (!n) {
			memmove(&open[index], &open[index + 1], (size_t)(--count - index) * sizeof(Open));
			continue;
		}
		double left = turns * whole;
		int taken = 0;
		while (taken < n - 1 && (left -= ways[taken] == from.way ? straightness : 1) >= 0) taken++;
		Cell to = {from.at.x + WAYS[ways[taken]].x, from.at.y + WAYS[ways[taken]].y};
		seen[to.y * across + to.x] = true;
		join(&tree, from.at, to);
		open[count++] = (Open){to, ways[taken]};
	}
	walk_round(w, &tree);
}

/* --- Keys --- */

#define LEAST_KEY 3 /* places of the tree a key is across: any fewer and nothing winds */

/* How many keys lie side by side each way for `count` along the longer side, as square as fits. */
static void keys_in(double across, double down, double count, int *columns, int *rows) {
	bool wide = across >= down;
	double longer = wide ? across : down, shorter = wide ? down : across;
	double along = clamp(js_round(count), 1, fmax(floor(longer / LEAST_KEY), 1));
	double other = clamp(js_round(along * shorter / longer), 1, fmax(floor(shorter / LEAST_KEY), 1));
	*columns = (int)(wide ? along : other);
	*rows = (int)(wide ? other : along);
}

static int edge_of(int block, int blocks, int side) { return (int)js_round((double)block * side / blocks); }

typedef struct {
	Cell a, b;
	double order;
} Link;

static int root_of(const int *group, int block) {
	while (group[block] != block) block = group[block];
	return block;
}

/* The picture in blocks, the line winding in to the middle of each and out again beside itself. The more it
 * strays, the more blocks wind their own way and are joined at random instead of in step. */
static void walk_keys(Arena *arena, Walk *w, int columns, int rows, double count) {
	const int across = columns / 2, down = rows / 2;
	Rng *rng = &w->rng;
	Tree tree = tree_make(arena, across, down);
	Walk block = {.v = arena_alloc(arena, (size_t)across * down * sizeof(Cell)), .room = across * down};
	int wide, tall;
	keys_in(across, down, count, &wide, &tall);
	for (int by = 0; by < tall; by++)
		for (int bx = 0; bx < wide; bx++) {
			int left = edge_of(bx, wide, across), right = edge_of(bx + 1, wide, across) - 1;
			int top = edge_of(by, tall, down), bottom = edge_of(by + 1, tall, down) - 1;
			bool own = rng_next(rng) < w->stray, flips_x = rng_next(rng) < 0.5, flips_y = rng_next(rng) < 0.5;
			/* In step, every other one is mirrored, so neighbours wind towards each other. */
			if (!own) flips_x = bx % 2, flips_y = by % 2;
			block.n = 0;
			walk_spiral(&block, right - left + 1, bottom - top + 1);
			for (int i = 0; i < block.n; i++) {
				Cell *at = &block.v[i];
				*at = (Cell){flips_x ? right - at->x : left + at->x, flips_y ? bottom - at->y : top + at->y};
				if (i) join(&tree, at[-1], *at);
			}
		}
	/* The blocks joined into one tree of their own: a random one, those in step going first. */
	Link *links = arena_alloc(arena, (size_t)wide * tall * 2 * sizeof(Link));
	int link_count = 0;
	for (int by = 0; by < tall; by++)
		for (int bx = 0; bx < wide; bx++)
			for (int way = 0; way < 2; way++) {
				Cell to = {bx + WAYS[way].x, by + WAYS[way].y};
				if (to.x >= wide || to.y >= tall) continue;
				int in_step = way == 0 || bx == 0 ? 0 : 1;
				Link link = {{bx, by}, to, in_step * (1 - w->stray) + rng_next(rng) * fmax(w->stray, 0.001)};
				int at = link_count++;
				for (; at > 0 && links[at - 1].order > link.order; at--) links[at] = links[at - 1];
				links[at] = link;
			}
	int *group = arena_alloc(arena, (size_t)wide * tall * sizeof(int));
	for (int i = 0; i < wide * tall; i++) group[i] = i;
	for (int i = 0; i < link_count; i++) {
		Cell a = links[i].a, b = links[i].b;
		int one = root_of(group, a.y * wide + a.x), two = root_of(group, b.y * wide + b.x);
		if (one == two) continue;
		group[one] = two;
		int left = edge_of(a.x, wide, across), right = edge_of(a.x + 1, wide, across) - 1;
		int top = edge_of(a.y, tall, down), bottom = edge_of(a.y + 1, tall, down) - 1;
		bool own = rng_next(rng) < w->stray;
		double place = rng_next(rng);
		if (a.y == b.y) {
			int row = own ? top + (int)(place * (bottom - top + 1)) : a.y % 2 ? bottom : top;
			join(&tree, (Cell){right, row}, (Cell){right + 1, row});
		} else {
			int column = own ? left + (int)(place * (right - left + 1)) : a.x % 2 ? right : left;
			join(&tree, (Cell){column, bottom}, (Cell){column, bottom + 1});
		}
	}
	walk_round(w, &tree);
}

/* --- Any of them --- */

/* What a grid's sides must be for a style's way through it to work out, and the fewest squares each way. */
static const struct {
	int even, odd, fewest;
} SIDES[] = {[V_FOLDED] = {1, 0, 2}, [V_WANDER] = {1, 0, 2}, [V_SWITCHBACK] = {0, 1, 3}, [V_KEYS] = {1, 0, 4}, [V_COILED] = {0, 0, 2}};

/* The numbers of squares near a side's own that a style can take. */
static int sides_near(double wanted, int style, int found[7]) {
	int middle = (int)js_round(wanted), fewest = SIDES[style].fewest, n = 0;
	for (int side = middle - 3; side <= middle + 3; side++)
		if (side >= fewest && !(SIDES[style].even && side % 2) && !(SIDES[style].odd && side % 2 == 0)) found[n++] = side;
	if (!n) found[n++] = fewest;
	return n;
}

static int side_in_parts(double side, double size, int parts) {
	return (int)fmax(js_round(side / size / parts / 2), ceil(SIDES[V_KEYS].fewest / 2.0 / parts)) * 2 * parts;
}

void route_grid(int style, double width, double height, double size, double count, int *columns, int *rows) {
	if (style == V_KEYS) {
		/* As many squares to each part as come nearest, so the parts are all alike. */
		int across, down;
		keys_in(width / size / 2, height / size / 2, count, &across, &down);
		*columns = side_in_parts(width, size, across);
		*rows = side_in_parts(height, size, down);
		return;
	}
	int wide[7], tall[7], wides = sides_near(width / size, style, wide), talls = sides_near(height / size, style, tall);
	double least = INFINITY;
	*columns = *rows = SIDES[style].fewest;
	for (int i = 0; i < wides; i++)
		for (int k = 0; k < talls; k++) {
			double w = width / wide[i], h = height / tall[k], uneven = log(w / h), off_size = log(sqrt(w * h) / size);
			double off = 3 * (uneven * uneven) + off_size * off_size;
			if (off >= least) continue;
			least = off;
			*columns = wide[i];
			*rows = tall[k];
		}
}

Route route_make(Arena *arena, int style, int columns, int rows, double seed, double stray, double count, bool runs_down) {
	/* Down the picture first is across one that lies on its side. */
	int across = runs_down ? rows : columns, down = runs_down ? columns : rows;
	Walk w = {.room = columns * rows, .stray = stray};
	w.v = arena_alloc(arena, (size_t)w.room * sizeof(Cell));
	switch (style) {
	case V_WANDER:
		w.rng = rng_make(seed * 9311 + 41);
		walk_wander(arena, &w, across, down);
		break;
	case V_SWITCHBACK: {
		/* From the whole picture down to a fold, by even steps of how many times smaller. */
		double longest = most_of(across, down);
		w.largest = stray <= 0 ? longest : 3 * pow(longest / 3, pow(1 - stray, 1.35) * 0.8);
		w.rng = rng_make(seed * 5381 + 23);
		walk_rows(&w, (Cell){0, 0}, (Cell){across - 1, down - 1});
		break;
	}
	case V_KEYS:
		w.rng = rng_make(seed * 6899 + 61);
		walk_keys(arena, &w, across, down, count);
		break;
	case V_COILED: walk_spiral(&w, across, down); break;
	default:
		w.rng = rng_make(seed * 7213 + 11);
		walk_folds(&w, (Cell){0, 0}, (Cell){across, 0}, (Cell){0, down});
	}
	/* Seen in a mirror or not, as the seed picks. */
	Rng rng = rng_make(seed * 4787 + 19);
	bool flips_x = rng_next(&rng) < 0.5, flips_y = rng_next(&rng) < 0.5;
	Route route = {arena_alloc(arena, (size_t)w.n * sizeof(Square)), w.n, style == V_WANDER || style == V_KEYS};
	for (int i = 0; i < w.n; i++) {
		double x = (runs_down ? w.v[i].y : w.v[i].x) + 0.5, y = (runs_down ? w.v[i].x : w.v[i].y) + 0.5;
		route.v[i] = (Square){flips_x ? columns - x : x, flips_y ? rows - y : y, 1};
	}
	return route;
}

/* --- Finer in places --- */

/* The four parts of a square, in the order one walks round them. */
static const Cell QUARTERS[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};

/* Which side of a square a neighbour is on: the way there, one of the four; nowhere if there's none. */
static Cell side_to(const Square *square, const Square *other) {
	if (!other) return (Cell){0, 0};
	double dx = other->x - square->x, dy = other->y - square->y;
	return fabs(dx) > fabs(dy) ? (Cell){(dx > 0) - (dx < 0), 0} : (Cell){0, (dy > 0) - (dy < 0)};
}

static bool is_on(Cell quarter, Cell side) {
	return (!side.x && !side.y) || (side.x ? quarter.x == (side.x > 0) : quarter.y == (side.y > 0));
}

static int color_of(const Square *square, Cell quarter) {
	double half = square->size / 2;
	return (int)mod(js_round((square->x - half) / half + quarter.x + (square->y - half) / half + quarter.y), 2);
}

static double far_from(const Square *square, Cell quarter, const Square *other) {
	double half = square->size / 2;
	return hypot(square->x + (quarter.x - 0.5) * half - other->x, square->y + (quarter.y - 0.5) * half - other->y);
}

/* A square split in four is walked from one of them to one beside it. On a board of black and white, each such
 * walk goes from one colour to the other, and so does the step into the next square: so which of a side's two
 * places the line goes through is settled for a whole run of split squares by where the run begins. */
static Route split_squares(Arena *arena, const Route *route, const bool *split, int splits, double seed) {
	const int count = route->n;
	Route next = {arena_alloc(arena, ((size_t)count + (size_t)splits * 3) * sizeof(Square)), 0, route->closed};
	/* A run that goes on past the end of a closed line starts before it: begin where none runs. */
	int turned = 0;
	while (route->closed && turned < count && split[turned]) turned++;
	if (turned == count) turned = 0;
	int color = (int)mod(seed, 2); /* that a run's squares are entered on */
	for (int i = 0; i < count; i++) {
		int here = (i + turned) % count, last = (here + count - 1) % count;
		const Square *square = &route->v[here];
		if (!split[here]) {
			next.v[next.n++] = *square;
			continue;
		}
		const Square *before = i > 0 || route->closed ? &route->v[last] : NULL;
		const Square *after = i < count - 1 || route->closed ? &route->v[(here + 1) % count] : NULL;
		Cell into = side_to(square, before), out = side_to(square, after);
		if ((i == 0 || !split[last]) && before) {
			/* The place nearer to where the line comes from; both alike, the seed's. */
			int places[4], n = 0;
			for (int k = 0; k < 4; k++)
				if (is_on(QUARTERS[k], into)) places[n++] = k;
			Cell a = QUARTERS[places[0]], b = QUARTERS[places[1]];
			double far_a = far_from(square, a, before), far_b = far_from(square, b, before);
			if (fabs(far_a - far_b) > 1e-6) color = color_of(square, far_a < far_b ? a : b);
		}
		int start = 0, end = 0;
		while (start < 3 && !(is_on(QUARTERS[start], into) && color_of(square, QUARTERS[start]) == color)) start++;
		while (end < 3 && !(is_on(QUARTERS[end], out) && color_of(square, QUARTERS[end]) != color)) end++;
		/* Round the four from the one to the other, the long way. */
		int step = (end - start + 4) % 4 == 1 ? 3 : 1;
		double half = square->size / 2;
		for (int k = 0; k < 4; k++) {
			Cell quarter = QUARTERS[(start + step * k) % 4];
			next.v[next.n++] = (Square){square->x + (quarter.x - 0.5) * half, square->y + (quarter.y - 0.5) * half, half};
		}
	}
	return next;
}

bool route_refine(Arena *arena, Route *route, int depth, IsFiner is_finer, void *context, double seed, int most) {
	double size = 1;
	for (int level = 1; level <= depth; level++, size /= 2) {
		bool *split = arena_alloc(arena, (size_t)route->n);
		int splits = 0;
		for (int i = 0; i < route->n; i++) {
			split[i] = route->v[i].size == size && is_finer(context, route->v[i], level);
			splits += split[i];
		}
		if (!splits) break;
		/* It only ever grows, so there's no need to see how large it would have been. */
		if (route->n + splits * 3 > most) return false;
		*route = split_squares(arena, route, split, splits, seed + level);
	}
	return true;
}
