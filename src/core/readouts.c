#include <stdio.h>
#include <string.h>

#include "own.h"
#include "readouts_parts.h"

/* Readouts: cards with an instrument each, drawn in thin lines on quiet paper with one accent, and small type that says
 * what's really there. As Linjal's patternReadouts.ts has it. */

static double rounded(double x) { return js_round(x * 10000) / 10000 + 0.0; }

/* --- Where the cards are, as shares of the picture --- */

/* The largest is cut in two again and again, so a board has large cards beside small ones. */
static void lay_board(Room *places, int count, double aspect, double seed) {
	static const double CUTS[] = {0.382, 0.5, 0.618, 0.34, 0.66};
	Rng rng = rng_make(seed * 131 + 77);
	places[0] = (Room){0, 0, 1, 1};
	for (int n = 1; n < count; n++) {
		int largest = 0;
		for (int i = 1; i < n; i++)
			if (places[i].width * places[i].height > places[largest].width * places[largest].height) largest = i;
		const Room whole = places[largest];
		/* What's nearly square is cut near its middle, so that no card is a sliver. */
		const double free = CUTS[(int)(rng_next(&rng) * 5)], wide = whole.width * aspect, cut = fmax(wide / whole.height, whole.height / wide) < 1.35 ? 0.5 : free;
		memmove(&places[largest + 2], &places[largest + 1], (size_t)(n - largest - 1) * sizeof *places);
		Room *one = &places[largest], *other = one + 1;
		*other = whole;
		if (wide > whole.height * 1.05) one->width *= cut, other->x += whole.width * cut, other->width *= 1 - cut;
		else one->height *= cut, other->y += whole.height * cut, other->height *= 1 - cut;
	}
	for (int i = 1; i < count; i++) {
		const Room one = places[i];
		int at = i;
		for (; at > 0 && (places[at - 1].y > one.y || (places[at - 1].y == one.y && places[at - 1].x > one.x)); at--) places[at] = places[at - 1];
		places[at] = one;
	}
}

/* Rows of cells as near to square as can be, with none left over where that can be; or only one row or column. */
static void lay_sheet(Room *places, int count, double aspect, bool is_strip) {
	int columns = is_strip && aspect < 1 ? 1 : count;
	double least = INFINITY;
	for (int n = 1; n <= count && !is_strip; n++) {
		const int rows = (count + n - 1) / n;
		const double cost = fabs(log(aspect / n * rows)) + (n * rows - count) * 0.35;
		if (cost < least) least = cost, columns = n;
	}
	const int rows = (count + columns - 1) / columns;
	for (int i = 0; i < count; i++) {
		/* A last row that's short shares its width out. */
		const int row = i / columns, in_row = row == rows - 1 ? count - row * columns : columns;
		places[i] = (Room){(double)(i - row * columns) / in_row, (double)row / rows, 1.0 / in_row, 1.0 / rows};
	}
}

static int deal_cards(const Maker *m, ReadoutCard *cards) {
	const Pattern *p = m->p;
	const int count = p->variant == V_SINGLE_CARD ? 1 : p->count < 1 ? 1 : p->count > MOST_DEALT ? MOST_DEALT : p->count, accents = p->color_count > 3 ? p->color_count - 2 : 1;
	const double aspect = m->w / fmax(m->h, 1), seed = p->seed;
	Room places[MOST_DEALT + 1];
	if (p->variant == V_CARD_BOARD) lay_board(places, count, aspect, seed);
	else lay_sheet(places, count, aspect, p->variant == V_CARD_STRIP);
	/* Every instrument comes up once before one comes up twice. */
	int deck[INSTRUMENTS];
	double by[INSTRUMENTS];
	for (int i = 0; i < INSTRUMENTS; i++) {
		Rng rng = rng_make(seed * 53 + i * 977 + 5);
		const double mine = rng_next(&rng);
		int at = i;
		for (; at > 0 && by[at - 1] > mine; at--) by[at] = by[at - 1], deck[at] = deck[at - 1];
		by[at] = mine, deck[at] = i;
	}
	for (int i = 0; i < count; i++) {
		Rng rng = rng_make(seed * 7919 + i * 613 + 31);
		double t[4];
		for (int k = 0; k < 4; k++) t[k] = rng_next(&rng);
		const Room *place = &places[i];
		ReadoutCard *card = &cards[i];
		*card = USUAL_CARD;
		snprintf(card->id, sizeof card->id, "c%d", i + 1);
		card->instrument = p->readouts.instrument ? p->readouts.instrument - 1 : deck[i % INSTRUMENTS];
		card->x = rounded(place->x + place->width / 2), card->y = rounded(place->y + place->height / 2);
		card->width = rounded(place->width), card->height = rounded(place->height);
		card->ground = t[0] >= p->readouts.mixed_grounds ? CARD_PAPER : t[1] < 0.5 ? CARD_INK : CARD_ACCENT;
		card->reading = floor(t[2] * 1000), card->color_shift = floor(t[3] * accents);
	}
	return count;
}

/* --- Inks --- */

static double luminance(Rgba color) {
	const double share[] = {color.r / 255.0, color.g / 255.0, color.b / 255.0}, much[] = {0.2126, 0.7152, 0.0722};
	double sum = 0;
	for (int i = 0; i < 3; i++) sum += much[i] * (share[i] <= 0.04 ? share[i] * 255 / 3294 : pow((share[i] + 0.055) / 1.055, 2.4));
	return sum;
}
/* How well one colour can be read on another, from 1 to 21. */
static double contrast_of(Rgba one, Rgba other) {
	const double a = luminance(one) + 0.05, b = luminance(other) + 0.05;
	return fmax(a, b) / fmin(a, b);
}
static bool is_same(Rgba one, Rgba other) { return memcmp(&one, &other, sizeof one) == 0; }

static Inks inks_of(const Pattern *p, const ReadoutCard *card) {
	const Rgba paper = p->colors[0], gray = {0x88, 0x88, 0x88, 255}, *rest = p->color_count > 1 ? &p->colors[1] : &gray;
	const int count = p->color_count > 1 ? p->color_count - 1 : 1;
	/* The second colour writes, unless it can't be read there: then the one that stands out most does. */
	Rgba ink = rest[0], accents[MOST_COLORS];
	for (int i = 1; i < count && contrast_of(rest[0], paper) < 4; i++)
		if (contrast_of(rest[i], paper) > contrast_of(ink, paper)) ink = rest[i];
	int accent_count = 0;
	for (int i = 0; i < count; i++)
		if (!is_same(rest[i], ink)) accents[accent_count++] = rest[i];
	if (!accent_count) accents[accent_count++] = ink;
	const Rgba accent = accents[(int)card->color_shift % accent_count];
	const Rgba under = card->ground == CARD_PAPER ? paper : card->ground == CARD_INK ? ink : accent;
	const Rgba over = card->ground == CARD_PAPER || (card->ground == CARD_ACCENT && contrast_of(paper, accent) <= contrast_of(ink, accent)) ? ink : paper;
	/* An accent has to be seen on its own ground too: else the one that is, or the ink itself. On its own colour the other of
	 * the two inks stands out. */
	Rgba strong = over;
	if (card->ground == CARD_ACCENT) accents[0] = is_same(over, paper) ? ink : paper, accent_count = 1;
	for (int i = accent_count - (card->ground == CARD_ACCENT); i >= 0; i--) {
		const Rgba one = card->ground == CARD_ACCENT ? accents[0] : i ? accents[i - 1] : accent;
		if (contrast_of(one, under) >= 1.9) strong = one;
	}
	return (Inks){under, over, color_mix(under, over, 0.55), color_mix(under, over, 0.2), strong, color_mix(under, strong, 0.24)};
}

/* The same inks as they'd be left behind, `left` of the way still there. */
static Inks faded(Inks inks, double left) {
	Rgba *all[] = {&inks.ink, &inks.mid, &inks.faint, &inks.accent, &inks.tint};
	for (int i = 0; i < 5; i++) *all[i] = color_mix(inks.ground, *all[i], left);
	return inks;
}

/* --- A card --- */

static bool bend_make(Bend *bend, const Readouts *own, const Room *box, double seed, double thin) {
	if (own->wobble == 0 && own->stepped == 0 && own->twist == 0 && own->bulge == 0) return false;
	bend->own = own;
	bend->middle = (Vec){box->x + box->width / 2, box->y + box->height / 2};
	bend->reach = fmin(box->width, box->height) / 2;
	bend->step = own->stepped * bend->reach * 0.12 + thin * 0.01;
	Rng rng = rng_make(seed * 17 + 3);
	for (int i = 0; i < 5; i++) {
		const double angle = rng_next(&rng) * TAU, from = rng_next(&rng) * TAU, way = rng_next(&rng) * TAU, size = own->wobble * bend->reach * 0.075 / (i + 1);
		bend->shakes[i].often = (i + 1) * 2.4 / bend->reach, bend->shakes[i].from = from;
		bend->shakes[i].cos = cos(angle), bend->shakes[i].sin = sin(angle);
		bend->shakes[i].across = cos(way) * size, bend->shakes[i].down = sin(way) * size;
	}
	return true;
}

static void two(Pen *pen, double x1, double y1, double x2, double y2, Rgba color, double width) {
	pen_line(pen, (Vec[]){{x1, y1}, {x2, y2}}, 2, color, width, 0, 0);
}

static void draw_frame(Pen *pen, const Room *room, int style, const Inks *inks, double thin, double unit) {
	const Vec corners[] = {{room->x, room->y}, {room->x + room->width, room->y}, {room->x + room->width, room->y + room->height}, {room->x, room->y + room->height}};
	if (style == FRAMED_LINE || style == FRAMED_BOTH) pen_line(pen, corners, 4, inks->faint, thin, 0, PEN_CLOSED);
	for (int i = 0; i < 4; i++) {
		const Vec at = corners[i];
		const double x = (i == 0 || i == 3 ? 1 : -1) * unit * 1.5, y = (i < 2 ? 1 : -1) * unit * 1.5, half = unit * 0.6;
		if (style == FRAMED_CORNERS || style == FRAMED_BOTH) pen_line(pen, (Vec[]){{at.x + x, at.y}, at, {at.x, at.y + y}}, 3, inks->ink, thin * 2, 0, 0);
		if (style != FRAMED_CROSSES) continue;
		two(pen, at.x - half, at.y, at.x + half, at.y, inks->ink, thin * 1.4);
		two(pen, at.x, at.y - half, at.x, at.y + half, inks->ink, thin * 1.4);
	}
	const int pieces = (int)fmax(js_round(room->width / (unit * 0.5) / 10), 1) * 10;
	for (int i = 0; style == FRAMED_RULER && i <= pieces; i++) {
		const double x = room->x + room->width * i / pieces, length = unit * (i % 10 == 0 ? 0.9 : i % 5 == 0 ? 0.6 : 0.32);
		const Rgba color = i % 10 == 0 ? inks->ink : inks->mid;
		two(pen, x, corners[0].y, x, corners[0].y + length, color, thin);
		two(pen, x, corners[2].y, x, corners[2].y - length, color, thin);
	}
}

/* Graph paper under an instrument. */
static void draw_grid(Pen *pen, const Room *plot, double step, Rgba color, double width) {
	const double right = plot->x + plot->width, bottom = plot->y + plot->height;
	for (double x = plot->x + fmod(plot->width, step) / 2; x <= right + 0.01; x += step) two(pen, x, plot->y, x, bottom, color, width);
	for (double y = plot->y + fmod(plot->height, step) / 2; y <= bottom + 0.01; y += step) two(pen, plot->x, y, right, y, color, width);
}

typedef struct {
	double shorter, narrowest, type, thin; /* type is one size over the whole picture, and small enough for its smallest card */
} Sizes;

static Room inside(Room room, double by) { return (Room){room.x + by, room.y + by, room.width - by * 2, room.height - by * 2}; }
static int letters(double room, double size) { return (int)floor(room / (size * CHARACTER_WIDTH)); }

static void draw_card(Pen *pen, const ReadoutCard *card, int number, const Sizes *sizes) {
	const Maker *m = pen->m;
	const Readouts *own = &m->p->readouts;
	const double shorter = sizes->shorter, type = sizes->type, thin = sizes->thin, line = type * 1.7;
	const double gap = own->gap * shorter, pad = own->padding * shorter * part_way(0.45, 1, between(sizes->narrowest / shorter, 0, 1));
	const Inks inks = inks_of(m->p, card);
	/* Worked out just as Linjal does, to the last bit: how many of a thing fit in a room goes by it. */
	Room outer = {(card->x - card->width / 2) * m->w + gap / 2, (card->y - card->height / 2) * m->h + gap / 2, card->width * m->w - gap, card->height * m->h - gap};
	/* The outermost cards stand as far from the picture's edge as from each other. */
	if (own->deals_cards) {
		const bool left = card->x - card->width / 2 < 0.001, top = card->y - card->height / 2 < 0.001;
		const bool right = card->x + card->width / 2 > 0.999, bottom = card->y + card->height / 2 > 0.999;
		outer.x += left ? gap / 2 : 0, outer.y += top ? gap / 2 : 0;
		outer.width -= (left + right) * (gap / 2), outer.height -= (top + bottom) * (gap / 2);
	}
	if (outer.width < 8 || outer.height < 8) return;
	if (card->ground != CARD_PAPER) {
		pen_area(pen, inks.ground);
		pen_outline(pen, (Vec[]){{outer.x, outer.y}, {outer.x + outer.width, outer.y}, {outer.x + outer.width, outer.y + outer.height}, {outer.x, outer.y + outer.height}}, 4);
	}
	const Room framed = inside(outer, card->ground != CARD_PAPER && own->frame != FRAMED_NONE ? pad * 0.5 : 0), inner = inside(framed, pad);
	draw_frame(pen, &framed, own->frame, &inks, thin, type * 1.1);
	if (inner.width < 6 || inner.height < 6) return;

	const Drawing *drawing = &DRAWINGS[card->instrument];
	const double seed = card->reading * 911 + own_place(card->id) * 7 + 13;
	const int across = letters(inner.width, type);
	/* A card too low or too narrow for words has none, and is all instrument. */
	const bool has_names = own->captions >= 0.25 && inner.height > type * 7 && across >= 8, has_facts = has_names && own->captions >= 0.75;
	const double head = has_names ? line * 1.5 : 0;
	Room room = {inner.x, inner.y + head, inner.width, inner.height - head};
	/* In a wide card a round instrument leaves half the room for a table of what it reads: elsewhere that stands in a line under it. */
	const bool is_beside = has_facts && drawing->is_round && room.width > room.height * 1.55 && across > 40;
	if (has_facts && !is_beside) room.height -= line * 1.5;
	const double large = own->number_size * fmin(room.height * 0.42, room.width * 0.3);
	const bool has_number = large > type * 1.6 && has_names;
	Room plot = room;
	if (is_beside) plot.width = fmin(room.height * 1.12, room.width * 0.6), plot.x = room.x + room.width - plot.width;
	else if (has_number) plot.y += large * 1.02, plot.height -= large * 1.02;
	const Room box = {plot.x + plot.width * (1 - own->zoom) / 2, plot.y + plot.height * (1 - own->zoom) / 2, plot.width * own->zoom, plot.height * own->zoom};
	/* All of it was needed for the words: Linjal has it drawn inside out. */
	if (plot.width < 1 || plot.height < 1) return;
	if (own->grid_strength > 0) draw_grid(pen, &plot, fmax(type * 1.6, 3), color_mix(inks.ground, inks.ink, own->grid_strength * 0.3), thin * 0.7);

	const double time = m->p->finish.flow_shift * card->pace;
	Sheet sheet = {.pen = pen, .box = box, .time = time, .seed = seed, .detail = own->detail, .accent_share = own->accent_share, .thin = thin, .type = type * 0.92,
		.has_words = has_facts && own->zoom <= 1.0001 && own->zoom > 0.6, .inks = inks};
	Bend bend;
	Fact facts[3];
	pen->window = &plot;
	pen->bend = bend_make(&bend, own, &box, seed, thin) ? &bend : NULL;
	/* What lies under it is drawn the same, but for its words, which are said once. */
	pen->is_mute = true;
	if (own->overlap > 0) {
		const int other = (int)fmod(seed * 31 + 7, INSTRUMENTS - 1);
		Sheet over = sheet;
		over.seed += 401;
		over.inks.ink = over.inks.mid = inks.accent;
		over.inks = faded(over.inks, own->overlap * 0.75);
		instrument_draw(other + (other >= card->instrument), over, facts);
	}
	for (int echo = (int)own->echo_count; echo > 0; echo--) {
		Sheet left_behind = sheet;
		left_behind.time -= echo * own->echo_step;
		left_behind.inks = faded(inks, 0.62 * pow(1 - echo / (own->echo_count + 1), 1.3) + 0.05);
		instrument_draw(card->instrument, left_behind, facts);
	}
	pen->is_mute = false;
	instrument_draw(card->instrument, sheet, facts);
	pen->window = NULL, pen->bend = NULL;

	if (!has_names) return;
	const double head_y = inner.y + type * 0.5, foot_y = inner.y + inner.height - type * 0.5, end = inner.x + inner.width, letter = type * CHARACTER_WIDTH;
	char words[48];
	snprintf(words, sizeof words, "%02d.%s", number, drawing->code);
	const int coded = (int)strlen(words), titled = (int)strlen(drawing->title);
	pen_text(pen, words, (Vec){inner.x, head_y}, inks.ink, type, TO_LEFT, true, false);
	if (across >= coded + titled + 3) pen_text(pen, drawing->title, (Vec){inner.x + letter * (coded + 2), head_y}, inks.mid, type, TO_LEFT, false, false);
	snprintf(words, sizeof words, "%02d", number);
	if (has_number) pen_text(pen, words, (Vec){inner.x - large * 0.06, room.y + large * (is_beside ? 0.5 : 0.36)}, inks.ink, large, TO_LEFT, true, false);
	if (!has_facts) return;
	snprintf(words, sizeof words, "R%03d", (int)card->reading);
	if (across >= coded + titled + 10) pen_text(pen, words, (Vec){end, head_y}, inks.mid, type, TO_RIGHT, false, false);
	if (is_beside) {
		/* The table: what each thing is, and what it reads. */
		const double wide = plot.x - room.x - type * 3;
		for (int i = 0; i < 3; i++) {
			const double y = foot_y - (2 - i) * line * 1.35;
			two(pen, room.x, y - line * 0.67, room.x + wide, y - line * 0.67, inks.faint, thin);
			pen_text(pen, facts[i].label, (Vec){room.x, y}, inks.mid, type, TO_LEFT, false, false);
			pen_text(pen, facts[i].value, (Vec){room.x + wide, y}, i == 2 ? inks.accent : inks.ink, type, TO_RIGHT, i == 2, facts[i].is_live);
		}
		return;
	}
	/* The last to the right, and the others before it as far as there's room. */
	int said = 0, free = across;
	for (int i = 2, n = 0; n < 3; i = n++) {
		snprintf(words, sizeof words, "%s %s", facts[i].label, facts[i].value);
		const int length = (int)strlen(words);
		if (i == 2) {
			pen_text(pen, words, (Vec){end, foot_y}, inks.accent, type, TO_RIGHT, true, facts[i].is_live);
			free -= length + 3;
			continue;
		}
		if (said + length > free) return;
		pen_text(pen, words, (Vec){inner.x + letter * said, foot_y}, inks.mid, type, TO_LEFT, false, i == 1 && facts[i].is_live);
		said += length + 3;
	}
}

void add_readouts(Maker *m) {
	const Readouts *own = &m->p->readouts;
	ReadoutCard *cards = arena_alloc(m->arena, (MOST_DEALT + MOST_CARDS) * sizeof *cards);
	const int count = own->deals_cards ? deal_cards(m, cards) : own->card_count;
	if (!own->deals_cards) memcpy(cards, own->cards, (size_t)count * sizeof *cards);
	Sizes sizes = {.shorter = fmin(m->w, m->h)};
	sizes.narrowest = sizes.shorter * 2;
	for (int i = 0; i < count; i++) sizes.narrowest = fmin(sizes.narrowest, fmin(cards[i].width * m->w, cards[i].height * m->h * 1.35));
	sizes.type = fmax(between(sizes.narrowest / 27, sizes.shorter * 0.0115, sizes.shorter * 0.0215) * own->text_size, 1);
	sizes.thin = fmax(sizes.shorter * 0.00125 * own->line_weight * part_way(0.75, 1, between(sizes.narrowest / sizes.shorter, 0, 1)), 0.2);
	add_backdrop(m);
	Pen pen = {.m = m};
	for (int i = 0; i < count; i++) draw_card(&pen, &cards[i], i + 1, &sizes);
	pen_end(&pen, own->glow_strength, fmin(sizes.shorter * 0.02, 200));
}
