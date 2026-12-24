#include "engraving_parts.h"

/* An engraving's sea: swells that run over each other on a plane seen from a little above it, out to the horizon. A place on
 * it is named by where it'd be on the page were the water flat (`flat`, down the page), which says how far off it is; its
 * height moves it straight up from there. So lines level on flat water lie on the waves as they are, and what's behind a crest
 * is found by looking from the nearest water to the farthest. Linjal's patternEngravingSea.ts. */

#define LENGTH 3.1  /* how long a swell is for its size, */
#define HEIGHT 0.15 /* and how high for its length, by how high up it's seen from */
#define FAR_ROWS 3.6 /* how many rows of small waves lie from one distance to 2.7 times it far out, */
#define FAR_HEIGHT 0.2 /* and how high */
/* The least ink there is on it, by day and by night, and the most by night but for a light's path. */
#define LEAST_INK 0.2
#define LEAST_AT_NIGHT 0.28
#define MOST_AT_NIGHT 0.42
#define FINER 4 /* its lines are numbered this much finer than they're drawn, for where a wave spreads them out */
#define EVERY 4 /* what changes slowly is asked for at every few corners */

struct Sea {
	int columns, rows;
	double wide, deep, right, horizon; /* a column's width, a row's height on flat water, the page's width */
	double *heights;
	double *places, *fronts; /* where each corner is on the page, and the highest that nearer water stands before it */
	double *darks, *spreads; /* and how much more room there is between lines anywhere at a distance than on flat water */
};

double horizon_of(const Plate *plate) { return plate->m->p->variant == ENGRAVING_SEA ? plate->h * plate->e->horizon : plate->h; }

/* Steeper on the side it runs to, narrow at the top and flat in the trough. */
static double wave_at(double turn, double lean) { return exp(1.5 * (cos(turn + lean * sin(turn)) - 1)) - 0.3; }

static void add_swell(const Plate *plate, Arena *arena, Sea *sea, const EngravedFold *fold, double focal) {
	const double start = throws_of(plate, fold->id), length = fold->size * LENGTH, high = fold->depth * length * HEIGHT;
	const double across = sin(radians(fold->angle)) / length, away = cos(radians(fold->angle)) / length;
	const double middle = plate->w / 2, flown = (length > LENGTH * 0.4 ? 1 : 2) * plate->flow; /* shorter ones pass faster */
	const uint32_t strays = noise_seed(start + 1), groups = noise_seed(start + 2);
	/* Where it strays and gathers. */
	const int slow_wide = (sea->columns - 2 + EVERY) / EVERY + 2, slow_tall = (sea->rows - 2 + EVERY) / EVERY + 2;
	double *stray = arena_alloc(arena, (size_t)(slow_wide * slow_tall) * sizeof(double));
	double *group = arena_alloc(arena, (size_t)(slow_wide * slow_tall) * sizeof(double));
	for (int k = 0; k < slow_wide * slow_tall; k++) {
		const double flat = (k / slow_wide * EVERY + 0.5) * sea->deep;
		const double x = (k % slow_wide * EVERY * sea->wide - middle) / flat / length, z = focal / flat / length;
		stray[k] = as_float(soft_noise(strays, x * 0.42, z * 0.5) * fold->wander * 0.95);
		group[k] = as_float(0.6 + 0.62 * soft_noise(groups, x * 0.5 + 9, z * 0.75));
	}
	for (int row = 0; row < sea->rows; row++) {
		const double flat = (row + 0.5) * sea->deep, z = focal / flat;
		/* So far off that it's finer than a line, it's flat. */
		const double shown = smooth((length * flat * flat / focal / plate->size - 0.7) / 2.4);
		if (shown == 0) continue;
		const int j = row / EVERY;
		const double ty = (double)row / EVERY - j;
		for (int column = 0; column < sea->columns; column++) {
			const int i = column / EVERY, k = j * slow_wide + i;
			const double tx = (double)column / EVERY - i, x = (column * sea->wide - middle) / flat;
			double even[2];
			for (int which = 0; which < 2; which++) {
				const double *of = which ? group : stray, top = of[k] + (of[k + 1] - of[k]) * tx;
				even[which] = top + (of[k + slow_wide] + (of[k + slow_wide + 1] - of[k + slow_wide]) * tx - top) * ty;
			}
			const double turn = TAU * (x * across + z * away + even[0] + flown) + start * 0.37;
			double *height = &sea->heights[row * sea->columns + column];
			*height = as_float(*height + high * shown * fmax(even[1], 0.05) * wave_at(turn, -0.42));
		}
	}
}

/* Beyond where a swell can still be drawn as it is, small ones that keep step with the distance. */
static void add_far_waves(const Plate *plate, Sea *sea, double focal, double tall, double longest, double highest) {
	const uint32_t strays = noise_seed(plate->seed * 17 + 6);
	for (int row = 0; row < sea->rows && longest > 0; row++) {
		const double flat = (row + 0.5) * sea->deep, seen = longest * flat * flat / focal / plate->size;
		const double high = FAR_HEIGHT * smooth((flat / plate->size - 1.5) / 4) * (1 - smooth((seen - 1) / 3)) * fmin(highest * 2, 1);
		if (high <= 0) continue;
		const double away = log(flat / tall);
		for (int column = 0; column < sea->columns; column++) {
			const double x = (column * sea->wide - plate->w / 2) / flat;
			const double turn = TAU * (away * FAR_ROWS + soft_noise(strays, x * 0.32, away * 2.6) * 1.5 - plate->flow);
			double *height = &sea->heights[row * sea->columns + column];
			*height = as_float(*height + high * (0.55 + 0.6 * soft_noise(strays, x * 0.45 + 30, away * 5)) * wave_at(turn, 0.42));
		}
	}
}

/* How dark the water is: by how it slopes, and by the path of each light on it. */
static void shade(const Plate *plate, Sea *sea, double focal, double tall, double highest) {
	const int columns = sea->columns, rows = sea->rows;
	const double *heights = sea->heights, middle = plate->w / 2, deep = sea->deep;
	const uint32_t n1 = noise_seed(plate->seed * 17 + 3), n2 = noise_seed(plate->seed * 17 + 4), n3 = noise_seed(plate->seed * 17 + 5);
	for (int row = 0; row < rows; row++) {
		const int up = row ? row - 1 : 0, low = row + 1 < rows ? row + 1 : row;
		const double flat = (row + 0.5) * deep, near = flat / tall, beyond = log(near + 0.24);
		/* How far a light's path reaches to each side here: it widens towards whoever looks. */
		const double reach = plate->unit * (0.026 + (plate->is_pale ? 0.15 : 0.12) * pow(near, 1.2));
		for (int column = 0; column < columns; column++) {
			const int k = row * columns + column, left = column ? column - 1 : 0, right = column + 1 < columns ? column + 1 : column;
			if (sea->places[k] > sea->fronts[k] + deep * 4) continue;
			const double across = column * sea->wide, x = (across - middle) / flat;
			/* How it slopes on the water itself, to the right and away. */
			const double aside = (heights[row * columns + right] - heights[row * columns + left]) / ((right - left) * sea->wide) * flat;
			const double down = (heights[low * columns + column] - heights[up * columns + column]) / ((low - up) * deep);
			const double away = -(down * flat * flat + aside * x * flat) / focal;
			/* Ripples lie wide and low, and never finer than can be drawn however far off they are. */
			const double beside = (across - middle) / (flat + tall * 0.24);
			const double rippled = soft_noise(n1, beside * 3.2 + 3, beyond * 19) * 0.6 + soft_noise(n2, beside * 7, beyond * 40 + 4) * 0.4;
			const double glint = soft_noise(n2, beside * 5 + 20, beyond * 44) + soft_noise(n1, beside * 13, beyond * 70 + 9) * 0.45;
			const double raised = highest > 0 ? clamp(heights[k] / highest, -0.3, 1) : 0, facing = clamp(away * 1.3, -0.22, 0.46);
			/* The side towards whoever looks shows the deep; the other mirrors the sky, and what stands highest lets the
			 * light through, in some places more than in others. */
			double dark = 0.38 + facing + rippled * 0.1 * (1 - near * 0.7) + 0.16 * exp(-near * 16) -
				smooth((raised - 0.22) / 0.6) * (0.24 + 0.14 * soft_noise(n3, x * 0.9, focal / flat + 8)) - raised * 0.06;
			double path = 0;
			for (int i = 0; i < plate->light_count; i++) {
				const Light *sun = &plate->lights[i];
				dark -= clamp((sun->x - across) / focal * aside * 0.6, -0.12, 0.12) * sun->strength;
				/* Drawn aside by every slope and broken by every ripple, the more so at its sides. */
				const double off = fabs((across - sun->x) / reach + aside * 1.6);
				const double sent = 1.05 - off + glint * (0.55 + 0.45 * off) - fmax(facing, 0) * 0.9;
				path = fmax(path, smooth(sent / 0.6) * fmin(sun->strength, 1));
			}
			const double ink = toned(plate->e, clamp(dark, 0, 1));
			/* Its lines run on all over it, hairs at the least, and stop nowhere but in the light. */
			const double kept = plate->is_pale ? clamp(1.04 - ink, LEAST_AT_NIGHT, MOST_AT_NIGHT)
				: fmax(ink, LEAST_INK * (1 - clamp(plate->e->brightness, 0, 1)));
			sea->darks[k] = as_float(lerp(kept, plate->is_pale ? 0.96 : 0.1, path));
		}
	}
}

Sea *sea_make(const Plate *plate) {
	Sea *sea = arena_alloc(plate->arena, sizeof(Sea));
	const double tall = fmax(plate->h - horizon_of(plate), 1), focal = plate->unit * 1.15;
	double highest = 0, longest = 0;
	for (const EngravedFold *fold = plate->e->folds; fold < plate->e->folds + plate->e->fold_count; fold++) {
		if (fold->depth <= 0) continue;
		highest += fold->depth * (fold->size * LENGTH) * HEIGHT;
		longest = fmax(longest, fold->size * LENGTH);
	}
	sea->horizon = horizon_of(plate);
	sea->right = plate->w;
	sea->wide = clamp(plate->size * 0.9, 3, 40);
	sea->deep = clamp(plate->size * 0.5, 2.5, 30);
	/* On past the page's bottom as far as a crest there could rise into it. */
	const int columns = sea->columns = (int)ceil(plate->w / sea->wide) + 1;
	const int rows = sea->rows = (int)ceil(tall / fmax(1 - highest * 0.8, 0.4) / sea->deep) + 1, count = columns * rows;
	double **const grids[] = {&sea->heights, &sea->places, &sea->fronts, &sea->darks};
	for (int i = 0; i < 4; i++) *grids[i] = arena_alloc(plate->arena, (size_t)count * sizeof(double));
	sea->spreads = arena_alloc(plate->arena, (size_t)rows * sizeof(double));
	Arena *arena = arena_new();
	for (int i = 0; i < plate->e->fold_count; i++)
		if (plate->e->folds[i].depth > 0) add_swell(plate, arena, sea, &plate->e->folds[i], focal);
	add_far_waves(plate, sea, focal, tall, longest, highest);
	double *places = sea->places, *fronts = sea->fronts, *widest = arena_alloc(arena, (size_t)rows * sizeof(double));
	for (int k = count - 1; k >= 0; k--) {
		const int row = k / columns;
		places[k] = as_float(sea->horizon + (row + 0.5) * sea->deep * (1 - sea->heights[k]));
		/* Not the water right by it, which it would else be hidden by. */
		fronts[k] = row + 2 < rows ? fmin(fronts[k + columns], places[k + 2 * columns]) : INFINITY;
	}
	for (int k = 0; k < count; k++) {
		fronts[k] = as_float(fmin(fronts[k], plate->h + tall));
		if (k + columns < count) widest[k / columns] = as_float(fmax(widest[k / columns], (places[k + columns] - places[k]) / sea->deep));
	}
	/* Round it as far as a line is drawn up a wave. */
	for (int row = 0; row < rows; row++) {
		const int off = 2 + (int)ceil(row * 0.06);
		for (int at = row > off ? row - off : 0; at < row + off && at < rows - 1; at++) sea->spreads[row] = fmax(sea->spreads[row], widest[at]);
	}
	shade(plate, sea, focal, tall, highest);
	arena_free(arena);
	return sea;
}

/* --- Asked about a place --- */

/* The square of the grid a place is in, across the page and down the flat water, and where in it. */
typedef struct {
	int corner, columns;
	double tx, ty;
} Within;

static Within look_at(const Sea *sea, double x, double flat) {
	const double gx = clamp(x / sea->wide, 0, sea->columns - 1.001), gy = clamp(flat / sea->deep - 0.5, 0, sea->rows - 1.001);
	const int i = (int)gx, j = (int)gy;
	return (Within){j * sea->columns + i, sea->columns, gx - i, gy - j};
}

static double evened(const Within *in, const double *of) {
	const double *at = of + in->corner, *under = at + in->columns, top = at[0] + (at[1] - at[0]) * in->tx;
	return top + (under[0] + (under[1] - under[0]) * in->tx - top) * in->ty;
}

static double even_at(const Sea *sea, const double *of, double x, double flat) {
	const Within in = look_at(sea, x, flat);
	return evened(&in, of);
}

double sea_hides(const Sea *sea, double x, double y, double flat) { return y - even_at(sea, sea->fronts, x, flat); }
double sea_top(const Sea *sea, double x) { return fmin(even_at(sea, sea->places, x, sea->deep), even_at(sea, sea->fronts, x, sea->deep)); }

/* --- Its lines --- */

/* A place on one of its lines, `run` along it. False where it isn't drawn at all. */
static bool add_place(const Press *press, const Sea *sea, const Cut *cut, double c, double s, double run) {
	const Hatch *hatch = press->hatch;
	const double apart = hatch->spacing / FINER, level = cut->line * apart, bottom = (sea->rows - 0.5) * sea->deep;
	const double x = run * c - level * s, plain = level * c + run * s;
	/* Only where the water spreads it out enough for it to be drawn. */
	const double least = hatch->spacing / (apart * (2 << rank_of(cut->line)));
	if (sea->spreads[(int)clamp(js_round(plain / sea->deep + HAIR), 0, sea->rows - 1)] < least - HAIR) return false;
	Within in = look_at(sea, x, plain);
	if (evened(&in, sea->darks) < hatch->starts_at - 0.15) return false;
	/* Drawn up the waves a little beyond where it'd lie level. */
	const double flat = clamp(plain * (1 - (press->plate->e->bend - 0.55) * 0.5 * evened(&in, sea->heights)), sea->deep / 2, bottom);
	in = look_at(sea, x, flat);
	const double *at = sea->places + in.corner, *under = at + in.columns;
	const double falls = ((under[0] - at[0]) * (1 - in.tx) + (under[1] - at[1]) * in.tx) / sea->deep;
	const double slope = ((at[1] - at[0]) * (1 - in.ty) + (under[1] - under[0]) * in.ty) / sea->wide;
	const double across = hypot(c, slope * c + falls * s), between = across > 0 ? fabs(falls) * apart / across : INFINITY;
	Place place = {x, evened(&in, sea->places), 0, flat, run, 1};
	if (falls > 0 && !is_crowded_out(hatch->spacing, cut->line, between)) {
		/* What crosses the water's own lines is laid only where it's seen from high enough. */
		const double seen = fabs(s) < 0.2 ? 1 : smooth((falls - 0.35) / 0.5), dark = evened(&in, sea->darks) * seen;
		place.width = width_at(hatch, cut->line, between, dark);
		place.whole = whole_at(hatch, dark);
	}
	cut_add(press->plate, place);
	return true;
}

/* An angle from level. Their depth is where they'd be on flat water. */
void sea_cut(const Press *press, const Sea *sea, double angle) {
	const double c = cos(angle), s = sin(angle), apart = press->hatch->spacing / FINER, step = 9;
	const double bottom = (sea->rows - 0.5) * sea->deep;
	/* Named from the page's corner and the horizon. */
	const double low = fmin(0, bottom * c) + fmin(0, -sea->right * s), high = fmax(0, bottom * c) + fmax(0, -sea->right * s);
	for (int line = (int)ceil(low / apart - HAIR); line * apart <= high + HAIR && !is_spent(press->plate); line++) {
		const double level = line * apart;
		double from, last;
		if (!span_within((const double[2][4]){{-level * s, c, 0, sea->right}, {level * c, s, 0, bottom}}, &from, &last)) continue;
		const Cut *cut = new_cut(press->plate, line);
		for (double far = from; far < last + step - HAIR; far += step) {
			if (add_place(press, sea, cut, c, s, fmin(far, last))) continue;
			if (cut->n > 1) print_cut(press, cut);
			new_cut(press->plate, line);
		}
		if (cut->n > 1) print_cut(press, cut);
	}
}

/* --- Its crests --- */

typedef struct {
	double x, y, width, flat;
	int next; /* on the same crest, counted from 1 */
} Top;
typedef struct {
	int first, last, count;
	bool is_taken; /* it goes on in this column */
} Crest;

/* Where the water turns out of sight: in each column its highest places with something hidden behind them, joined to those
 * beside them. As wide as there's much behind it, so one grows from nothing as a wave comes to stand before another. */
void sea_crests(const Press *press, const Sea *sea, double wide) {
	Arena *arena = arena_new();
	const int columns = sea->columns;
	const double *places = sea->places;
	Top *tops = NULL;
	Crest *crests = NULL;
	int *open = arena_alloc(arena, (size_t)sea->rows * sizeof(int)), *next = arena_alloc(arena, (size_t)sea->rows * sizeof(int));
	int *done = NULL, top_count = 0, top_room = 0, crest_count = 0, crest_room = 0, open_count = 0, done_count = 0, done_room = 0;
	for (int column = 0; column < columns; column++) {
		int next_count = 0;
		for (int row = sea->rows - 2; row > 0; row--) {
			const int k = row * columns + column;
			const double before = places[k + columns], here = places[k], behind = places[k - columns];
			if (here > before || here >= behind || here > sea->fronts[k] + 0.5) continue;
			int hidden = 1; /* how far on the next water in sight is */
			while (row - hidden > 0 && places[k - hidden * columns] > here) hidden++;
			const double bent = before + behind - 2 * here, risen = behind - before;
			const double flat = (row + 0.5 + (bent > 0 ? 0.5 * risen / bent : 0)) * sea->deep;
			const double y = here - (bent > 0 ? risen * risen / (8 * bent) : 0);
			int found = -1;
			double least = 2 + sea->wide * 0.6;
			for (int i = 0; i < open_count; i++) {
				if (crests[open[i]].is_taken) continue;
				const Top *last = &tops[crests[open[i]].last];
				const double away = fabs(last->y - y) + fabs(last->flat - flat) * 0.12;
				if (away < least) least = away, found = open[i];
			}
			tops = with_room(arena, tops, top_count, &top_room, sizeof(Top));
			tops[top_count++] = (Top){column * sea->wide, y, smooth((hidden - 1) * sea->deep / (4 + flat * 0.08)), flat, 0};
			if (found < 0) {
				crests = with_room(arena, crests, crest_count, &crest_room, sizeof(Crest));
				found = crest_count++;
				crests[found] = (Crest){.first = top_count - 1};
			} else {
				tops[crests[found].last].next = top_count;
			}
			crests[found].last = top_count - 1;
			crests[found].count++;
			crests[found].is_taken = true;
			next[next_count++] = found;
		}
		for (int i = 0; i < open_count; i++) {
			if (crests[open[i]].is_taken) continue;
			done = with_room(arena, done, done_count, &done_room, sizeof(int));
			done[done_count++] = open[i];
		}
		for (int i = 0; i < next_count; i++) crests[next[i]].is_taken = false;
		int *const before = open;
		open = next, open_count = next_count, next = before;
	}
	for (int i = 0; i < done_count + open_count; i++) {
		const Crest *crest = &crests[i < done_count ? done[i] : open[i - done_count]];
		if (crest->count <= 3) continue;
		/* Each drawn out to nothing where it begins and ends within the page. */
		const bool begins = tops[crest->first].x > sea->wide, ends = tops[crest->last].x < (columns - 2) * sea->wide;
		const Cut *cut = new_cut(press->plate, 0);
		const Top *top = &tops[crest->first];
		for (int k = 0; k < crest->count; k++) {
			const double width = top->width * (begins ? smooth(k / 4.0) : 1) * (ends ? smooth((crest->count - 1 - k) / 4.0) : 1);
			cut_add(press->plate, (Place){top->x, top->y, width * wide, top->flat, 0, 1});
			top = &tops[top->next - (top->next > 0)];
		}
		print_cut(press, cut);
	}
	arena_free(arena);
}
