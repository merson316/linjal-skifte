#include "engraving_parts.h"

/* What an engraving's things lie on or hang in front of: cloth in folds, and a sky. Drape is a field of heights, which says
 * both how dark each place is and how the lines run over it. Linjal's patternEngravingSheets.ts. */

/* What changes slowly over a field, asked for at every `by`th corner and evened out between: a grid for each of the
 * numbers that `ask` gives of a place. */
typedef void (*Ask)(const void *context, double x, double y, double *numbers);

static void coarse_over(Arena *arena, const Field *field, int by, Ask ask, const void *context, int numbers, double **grids) {
	const int wide = (field->columns - 2 + by) / by + 1, tall = (field->rows - 2 + by) / by + 1;
	double *known = arena_alloc(arena, (size_t)(wide * tall * numbers) * sizeof(double));
	for (int k = 0; k < wide * tall; k++) {
		double *own = &known[k * numbers];
		ask(context, field->min_x + k % wide * by * field->step, field->min_y + k / wide * by * field->step, own);
		for (int i = 0; i < numbers; i++) own[i] = as_float(own[i]);
	}
	for (int i = 0; i < numbers; i++) {
		grids[i] = arena_alloc(arena, (size_t)field_count(field) * sizeof(double));
		for (int k = 0; k < field_count(field); k++) {
			const int column = k % field->columns, row = k / field->columns;
			const int across = (int)fmin(column / by, wide - 2), down = (int)fmin(row / by, tall - 2);
			const double tx = (double)column / by - across, ty = (double)row / by - down;
			const double *at = &known[(down * wide + across) * numbers + i], *under = at + wide * numbers;
			const double top = at[0] + (at[numbers] - at[0]) * tx, low = under[0] + (under[numbers] - under[0]) * tx;
			grids[i][k] = as_float(top + (low - top) * ty);
		}
	}
}

/* --- Drape --- */

/* The folds of one lot: which way they run, and how far they've drifted from where they are at rest. */
typedef struct {
	double c, s, middle_x, middle_y, apart, loose;
	Vec a, b;
	uint32_t noises[4];
} Folds;

/* How a drift goes round and comes back after a whole turn: nothing at 0. */
static Vec drift_of(double shift, double start) {
	const double angle = TAU * shift + start;
	return (Vec){cos(angle) - cos(start), sin(angle) - sin(start)};
}

static void ask_folds(const void *context, double x, double y, double *out) {
	const Folds *f = context;
	const uint32_t *n = f->noises;
	const double p = ((x - f->middle_x) * f->c + (y - f->middle_y) * f->s) / f->apart, q = ((y - f->middle_y) * f->c - (x - f->middle_x) * f->s) / f->apart;
	const double drift = (soft_noise(n[0], p * 0.35 + f->a.x * 0.12, q * 0.22 + f->a.y * 0.12) * 1.5 +
		soft_noise(n[1], p * 0.9 + 7 + f->b.x * 0.1, q * 0.4 + f->b.y * 0.1) * 0.42) * f->loose;
	out[0] = p + drift;
	out[1] = 0.62 + 0.38 * soft_noise(n[2], p * 0.45 + f->b.x * 0.1, q * 0.3 + 5 + f->b.y * 0.1);
	/* Lesser folds between the large ones, here and there. */
	out[2] = p * 2.3 + drift * 1.4 + soft_noise(n[3], p * 0.6 + f->a.x * 0.1, q * 0.35) * 1.2 * f->loose;
	out[3] = clamp(0.5 + soft_noise(n[3], p * 0.5 + 3, q * 0.4 - 8) * 1.1, 0, 1) * 0.22;
	out[4] = soft_noise(n[0], p * 0.2 + 9, q * 0.2) * 0.5;
}

/* Rounded ridges with sharp valleys between, that wander, part and run together. */
static void add_folds(const Plate *plate, Arena *arena, const EngravedFold *fold, const Field *field, double *heights, double *open) {
	const double flow = plate->m->p->variant == ENGRAVING_DRAPERY ? plate->flow : 0, own = throws_of(plate, fold->id);
	Folds f = {.c = cos(radians(fold->angle)), .s = sin(radians(fold->angle)), .middle_x = plate->w / 2, .middle_y = plate->h / 2,
		.apart = fold->size * plate->unit, .loose = fold->wander / 0.6, .a = drift_of(flow, own), .b = drift_of(-flow, own + 2)};
	for (int i = 0; i < 4; i++) f.noises[i] = noise_seed(own + i + 1);
	double *grids[5];
	coarse_over(arena, field, 4, ask_folds, &f, 5, grids);
	const double tall = f.apart * 0.55 * fold->depth, shut = fmin(fold->depth, 1);
	for (int k = 0; k < field_count(field); k++) {
		const double main = cos(M_PI * grids[0][k]), ridge = sqrt(main * main + 0.012), less = cos(M_PI * grids[2][k]);
		heights[k] = as_float(heights[k] + (ridge * grids[1][k] + sqrt(less * less + 0.03) * grids[3][k] + grids[4][k]) * tall);
		open[k] = as_float(open[k] * (1 + (fmin(0.35 + ridge * 0.9, 1) - 1) * shut));
	}
}

#define DENT_REACH 6.0 /* how far a ball presses cloth down round it, in squares of its own radius */

/* The first and the last of a row of corners a step apart that lie between two places, and between two others. */
static int first_in(double step, double from, double within) { return (int)fmax(fmax(ceil(from / step), ceil(within / step)), 0); }
static int last_in(double step, int count, double to, double within) {
	return (int)fmax(fmin(fmin(floor(to / step), floor(within / step)), count - 1), -1);
}

/* It gives a little under what lies on it, as deep as the ball that presses it most. */
static void add_dents(Arena *arena, const Form *form, const Field *field, double *heights) {
	const int columns = field->columns, count = field_count(field);
	const Reach *reach = &form->reach;
	const double step = field->step, spare = (reach->max_y - reach->min_y) * 0.8;
	double *deepest = arena_alloc(arena, (size_t)count * sizeof(double)), *nearest = arena_alloc(arena, (size_t)count * sizeof(double));
	for (int k = 0; k < count; k++) nearest[k] = DENT_REACH;
	int from = count, to = -1; /* what's been asked about since it was last worked out how deep it is */
	for (int i = 0; i < form->shade_count; i++) {
		const Ball *b = &form->shades[i];
		const double r = b->r, far = r * sqrt(DENT_REACH);
		const int top = first_in(step, b->y - far, reach->min_y - spare), bottom = last_in(step, field->rows, b->y + far, reach->max_y + spare);
		const int left = first_in(step, b->x - far, reach->min_x - spare), right = last_in(step, columns, b->x + far, reach->max_x + spare);
		for (int row = top; row <= bottom; row++) {
			const double dy = row * step - b->y;
			for (int column = left; column <= right; column++) {
				const double dx = column * step - b->x, away = (dx * dx + dy * dy) / (r * r);
				if (away < nearest[row * columns + column]) nearest[row * columns + column] = away;
			}
		}
		if (top <= bottom && top * columns < from) from = top * columns;
		if (top <= bottom && (bottom + 1) * columns > to) to = (bottom + 1) * columns;
		/* For balls of one size only the nearest counts. */
		if (i + 1 < form->shade_count && b[1].r == r) continue;
		for (int k = from; k < to; k++) {
			if (nearest[k] >= DENT_REACH) continue;
			deepest[k] = fmax(deepest[k], r * 0.32 * exp(-nearest[k] * 0.75));
			nearest[k] = DENT_REACH;
		}
		from = count, to = -1;
	}
	for (int k = 0; k < count; k++) heights[k] = as_float(heights[k] - deepest[k]);
}

/* What the forms keep off it: how open it is under them, then how much of each light gets there. */
static void ask_shadows(const void *context, double x, double y, double *out) {
	const Plate *plate = context;
	const Spot at = {x, y, 0};
	const int count = shading_count(plate, plate->form_count, plate->shade_count);
	out[0] = open_at(plate->forms, count, NULL, at, (Spot){0, 0, 1});
	for (int i = 0; i < plate->light_count; i++)
		out[i + 1] = reached_by(plate->forms, count, plate->e->shadow_strength, &plate->lights[i], NULL, at);
}

Drape drape_make(const Plate *plate) {
	const double step = clamp(plate->size * 0.9, 2, 40);
	Drape cloth = {.field = {0, 0, step, (int)fmax(ceil(plate->w / step), 1) + 1, (int)fmax(ceil(plate->h / step), 1) + 1}};
	const int count = field_count(&cloth.field);
	Arena *arena = arena_new();
	double *open = arena_alloc(arena, (size_t)count * sizeof(double)), *across, *down, *kept[MOST_LOTS + 1];
	cloth.heights = arena_alloc(plate->arena, (size_t)count * sizeof(double));
	cloth.darks = arena_alloc(plate->arena, (size_t)count * sizeof(double));
	for (int k = 0; k < count; k++) open[k] = 1;
	for (int i = 0; i < plate->e->fold_count; i++)
		if (plate->e->folds[i].depth > 0) add_folds(plate, arena, &plate->e->folds[i], &cloth.field, cloth.heights, open);
	for (int i = 0; i < plate->form_count; i++) add_dents(arena, &plate->forms[i], &cloth.field, cloth.heights);
	slopes_of(arena, &cloth.field, cloth.heights, &across, &down);
	const bool has_forms = plate->form_count > 0;
	/* Shadows are soft, so they're only looked for at every so many corners. */
	if (has_forms) coarse_over(arena, &cloth.field, 4, ask_shadows, plate, plate->light_count + 1, kept);
	for (int k = 0; k < count; k++) {
		const double nz = 1 / sqrt(across[k] * across[k] + down[k] * down[k] + 1), left = open[k] * (has_forms ? kept[0][k] : 1);
		const Vec at = corner_at(&cloth.field, k);
		double bright = AMBIENT * left;
		for (int i = 0; i < plate->light_count; i++)
			bright += given_by(&plate->lights[i], plate->unit, (Spot){at.x, at.y, 0}, (Spot){-across[k] * nz, -down[k] * nz, nz}, left,
				has_forms ? kept[i + 1][k] : 1, 0);
		const double dark = as_float(toned(plate->e, dark_of(bright)));
		cloth.darks[k] = plate->is_pale ? as_float(1 - dark) : dark;
	}
	arena_free(arena);
	return cloth;
}

void drape_cut(const Press *press, const Drape *cloth, double angle) {
	Arena *arena = arena_new();
	const int count = field_count(&cloth->field);
	const double c = cos(angle), s = sin(angle), bend = press->plate->e->bend;
	double *us = arena_alloc(arena, (size_t)count * sizeof(double)), *alongs = arena_alloc(arena, (size_t)count * sizeof(double));
	for (int k = 0; k < count; k++) {
		const Vec at = corner_at(&cloth->field, k);
		/* A hair off half a spacing from the edge: right in the middle, a last digit would say which of two numbers it becomes. */
		us[k] = as_float((at.y * c - at.x * s + cloth->heights[k] * bend) / press->hatch->spacing + (0.5 + HAIR));
		alongs[k] = as_float(at.x * c + at.y * s);
	}
	cut_field(press, &cloth->field, us, cloth->darks, alongs, NULL);
	arena_free(arena);
}

/* --- Sky --- */

/* One of its lights and the rays round it: whole numbers of them, so they go round as one. */
typedef struct {
	double starts[4];
	bool is_first; /* or where the first is, whose rays it shares */
} Beam;

static double beam_at(const Beam *beam, double angle) {
	static const uint8_t COUNTS[4] = {7, 12, 19, 31}, HIGHS[4] = {40, 30, 22, 16};
	double high = 0.5;
	for (int i = 0; i < 4; i++) high += HIGHS[i] / 100.0 * sin(angle * COUNTS[i] + beam->starts[i]);
	return high;
}

/* How dark the sky is, by how far off each light is and whether one of its rays passes there. The first light's is the same
 * all along a line out from it: `first`. */
static double sky_dark(const Plate *plate, const Beam *beams, double x, double y, double first) {
	double left = 1;
	for (int i = 0; i < plate->light_count; i++) {
		const Light *light = &plate->lights[i];
		const double dx = x - light->x, dy = y - light->y, far = sqrt(dx * dx + dy * dy) / plate->unit;
		const double beam = beams[i].is_first ? first : beam_at(&beams[i], atan2(dy, dx)), lit = exp(-far * 1.7) * 1.35 + 0.14;
		const double beamed = lerp(1, clamp(beam * 1.5 - 0.1, 0.12, 1.5), plate->e->lights[i].ray_strength * clamp(far * 3, 0, 1));
		left *= exp(-1.15 * light->strength * lit * beamed);
	}
	return toned(plate->e, clamp(left * 0.86, 0, 1));
}

/* Lines out from the first light all round, more of them beginning the farther out it is. */
void sky_cut(const Press *press, double bottom) {
	Plate *plate = press->plate;
	const Hatch *hatch = press->hatch;
	const Light *light = &plate->lights[0];
	Beam beams[MOST_LOTS];
	for (int i = 0; i < plate->light_count; i++) {
		const double own = plate->seed * 1.7 + own_place(plate->e->lights[i].id) * 3.1;
		for (int k = 0; k < 4; k++) beams[i].starts[k] = own * (k + 1) * 1.3 + TAU * plate->flow * (k % 2 ? -1 : 1);
		beams[i].is_first = plate->lights[i].x == light->x && plate->lights[i].y == light->y;
	}
	/* As many whatever the light's place, so none come and go while it moves. */
	const double count = pow(2, ceil(log2(TAU * hypot(plate->w, plate->h) / hatch->spacing)));
	for (int line = 0; line < count; line++) {
		const double angle = TAU * line / count, c = cos(angle), s = sin(angle), first = beam_at(&beams[0], angle);
		double into, to;
		if (!span_within((const double[2][4]){{light->x, c, 0, plate->w}, {light->y, s, 0, bottom}}, &into, &to)) continue;
		/* Nearer than that its rank is crowded out. */
		const double from = fmax(fmax(DISK * plate->unit, hatch->spacing * count / (TAU * (2 << rank_of(line)))), into);
		const Cut *cut = new_cut(plate, line);
		for (double at = from; to > from; at += 14) {
			const bool is_last = at >= to - HAIR;
			const double far = is_last ? to : at, x = light->x + c * far, y = light->y + s * far, inked = sky_dark(plate, beams, x, y, first);
			const double dark = plate->is_pale ? 1 - inked : inked;
			cut_add(plate, (Place){x, y, width_at(hatch, line, far * TAU / count, dark), 0, far, whole_at(hatch, dark)});
			if (is_last) break;
		}
		if (cut->n > 1) print_cut(press, cut);
	}
}

/* A light in the sky, as rings that all but touch. */
void disk_cut(const Press *press, const Light *light) {
	const double radius = DISK * press->plate->unit * 0.9;
	const int count = (int)fmax(js_round(radius / (press->plate->size * 0.5)), 3);
	for (int ring = 0; ring < count; ring++) {
		const Cut *cut = new_cut(press->plate, 0);
		const double apart = radius / count, own = apart * (ring + 0.5);
		for (int i = 0; i <= 48; i++)
			cut_add(press->plate, (Place){light->x + cos(TAU * i / 48) * own, light->y + sin(TAU * i / 48) * own, apart * 0.86, 0, 0, 1});
		print_cut(press, cut);
	}
}
