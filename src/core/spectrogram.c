#include <string.h>

#include "num.h"
#include "spectrogram_parts.h"

/* A picture of a sound, time along it and pitch up it, the louder the brighter. It's made as a grid of loudness
 * (spectrogram_sound.c) and drawn as an item to a colour, each holding every place at least that loud: a colour lies under all that's
 * louder, and what's in one item is filled as one, so no seam shows between cells at any size. Linjal's patternSpectrogram.ts. */

/* Past these it's made of fewer, larger cells. */
#define MOST_CELLS 150000.0
#define MOST_MARKS 42000.0      /* as many when each is a mark of its own */
#define MOST_GRID 800000.0      /* of the sound itself: a picture that's hardly any height has as many as it's wide */
#define MOST_WORK 12000000.0    /* cells gone through to lay the voices, all their lines together */
#define MOST_RUNS 200000.0      /* stretches of cells drawn, all the steps together: noise all over has very many */
enum { FEWEST_ROWS = 8 };       /* of a lane, however low it is */
#define LANE_GAP 0.05           /* of the height, left between two recordings over each other */

typedef struct {
	Maker *m;
	Arena *arena; /* for what isn't drawn */
	const Spectrogram *s;
	SpectrogramVoice voices[MOST_VOICES];
	int voice_count, lanes, steps;
	Vec middle;
	double outer, inner; /* where a round one ends, and its hole */
} Sound;

typedef struct {
	int columns, rows;
	double left, top, wide, high; /* where the first cell is, and how large each */
	uint8_t *levels;              /* a row at a time from the top: 0 is the ground's */
} Cells;

/* --- How fine it is --- */

/* How many cells of the sound there are across and up in each lane, with cells this large: fewer where there would be very many,
 * or very many voices of very many lines, which take long to lay. */
static void grid_of(const Sound *o, double cell, double *across, double *up) {
	const Spectrogram *s = o->s;
	const double least = s->is_round ? 24 : 8;
	double columns = js_round((s->is_round ? TAU * o->outer * 0.8 : o->m->w) / (cell * s->cell_stretch));
	if (s->is_round) columns = fmin(columns, 1600);
	columns = fmax(columns, least);
	double rows = fmax(js_round((s->is_round ? o->outer * (1 - s->hole_size) : o->m->h) / o->lanes / cell), FEWEST_ROWS);
	/* Fewer rows make each line reach over more of them, so it's asked again. */
	for (int i = 0; i < 6; i++) {
		double work = columns * rows * sound_load(o->voices, o->voice_count, columns, rows, s->glow_strength);
		double over = fmax(columns * rows * o->lanes / MOST_GRID, work / MOST_WORK);
		if (over <= 1) break;
		double fewer = fmax(floor(rows / sqrt(over)), FEWEST_ROWS);
		columns = fmax(floor(columns * rows / fewer / over), least);
		rows = fewer;
	}
	*across = columns;
	*up = rows;
}

/* The smallest cells there's room for: a round one, which takes less room, goes finer. */
static double finest_size(const Sound *o) {
	const Spectrogram *s = o->s;
	const double w = o->m->w, h = o->m->h, across = o->outer * 2, area = s->is_round ? fmin(w * h, across * across) : w * h;
	/* Round, what's drawn is as wide as it's tall whatever a cell of the sound is, but for rays. */
	const double stretch = s->is_round && s->drawn_as != SOUND_LINES ? 1 : s->cell_stretch;
	const double cell = fmax(sqrt(area / ((s->drawn_as == SOUND_CELLS ? MOST_CELLS : MOST_MARKS) * stretch)), 1);
	if (s->is_round) return cell;
	double columns, rows;
	grid_of(o, cell, &columns, &rows);
	return columns < js_round(w / (cell * s->cell_stretch)) ? w / (columns * s->cell_stretch) : cell;
}

/* --- Its cells --- */

/* How loud it is in every cell of a grid whose lanes lie under each other. */
static Cells cells_of(const Sound *o, double cell) {
	double columns, rows;
	grid_of(o, cell, &columns, &rows);
	Cells cells = {.columns = (int)columns, .rows = (int)rows * o->lanes, .wide = o->m->w / columns, .high = o->m->h / (rows * o->lanes)};
	const size_t each = (size_t)columns * (size_t)rows;
	cells.levels = arena_alloc(o->arena, each * (size_t)o->lanes);
	const SoundGrid grid = {(int)columns, (int)rows, (o->s->is_round ? 2 : o->m->w / o->m->h) * o->lanes};
	for (int lane = 0; lane < o->lanes; lane++) {
		/* The voices that lie in it, placed as if it were the whole picture. */
		SpectrogramVoice voices[MOST_VOICES];
		int count = 0;
		for (int i = 0; i < o->voice_count; i++) {
			if (fmin(floor(o->voices[i].y * o->lanes), o->lanes - 1) != lane) continue;
			voices[count] = o->voices[i];
			voices[count].y = voices[count].y * o->lanes - lane;
			count++;
		}
		sound_levels(o->s, voices, count, grid, (double)o->m->p->seed + lane * 71, &cells.levels[each * (size_t)lane]);
		if (lane && !o->s->is_round) memset(&cells.levels[each * (size_t)lane], 0, (size_t)(fmax(js_round(rows * LANE_GAP), 1) * columns));
	}
	return cells;
}

/* How far from its middle a round one is ever seen, however it's turned: past that nothing is made. */
static double seen_out(const Sound *o, double cell) {
	return fmin(sqrt(o->m->w * o->m->w + o->m->h * o->m->h) / 2 + cell, o->outer);
}

/* The sound of a round one, a turn of it a row. */
static Cells round_sound(const Sound *o, double cell) {
	Cells cells = cells_of(o, cell);
	/* What's never seen is silent. */
	/* That may be more than there is of it: all of the ring can be outside the picture. */
	const double unseen = fmin(fmax((o->outer - seen_out(o, cell)) / (o->outer - o->inner), 0), 1);
	memset(cells.levels, 0, (size_t)floor(unseen * cells.rows) * (size_t)cells.columns);
	return cells;
}

/* Places right on an eighth of a turn or a ring's edge are many, and mustn't go by a last digit. */
static int level_at(const Sound *o, const Cells *sound, double turn, double out) {
	const double past = 1e-6, r = floor((o->outer - out) / (o->outer - o->inner) * sound->rows + past);
	if (r < 0 || r >= sound->rows) return 0;
	return sound->levels[(size_t)r * (size_t)sound->columns + (size_t)(turn * sound->columns + past) % (size_t)sound->columns];
}

/* A square grid that takes from the sound what's at each place in it. */
static Cells round_cells(const Sound *o, double cell) {
	const Cells sound = round_sound(o, cell);
	const int side = (int)fmax(ceil(seen_out(o, cell) * 2 / cell), 8);
	const double half = side * cell / 2;
	Cells cells = {side, side, o->middle.x - half, o->middle.y - half, cell, cell, arena_alloc(o->arena, (size_t)side * (size_t)side)};
	for (int r = 0; r < side; r++)
		for (int c = 0; c < side; c++) {
			const double x = (c + 0.5) * cell - half, y = (r + 0.5) * cell - half;
			double turn = atan2(x, -y) / TAU; /* from the top, clockwise */
			if (turn < 0) turn += 1;
			cells.levels[r * side + c] = (uint8_t)level_at(o, &sound, turn, sqrt(x * x + y * y));
		}
	return cells;
}

/* --- What's drawn --- */

/* The lines or dots of each step of loudness, the quietest first. */
typedef struct {
	int counts[MOST_SOUND_STEPS];
	Speck *runs[MOST_SOUND_STEPS];
	Vec *dots[MOST_SOUND_STEPS];
} Marks;

/* Where a run starts or ends that's so many cells along so many-th line: rows, or rays out from the middle. */
static Vec place_on(const Sound *o, const Cells *cells, bool is_rays, int line, int along) {
	if (!is_rays) return (Vec){cells->left + along * cells->wide, cells->top + (line + 0.5) * cells->high};
	const double angle = (line + 0.5) / cells->columns * TAU, out = lerp(o->outer, o->inner, (double)along / cells->rows);
	return (Vec){o->middle.x + sin(angle) * out, o->middle.y - cos(angle) * out};
}

/* The stretches of each line at least as loud as each step, counted first and then, if there are marks to put them in, laid. Where
 * time goes round they run on into the first column once more, so nothing shows between a picture that goes by and itself after it. */
static double runs_of(const Sound *o, const Cells *cells, bool is_rays, bool goes_on, int counts[MOST_SOUND_STEPS], Marks *marks) {
	const int lines = is_rays ? cells->columns : cells->rows, length = is_rays ? cells->rows : cells->columns, last = length + goes_on;
	const size_t to_next = is_rays ? (size_t)cells->columns : 1, to_line = is_rays ? 1 : (size_t)cells->columns;
	int from[MOST_SOUND_STEPS];
	double runs = 0;
	memset(counts, 0, MOST_SOUND_STEPS * sizeof *counts);
	for (int line = 0; line < lines; line++) {
		int before = 0;
		for (int i = 0; i <= last; i++) {
			const int level = i < last ? cells->levels[(size_t)line * to_line + (size_t)(i % length) * to_next] : 0;
			for (int step = before; step < level; step++) from[step] = i, runs++;
			for (int step = level; step < before; step++) {
				if (marks) marks->runs[step][counts[step]] = (Speck){place_on(o, cells, is_rays, line, from[step]), place_on(o, cells, is_rays, line, i), 0};
				counts[step]++;
			}
			before = level;
		}
	}
	return runs;
}

static Marks lines_of(const Sound *o, double finest, bool goes_on, double *cell, double *high) {
	const bool is_rays = o->s->is_round && o->s->drawn_as == SOUND_LINES;
	Cells (*const make)(const Sound *, double) = !o->s->is_round ? cells_of : is_rays ? round_sound : round_cells;
	Cells cells = make(o, finest);
	Marks marks = {0};
	*cell = finest;
	/* No more than there's room for. With no fewer rows to be had, there are fewer columns alone. */
	double over = runs_of(o, &cells, is_rays, false, marks.counts, NULL) / MOST_RUNS;
	if (over > 1) {
		*cell = finest * (!o->s->is_round && cells.rows <= FEWEST_ROWS * o->lanes ? over : sqrt(over));
		cells = make(o, *cell);
	}
	*high = cells.high;
	runs_of(o, &cells, is_rays, goes_on, marks.counts, NULL);
	for (int i = 0; i < o->steps; i++) marks.runs[i] = arena_alloc(o->m->arena, (size_t)marks.counts[i] * sizeof(Speck));
	runs_of(o, &cells, is_rays, goes_on, marks.counts, &marks);
	return marks;
}

static void lay_dot(Marks *marks, bool is_counted, int level, Vec at) {
	if (!level) return;
	if (is_counted) marks->dots[level - 1][marks->counts[level - 1]] = at;
	marks->counts[level - 1]++;
}

static Marks dots_of(const Sound *o, double cell) {
	const Cells sound = o->s->is_round ? round_sound(o, cell) : cells_of(o, cell);
	const double seen = seen_out(o, cell);
	const int rings = (int)fmax(js_round((o->outer - o->inner) / cell), 4);
	Marks marks = {0};
	/* Counted, and then laid. */
	for (int pass = 0; pass < 2; pass++) {
		for (int i = 0; pass && i < o->steps; i++) {
			marks.dots[i] = arena_alloc(o->m->arena, (size_t)marks.counts[i] * sizeof(Vec));
			marks.counts[i] = 0;
		}
		for (int r = 0; !o->s->is_round && r < sound.rows; r++)
			for (int c = 0; c < sound.columns; c++)
				lay_dot(&marks, pass, sound.levels[(size_t)r * (size_t)sound.columns + (size_t)c], (Vec){(c + 0.5) * sound.wide, (r + 0.5) * sound.high});
		for (int ring = 0; o->s->is_round && ring < rings; ring++) {
			const double out = lerp(o->outer, o->inner, (ring + 0.5) / rings);
			if (out > seen) continue;
			const int count = (int)fmax(js_round(TAU * out / cell), 6);
			for (int i = 0; i < count; i++) {
				const double turn = (i + (ring % 2) / 2.0) / count, angle = turn * TAU;
				lay_dot(&marks, pass, level_at(o, &sound, turn, out), (Vec){o->middle.x + sin(angle) * out, o->middle.y - cos(angle) * out});
			}
		}
	}
	return marks;
}

/* Turned round the middle, by its sine and cosine, and moved along. */
typedef struct {
	double c, s, x;
} Move;

static Vec moved(const Sound *o, Vec at, Move by) {
	const double x = at.x - o->middle.x, y = at.y - o->middle.y;
	return (Vec){o->middle.x + x * by.c - y * by.s + by.x, o->middle.y + x * by.s + y * by.c};
}

/* What a step has in it, once where it's at rest: gone by, it's followed by itself, and round a middle it only turns. */
static void add_marks(const Sound *o, const Marks *marks, int step, double size, const Move *moves, int move_count) {
	const int count = marks->counts[step];
	const Rgba color = color_ramp(o->m->p->colors, o->m->p->color_count, (step + 1.0) / o->steps);
	for (int k = 0; k < (move_count ? move_count : 1); k++) {
		Item *item = add_item(o->m, marks->dots[step] ? I_DOTS : I_SPECKS, color);
		item->mark = M_CIRCLE;
		item->size = item->width = size;
		item->spot_count = count;
		Vec *spots = marks->dots[step];
		Speck *runs = marks->runs[step];
		if (move_count && spots) {
			spots = arena_alloc(o->m->arena, (size_t)count * sizeof *spots);
			for (int i = 0; i < count; i++) spots[i] = moved(o, marks->dots[step][i], moves[k]);
		} else if (move_count) {
			runs = arena_alloc(o->m->arena, (size_t)count * sizeof *runs);
			for (int i = 0; i < count; i++) runs[i] = (Speck){moved(o, marks->runs[step][i].from, moves[k]), moved(o, marks->runs[step][i].to, moves[k]), 0};
		}
		for (int i = 0; runs && i < count; i++) runs[i].width = size;
		item->spots = spots;
		item->specks = runs;
	}
}

/* --- Sweeps --- */

static Rgba see_through(Rgba color, double alpha) {
	color.a = (uint8_t)js_round(clamp(alpha, 0, 1) * 255);
	return color;
}

/* Stops of one colour, evenly along a share of the way. */
static Paint *paint_of(Maker *m, const double *alphas, int count, double strength, Rgba color, double share) {
	Paint *paint = arena_alloc(m->arena, sizeof *paint);
	Stop *stops = arena_alloc(m->arena, (size_t)(count + 1) * sizeof *stops);
	for (int i = 0; i < count; i++) stops[i] = (Stop){(double)i / (count - 1) * share, see_through(color, alphas[i] * strength)};
	*paint = (Paint){.stops = stops, .count = count};
	return paint;
}

static Item *add_upright(Maker *m, double x, double y, double wide, double high, Rgba color) {
	Item *item = add_item(m, I_FILL, color);
	polys_add(m->arena, &item->shape, (Vec[]){{x, y}, {x + wide, y}, {x + wide, y + high}, {x, y + high}}, 4);
	return item;
}

/* The same in a colour that goes from one see-through to another along it. */
static void add_shade(Maker *m, double x, double wide, Paint *paint) {
	paint->from = (Vec){x, m->h / 2};
	paint->to = (Vec){x + wide, m->h / 2};
	add_upright(m, x, 0, wide, m->h, paint->stops[0].color)->paint = paint;
}

/* A line, and ahead of it what it lit the last time round, fading. It comes in from beside the picture and goes out at the other
 * side; round a middle, where there's no beside, it appears. */
static void add_sweep(const Sound *o, const SpectrogramSweep *sweep) {
	static const double FADES[] = {0.96, 0.86, 0.6, 0.25, 0}, SHINES[] = {0, 0.06, 0.22};
	const double COMES_IN = 0.08; /* of its way, round */
	Maker *m = o->m;
	const double part = turn_of(sweep->at), thick = fmax(fmin(m->w, m->h) * 0.0022, 1);
	if (part == 0) return;
	const Rgba ground = m->p->colors[0], light = m->p->colors[m->p->color_count - 1], line = see_through(light, sweep->strength);
	if (o->s->is_round) {
		const double out = o->outer + thick * 2, shown = fmin(fmin(part / COMES_IN, (1 - part) / COMES_IN), 1);
		const Move by = {cos(part * TAU), sin(part * TAU), 0};
		Item *faded = add_item(m, I_FILL, ground);
		add_ellipse(m, faded, o->middle, out, out);
		Paint *paint = paint_of(m, FADES, 5, 1, ground, fmax(sweep->fade, 0.001));
		((Stop *)paint->stops)[paint->count++] = (Stop){1, see_through(ground, 0)};
		paint->radial = true;
		paint->from = o->middle;
		paint->to = moved(o, (Vec){o->middle.x, o->middle.y - 1}, by);
		paint->radius = -1;
		faded->paint = paint;
		Item *hand = add_upright(m, o->middle.x - thick / 2, o->middle.y - out, thick, out - o->inner, line);
		faded = hand - 1; /* the list may have moved */
		for (Item *one = faded; one <= hand; one++) {
			one->opacity = shown;
			for (int i = 0; i < one->shape.v[0].n; i++) one->shape.v[0].p[i] = moved(o, one->shape.v[0].p[i], by);
		}
		return;
	}
	const double fade = sweep->fade * m->w, shine = m->w * 0.03, x = lerp(-fade - thick, m->w + shine, part);
	if (fade > 0) add_shade(m, x, fmax(fade, thick), paint_of(m, FADES, 5, 1, ground, 1));
	add_shade(m, x - shine, shine, paint_of(m, SHINES, 3, sweep->strength, light, 1));
	add_upright(m, x, 0, thick, m->h, line);
}

void add_spectrogram(Maker *m) {
	const Pattern *p = m->p;
	const Spectrogram *s = &p->spectrogram;
	Sound o = {.m = m, .arena = arena_new(), .s = s, .voice_count = s->voice_count, .lanes = (int)s->lane_count, .steps = (int)s->color_steps,
		.middle = {m->w / 2, m->h / 2}, .outer = fmin(m->w, m->h) / 2 * s->round_size};
	o.inner = o.outer * s->hole_size;
	if (s->deals_voices) o.voice_count = spectrogram_deal(p, o.voices);
	else memcpy(o.voices, s->voices, sizeof o.voices);
	add_backdrop(m);

	const double gone = turn_of(p->finish.flow_shift), finest = fmax(p->size, finest_size(&o));
	const Move moves[2] = {s->is_round ? (Move){cos(gone * TAU), -sin(gone * TAU), 0} : (Move){1, 0, -gone * m->w}, {1, 0, (1 - gone) * m->w}};
	/* How much of its cell a mark fills, from a hairline to more than all of it. */
	double cell = finest, high = 0, least = 0.1, most = 0.9;
	Marks marks;
	if (s->drawn_as == SOUND_DOTS) marks = dots_of(&o, finest), least = 0.16, most = 1.08;
	else marks = lines_of(&o, finest, gone > 0 && !s->is_round, &cell, &high);
	arena_free(o.arena);
	for (int i = 0; i < o.steps; i++)
		add_marks(&o, &marks, i, s->drawn_as == SOUND_CELLS ? high : cell * lerp(least, most, (i + 1.0) / o.steps), moves, gone == 0 ? 0 : 2 - s->is_round);
	for (int i = 0; i < s->sweep_count; i++) add_sweep(&o, &s->sweeps[i]);
}
