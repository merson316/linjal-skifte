#include <string.h>

#include "own.h"
#include "sashiko_parts.h"

/* The cloth Sashiko is sewn on, Linjal's patternCloth.ts: one piece, or many pieced together and mended with
 * more, each with what's dealt for it, and what the cloth itself is drawn as: its weave, its wear, and the
 * shade along its seams. */

double noise_of(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
	uint32_t hash = (a ^ 0x9e3779b9u) * 0x85ebca6bu ^ (b + 0x7f4a7c15u) * 0xc2b2ae35u;
	hash = (hash ^ hash >> 15) * 0x7feb352du ^ (c + 0x3c6ef372u) * 0x165667b1u;
	hash = (hash ^ hash >> 13) * 0x846ca68bu ^ (d + 0x1b873593u) * 0x27d4eb2fu;
	hash ^= hash >> 16;
	hash *= 0x45d9f3bu;
	hash ^= hash >> 15;
	return hash / 4294967296.0;
}

/* --- Lines and what keeps them in --- */

static void outline_box(Poly outline, Vec *low, Vec *high) {
	*low = *high = outline.p[0];
	for (int i = 1; i < outline.n; i++) {
		*low = (Vec){fmin(low->x, outline.p[i].x), fmin(low->y, outline.p[i].y)};
		*high = (Vec){fmax(high->x, outline.p[i].x), fmax(high->y, outline.p[i].y)};
	}
}

Vec outline_middle(Poly outline) {
	Vec low, high;
	outline_box(outline, &low, &high);
	return (Vec){(low.x + high.x) / 2, (low.y + high.y) / 2};
}

/* A length to the last bit as JavaScript has it (Math.hypot in V8). Beside a long slanting side the place that says
 * which way is in can lie right on it, and then that bit decides. */
static double js_hypot(double x, double y) {
	const double parts[2] = {fabs(x), fabs(y)}, most = fmax(parts[0], parts[1]);
	double sum = 0, lost = 0;
	if (most == 0) return 0;
	for (int i = 0; i < 2; i++) {
		double part = parts[i] / most, more = part * part - lost, next = sum + more;
		lost = next - sum - more;
		sum = next;
	}
	return sqrt(sum) * most;
}

bool edge_of(Vec from, Vec to, Vec middle, Edge *edge) {
	double length = js_hypot(from.x - to.x, from.y - to.y);
	if (length < 1e-6) return false;
	Vec normal = {-(to.y - from.y) / length, (to.x - from.x) / length};
	bool in = (middle.x - from.x) * normal.x + (middle.y - from.y) * normal.y > 0;
	*edge = (Edge){from, in ? normal : (Vec){-normal.x, -normal.y}, 0};
	return true;
}

int edges_of(Poly outline, Edge *edges) {
	Vec middle = outline_middle(outline);
	int count = 0;
	for (int i = 0; i < outline.n; i++) count += edge_of(outline.p[i], outline.p[(i + 1) % outline.n], middle, &edges[count]);
	return count;
}

static double past(const Edge *edge, Vec at) {
	return (at.x - edge->on.x) * edge->inward.x + (at.y - edge->on.y) * edge->inward.y - edge->room;
}

bool inside_of(Vec from, Vec to, const Edge *edges, int count, Stretch *kept) {
	double low = 0, high = 1;
	for (int i = 0; i < count; i++) {
		double a = past(&edges[i], from), b = past(&edges[i], to);
		if (a < 0 && b < 0) return false;
		if (a < 0) low = fmax(low, a / (a - b));
		else if (b < 0) high = fmin(high, a / (a - b));
	}
	*kept = (Stretch){low, high};
	return low < high;
}

static bool in_box(const Maker *m, Vec at) { return at.x >= 0 && at.x <= m->w && at.y >= 0 && at.y <= m->h; }

bool inside_box(const Maker *m, Vec *from, Vec *to) {
	if (in_box(m, *from) && in_box(m, *to)) return true;
	const Edge box[4] = {{{0, 0}, {1, 0}, 0}, {{0, 0}, {0, 1}, 0}, {{m->w, m->h}, {-1, 0}, 0}, {{m->w, m->h}, {0, -1}, 0}};
	Stretch kept;
	if (!inside_of(*from, *to, box, 4, &kept)) return false;
	Vec a = *from, b = *to;
	*from = between(a, b, kept.low);
	*to = between(a, b, kept.high);
	return true;
}

double to_thousandth(double x) { return js_round(x * 1000) / 1000 + 0.0; }

Line *gather_line(Maker *m, Lines *lines, Vec from, Vec to) {
	if (lines->n == lines->room) {
		lines->room = lines->room ? lines->room * 2 : 32;
		Line *grown = arena_alloc(m->arena, (size_t)lines->room * sizeof *grown);
		if (lines->n) memcpy(grown, lines->v, (size_t)lines->n * sizeof *grown);
		lines->v = grown;
	}
	Line *line = &lines->v[lines->n++];
	*line = (Line){.from = {to_thousandth(from.x), to_thousandth(from.y)}, .to = {to_thousandth(to.x), to_thousandth(to.y)}};
	return line;
}

Item *add_straight(Maker *m, const Lines *lines, Rgba color, double width, enum Cap cap) {
	Chain *chains = arena_alloc(m->arena, (size_t)lines->n * sizeof *chains);
	Vec *spots = arena_alloc(m->arena, (size_t)lines->n * 2 * sizeof *spots);
	for (int i = 0; i < lines->n; i++) {
		spots[i * 2] = lines->v[i].from;
		spots[i * 2 + 1] = lines->v[i].to;
		chains[i] = (Chain){&spots[i * 2], 2, false};
	}
	Item *item = add_item(m, I_LINE, color);
	item->chains = chains;
	item->chain_count = lines->n;
	item->width = width;
	item->cap = cap;
	return item;
}

/* --- The pieces --- */

/* What's thrown for a piece, each by a number of its own. */
enum { CUT = 1, SIDE, LEAN, MOTIF, TURNED, ACCENT, ACCENT_COLOR, SHADE, STRIPED };
enum { MENDS_FROM = 500 }; /* so another patch changes nothing about them */

/* Without corners all but on the one before, half a unit off. */
static Poly tidied(Poly outline) {
	const double closest = 0.5;
	int n = 0;
	Vec *p = outline.p;
	for (int i = 0; i < outline.n; i++)
		if (!n || apart(p[i], p[n - 1]) > closest) p[n++] = p[i];
	if (n > 1 && apart(p[0], p[n - 1]) <= closest) n--;
	return (Poly){p, n};
}

/* Whether two outlines lie along each other somewhere: the two pieces are sewn together there. */
static bool are_neighbours(Poly one, Poly other) {
	for (int i = 0; i < one.n; i++) {
		Vec a = one.p[i], b = one.p[(i + 1) % one.n];
		double length = apart(a, b);
		if (length < 1) continue;
		Vec along = {(b.x - a.x) / length, (b.y - a.y) / length};
		for (int k = 0; k < other.n; k++) {
			double on[2], off[2];
			for (int end = 0; end < 2; end++) {
				Vec at = other.p[(k + end) % other.n];
				on[end] = (at.x - a.x) * along.x + (at.y - a.y) * along.y;
				off[end] = fabs((at.y - a.y) * along.x - (at.x - a.x) * along.y);
			}
			double lapped = fmin(fmax(on[0], on[1]), length) - fmax(fmin(on[0], on[1]), 0);
			if (off[0] < 0.5 && off[1] < 0.5 && lapped > 1) return true;
		}
	}
	return false;
}

/* Which way a cut across the picture faces, or one down it, leaning by less than a quarter: to the last bit as V8
 * has the cosine and sine of it, since other libraries round some otherwise (js_hypot says why that counts). These
 * are the sums of fdlibm's __kernel_sin and __kernel_cos, and the start of its __ieee754_rem_pio2. */
static Vec cut_normal(double lean, bool upright) {
	double x = lean, rest = 0;
	if (!upright) {
		const double angle = M_PI / 2 + lean;
		const bool close = angle >= 0x1.921fbp0 && angle < 0x1.921fcp0;
		const double most = angle - 1.57079632673412561417e+00 - (close ? 6.07710050630396597660e-11 : 0);
		const double left = close ? 2.02226624879595063154e-21 : 6.07710050650619224932e-11;
		x = most - left;
		rest = most - x - left;
	}
	const double z = x * x, v = z * x, sixth = -1.66666666666666324348e-01;
	const double s = 8.33333333332248946124e-03 + z * (-1.98412698298579493134e-04 + z * (2.75573137070700676789e-06 +
		z * (-2.50507602534068634195e-08 + z * 1.58969099521155010221e-10)));
	const double c = z * (4.16666666666666019037e-02 + z * (-1.38888888888741095749e-03 + z * (2.48015872894767294178e-05 +
		z * (-2.75573143513906633035e-07 + z * (2.08757232129817482790e-09 + z * -1.13596475577881948265e-11)))));
	const double sine = upright ? x + v * (sixth + z * s) : x - ((z * (0.5 * rest - v * s) - rest) - v * sixth);
	const double cosine = 1 - (0.5 * z - (z * c - x * rest));
	/* A quarter turn on, one takes the other's place. */
	return upright ? (Vec){cosine, sine} : (Vec){-sine, cosine};
}

/* A patch as it's cut: the size it would have if every cut were through the middle, and those it lay along
 * then. */
typedef struct {
	Poly outline;
	double wide, tall;
	bool near[MOST_PATCHES];
} Cut;

/* The box cut in two, then its largest piece, and on until there are as many as asked. Which is cut goes by how
 * large each would be if every cut were through the middle, so that where the cuts lie can change without
 * another piece being chosen. */
static int cut_patches(Maker *m, Cut *cuts, Seam *seams, int *seam_count) {
	const Sashiko *s = &m->p->sashiko;
	const uint32_t seed = m->p->seed;
	Vec *corners = arena_alloc(m->arena, 4 * sizeof *corners);
	corners[1].x = corners[2].x = m->w;
	corners[2].y = corners[3].y = m->h;
	cuts[0] = (Cut){.outline = {corners, 4}, .wide = m->w, .tall = m->h};
	int count = 1;
	for (int index = 1; index < (int)s->patch_count; index++) {
		int chosen = 0;
		double most = -1;
		for (int i = 0; i < count; i++) {
			/* Among those all but as large as each other, any. */
			double weight = cuts[i].wide * cuts[i].tall * (1 + noise_of(seed, (uint32_t)i, CUT, (uint32_t)index) * 0.1);
			if (weight > most) most = weight, chosen = i;
		}
		Cut *cut = &cuts[chosen];
		double wide = cut->wide, tall = cut->tall;
		/* Across its longer side, or either way where they're much alike. */
		bool square = fmax(wide, tall) < fmin(wide, tall) * 1.3;
		bool upright = square && s->patch_variation > 0 ? noise_of(seed, (uint32_t)index, SIDE, 11) < 0.5 : wide >= tall;
		double share = 0.5 + (noise_of(seed, (uint32_t)index, CUT, 11) - 0.5) * 0.62 * s->patch_variation;
		double lean = (noise_of(seed, (uint32_t)index, LEAN, 11) - 0.5) * 0.36 * s->crookedness;
		Vec low, high;
		outline_box(cut->outline, &low, &high);
		Vec on = {(low.x + high.x) / 2, (low.y + high.y) / 2};
		double *moved = upright ? &on.x : &on.y;
		*moved = upright ? lerp(low.x, high.x, share) : lerp(low.y, high.y, share);
		/* A straight cut lies on a whole unit, where it's crisp. */
		if (s->crookedness == 0) *moved = js_round(*moved);
		Vec normal = cut_normal(lean, upright);
		Poly first = tidied(poly_clip(m->arena, cut->outline, on, normal));
		Poly second = tidied(poly_clip(m->arena, cut->outline, on, (Vec){-normal.x, -normal.y}));
		if (first.n < 3 || second.n < 3 || fmin(poly_area(first), poly_area(second)) < 1) continue;
		cut->outline = first;
		if (upright) cut->wide = wide / 2;
		else cut->tall = tall / 2;
		cuts[count] = (Cut){.outline = second, .wide = cut->wide, .tall = cut->tall};
		for (int i = 0; i < count; i++) cuts[count].near[i] = are_neighbours(cuts[i].outline, second);
		Vec ends[2];
		int found = 0;
		for (int i = 0; i < first.n && found < 2; i++) {
			Vec at = first.p[i];
			if (fabs((at.x - on.x) * normal.x + (at.y - on.y) * normal.y) < 0.01) ends[found++] = at;
		}
		if (found == 2) seams[(*seam_count)++] = (Seam){ends[0], ends[1], count};
		count++;
	}
	return count;
}

/* A lot of mends' outlines, each going by those of its lot before it alone; one there's no room for has none. */
static void place_mends(Maker *m, const Mends *lot, Poly *outlines) {
	Vec places[60];
	double reaches[60];
	int placed = 0;
	const double side = fmin(m->w, m->h) * lot->size;
	const int own = own_place(lot->id) * THROWS_APART;
	for (int index = 0; index < (int)lot->count; index++) {
		Rng rng = rng_make(floor(noise_of(m->p->seed, (uint32_t)(own + index), 23, 5) * 2147483648.0));
		double longer = side * (0.8 + rng_next(&rng) * 0.55);
		double shorter = longer * (0.62 + rng_next(&rng) * 0.38);
		bool lies = rng_next(&rng) < 0.5;
		double w = lies ? longer : shorter, h = lies ? shorter : longer;
		double turn = (rng_next(&rng) - 0.5) * 0.7 * m->p->sashiko.crookedness;
		double reach = hypot(w, h) / 2, farthest = -1;
		/* Of many places the one farthest from the others, however large they are. */
		Vec at = {0, 0};
		for (int k = 0; k < 16; k++) {
			Vec one;
			one.x = m->w * (0.08 + rng_next(&rng) * 0.84);
			one.y = m->h * (0.08 + rng_next(&rng) * 0.84);
			double far = INFINITY;
			for (int i = 0; i < placed; i++) far = fmin(far, apart(places[i], one));
			if (far > farthest) farthest = far, at = one;
		}
		/* Where it would lie on another it's smaller, and at last not sewn on at all. */
		double room = INFINITY;
		for (int i = 0; i < placed; i++) room = fmin(room, apart(places[i], at) - reaches[i]);
		double fits = clamp(room / reach, 0, 1);
		if (fits < 0.45) continue;
		places[placed] = at;
		reaches[placed++] = reach * fits;
		Vec *corners = arena_alloc(m->arena, 4 * sizeof *corners);
		for (int i = 0; i < 4; i++) {
			double dx = (i == 1 || i == 2 ? w : -w) / 2 * fits, dy = (i > 1 ? h : -h) / 2 * fits;
			corners[i] = (Vec){at.x + dx * cos(turn) - dy * sin(turn), at.y + dx * sin(turn) + dy * cos(turn)};
		}
		outlines[index] = (Poly){corners, 4};
	}
}

/* The colours that read as thread on a cloth of one of them: those that read well first, or the best there is
 * where none does. The first colour, the cloth's, is a thread too on cloth of another, after the rest. */
static int threads_on(const Pattern *p, int cloth, int threads[MOST_COLORS]) {
	const double reads_from = 0.26, reads_well_from = 0.36;
	const int colors = p->color_count;
	if (colors == 1) return threads[0] = 0, 1;
	double off[MOST_COLORS], own = color_lightness(p->colors[cloth]);
	int best = 0, count = 0;
	for (int i = 0; i < colors; i++) {
		off[i] = i == cloth ? -1 : fabs(color_lightness(p->colors[i]) - own);
		if (off[i] > off[best]) best = i;
	}
	for (int well = 1; well >= 0; well--)
		for (int k = 1; k <= colors; k++) {
			int i = k % colors;
			if (i != cloth && off[i] >= reads_from && (off[i] >= reads_well_from) == well) threads[count++] = i;
		}
	if (!count) threads[count++] = best;
	return count;
}

/* The motifs dealt to the pieces where none are listed: the style's own, then others in an order of the seed's. */
static int deal_motifs(const Pattern *p, int dealt[SASHIKO_STYLES]) {
	double at[SASHIKO_STYLES];
	int count = 1;
	dealt[0] = p->variant;
	for (int id = 0; id < SASHIKO_STYLES; id++) {
		if (id == p->variant) continue;
		double mine = noise_of(p->seed, (uint32_t)count - 1, 1, 19);
		int k = count++;
		for (; k > 1 && at[k - 1] > mine; k--) at[k] = at[k - 1], dealt[k] = dealt[k - 1];
		at[k] = mine;
		dealt[k] = id;
	}
	return (int)p->sashiko.motif_count;
}

/* What a piece is sewn with. */
static void take_motif(const Pattern *p, const Cloth *cloth, Piece *piece, const bool *near) {
	const Sashiko *s = &p->sashiko;
	const uint32_t seed = p->seed, index = (uint32_t)piece->index;
	const bool first = piece->index == 0;
	const double turned = !first && noise_of(seed, index, TURNED, 3) < s->turned_share ? 90 : 0;
	/* Each listed one draws for the piece and the highest has it, so taking one away changes only the pieces that
	 * were sewn with it, and more of one takes from every other alike. */
	const SewnMotif *drawn = NULL;
	double highest = -1;
	for (int i = 0; i < s->motif_list_count; i++) {
		const SewnMotif *one = &s->motifs[i];
		if (one->share <= 0) continue;
		double draw = pow(noise_of(seed, index, (uint32_t)(MOTIF + own_place(one->id) * THROWS_APART), 3), 1 / one->share);
		if (draw > highest) highest = draw, drawn = one;
	}
	if (drawn) {
		piece->motif = drawn->motif;
		piece->motif_scale = drawn->scale;
		piece->motif_turn = turned + drawn->turn;
		piece->motif_place = own_place(drawn->id);
		return;
	}
	/* The first piece has the style's own, any other another than those it was cut from beside, where there is one. */
	int dealt[SASHIKO_STYLES], count = deal_motifs(p, dealt);
	int start = first ? 0 : (int)(noise_of(seed, index, MOTIF, 3) * count);
	piece->motif = dealt[start];
	for (int k = 0; k < count; k++) {
		int id = dealt[(start + k) % count];
		bool beside = piece->is_mend && id == p->variant;
		for (int i = 0; near && i < cloth->count; i++) beside |= near[i] && cloth->pieces[i].motif == id;
		if (beside) continue;
		piece->motif = id;
		break;
	}
	piece->motif_scale = 1;
	piece->motif_turn = turned;
	piece->motif_place = piece->motif - p->variant;
}

/* A piece with all that's dealt for it. The first is the plain one: the style's own motif, on the first colour as
 * it is. */
static void add_piece(const Pattern *p, Cloth *cloth, Piece piece, const bool *near) {
	const Sashiko *s = &p->sashiko;
	const uint32_t seed = p->seed, index = (uint32_t)piece.index;
	const bool first = piece.index == 0;
	take_motif(p, cloth, &piece, near);
	if (!first && p->color_count > 1 && noise_of(seed, index, ACCENT, 3) < s->accent_share)
		piece.cloth_color = 1 + (int)(noise_of(seed, index, ACCENT_COLOR, 3) * (p->color_count - 1));
	/* Five steps from deep to faded; a mend is never the shade most of the cloth is. */
	int step = (int)(noise_of(seed, index, SHADE, 3) * 5) - 2;
	piece.shade_step = first ? 0 : piece.is_mend && step == 0 ? 2 : step;
	for (int i = 0; i < s->stripes_count; i++) {
		uint32_t own = (uint32_t)(STRIPED + own_place(s->stripes[i].id) * THROWS_APART);
		piece.striped[i] = !first && noise_of(seed, index, own, 3) < s->stripes[i].share;
	}
	piece.thread_count = threads_on(p, piece.cloth_color, piece.threads);
	cloth->pieces[cloth->count++] = piece;
}

Cloth cloth_cut(Maker *m) {
	const Sashiko *s = &m->p->sashiko;
	int most = (int)s->patch_count;
	for (int i = 0; i < s->mends_count; i++) most += (int)s->mends[i].count;
	Cut *cuts = arena_alloc(m->arena, (size_t)s->patch_count * sizeof *cuts);
	Cloth cloth = {.pieces = arena_alloc(m->arena, (size_t)most * sizeof(Piece)),
		.seams = arena_alloc(m->arena, (size_t)s->patch_count * sizeof(Seam))};
	int patches = cut_patches(m, cuts, cloth.seams, &cloth.seam_count);
	for (int i = 0; i < patches; i++) add_piece(m->p, &cloth, (Piece){.index = i, .outline = cuts[i].outline}, cuts[i].near);
	for (int lot = 0; lot < s->mends_count; lot++) {
		const Mends *mends = &s->mends[lot];
		Poly outlines[60] = {{0}};
		place_mends(m, mends, outlines);
		for (int i = 0; i < (int)mends->count; i++)
			if (outlines[i].n)
				add_piece(m->p, &cloth, (Piece){.index = MENDS_FROM + own_place(mends->id) * THROWS_APART + i,
					.outline = outlines[i], .is_mend = true, .layer = lot + 1, .fray_length = mends->fray_length}, NULL);
	}
	return cloth;
}

/* --- What the cloth is drawn as --- */

/* Dark cloth fades paler, where pale cloth yellows. */
static bool is_dark(Rgba color) { return color_lightness(color) < 0.6; }

/* As faded or as deep as pieces are to differ. */
static Rgba cloth_color(const Pattern *p, const Piece *piece) {
	Rgba color = p->colors[piece->cloth_color];
	double amount = piece->shade_step * p->sashiko.shade_variation;
	return amount == 0 ? color : color_shade(color, amount * (is_dark(color) ? 0.055 : -0.032));
}

/* From one of the cloth's own threads to the next. */
static double weave_pitch(double size) { return clamp(size * 0.022, 2, 8); }

static bool alike(Rgba a, Rgba b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

/* What's of one colour, each kept in the order it first came. */
typedef struct {
	Rgba color;
	Polys outlines;
	Lines lines;
} Dyed;

static Dyed *dyed_in(Dyed *dyed, int *count, Rgba color) {
	int i = 0;
	while (i < *count && !alike(dyed[i].color, color)) i++;
	if (i == *count) dyed[(*count)++] = (Dyed){.color = color};
	return &dyed[i];
}

static Item *add_round(Maker *m, Polys outlines, Rgba color, double width) {
	Chain *chains = arena_alloc(m->arena, (size_t)outlines.n * sizeof *chains);
	for (int i = 0; i < outlines.n; i++) chains[i] = (Chain){outlines.v[i].p, outlines.v[i].n, true};
	Item *item = add_item(m, I_LINE, color);
	item->chains = chains;
	item->chain_count = outlines.n;
	item->width = width;
	item->cap = CAP_ROUND;
	return item;
}

/* The pieces filled, those of one colour as one. */
static void add_colors(Maker *m, const Piece *pieces, int count) {
	Dyed *dyed = arena_alloc(m->arena, (size_t)count * sizeof *dyed);
	int colors = 0;
	for (int i = 0; i < count; i++) {
		Poly outline = poly_in_box(m->arena, pieces[i].outline, m->w, m->h);
		if (outline.n < 3) continue;
		/* A hair smaller, so it has no place in common with the one beside it. */
		Vec middle = outline_middle(outline);
		for (int k = 0; k < outline.n; k++) {
			double away = apart(outline.p[k], middle);
			if (away >= 0.1) outline.p[k] = between(outline.p[k], middle, 0.04 / away);
		}
		polys_add(m->arena, &dyed_in(dyed, &colors, cloth_color(m->p, &pieces[i]))->outlines, outline.p, outline.n);
	}
	for (int i = 0; i < colors; i++) {
		add_item(m, I_FILL, dyed[i].color)->shape = dyed[i].outlines;
		/* Over the hair between two pieces, where the cloth under them would show as a line. */
		add_round(m, dyed[i].outlines, dyed[i].color, 0.8)->miters = true;
	}
}

/* The soft shade along pieces' edges, where one lies over another. */
static void add_seam_shades(Maker *m, const Piece *pieces, int count, double thread) {
	const double relief = m->p->sashiko.relief;
	Polys outlines = {0};
	for (int i = 0; i < count; i++) {
		Poly outline = poly_in_box(m->arena, pieces[i].outline, m->w, m->h);
		if (outline.n >= 3) polys_add(m->arena, &outlines, outline.p, outline.n);
	}
	if (!outlines.n || relief == 0) return;
	const Rgba black = {0, 0, 0, 255};
	add_round(m, outlines, with_alpha(black, 0.12 * (0.35 + relief * 0.65)), thread * 2.6);
	add_round(m, outlines, with_alpha(black, 0.34 * (0.35 + relief * 0.65)), thread * 0.7);
}

/* The stripes of a piece cut from a striped cloth, its own. */
static void add_piece_stripes(Maker *m, const Piece *piece, const StripedCloth *striped, double size) {
	Rgba color = cloth_color(m->p, piece);
	const uint32_t own = (uint32_t)(own_place(striped->id) * THROWS_APART), index = (uint32_t)piece->index, seed = m->p->seed;
	bool upright = striped->way == STRIPE_MIXED ? noise_of(seed, index, own + 1, 31) < 0.7 : striped->way == STRIPE_UPRIGHT;
	double step = size * (0.09 + noise_of(seed, index, own + 2, 31) * 0.13) * striped->spacing;
	Vec low, high;
	outline_box(piece->outline, &low, &high);
	Edge *edges = arena_alloc(m->arena, (size_t)piece->outline.n * sizeof *edges);
	int edge_count = edges_of(piece->outline, edges);
	Lines lines = {0};
	for (double at = (upright ? low.x : low.y) + step / 2; at < (upright ? high.x : high.y); at += step) {
		Vec a = upright ? (Vec){at, low.y - 1} : (Vec){low.x - 1, at}, b = upright ? (Vec){at, high.y + 1} : (Vec){high.x + 1, at};
		Stretch kept;
		if (!inside_of(a, b, edges, edge_count, &kept)) continue;
		Vec from = between(a, b, kept.low), to = between(a, b, kept.high);
		if (inside_box(m, &from, &to)) gather_line(m, &lines, from, to);
	}
	if (!lines.n) return;
	/* Never so thick that they close up. */
	double width = step * fmin((0.18 + noise_of(seed, index, own + 3, 31) * 0.3) * striped->thickness, 0.85);
	add_straight(m, &lines, color_shade(color, is_dark(color) ? 0.075 : -0.07), width, CAP_BUTT);
}

static void add_stripes(Maker *m, const Piece *pieces, int count, double size) {
	const Sashiko *s = &m->p->sashiko;
	for (int i = 0; i < count; i++)
		for (int k = 0; k < s->stripes_count; k++)
			if (pieces[i].striped[k]) add_piece_stripes(m, &pieces[i], &s->stripes[k], size);
}

/* The loose threads at mends' raw edges: the cloth's own, run out past it. */
static void add_fray(Maker *m, const Piece *mends, int count, double size) {
	const uint32_t seed = m->p->seed;
	const double pitch = weave_pitch(size) * 1.1;
	Dyed *dyed = arena_alloc(m->arena, (size_t)count * sizeof *dyed);
	int colors = 0;
	for (int i = 0; i < count; i++) {
		const Piece *mend = &mends[i];
		if (mend->fray_length <= 0) continue;
		Lines *lines = &dyed_in(dyed, &colors, cloth_color(m->p, mend))->lines;
		Vec middle = outline_middle(mend->outline);
		for (int side = 0; side < mend->outline.n; side++) {
			Vec from = mend->outline.p[side], to = mend->outline.p[(side + 1) % mend->outline.n];
			Edge edge;
			if (!edge_of(from, to, middle, &edge)) continue;
			double length = apart(from, to);
			Vec along = {(to.x - from.x) / length, (to.y - from.y) / length}, inward = edge.inward;
			for (int k = 0; k < (int)(length / pitch); k++) {
				Vec at = between(from, to, (k + 0.5) * pitch / length);
				/* Most are short, a few long. */
				uint32_t own = (uint32_t)(mend->index * 8 + side);
				double reach = size * 0.1 * mend->fray_length * (0.25 + pow(noise_of(seed, own, (uint32_t)k, 61), 3));
				double lean = (noise_of(seed, own, (uint32_t)k, 62) - 0.5) * reach * 0.7;
				Vec a = {at.x + inward.x, at.y + inward.y};
				Vec b = {at.x - inward.x * reach + along.x * lean, at.y - inward.y * reach + along.y * lean};
				if (inside_box(m, &a, &b)) gather_line(m, lines, a, b);
			}
		}
	}
	for (int i = 0; i < colors; i++)
		add_straight(m, &dyed[i].lines, color_shade(dyed[i].color, is_dark(dyed[i].color) ? 0.12 : -0.04), pitch * 0.4, CAP_ROUND);
}

/* The cloth's own threads, across and down, some paler and some deeper, as homespun is. */
static void add_weft_and_warp(Maker *m, double size) {
	const double pitch = weave_pitch(size);
	const bool dark = is_dark(m->p->colors[0]);
	const struct {
		uint8_t ink;
		double alpha, width, up_to;
	} looks[3] = {{255, dark ? 0.1 : 0.4, 0.42, 0.45}, {255, dark ? 0.07 : 0.3, 0.7, 0.6}, {0, dark ? 0.17 : 0.09, 0.45, 1}};
	for (int down = 0; down < 2; down++) {
		Lines lines[3] = {{0}};
		for (int i = 0; i < (int)((down ? m->w : m->h) / pitch); i++) {
			double at = (i + 0.5 + (noise_of(m->p->seed, (uint32_t)i, down ? 4 : 2, 53) - 0.5) * 0.5) * pitch;
			double thrown = noise_of(m->p->seed, (uint32_t)i, down ? 3 : 1, 53);
			int look = 0;
			while (thrown >= looks[look].up_to) look++;
			if (down) gather_line(m, &lines[look], (Vec){at, 0}, (Vec){at, m->h});
			else gather_line(m, &lines[look], (Vec){0, at}, (Vec){m->w, at});
		}
		for (int i = 0; i < 3; i++) {
			uint8_t ink = looks[i].ink;
			Rgba color = with_alpha((Rgba){ink, ink, ink, 255}, looks[i].alpha * m->p->sashiko.weave_strength);
			if (lines[i].n) add_straight(m, &lines[i], color, pitch * looks[i].width, CAP_BUTT);
		}
	}
}

/* The cloth worn paler in one place, and left deeper far from it. */
static void add_fade(Maker *m) {
	const bool dark = is_dark(m->p->colors[0]);
	const double strong = m->p->sashiko.fade_strength;
	const Rgba white = {255, 255, 255, 255}, black = {0, 0, 0, 255};
	Stop *stops = arena_alloc(m->arena, 4 * sizeof *stops);
	stops[0] = (Stop){0, with_alpha(white, (dark ? 0.16 : 0.3) * strong)};
	stops[1] = (Stop){0.5, with_alpha(white, 0)};
	stops[2] = (Stop){0.5, with_alpha(black, 0)};
	stops[3] = (Stop){1, with_alpha(black, (dark ? 0.42 : 0.16) * strong)};
	Paint *paint = arena_alloc(m->arena, sizeof *paint);
	Vec at = {m->w * (0.2 + noise_of(m->p->seed, 1, 1, 9) * 0.6), m->h * (0.15 + noise_of(m->p->seed, 1, 2, 9) * 0.5)};
	*paint = (Paint){.radial = true, .from = at, .radius = fmax(m->w, m->h) * 0.95, .stops = stops, .count = 4};
	Item *item = add_item(m, I_FILL, black);
	polys_add(m->arena, &item->shape, (const Vec[]){{0, 0}, {m->w, 0}, {m->w, m->h}, {0, m->h}}, 4);
	item->paint = paint;
}

void add_cloth(Maker *m, const Cloth *cloth, double size, double thread) {
	const Sashiko *s = &m->p->sashiko;
	int patches = 0;
	while (patches < cloth->count && !cloth->pieces[patches].is_mend) patches++;
	if (patches > 1) {
		add_colors(m, cloth->pieces, patches);
		add_stripes(m, cloth->pieces, patches, size);
		add_seam_shades(m, cloth->pieces, patches, thread);
	}
	for (int from = patches, to; from < cloth->count; from = to) {
		const Piece *mends = &cloth->pieces[from];
		for (to = from; to < cloth->count && cloth->pieces[to].layer == mends->layer;) to++;
		add_seam_shades(m, mends, to - from, thread);
		add_fray(m, mends, to - from, size);
		add_colors(m, mends, to - from);
		add_stripes(m, mends, to - from, size);
	}
	if (s->weave_strength > 0) add_weft_and_warp(m, size);
	if (s->fade_strength > 0) add_fade(m);
}
