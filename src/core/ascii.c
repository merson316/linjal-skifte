#include "ascii_parts.h"

#include <string.h>

#include "own.h"

/* ASCII: a picture typed in characters. A scene says how bright each place of a grid is, and the place gets a character with
 * as much ink as that. All those alike of one colour are drawn together. As Linjal's patternAscii.ts has it. */

enum { MOST_PLACES = 26000, COLOR_STEPS = 9, MOST_SWELLS = 4, MOST_GLYPHS = 13 + 4 };

/* Those that aren't on a keyboard, so they're drawn here. */
enum { DOT = 1, SPOT, BALL, DISC, SHADE_LIGHT, SHADE_HALF, SHADE_DARK, SHADE_FULL, SLANT, ARROW_RIGHT, ARROW_DOWN, ARROW_LEFT, ARROW_UP, SPARK, STAR,
	HEART, DIAMOND, SPADE, CLUB, DRAWN_END };

/* Each set from least ink to most. */
static const char SETS_TYPED[ASCII_SETS][MOST_GLYPHS - 4 + 1] = {
	".:-=+*ox#%@",
	".;/<{$&#@",
	{DOT, SPOT, BALL, DISC},
	{SHADE_LIGHT, SHADE_HALF, SHADE_DARK, SHADE_FULL},
	"10",
	"1742356908",
	"ilrcvnakSGRNW",
	{DOT, '-', '/', SLANT, 'x', 'X', SHADE_HALF},
	"'()[]{}8",
	{DOT, '-', ARROW_RIGHT, ARROW_DOWN, ARROW_LEFT, ARROW_UP},
	{DOT, DIAMOND, CLUB, HEART, SPADE},
	{DOT, '+', '*', SPARK, STAR},
};
static const char LEANS[] = "|/-\\"; /* the four ways an edge can lie */

enum { SECOND_THINGS = 1 << ASCII_PLANET | 1 << ASCII_SEA | 1 << ASCII_LINKS | 1 << ASCII_CUBE | 1 << ASCII_TUNNEL | 1 << ASCII_GALAXY |
		1 << ASCII_MOUNTAINS | 1 << ASCII_EYE,
	LIT_THINGS = 1 << ASCII_PLANET | 1 << ASCII_DONUT | 1 << ASCII_LINKS | 1 << ASCII_CUBE | 1 << ASCII_GEM | 1 << ASCII_HEAD | 1 << ASCII_HEART |
		1 << ASCII_EYE | 1 << ASCII_MOUNTAINS,
	DEALT_THINGS = 1 << ASCII_PLANET | 1 << ASCII_DONUT | 1 << ASCII_LINKS | 1 << ASCII_CUBE | 1 << ASCII_GEM | 1 << ASCII_HEART | 1 << ASCII_EYE |
		1 << ASCII_GALAXY };

static double rounded(double x) { return js_round(x * 1000) / 1000 + 0.0; }

/* --- Characters --- */

/* One as it's being made, `size` tall round 0, 0. */
typedef struct {
	Maker *m;
	Polys polys;
	Path path;
	double size;
} Glyph;

static Vec sized(const Glyph *g, double x, double y) { return (Vec){x * g->size, y * g->size}; }
static void glyph_point(Glyph *g, double x, double y) { path_add(g->m, &g->path, sized(g, x, y)); }
static void glyph_end(Glyph *g) {
	if (g->path.n) polys_add(g->m->arena, &g->polys, g->path.p, g->path.n);
	g->path.n = 0;
}
static void glyph_box(Glyph *g, double left, double top, double right, double bottom) {
	glyph_point(g, left, top), glyph_point(g, right, top), glyph_point(g, right, bottom), glyph_point(g, left, bottom);
	glyph_end(g);
}
static void glyph_circle(Glyph *g, double x, double y, double radius) {
	const int sides = (int)between(ceil(sqrt(radius * g->size * g->m->zoom) * 12), 12, 256);
	for (int i = 0; i < sides; i++) glyph_point(g, x + cos(TAU * i / sides) * radius, y + sin(TAU * i / sides) * radius);
	glyph_end(g);
}

/* Corners in hundredths. */
static void glyph_corners(Glyph *g, const int8_t (*at)[2], int count, double c, double s) {
	for (int i = 0; i < count; i++) glyph_point(g, (at[i][0] * c - at[i][1] * s) / 100, (at[i][0] * s + at[i][1] * c) / 100);
	glyph_end(g);
}
/* Curves with two handles each, one after another, in halves of a hundredth. */
static void glyph_curves(Glyph *g, const int8_t (*at)[2], int count) {
	Vec p[4];
	for (int i = 0; i < count; i++) {
		for (int k = 0; k < 4; k++) p[k] = sized(g, at[i * 3 + k][0] / 200.0, at[i * 3 + k][1] / 200.0);
		path_curve(g->m, &g->path, p[0], p[1], p[2], p[3]);
	}
}

static void glyph_drawn(Glyph *g, int one) {
	static const uint8_t ROUND[] = {7, 14, 22, 30};
	/* In halves of a hundredth, as an arrow's shaft is that fine. */
	static const int8_t ARROW[][2] = {{54, 0}, {10, -40}, {10, -11}, {-54, -11}, {-54, 11}, {10, 11}, {10, 40}};
	static const int8_t LOZENGE[][2] = {{0, -33}, {24, 0}, {0, 33}, {-24, 0}}, SLASH[][2] = {{25, -50}, {35, -50}, {-25, 50}, {-35, 50}};
	static const int8_t STEM[][2] = {{-3, -10}, {3, -10}, {10, 32}, {-10, 32}};
	static const int8_t LOVE[][2] = {{0, 54}, {-68, 6}, {-64, -50}, {-30, -50}, {-12, -50}, {-2, -38}, {0, -26}, {2, -38}, {12, -50}, {30, -50},
		{64, -50}, {68, 6}, {0, 54}};
	/* Down the right of a spade, round its foot and up the left. */
	static const int8_t BLADE[][2] = {{0, -64}, {20, -32}, {58, -14}, {58, 16}, {58, 44}, {20, 44}, {9, 24}, {-9, 24}, {-20, 44}, {-58, 44}, {-58, 16},
		{-58, -14}, {-20, -32}, {0, -64}};
	static const int8_t FOOT[][2] = {{9, 24}, {20, 64}, {-20, 64}};
	switch (one) {
	case DOT: case SPOT: case BALL: case DISC: glyph_circle(g, 0, 0, ROUND[one - DOT] / 100.0); break;
	case SHADE_LIGHT: case SHADE_HALF: case SHADE_DARK:
		for (int i = 0; i < 60; i++) {
			const int column = i % 6, row = i / 6, both = column + row;
			if (one == SHADE_LIGHT ? row % 2 == 0 && both % 4 == 0 : both % 2 == 0 || (one == SHADE_DARK && row % 2 == 0))
				glyph_box(g, column * 0.1 - 0.3, row * 0.1 - 0.5, column * 0.1 - 0.2, row * 0.1 - 0.4);
		}
		break;
	case SHADE_FULL: glyph_box(g, -0.3, -0.5, 0.3, 0.5); break;
	case SLANT: glyph_corners(g, SLASH, 4, 1, 0); break;
	case ARROW_RIGHT: case ARROW_DOWN: case ARROW_LEFT: case ARROW_UP: {
		static const int8_t WAYS[][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
		glyph_corners(g, ARROW, 7, WAYS[one - ARROW_RIGHT][0] * 0.5, WAYS[one - ARROW_RIGHT][1] * 0.5);
		break;
	}
	case SPARK: case STAR: {
		const int points = one == SPARK ? 4 : 5;
		for (int i = 0; i < points * 2; i++) {
			const double turn = M_PI * i / points - M_PI / 2, out = one == SPARK ? (i % 2 ? 0.09 : 0.3) : i % 2 ? 0.135 : 0.31;
			glyph_point(g, cos(turn) * out, sin(turn) * out);
		}
		glyph_end(g);
		break;
	}
	case HEART:
		glyph_curves(g, LOVE, 4);
		glyph_end(g);
		break;
	case DIAMOND: glyph_corners(g, LOZENGE, 4, 1, 0); break;
	case SPADE:
		glyph_curves(g, BLADE, 2);
		for (int i = 0; i < 3; i++) glyph_point(g, FOOT[i][0] / 200.0, FOOT[i][1] / 200.0);
		glyph_curves(g, &BLADE[7], 2);
		glyph_end(g);
		break;
	default:
		glyph_circle(g, 0, -0.18, 0.135), glyph_circle(g, -0.15, 0.05, 0.135), glyph_circle(g, 0.15, 0.05, 0.135);
		glyph_corners(g, STEM, 4, 1, 0);
	}
}

static int number_from(const uint8_t **at) {
	int number = 0, shift = 0;
	do number |= (**at & 0x7f) << shift, shift += 7;
	while (*(*at)++ & 0x80);
	return number;
}
static int unfolded(int number) { return number & 1 ? -(number / 2 + 1) : number / 2; }

typedef struct {
	int way, x, y;
} Step;
enum { MOST_STEPS = 128 };

/* The steps of an outline up to its end, each from the one before: what the end says besides. */
static int steps_read(const uint8_t **at, Step *steps, int *count) {
	int x = 0, y = 0, number;
	for (*count = 0; (number = number_from(at)) & 3;) {
		x += unfolded(number >> 2), y += unfolded(number_from(at));
		steps[(*count)++] = (Step){number & 3, x, y};
	}
	return number;
}

static void glyph_steps(Glyph *g, const Step *steps, int count) {
	Vec was = {0, 0};
	for (int i = 0; i < count; i++) {
		Vec to = sized(g, steps[i].x / 1000.0, steps[i].y / 1000.0);
		if (steps[i].way == 1) glyph_end(g);
		if (steps[i].way == 3) {
			/* Towards this one, to the next. */
			const Vec end = sized(g, steps[i + 1].x / 1000.0, steps[i + 1].y / 1000.0);
			const Vec one = {was.x + (to.x - was.x) * 2 / 3, was.y + (to.y - was.y) * 2 / 3}, other = {end.x + (to.x - end.x) * 2 / 3, end.y + (to.y - end.y) * 2 / 3};
			if (g->path.n) g->path.n--;
			path_curve(g->m, &g->path, was, one, other, end);
			to = end, i++;
		}
		path_add(g->m, &g->path, to);
		was = to;
	}
	glyph_end(g);
}

static void glyph_typed(Glyph *g, char letter, bool is_bold) {
	const uint8_t *at = ASCII_STEPS;
	Step steps[MOST_STEPS];
	int count = 0;
	for (const char *one = ASCII_TYPED; *one; one++) {
		const bool is_it = *one == letter;
		const int is_whole = steps_read(&at, steps, &count);
		if (is_it && is_bold) break;
		if (is_whole) steps_read(&at, steps, &count);
		else
			for (int i = 0, x = 0, y = 0; i < count; i++) {
				x += unfolded(number_from(&at)), y += unfolded(number_from(&at));
				steps[i].x += x, steps[i].y += y;
			}
		if (is_it) break;
	}
	glyph_steps(g, steps, count);
}


Polys character_outline(Maker *m, char letter, bool is_bold, double size) {
	Glyph g = {.m = m, .size = size};
	if (letter < DRAWN_END) glyph_drawn(&g, letter);
	else glyph_typed(&g, letter, is_bold);
	return g.polys;
}

enum { LETTERED = 64, MAPPED = LETTERED - 3 }; /* only the plain face has the last three */
static int letter_place(char letter, int face) {
	const char *found = face ? strchr(MAP_LETTERS, letter) : NULL;
	const int at = found && letter ? (int)(found - MAP_LETTERS) : -1;
	return face == FACE_PLAIN || at < MAPPED ? at : -1;
}

double letter_width(char letter, int face) {
	const int place = letter_place(letter, face);
	return letter == ' ' && face ? 0.26 : place < 0 ? 0.6 : MAP_WIDTHS[face - 1][place] / 10.0 / 100;
}

Polys letter_outline(Maker *m, char letter, int face, bool is_bold, double size) {
	int place = letter_place(letter, face), count = 0;
	if (place < 0) return character_outline(m, letter, is_bold, size);
	Glyph g = {.m = m, .size = size};
	const uint8_t *at = MAP_STEPS;
	Step steps[MOST_STEPS];
	for (place += face == FACE_PLAIN ? 0 : LETTERED + (face - FACE_SERIF) * MAPPED; place >= 0; place--) steps_read(&at, steps, &count);
	for (int i = 0; i < count; i++) steps[i].x *= 3, steps[i].y *= 3; /* as tools/make_map_letters.mjs has them */
	glyph_steps(&g, steps, count);
	return g.polys;
}

/* --- The page --- */

typedef struct {
	const View *view;
	double strength, x, y, half, cos, sin;
	bool is_shaded, is_solid;
	TypedGrid grid;
} Laid;

typedef struct {
	const Maker *m;
	const Ascii *a;
	int columns, rows, laid_count;
	double wide, tall, shorter; /* a place, and the picture's shorter side */
	const double *pushes;
	Laid laid[MOST_ASCII_SCENES];
} Page;

/* How bright it is at a place of the page, and whether that's a scene's second thing. */
static Seen look_at(const Page *page, int column, int row) {
	const Ascii *a = page->a;
	const Pattern *p = page->m->p;
	const double wave = sin((double)row / page->rows * TAU * 1.5 + p->finish.flow_shift * TAU) * a->wave * 0.18;
	const double push = page->pushes[row] * a->glitch * 0.7 + wave, high = fmax(a->chunk * 0.55, 1);
	double px = (floor(column / a->chunk) + 0.5) * a->chunk * page->wide + push * page->shorter, py = (floor(row / high) + 0.5) * high * page->tall;
	if (a->twist != 0 || a->mirror_count > 1) {
		const Vec at = center_at(page->m);
		const double far = hypot(px - at.x, py - at.y);
		double way = atan2(py - at.y, px - at.x) + a->twist * M_PI * exp(-far / (page->shorter * 0.35));
		if (a->mirror_count > 1) {
			const double part = TAU / a->mirror_count;
			way = fabs(left_of(way + M_PI / 2 + part / 2, part) - part / 2) - M_PI / 2;
		}
		px = at.x + cos(way) * far, py = at.y + sin(way) * far;
	}
	Seen best = {0, false};
	for (int i = 0; i < page->laid_count; i++) {
		const Laid *one = &page->laid[i];
		const double dx = (px - one->x) / one->half, dy = (py - one->y) / one->half;
		const Seen seen = view_at(one->view, dx * one->cos + dy * one->sin, dy * one->cos - dx * one->sin, &one->grid);
		const double tone = one->is_shaded && seen.tone > 0 ? 1.04 - seen.tone * 0.98 : seen.tone;
		/* A thing hides what's behind it; light, rain and the like are seen through. */
		if ((one->is_solid && seen.tone > 0) || tone * one->strength > best.tone) best = (Seen){tone * one->strength, seen.is_second};
	}
	return best;
}

/* The scenes there are: those someone placed, or the one of the pattern's style, as the seed has it. */
static int parts_of(const Pattern *p, AsciiPart *parts) {
	const Ascii *a = &p->ascii;
	if (!a->deals_scenes) {
		memcpy(parts, a->scenes, sizeof a->scenes);
		return a->scene_count;
	}
	Rng rng = rng_make((double)p->seed * 389 + 21);
	const double size = rng_next(&rng), across = rng_next(&rng);
	parts[0] = USUAL_ASCII_PART;
	parts[0].scene = p->variant;
	if (DEALT_THINGS >> p->variant & 1) parts[0].size = rounded(0.92 + size * 0.22), parts[0].x = rounded(0.5 + (across - 0.5) * 0.04);
	return 1;
}

static double apart(const Pattern *p, Rgba color) { return fabs(color_lightness(color) - color_lightness(p->colors[0])); }

/* What a place throws for itself, so a setting turned changes no other's throw. */
static double thrown_next(uint32_t *h) {
	*h = (*h ^ *h >> 15) * 2246822519u;
	*h ^= *h >> 13;
	return *h / 4294967296.0;
}

void add_ascii(Maker *m) {
	const Pattern *p = m->p;
	const Ascii *a = &p->ascii;
	add_backdrop(m);
	/* Whole characters across and down, sharing the box out between them. Blocks have to touch. */
	const bool is_blocks = a->characters == TYPED_BLOCKS;
	const double wide = 0.6 * a->letter_spacing, tall = a->line_spacing * (is_blocks ? 1 : 0.95);
	const double wanted = fmax(fmax(p->size, sqrt(m->w * m->h / (MOST_PLACES * wide * tall))), 2);
	const int columns = (int)fmax(js_round(m->w / (wanted * wide)), 1), rows = (int)fmax(js_round(m->h / (wanted * tall)), 1);
	const double cell_wide = m->w / columns, cell_tall = m->h / rows, shorter = fmin(m->w, m->h);
	/* They fill the larger way and lap a hair; letters keep to the smaller. */
	const double size = (is_blocks ? fmax(cell_wide / wide, cell_tall / tall) * 1.02 : fmin(cell_wide / wide, cell_tall / tall)) * a->character_scale;

	/* On paper, what stands in light is typed by its shadows; what gives light itself never is. */
	const Rgba *marks = mark_colors(p), ground = p->colors[0];
	const int marked = mark_count(p);
	Rgba boldest = marks[0];
	for (int i = 1; i < marked; i++)
		if (apart(p, marks[i]) > apart(p, boldest)) boldest = marks[i];
	const bool is_paper = color_lightness(ground) > color_lightness(boldest);
	const double beats = a->beat_count, flow = beats > 0 ? floor(p->finish.flow_shift * beats + 1e-6) / beats : p->finish.flow_shift;
	Pattern still = *p;
	still.finish.flow_shift = flow;
	Maker at_beat = *m;
	at_beat.p = &still;

	Page page = {.m = &at_beat, .a = a, .columns = columns, .rows = rows, .wide = cell_wide, .tall = cell_tall, .shorter = shorter};
	AsciiPart parts[MOST_ASCII_SCENES];
	page.laid_count = parts_of(p, parts);
	int kinds = 0;
	for (int i = 0; i < page.laid_count; i++) {
		const AsciiPart *one = &parts[i];
		const double turn = (p->angle + one->angle) * M_PI / 180, c = cos(turn), s = sin(turn), half = shorter / 2 * one->size;
		const double seed = a->deals_scenes ? p->seed : own_place(one->id) * 9973.0 + p->seed;
		const bool is_lit = LIT_THINGS >> one->scene & 1;
		kinds |= 1 << one->scene;
		page.laid[i] = (Laid){.view = view_make(m->arena, one->scene, seed, flow * one->pace), .strength = one->strength,
			.x = (one->x + p->center_x - 0.5) * m->w, .y = (one->y + p->center_y - 0.5) * m->h, .half = half, .cos = c, .sin = s,
			.is_shaded = a->typed == TYPED_SHADOW || (a->typed == TYPED_AUTO && is_paper && is_lit), .is_solid = is_lit,
			.grid = {cell_wide / half, cell_tall / half, (fabs(c) * m->h + fabs(s) * m->w) / 2 / half}};
	}
	double *pushes = arena_alloc(m->arena, (size_t)rows * sizeof(double));
	Rng rng = rng_make((double)p->seed * 1201 + 3);
	for (int n = 0; n < rows;) {
		const double share = rng_next(&rng), off = rng_next(&rng) < 0.5 ? rng_next(&rng) - 0.5 : 0;
		for (int more = 1 + (int)floor(share * share * 7); more && n < rows; more--) pushes[n++] = off;
	}
	page.pushes = pushes;

	const int places = columns * rows;
	float *tones = arena_alloc(m->arena, (size_t)places * sizeof(float));
	bool *seconds = arena_alloc(m->arena, (size_t)places * sizeof(bool));
	for (int i = 0; i < places; i++) {
		const Seen seen = look_at(&page, i % columns, i / columns);
		tones[i] = (float)(seen.tone <= 0 ? 0 : between((seen.tone - 0.5) * a->contrast + 0.5 + a->brightness, 0, 1));
		seconds[i] = seen.is_second;
	}

	const bool has_second = a->has_accent && marked > 2 && (kinds & SECOND_THINGS);
	/* A last colour that stands out less than the one before it is for second things alone. */
	const int ramp = marked - (a->has_accent && marked > 2 && apart(p, marks[marked - 1]) < apart(p, marks[marked - 2]));
	/* Each step's colour, sunk into the ground by as much as it's dim. */
	Rgba colors[COLOR_STEPS * 2];
	for (int i = 0; i < COLOR_STEPS * 2; i++) {
		const double share = (double)(i % COLOR_STEPS) / (COLOR_STEPS - 1), along = share * (ramp - 1), at = fmin(floor(along), fmax(ramp - 2, 0));
		const bool is_second = i >= COLOR_STEPS;
		const Rgba color = is_second ? marks[marked - 1] : ramp == 1 ? marks[0] : color_mix(marks[(int)at], marks[(int)at + 1], along - at);
		/* Where the colours go by something else, brightness is told by the characters alone. */
		const double sunk = a->color_by == COLORED_BRIGHTNESS || is_second ? a->fade * pow(1 - share, 1.4) : 0;
		colors[i] = color_mix(color, ground, sunk * 0.85);
	}

	const char *set = SETS_TYPED[a->characters];
	const int count = (int)strlen(set), glyphs = count + (a->edge_strength > 0 ? 4 : 0), swells = a->swell > 0 ? MOST_SWELLS : 1, each = glyphs * swells;
	int counts[COLOR_STEPS * 2 * MOST_GLYPHS * MOST_SWELLS] = {0}, lit[COLOR_STEPS * 2] = {0};
	/* Every place's look and where it is, and how many there are of each look. */
	Vec *at = arena_alloc(m->arena, (size_t)places * sizeof(Vec));
	uint16_t *looks = arena_alloc(m->arena, (size_t)places * sizeof(uint16_t));
	const double beat = beats > 0 ? js_round(flow * beats) : 0, mid_x = m->w / 2, mid_y = m->h / 2;
	for (int i = 0; i < places; i++) {
		const int column = i % columns, row = i / columns;
		uint32_t h = (uint32_t)((int64_t)column * 7919 + (int64_t)row * 104729 + (int64_t)p->seed * 31 + 1) * 2654435761u;
		double r[6]; /* lost, dusty, dust, picked, coloured, how often it changes */
		for (int k = 0; k < 6; k++) r[k] = thrown_next(&h);
		/* Characters change at a pace of their own: every few beats, each at another one. */
		const double every = 2 + floor(r[5] * 5), over = beats > 0 ? floor(left_of(beat + floor(r[3] * every), beats) / every) : 0;
		const double restless = beat == 0 ? r[3] : left_of(r[3] + over * 0.618034, 1);
		double tone = tones[i];
		const bool is_dust = tone < 0.035 && r[1] < a->dust;
		looks[i] = UINT16_MAX;
		if (is_dust) tone = 0.05 + r[2] * r[2] * r[2] * 0.4;
		if (tone < 0.035 || r[0] < a->loss) continue;
		int glyph = a->picked_by == PICKED_CHANCE ? (int)floor(restless * count) :
			(int)between(floor(tone * count + (restless - 0.5) * a->unrest * 2.4), 0, count - 1);
		if (a->edge_strength > 0 && !is_dust && column > 0 && row > 0 && column < columns - 1 && row < rows - 1) {
			const double gx = (double)tones[i + 1] - tones[i - 1], gy = ((double)tones[i + columns] - tones[i - columns]) * (cell_wide / cell_tall);
			if (hypot(gx, gy) > part_way(0.75, 0.14, a->edge_strength)) {
				/* Along the edge, which is across the way it gets brighter. */
				glyph = count + (int)js_round(atan2(gy, gx) / M_PI * 4 + 8) % 4;
				tone = fmax(tone, 0.6);
			}
		}
		const bool is_second = has_second && seconds[i] && !is_dust;
		double share = tone;
		if (!is_second && a->color_by == COLORED_DOWN) share = row / fmax(rows - 1, 1);
		if (!is_second && a->color_by == COLORED_ACROSS) share = column / fmax(columns - 1, 1);
		if (!is_second && a->color_by == COLORED_ROUND)
			share = 1 - fabs(atan2(row + 0.5 - rows * p->center_y, (column + 0.5 - columns * p->center_x) * 0.55) / M_PI);
		if (!is_second && a->color_by == COLORED_CHANCE) share = r[4];
		const int colored = (is_second ? COLOR_STEPS : 0) + (int)between(js_round(share * (COLOR_STEPS - 1)), 0, COLOR_STEPS - 1);
		double x = (column + 0.5) * cell_wide, y = (row + 0.5) * cell_tall;
		if (a->bulge != 0) {
			const double u = (x - mid_x) / mid_x, v = (y - mid_y) / mid_y, by = 1 - a->bulge * 0.16 * (u * u + v * v - (a->bulge > 0 ? 0 : 2));
			x = mid_x + (x - mid_x) * by, y = mid_y + (y - mid_y) * by;
		}
		const int look = (colored * glyphs + glyph) * swells + (int)fmin(floor(tone * swells), swells - 1);
		at[i] = (Vec){rounded(x), rounded(y)};
		/* Its top bit is for dust, which has no light behind it. */
		looks[i] = (uint16_t)(look | is_dust << 15);
		counts[look]++;
		lit[colored] += !is_dust;
	}

	/* Light behind each: they lap a hair, so no line shows between them. */
	for (int i = 0; i < COLOR_STEPS * 2 && a->backlight > 0; i++) {
		if (!lit[i]) continue;
		Vec *spots = arena_alloc(m->arena, (size_t)lit[i] * sizeof(Vec));
		int n = 0;
		for (int k = 0; k < places; k++)
			if (looks[k] >> 15 == 0 && looks[k] / each == i) spots[n++] = at[k];
		Item *item = add_item(m, I_DOTS, color_mix(ground, colors[i], a->backlight * 0.8));
		item->mark = M_SQUARE;
		item->size = rounded(cell_wide + 0.3), item->stretch = rounded((cell_tall + 0.3) / (cell_wide + 0.3));
		item->spots = spots, item->spot_count = n;
		Glyph square = {.m = m, .size = item->size};
		glyph_box(&square, -0.5, -0.5 * item->stretch, 0.5, 0.5 * item->stretch);
		item->shape = square.polys;
	}
	Polys known[MOST_GLYPHS][MOST_SWELLS] = {{{0}}};
	for (int i = 0; i < COLOR_STEPS * 2; i++) {
		int any = 0;
		for (int k = 0; k < each; k++) any += counts[i * each + k];
		if (!any) continue;
		/* Only the brighter half has light to give, all of a colour together. */
		if (a->glow_strength > 0 && a->glow_reach > 0 && i % COLOR_STEPS >= COLOR_STEPS * 0.6) {
			Layer *layer = add_layer(m);
			layer->glow_radius = a->glow_reach, layer->glow_strength = a->glow_strength;
		} else end_layer(m);
		for (int k = 0; k < each; k++) {
			const int look = i * each + k, swell = k % swells;
			if (!counts[look]) continue;
			const double grown = swells > 1 ? part_way(1 - a->swell * 0.35, 1 + a->swell * 0.6, swell / (swells - 1.0)) : 1;
			Item *item = add_item(m, I_DOTS, colors[i]);
			item->mark = M_CHARACTER;
			item->size = fmax(rounded(size * grown), 0.5);
			Vec *spots = arena_alloc(m->arena, (size_t)counts[look] * sizeof(Vec));
			for (int n = 0; item->spot_count < counts[look]; n++)
				if (looks[n] != UINT16_MAX && (looks[n] & 0x7fff) == look) spots[item->spot_count++] = at[n];
			item->spots = spots;
			Polys *glyph = &known[k / swells][swell];
			if (!glyph->n) *glyph = character_outline(m, k / swells < count ? set[k / swells] : LEANS[k / swells - count], a->is_bold, item->size);
			item->shape = *glyph;
		}
	}
}
