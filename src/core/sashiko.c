#include <string.h>

#include "own.h"
#include "sashiko_parts.h"

/* Sashiko, Linjal's patternSashiko.ts: a motif in running stitch on cloth, over the whole picture or on patches
 * pieced together and mended (sashiko_cloth.c). Every line of a motif (sashiko_motifs.c) takes a whole number of
 * stitches, none runs through a place where lines meet, and where many meet they stop short of one another. */

#define MOST_STITCHES 10000.0      /* past it the motif is made larger */
#define MOST_EDGE_STITCHES 24000.0 /* along edges, over and above those: past it theirs are longer */
#define CUT_GONE 0.5   /* how much of a stitch an edge has to leave of it for it to be sewn, */
#define CUT_WHOLE 0.54 /* and to be sewn as it is */
#define STRAND_STEP 1.12 /* how much wider threads side by side are apart than one is wide */
#define PULL 0.05   /* how much of the way across the front takes to pull a stitch out, or sew it */
#define CHANGE 0.06 /* and a change of colour, one thread out and the next in */
enum { WIDTH_STEPS = 6 }; /* how many widths a stitch too short to be a line can have */

/* How a pattern is stitched: how wide one thread is, and all of a stitch's together, and how long a stitch is that
 * has all the room it wants, and the gap after it. */
typedef struct {
	double size, thread, wide, stitch, gap;
} Sewing;

/* A motif's line at its size, with where its stitches lie along it. */
typedef struct {
	const Vec *spots;
	const double *along; /* how long it is up to each of them */
	int n, part;
	double from, to; /* where its first stitch starts and its last one ends */
	int count;
	double stitch, pitch;
	Vec middle;
	double reach; /* how far from its middle any of it is */
} LaidLine;

/* A motif at a size: laid out once for all the pieces it's on. */
typedef struct {
	int which;
	double scale; /* against the pattern's size */
	Motif motif;
	LaidLine *lines;
	Sewing sewing;
} Laid;

/* The stitches of one colour, in one thickness. */
typedef struct {
	Rgba color;
	double place, thread; /* its colour's place among them, between two for one mixed of both */
	Lines lines;
} Thread;

/* What a stitch is sewn in, and how much of it is there while it changes colour. */
typedef struct {
	Rgba color;
	double place, left;
} ThreadLook;

/* A mend a little larger than it is, so what's sewn under it stops before it. */
typedef struct {
	int layer, edge_count;
	Edge edges[4];
	Vec middle;
	double reach;
} Cover;

typedef struct {
	Maker *m;
	const Pattern *p;
	const Sashiko *s;
	Cloth cloth;
	bool pieced;
	Laid *laid;
	int laid_count;
	Sewing sewing;
	double hem; /* where the motifs start inside every hem there is */
	Cover *covers;
	int cover_count;
	Thread *threads;
	int thread_count, thread_room;
	Lines marked; /* the motifs' own lines, as marked on the cloth before it was sewn */
} Work;

/* One stitch's own throws, each by a number of its own. */
typedef struct {
	uint32_t seed, b, c, d;
	double march; /* how far it has gone towards the next one's place */
} Throws;

/* One stitch as it's asked for, before what cuts it off. */
typedef struct {
	Vec from, to;
	double whole; /* how long it would be uncut */
	const Edge *edges;
	int edge_count, layer;
	ThreadLook look;
	double thread;
	Stretch sewn; /* the stretch of it that's in the cloth */
	Throws throws;
} Stitch;

/* Eased from 0 to 1, and held there outside. */
static double smooth(double t) {
	double at = clamp(t, 0, 1);
	return at * at * (3 - 2 * at);
}

static double part_of(double x) { return fmod(fmod(x, 1) + 1, 1); }

static double thrown(const Throws *t, int what) {
	uint32_t seed = t->seed ^ (uint32_t)(what * 7919);
	double now = noise_of(seed, t->b, t->c, t->d);
	/* Moved on by a whole stitch it looks as the next one did, so a loop has no seam. */
	return t->march == 0 ? now : lerp(now, noise_of(seed, t->b, t->c, t->d + 1), smooth(t->march));
}

/* --- The stitches that fit a motif's lines --- */

static double *lengths_along(Arena *arena, const Vec *spots, int n) {
	double *along = arena_alloc(arena, (size_t)n * sizeof *along);
	for (int i = 1; i < n; i++) along[i] = along[i - 1] + apart(spots[i - 1], spots[i]);
	return along;
}

/* The place `at` along a line, on past its ends as they run where it's further. */
static Vec place_on(const Vec *spots, const double *along, int n, double at) {
	int i = 1;
	while (i < n - 1 && along[i] < at) i++;
	return between(spots[i - 1], spots[i], (at - along[i - 1]) / (along[i] - along[i - 1]));
}

/* An end of one of a motif's lines, and the line from there. */
typedef struct {
	const Vec *spots;
	const double *along;
	int n;
	Vec by; /* how far its repeat is moved */
} End;

static Vec end_place(const End *end, double at) {
	Vec place = place_on(end->spots, end->along, end->n, at);
	return (Vec){place.x + end->by.x, place.y + end->by.y};
}

/* Places that are one to a five-hundredth. */
static bool same_place(Vec a, Vec b) {
	return js_round(a.x * 500) == js_round(b.x * 500) && js_round(a.y * 500) == js_round(b.y * 500);
}

/* How far from each end of a motif's lines, two to a line, the thread has to stop so that no two of those meeting
 * there touch: `gap` between any two of them, in motif sizes. Lines that leave side by side need the most, so
 * it's found by trying rather than by the angle between them. */
static double *room_at_ends(Arena *arena, const Motif *motif, double gap) {
	const int count = motif->count * 2;
	End *own = arena_alloc(arena, (size_t)count * sizeof *own), *others = arena_alloc(arena, (size_t)count * 25 * sizeof *others);
	double *rooms = arena_alloc(arena, (size_t)count * sizeof *rooms);
	for (int i = 0; i < motif->count; i++) {
		const MotifLine *line = &motif->lines[i];
		Vec *back = arena_alloc(arena, (size_t)line->n * sizeof *back);
		for (int k = 0; k < line->n; k++) back[k] = line->spots[line->n - 1 - k];
		own[i * 2] = (End){line->spots, lengths_along(arena, line->spots, line->n), line->n, {0, 0}};
		own[i * 2 + 1] = (End){back, lengths_along(arena, back, line->n), line->n, {0, 0}};
	}
	for (int k = 0; k < count; k++) {
		const End *end = &own[k];
		int other_count = 0;
		for (int i = -2; i <= 2; i++)
			for (int j = -2; j <= 2; j++) {
				Vec by = {motif->u.x * i + motif->v.x * j, motif->u.y * i + motif->v.y * j};
				for (int o = 0; o < count; o++) {
					End other = own[o];
					other.by = by;
					Vec first = {other.spots[0].x + by.x, other.spots[0].y + by.y}, next = {other.spots[1].x + by.x, other.spots[1].y + by.y};
					if (fabs(first.x - end->spots[0].x) < 0.01 && fabs(first.y - end->spots[0].y) < 0.01 &&
						same_place(first, end->spots[0]) && apart(next, end->spots[1]) > 1e-6)
						others[other_count++] = other;
				}
			}
		double low = 0, high = end->along[end->n - 1] * 0.4;
		for (int step = 0; step < 16; step++) {
			double middle = (low + high) / 2;
			Vec place = end_place(end, middle);
			bool clear = true;
			for (int o = 0; o < other_count && clear; o++) clear = apart(end_place(&others[o], middle), place) >= gap;
			if (clear) high = middle;
			else low = middle;
		}
		rooms[k] = high;
	}
	return rooms;
}

/* From one stitch to the next in a motif, as a share of the pattern's size: alike however large the motif is, but
 * where each of its lines is one stitch, that's as long as they are. */
static double pitch_of(const Motif *motif, double scale, const Sashiko *s) {
	if (!motif->one_stitch) return s->stitch_length * (1 + s->stitch_gap);
	double least = INFINITY;
	for (int i = 0; i < motif->count; i++) least = fmin(least, apart(motif->lines[i].spots[0], motif->lines[i].spots[1]));
	return least * scale;
}

/* How many stitches a line of a motif takes, by the motif's own measure: grown, it keeps them. */
static double stitches_on(const Laid *laid, double length, double pitch) {
	return laid->motif.one_stitch ? 1 : fmax(js_round(length * laid->scale / pitch), 1);
}

/* The thickest thread that leaves a stitch longer than all its threads are wide. */
static double thread_for(double stitch, const Sashiko *s) { return stitch * 0.62 / (1 + (s->strand_count - 1) * 0.6); }

static void set_thread(Sewing *sewing, double thread, const Sashiko *s) {
	sewing->thread = thread;
	sewing->wide = thread * (1 + (s->strand_count - 1) * STRAND_STEP);
}

static Sewing sewing_of(Work *w) {
	const Sashiko *s = w->s;
	/* How many stitches the closest-sewn motif has to a square of its size, and how short the shortest are. A motif
	 * made smaller than the rest makes none but its own thread finer. */
	double densest = 0, shortest = INFINITY;
	for (int i = 0; i < w->laid_count; i++) {
		const Laid *laid = &w->laid[i];
		const Motif *motif = &laid->motif;
		double count = 0, pitch = pitch_of(motif, laid->scale, s);
		for (int k = 0; k < motif->count; k++) {
			const MotifLine *line = &motif->lines[k];
			count += stitches_on(laid, lengths_along(w->m->arena, line->spots, line->n)[line->n - 1], pitch);
		}
		double area = fabs(motif->u.x * motif->v.y - motif->u.y * motif->v.x);
		densest = fmax(densest, count / area / (laid->scale * laid->scale));
		shortest = fmin(shortest, pitch_of(motif, fmax(laid->scale, 1), s));
	}
	Sewing sewing = {.size = fmax(w->p->size, sqrt(w->m->w * w->m->h * densest * s->strand_count / MOST_STITCHES))};
	sewing.stitch = sewing.size * s->stitch_length;
	sewing.gap = sewing.stitch * s->stitch_gap;
	set_thread(&sewing, fmin(w->p->line_width, thread_for(sewing.size * shortest / (1 + s->stitch_gap), s)), s);
	return sewing;
}

/* A motif's lines at their size, each with the whole number of stitches that fits it. */
static void lay_lines(Work *w, Laid *laid) {
	const Sashiko *s = w->s;
	Arena *arena = w->m->arena;
	const Motif *motif = &laid->motif;
	const double pitch = pitch_of(motif, laid->scale, s), size = w->sewing.size * laid->scale;
	/* In finer thread where its stitches are too short for the rest's. */
	laid->sewing = w->sewing;
	double finer = thread_for(w->sewing.size * pitch / (1 + s->stitch_gap), s);
	if (finer < w->sewing.thread) set_thread(&laid->sewing, finer, s);
	const double thread = laid->sewing.thread, wide = laid->sewing.wide;
	const double gap = pitch * w->sewing.size * s->stitch_gap / (1 + s->stitch_gap);
	const double *rooms = room_at_ends(arena, motif, (wide + thread * 0.35) / size * fmax(s->meeting_gap, 0.001));
	/* Lines that part very slowly may touch at their tips: a hole that large would show as one. */
	const double most = (gap * 1.1 + wide * 0.8) * fmax(s->meeting_gap, 1);
	laid->lines = arena_alloc(arena, (size_t)motif->count * sizeof *laid->lines);
	for (int i = 0; i < motif->count; i++) {
		const MotifLine *own = &motif->lines[i];
		Vec *spots = arena_alloc(arena, (size_t)own->n * sizeof *spots);
		for (int k = 0; k < own->n; k++) spots[k] = (Vec){own->spots[k].x * size, own->spots[k].y * size};
		const double *along = lengths_along(arena, spots, own->n);
		const double length = along[own->n - 1];
		double room[2];
		for (int end = 0; end < 2; end++)
			room[end] = clamp(fmax(fmin(rooms[i * 2 + end] * size, most) - thread / 2, gap * 0.5 * fmin(s->meeting_gap, 1)), 0,
				length * 0.42);
		LaidLine line = {.spots = spots, .along = along, .n = own->n, .part = own->part, .from = room[0], .to = length - room[1]};
		line.count = (int)stitches_on(laid, length / size, pitch);
		line.stitch = (line.to - line.from) / (line.count + (line.count - 1) * s->stitch_gap);
		line.pitch = line.stitch * (1 + s->stitch_gap);
		line.middle = place_on(spots, along, own->n, length / 2);
		for (int k = 0; k < own->n; k++) line.reach = fmax(line.reach, apart(spots[k], line.middle));
		laid->lines[i] = line;
	}
}

static Laid *laid_for(const Work *w, const Piece *piece) {
	for (int i = 0; i < w->laid_count; i++)
		if (w->laid[i].which == piece->motif && w->laid[i].scale == piece->motif_scale) return &w->laid[i];
	return NULL;
}

/* --- What moves: stitches come out and go in again, and take their next colour --- */

/* When a change that runs across the picture comes to a place, from 0 to 1, each line a little its own. */
static double order_at(const Work *w, Vec at, double own) {
	double wide = w->m->w, tall = w->m->h * 0.35;
	return clamp((at.x + at.y * tall / w->m->h) / (wide + tall), 0, 1) * 0.94 + own * 0.06;
}

/* What the flow leaves of a stitch, as shares of it: a front goes across that pulls the stitches out, from their
 * starts, and one behind it that sews them in again. */
static Stretch sewn_at(const Work *w, double order) {
	double flow = part_of(w->p->finish.flow_shift), unpicked = w->s->unpicked_share;
	double since = flow * (1 + unpicked + PULL * 2) - order;
	if (flow == 0 || since <= 0 || since >= unpicked + PULL) return (Stretch){0, 1};
	if (since < PULL) return (Stretch){smooth(since / PULL), 1};
	return since <= unpicked ? (Stretch){1, 1} : (Stretch){0, smooth((since - unpicked) / PULL)};
}

static int thread_at(const Piece *piece, double step) {
	const int count = piece->thread_count;
	return piece->threads[(int)fmod(fmod(step, count) + count, count)];
}

/* The colour of a stitch: by what the threads are coloured by, and turned by the colours' offset, where each in its
 * order is taken out and sewn again in the next colour that reads on its cloth. `offset` is how many colours on
 * from the piece's own the thread is. */
static ThreadLook look_at(const Work *w, const Piece *piece, int part, Vec at, double order, double offset) {
	const Finish *f = &w->p->finish;
	if (f->has_line_color) return (ThreadLook){f->line_color, 1, 1};
	double place = offset;
	switch (w->s->thread_coloring) {
	case THREAD_PATCH: place += piece->index; break;
	case THREAD_MOTIF: place += piece->motif_place; break;
	case THREAD_LINE: place += part; break;
	case THREAD_BLEND: {
		/* In six steps from each to the next, as thread dyed along its length runs. */
		double steps = (piece->thread_count - 1) * 6;
		place = js_round(clamp(at.x / w->m->w * 0.62 + at.y / w->m->h * 0.38, 0, 1) * steps) / 6 + offset;
		break;
	}
	default: break;
	}
	const double turned = part_of(f->color_offset);
	const bool turning = turned > 0 && piece->thread_count > 1;
	/* A whole turn takes every thread once through its colours, a sweep across to each. */
	const double sweeps = turning ? turned * piece->thread_count : 0;
	const double since = fmod(sweeps, 1) * (1 + CHANGE * 2) - CHANGE - order;
	const double now = place + floor(sweeps) + (turning && since > 0 ? 1 : 0), whole = floor(now), past = now - whole;
	const int on = thread_at(piece, whole);
	Rgba color = w->p->colors[on];
	if (past != 0) color = color_mix(color, w->p->colors[thread_at(piece, whole + 1)], past);
	return (ThreadLook){color, on + past, turning ? smooth(fabs(since) / CHANGE) : 1};
}

/* --- Sewing --- */

/* The stretches of a line on one layer that no mend lies over: how many. */
static int past_mends(const Work *w, Vec from, Vec to, Stretch kept, int layer, Stretch out[MOST_MENDS + 1]) {
	int count = 1;
	out[0] = kept;
	const double length = apart(from, to);
	for (int i = 0; i < w->cover_count; i++) {
		const Cover *cover = &w->covers[i];
		Stretch hidden;
		if (cover->layer <= layer || apart(from, cover->middle) > cover->reach + length ||
			!inside_of(from, to, cover->edges, cover->edge_count, &hidden))
			continue;
		/* Each leaves what's before it and what's after it: in the middle of one, that's one more. */
		Stretch left[MOST_MENDS + 1];
		int n = 0;
		for (int k = 0; k < count; k++) {
			Stretch before = {out[k].low, fmin(out[k].high, hidden.low)}, after = {fmax(out[k].low, hidden.high), out[k].high};
			if (before.high > before.low) left[n++] = before;
			if (after.high > after.low) left[n++] = after;
		}
		memcpy(out, left, (size_t)n * sizeof *left);
		count = n;
	}
	return count;
}

static Lines *lines_of(Work *w, const ThreadLook *look, double thread) {
	for (int i = 0; i < w->thread_count; i++) {
		Thread *one = &w->threads[i];
		if (one->thread == thread && one->color.r == look->color.r && one->color.g == look->color.g && one->color.b == look->color.b)
			return &one->lines;
	}
	if (w->thread_count == w->thread_room) {
		w->thread_room = w->thread_room ? w->thread_room * 2 : 32;
		Thread *grown = arena_alloc(w->m->arena, (size_t)w->thread_room * sizeof *grown);
		if (w->thread_count) memcpy(grown, w->threads, (size_t)w->thread_count * sizeof *grown);
		w->threads = grown;
	}
	w->threads[w->thread_count] = (Thread){.color = look->color, .place = look->place, .thread = thread};
	return &w->threads[w->thread_count++].lines;
}

/* What's left of a stitch, as a line for each of its threads. */
static void draw_stitch(Work *w, Vec from, Vec to, const Stitch *stitch) {
	const Sashiko *s = w->s;
	const double thread = stitch->thread, length = apart(from, to);
	if (length < thread * 0.8) return;
	const Vec along = {(to.x - from.x) / length, (to.y - from.y) / length};
	/* Shorter than the thread is wide it's a dot, in a few sizes, so they stay few items. */
	const bool dot = length < thread;
	/* Its round ends are part of its length. */
	const double end = fmin(w->p->finish.ends == E_FLAT ? 0 : thread / 2, length / 2 - 0.01);
	const double strays = s->wobble * stitch->whole * 0.3;
	Lines *lines = lines_of(w, &stitch->look, thread);
	for (int strand = 0; strand < (int)s->strand_count; strand++) {
		/* Threads beside the first lie by it, not quite as it does. */
		double off[2];
		for (int k = 0; k < 2; k++) {
			off[k] = (strand - (s->strand_count - 1) / 2) * thread * STRAND_STEP + (thrown(&stitch->throws, k + 1) - 0.5) * strays;
			if (strand) off[k] += (thrown(&stitch->throws, k + 1 + strand * 10) - 0.5) * strays * 0.35;
		}
		Vec a = {from.x + along.x * end - along.y * off[0], from.y + along.y * end + along.x * off[0]};
		Vec b = {to.x - along.x * end - along.y * off[1], to.y - along.y * end + along.x * off[1]};
		if (!inside_box(w->m, &a, &b)) continue;
		double bow = (thrown(&stitch->throws, 3 + strand * 10) - 0.5) * s->slack * (length - thread) * 0.55;
		bool cut = apart(a, b) < length - end * 2 - 0.01;
		Line *line = gather_line(w->m, lines, a, b);
		if (dot) line->sixths = (int)js_round(length / thread * WIDTH_STEPS);
		if (dot || cut || fabs(bow) < 0.05) continue;
		Vec third = {(b.x - a.x) / 3, (b.y - a.y) / 3}, out = {-along.y * bow, along.x * bow};
		line->bent = true;
		line->out = (Vec){to_thousandth(third.x + out.x), to_thousandth(third.y + out.y)};
		line->into = (Vec){to_thousandth(-third.x + out.x), to_thousandth(-third.y + out.y)};
	}
}

static void sew(Work *w, const Stitch *stitch) {
	Stretch kept, seen[MOST_MENDS + 1];
	const Vec from = stitch->from, to = stitch->to;
	if (!inside_of(from, to, stitch->edges, stitch->edge_count, &kept)) return;
	const int count = past_mends(w, from, to, kept, stitch->layer, seen);
	for (int i = 0; i < count; i++) {
		const double low = seen[i].low, high = seen[i].high;
		/* Cut by an edge, a stitch is never a crumb: it goes, quickly, before it's as short as that. */
		double cut = 1;
		if (high - low < 0.999)
			cut = clamp(((high - low) * apart(from, to) / stitch->whole - CUT_GONE) / (CUT_WHOLE - CUT_GONE), 0, 1);
		double left = fmin(cut, stitch->look.left), middle = (low + high) / 2;
		double start = lerp(middle, low, left), end = lerp(middle, high, left);
		draw_stitch(w, between(from, to, lerp(start, end, stitch->sewn.low)), between(from, to, lerp(start, end, stitch->sewn.high)),
			stitch);
	}
}

/* Marks a line on the cloth to sew along, as far as it's on the piece and in the picture. */
static void mark(Work *w, Vec from, Vec to, const Piece *piece, const Edge *edges, int edge_count) {
	Stretch kept, seen[MOST_MENDS + 1];
	if (!inside_of(from, to, edges, edge_count, &kept)) return;
	const int count = past_mends(w, from, to, kept, piece->layer, seen);
	for (int i = 0; i < count; i++) {
		Vec a = between(from, to, seen[i].low), b = between(from, to, seen[i].high);
		if (inside_box(w->m, &a, &b)) gather_line(w->m, &w->marked, a, b);
	}
}

/* Whether a line lies along the picture's own edge, `by` in from it. */
static bool along_edge(const Maker *m, Vec from, Vec to, double by) {
	const double across[2] = {by, m->w - by}, down[2] = {by, m->h - by};
	for (int i = 0; i < 2; i++)
		if ((fabs(from.x - across[i]) < 0.01 && fabs(to.x - across[i]) < 0.01) ||
			(fabs(from.y - down[i]) < 0.01 && fabs(to.y - down[i]) < 0.01))
			return true;
	return false;
}

/* How far in from the picture's edge a row of a hem is. */
static double hem_row(const Work *w, const Hem *hem, double row) {
	double step = w->sewing.stitch * 0.6 + w->sewing.wide * 1.4;
	return (row * hem->spacing + 0.8) * step + hem->inset * w->sewing.size;
}

static double inside_hems(const Work *w) {
	double most = 0;
	for (int i = 0; i < w->s->hem_count; i++) {
		const Hem *hem = &w->s->hems[i];
		double step = w->sewing.stitch * 0.6 + w->sewing.wide * 1.4;
		if (hem->row_count > 0)
			most = fmax(most, ((hem->row_count - 1) * hem->spacing + 1 + 0.35) * step + hem->inset * w->sewing.size);
	}
	return most;
}

/* How far in from a piece's edges its motif stops, so that it's clear of every seam. */
static double room_inside_seams(const Work *w) {
	const Sewing *sewing = &w->sewing;
	double most = -1;
	for (int i = 0; i < w->s->seam_count; i++) {
		const SeamSewing *seam = &w->s->seams[i];
		double length = sewing->stitch * seam->stitch_scale;
		if (seam->style == SEAM_RUNNING) most = fmax(most, sewing->stitch * 0.95 + sewing->thread + seam->inset * sewing->size);
		if (seam->style == SEAM_WHIP) most = fmax(most, length * 0.75 + sewing->thread * 0.6);
		if (seam->style == SEAM_CROSS) most = fmax(most, length * 0.65 + sewing->thread * 0.6);
	}
	return most >= 0 ? most : sewing->thread * 0.7 + sewing->gap * 0.3;
}

/* A repeat of a motif where it lies on the page. */
typedef struct {
	Vec middle, by; /* of the piece, and from there before it's turned */
	double cos, sin;
	uint32_t row;
} Repeat;

static Vec on_page(const Repeat *r, Vec at) {
	double x = at.x + r->by.x, y = at.y + r->by.y;
	return (Vec){r->middle.x + x * r->cos - y * r->sin, r->middle.y + x * r->sin + y * r->cos};
}

static void sew_line(Work *w, const Piece *piece, const Laid *laid, int which, const Repeat *repeat, const Edge *edges,
	int edge_count) {
	const LaidLine *line = &laid->lines[which];
	const Vec middle = on_page(repeat, line->middle);
	for (int i = 0; i < edge_count; i++) {
		const Edge *edge = &edges[i];
		if (!((middle.x - edge->on.x) * edge->inward.x + (middle.y - edge->on.y) * edge->inward.y >
			edge->room - (line->reach + laid->sewing.stitch)))
			return;
	}
	if (w->s->chalk_strength > 0) {
		/* A curve in half as many pieces is as good for so fine a line. */
		for (int i = 0, next; i < line->n - 1; i = next) {
			next = i + 2 < line->n ? i + 2 : line->n - 1;
			mark(w, on_page(repeat, line->spots[i]), on_page(repeat, line->spots[next]), piece, edges, edge_count);
		}
	}
	const uint32_t own = (uint32_t)piece->index * 1009u + (uint32_t)which;
	const double line_throw = noise_of(w->p->seed, repeat->row, own, 71), march = part_of(w->p->finish.dash_offset);
	const double uneven = w->s->length_variation * line->stitch * 0.42;
	for (int slot = march > 0 ? -1 : 0; slot < line->count; slot++) {
		Stitch stitch = {.whole = line->stitch, .edges = edges, .edge_count = edge_count, .layer = piece->layer,
			.thread = laid->sewing.thread, .throws = {w->p->seed, repeat->row, own, (uint32_t)slot, march}};
		double start = line->from + (slot + march) * line->pitch;
		double low = fmax(start + (thrown(&stitch.throws, 4) - 0.5) * uneven, line->from);
		double high = fmin(start + line->stitch + (thrown(&stitch.throws, 5) - 0.5) * uneven, line->to);
		if (high <= low) continue;
		stitch.from = on_page(repeat, place_on(line->spots, line->along, line->n, low));
		stitch.to = on_page(repeat, place_on(line->spots, line->along, line->n, high));
		double order = order_at(w, (Vec){(stitch.from.x + stitch.to.x) / 2, (stitch.from.y + stitch.to.y) / 2}, line_throw);
		stitch.look = look_at(w, piece, line->part, middle, order, 0);
		stitch.sewn = sewn_at(w, order);
		sew(w, &stitch);
	}
}

/* Sews a piece's motif over it, from its middle out. */
static void sew_motif(Work *w, const Piece *piece, const Laid *laid) {
	const Sewing *sewing = &laid->sewing;
	const Poly outline = piece->outline;
	const Vec middle = outline_middle(outline);
	Edge *edges = arena_alloc(w->m->arena, (size_t)outline.n * sizeof *edges);
	int edge_count = 0;
	const double inside = room_inside_seams(w);
	for (int i = 0; i < outline.n; i++) {
		Vec from = outline.p[i], to = outline.p[(i + 1) % outline.n];
		if (!edge_of(from, to, middle, &edges[edge_count])) continue;
		bool open = !piece->is_mend && along_edge(w->m, from, to, 0);
		edges[edge_count++].room = open && w->hem > 0 ? w->hem : !open && w->pieced ? inside : -sewing->size * 2;
	}
	const double turn = (w->p->angle + piece->motif_turn) * M_PI / 180, step = sewing->size * laid->scale;
	Repeat repeat = {.middle = middle, .cos = cos(turn), .sin = sin(turn)};
	const Vec u = {laid->motif.u.x * step, laid->motif.u.y * step}, v = {laid->motif.v.x * step, laid->motif.v.y * step};
	/* Which repeats can reach the piece, from its corners turned back. */
	const double whole = u.x * v.y - u.y * v.x;
	Vec low = {INFINITY, INFINITY}, high = {-INFINITY, -INFINITY};
	for (int i = 0; i < outline.n; i++) {
		double dx = outline.p[i].x - middle.x, dy = outline.p[i].y - middle.y;
		double x = dx * repeat.cos + dy * repeat.sin, y = dy * repeat.cos - dx * repeat.sin;
		double across = (x * v.y - y * v.x) / whole, down = (y * u.x - x * u.y) / whole;
		low = (Vec){fmin(low.x, across), fmin(low.y, down)};
		high = (Vec){fmax(high.x, across), fmax(high.y, down)};
	}
	for (int i = (int)floor(low.x) - 2; i <= (int)ceil(high.x) + 2; i++)
		for (int j = (int)floor(low.y) - 2; j <= (int)ceil(high.y) + 2; j++) {
			repeat.by = (Vec){u.x * i + v.x * j, u.y * i + v.y * j};
			repeat.row = (uint32_t)i * 4099u ^ (uint32_t)j * 65537u;
			for (int which = 0; which < laid->motif.count; which++) sew_line(w, piece, laid, which, &repeat, edges, edge_count);
		}
}

/* --- Edges --- */

/* A line along an edge to sew along, or over where two pieces meet, by one of the lists of those. */
typedef struct {
	Vec from, to;
	enum SeamStyle style;
	double stitch_scale, thread_offset;
	uint32_t which; /* among its piece's, as its throws go by */
} EdgeLine;
typedef struct {
	EdgeLine *v;
	int n, room;
} EdgeLines;
enum { LINES_APART = THROWS_APART * 10 }; /* how far on they're numbered of each hem or seam after the first */

static void add_edge_line(Work *w, EdgeLines *lines, EdgeLine line) {
	if (lines->n == lines->room) {
		lines->room = lines->room ? lines->room * 2 : 8;
		EdgeLine *grown = arena_alloc(w->m->arena, (size_t)lines->room * sizeof *grown);
		if (lines->n) memcpy(grown, lines->v, (size_t)lines->n * sizeof *grown);
		lines->v = grown;
	}
	lines->v[lines->n++] = line;
}

/* What's left of a piece `by` in from its edges, or as far in as the hems where that's the picture's own. */
static Poly piece_inside(const Work *w, const Piece *piece, double by) {
	const Poly outline = piece->outline;
	const Vec middle = outline_middle(outline);
	Poly left = outline;
	for (int i = 0; i < outline.n; i++) {
		Vec from = outline.p[i], to = outline.p[(i + 1) % outline.n];
		bool at_edge = !piece->is_mend && along_edge(w->m, from, to, 0);
		if (at_edge && w->hem == 0) continue;
		Vec corners[3] = {from, to, middle};
		Edge edges[3];
		edges_of((Poly){corners, 3}, edges);
		double room = at_edge ? w->hem : by;
		Vec inward = edges[0].inward, on = {edges[0].on.x + inward.x * room, edges[0].on.y + inward.y * room};
		left = poly_clip(w->m->arena, left, on, (Vec){-inward.x, -inward.y});
	}
	return left;
}

/* Whether a side of that is sewn along: not where it's along the picture's own edge. */
static bool side_inside(const Work *w, const Piece *piece, Poly inside, int i) {
	return piece->is_mend || !along_edge(w->m, inside.p[i], inside.p[(i + 1) % inside.n], w->hem);
}

/* How far in from a seam it's sewn down in running stitch. */
static double beside_seam(const Work *w, double inset) {
	return w->sewing.stitch * 0.42 + w->sewing.thread * 0.5 + inset * w->sewing.size;
}

/* The lines a piece's edges are sewn down along: just inside its own, or right on its seams. */
static void seam_lines(Work *w, EdgeLines *lines, const Piece *piece, int place) {
	for (int k = 0; k < w->s->seam_count; k++) {
		const SeamSewing *seam = &w->s->seams[k];
		EdgeLine line = {.style = seam->style, .stitch_scale = seam->stitch_scale, .thread_offset = seam->thread_offset,
			.which = (uint32_t)(own_place(seam->id) * LINES_APART)};
		if (seam->style == SEAM_NONE) continue;
		if (seam->style != SEAM_RUNNING && !piece->is_mend) {
			for (int i = 0; i < w->cloth.seam_count; i++) {
				if (w->cloth.seams[i].piece != place) continue;
				line.from = w->cloth.seams[i].from;
				line.to = w->cloth.seams[i].to;
				add_edge_line(w, lines, line);
				line.which++;
			}
			continue;
		}
		Poly ring = seam->style == SEAM_RUNNING ? piece_inside(w, piece, beside_seam(w, seam->inset)) : piece->outline;
		for (int i = 0; i < ring.n; i++) {
			if (!side_inside(w, piece, ring, i)) continue;
			line.from = ring.p[i];
			line.to = ring.p[(i + 1) % ring.n];
			add_edge_line(w, lines, line);
			line.which++;
		}
	}
}

/* What a piece has of the rows round the picture's own edge, each a ring that turns the corners. */
static void hem_lines(Work *w, EdgeLines *lines, const Piece *piece) {
	if (piece->is_mend || w->hem == 0) return;
	const double width = w->m->w, height = w->m->h;
	Edge *edges = arena_alloc(w->m->arena, (size_t)piece->outline.n * sizeof *edges);
	const int edge_count = edges_of(piece->outline, edges);
	/* Numbered on from the lines a running seam has here, whatever its seams are sewn in. */
	uint32_t first = 0;
	if (w->pieced) {
		Poly inside = piece_inside(w, piece, beside_seam(w, 0));
		for (int i = 0; i < inside.n; i++) first += side_inside(w, piece, inside, i);
	}
	for (int k = 0; k < w->s->hem_count; k++) {
		const Hem *hem = &w->s->hems[k];
		EdgeLine line = {.style = SEAM_RUNNING, .stitch_scale = hem->stitch_scale, .thread_offset = hem->thread_offset,
			.which = first + (uint32_t)(own_place(hem->id) * LINES_APART)};
		for (int row = 0; row < (int)hem->row_count; row++) {
			const double by = hem_row(w, hem, row);
			if (width - by <= by || height - by <= by) continue;
			const Vec ring[4] = {{by, by}, {width - by, by}, {width - by, height - by}, {by, height - by}};
			for (int i = 0; i < 4; i++) {
				Stretch kept;
				if (!inside_of(ring[i], ring[(i + 1) % 4], edges, edge_count, &kept)) continue;
				line.from = between(ring[i], ring[(i + 1) % 4], kept.low);
				line.to = between(ring[i], ring[(i + 1) % 4], kept.high);
				add_edge_line(w, lines, line);
				line.which++;
			}
		}
	}
}

/* From one of an edge's stitches to the next, when they're `longer` than they would be. */
static double edge_pitch(const Work *w, const EdgeLine *line, double longer) {
	double length = w->sewing.stitch * line->stitch_scale * longer;
	return line->style == SEAM_RUNNING ? length + w->sewing.gap * longer : fmax(length * 0.95, w->sewing.wide * 2.4);
}

/* Sews along an edge in stitches of its own length, out from its middle, so it's alike at both ends. */
static void sew_edge(Work *w, const Piece *piece, const EdgeLine *line, double longer) {
	const Sashiko *s = w->s;
	const Vec start = line->from, finish = line->to;
	const double stitch = w->sewing.stitch * line->stitch_scale * longer, pitch = edge_pitch(w, line, longer);
	const double length = apart(start, finish);
	if (length < stitch) return;
	const bool over_seam = line->style != SEAM_RUNNING;
	const Vec along = {(finish.x - start.x) / length, (finish.y - start.y) / length};
	const double room = (over_seam ? stitch : w->sewing.gap * longer) * 0.5;
	const Edge ends[2] = {{start, along, room}, {finish, {-along.x, -along.y}, room}};
	if (s->chalk_strength > 0 && !over_seam) mark(w, start, finish, piece, NULL, 0);
	/* Shorter than the rest, they're in thread fine enough for it. */
	const double thread = line->stitch_scale < 1 ? fmin(w->sewing.thread, thread_for(stitch, s)) : w->sewing.thread;
	/* Along the edge, or over the seam: aslant one way, or both ways for a cross. */
	const Vec ways[2] = {!over_seam ? (Vec){0.5, 0} : line->style == SEAM_WHIP ? (Vec){0.08, 0.46} : (Vec){0.36, 0.44}, {-0.36, 0.44}};
	const int most = (int)ceil(length / 2 / pitch);
	for (int slot = -most; slot < most; slot++) {
		Stitch one = {.edges = ends, .edge_count = 2, .layer = piece->layer, .thread = thread,
			.throws = {w->p->seed, (uint32_t)slot, 90000u + (uint32_t)piece->index, line->which, 0}};
		Vec middle = between(start, finish, 0.5 + (slot + 0.5) * pitch / length);
		double order = order_at(w, middle, 0.5), uneven = 1 + (thrown(&one.throws, 4) - 0.5) * 0.4 * s->length_variation;
		one.look = look_at(w, piece, 0, middle, order, line->thread_offset);
		one.sewn = sewn_at(w, order);
		for (int way = 0; way < (line->style == SEAM_CROSS ? 2 : 1); way++) {
			double on = ways[way].x, over = ways[way].y;
			Vec half = {(along.x * on - along.y * over) * stitch * uneven, (along.y * on + along.x * over) * stitch * uneven};
			one.from = (Vec){middle.x - half.x, middle.y - half.y};
			one.to = (Vec){middle.x + half.x, middle.y + half.y};
			one.whole = apart(one.from, one.to);
			sew(w, &one);
		}
	}
}

/* --- What it's all drawn as --- */

/* Lines of a thread of this width as items: one, and one more for each width that dots among them have. `shift` is
 * how far they lie from where they are, and never past the box. */
static void add_threads(Work *w, const Lines *lines, Rgba color, double thread, double width, Vec shift, enum Cap cap) {
	Maker *m = w->m;
	bool done[WIDTH_STEPS + 1] = {false};
	int left = lines->n;
	do {
		int sixths = 0, count = 0;
		for (int i = 0; i < lines->n; i++)
			if (!done[lines->v[i].sixths]) {
				sixths = lines->v[i].sixths;
				break;
			}
		done[sixths] = true;
		for (int i = 0; i < lines->n; i++) count += lines->v[i].sixths == sixths;
		Chain *chains = arena_alloc(m->arena, (size_t)count * sizeof *chains);
		int at = 0;
		for (int i = 0; i < lines->n; i++) {
			const Line *line = &lines->v[i];
			if (line->sixths != sixths) continue;
			Vec a = line->from, b = line->to;
			if (shift.x > 0) {
				a = (Vec){fmin(a.x + shift.x, m->w), fmin(a.y + shift.y, m->h)};
				b = (Vec){fmin(b.x + shift.x, m->w), fmin(b.y + shift.y, m->h)};
			}
			Path path = {0};
			if (line->bent) path_curve(m, &path, a, (Vec){a.x + line->out.x, a.y + line->out.y}, (Vec){b.x + line->into.x, b.y + line->into.y}, b);
			else path_add(m, &path, a);
			path_add(m, &path, b);
			chains[at++] = (Chain){path.p, path.n, false};
		}
		Item *item = add_item(m, I_LINE, color);
		item->chains = chains;
		item->chain_count = count;
		item->width = sixths ? thread * sixths / WIDTH_STEPS : width;
		item->cap = cap;
		left -= count;
	} while (left > 0);
}

/* A colour made more see-through still by the opacity that lines have. */
static Rgba faded(const Work *w, Rgba color) {
	double opacity = w->p->finish.line_opacity;
	return opacity >= 1 ? color : with_alpha(color, color.a / 255.0 * opacity);
}

/* The turns of a thread, as fine ribs across it. */
static void add_twist(Work *w, const Thread *one, double strength) {
	const double thread = one->thread;
	Lines ribbed = {.v = arena_alloc(w->m->arena, (size_t)one->lines.n * sizeof(Line))};
	for (int i = 0; i < one->lines.n; i++) {
		Line line = one->lines.v[i];
		if (line.sixths) continue;
		/* Without its bow where that's less than would be seen. */
		if (line.bent && hypot(line.out.x + line.into.x, line.out.y + line.into.y) / 2 < thread * 0.1) line.bent = false;
		ribbed.v[ribbed.n++] = line;
	}
	add_threads(w, &ribbed, faded(w, with_alpha(color_shade(one->color, -0.3), strength)), thread, thread * 0.84, (Vec){0, 0}, CAP_BUTT);
	Item *item = &w->m->scene.items[w->m->scene.count - 1];
	item->dash = thread * 0.14;
	item->gap = thread * 0.4;
}

/* The threads: their shadow on the cloth, themselves by colour, and their twist. */
static void add_all_threads(Work *w) {
	const double relief = w->s->relief;
	Thread *threads = w->threads;
	const int count = w->thread_count;
	/* In the order of the colours, whichever was sewn first. */
	for (int i = 1; i < count; i++) {
		Thread one = threads[i];
		int k = i;
		for (; k > 0 && (threads[k - 1].place > one.place || (threads[k - 1].place == one.place && threads[k - 1].thread < one.thread)); k--)
			threads[k] = threads[k - 1];
		threads[k] = one;
	}
	const enum Ends ends = w->p->finish.ends;
	const enum Cap cap = ends == E_FLAT ? CAP_BUTT : ends == E_SQUARE ? CAP_SQUARE : CAP_ROUND;
	/* One shadow for all of a thickness, the thickest first. */
	for (double below = INFINITY, thread; relief > 0; below = thread) {
		thread = 0;
		for (int i = 0; i < count; i++)
			if (threads[i].thread < below) thread = fmax(thread, threads[i].thread);
		if (thread == 0) break;
		int n = 0;
		for (int i = 0; i < count; i++) n += threads[i].thread == thread ? threads[i].lines.n : 0;
		if (!n) continue;
		Lines all = {.v = arena_alloc(w->m->arena, (size_t)n * sizeof(Line))};
		for (int i = 0; i < count; i++) {
			if (threads[i].thread != thread || !threads[i].lines.n) continue;
			memcpy(&all.v[all.n], threads[i].lines.v, (size_t)threads[i].lines.n * sizeof(Line));
			all.n += threads[i].lines.n;
		}
		Rgba black = with_alpha((Rgba){0, 0, 0, 255}, 0.42 * relief);
		add_threads(w, &all, faded(w, black), thread, thread * 1.15, (Vec){thread * 0.16, thread * 0.34}, cap);
	}
	for (int i = 0; i < count; i++)
		add_threads(w, &threads[i].lines, faded(w, threads[i].color), threads[i].thread, threads[i].thread, (Vec){0, 0}, cap);
	/* Where it's thick enough for them to show. */
	for (int i = 0; i < count; i++) {
		double twist = relief * w->p->finish.line_opacity * smooth((threads[i].thread - 1.4) / 0.8);
		if (twist > 0) add_twist(w, &threads[i], (color_lightness(threads[i].color) > 0.8 ? 0.5 : 0.75) * twist);
	}
}

/* Each motif the pieces are sewn with, at each size, once. */
static void lay_motifs(Work *w) {
	w->laid = arena_alloc(w->m->arena, (size_t)w->cloth.count * sizeof *w->laid);
	for (int i = 0; i < w->cloth.count; i++) {
		const Piece *piece = &w->cloth.pieces[i];
		if (laid_for(w, piece)) continue;
		w->laid[w->laid_count++] = (Laid){.which = piece->motif, .scale = piece->motif_scale,
			.motif = motif_of(w->m->arena, piece->motif, w->p->seed)};
	}
	w->sewing = sewing_of(w);
	for (int i = 0; i < w->laid_count; i++) lay_lines(w, &w->laid[i]);
}

static void find_covers(Work *w) {
	w->covers = arena_alloc(w->m->arena, (size_t)w->cloth.count * sizeof *w->covers);
	for (int i = 0; i < w->cloth.count; i++) {
		const Piece *piece = &w->cloth.pieces[i];
		if (!piece->is_mend) continue;
		Cover *cover = &w->covers[w->cover_count++];
		cover->layer = piece->layer;
		cover->middle = outline_middle(piece->outline);
		cover->edge_count = edges_of(piece->outline, cover->edges);
		for (int k = 0; k < cover->edge_count; k++) cover->edges[k].room = -(w->sewing.thread * 0.9 + w->sewing.gap * 0.25);
		for (int k = 0; k < piece->outline.n; k++) cover->reach = fmax(cover->reach, apart(piece->outline.p[k], cover->middle));
		cover->reach += w->sewing.stitch;
	}
}

void add_sashiko(Maker *m) {
	Work w = {.m = m, .p = m->p, .s = &m->p->sashiko, .cloth = cloth_cut(m)};
	w.pieced = w.cloth.count > 1;
	lay_motifs(&w);
	find_covers(&w);
	w.hem = inside_hems(&w);
	EdgeLines *edges = arena_alloc(m->arena, (size_t)w.cloth.count * sizeof *edges);
	double count = 0;
	for (int i = 0; i < w.cloth.count; i++) {
		if (w.pieced) seam_lines(&w, &edges[i], &w.cloth.pieces[i], i);
		hem_lines(&w, &edges[i], &w.cloth.pieces[i]);
		for (int k = 0; k < edges[i].n; k++) {
			const EdgeLine *line = &edges[i].v[k];
			count += apart(line->from, line->to) / edge_pitch(&w, line, 1) * (line->style == SEAM_CROSS ? 2 : 1);
		}
	}
	/* Longer along the edges, so that there are never too many. */
	const double longer = fmax(count * w.s->strand_count / MOST_EDGE_STITCHES, 1);
	for (int i = 0; i < w.cloth.count; i++) {
		const Piece *piece = &w.cloth.pieces[i];
		sew_motif(&w, piece, laid_for(&w, piece));
		for (int k = 0; k < edges[i].n; k++) sew_edge(&w, piece, &edges[i].v[k], longer);
	}
	add_backdrop(m);
	add_cloth(m, &w.cloth, w.sewing.size, w.sewing.thread);
	if (w.marked.n) {
		const uint8_t light = color_lightness(m->p->colors[0]) < 0.6;
		Rgba chalk = light ? (Rgba){255, 255, 255, 255} : (Rgba){0x4a, 0x55, 0x68, 255};
		add_straight(m, &w.marked, with_alpha(chalk, 0.55 * w.s->chalk_strength), fmax(w.sewing.thread * 0.32, 0.5), CAP_ROUND);
	}
	add_all_threads(&w);
}
