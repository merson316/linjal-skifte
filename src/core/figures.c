#include <math.h>
#include <stdio.h>
#include <string.h>

#include "figures_parts.h"
#include "lettering.h"
#include "own.h"

/* Figures: posters, each one bold shape in ink on one ground, with a large word and small type that counts what's drawn. As Linjal's
 * patternFigures.ts has them. */

static double rounded(double x) { return js_round(x * 10000) / 10000 + 0.0; }

static int deal_cards(const Maker *m, FigureCard *cards) {
	const Pattern *p = m->p;
	const int count = cards_dealt(p), accents = p->color_count > 3 ? p->color_count - 2 : 1;
	const double seed = p->seed;
	Room places[MOST_DEALT + 1];
	lay_places(places, count, p->figures.layout, m->w / fmax(m->h, 1), seed);
	/* Every other figure comes up once before one comes up twice. */
	int deck[FIGURE_KINDS];
	double by[FIGURE_KINDS];
	for (int i = 0; i < FIGURE_KINDS - 1; i++) {
		Rng rng = rng_make(seed * 59 + i * 983 + 7);
		const double mine = rng_next(&rng);
		int at = i;
		for (; at > 0 && by[at - 1] > mine; at--) by[at] = by[at - 1], deck[at] = deck[at - 1];
		by[at] = mine, deck[at] = i + (i >= p->variant);
	}
	for (int i = 0; i < count; i++) {
		Rng rng = rng_make(seed * 7873 + i * 619 + 41);
		double t[5];
		for (int k = 0; k < 5; k++) t[k] = rng_next(&rng);
		const Room *place = &places[i];
		FigureCard *card = &cards[i];
		*card = USUAL_FIGURE_CARD;
		snprintf(card->id, sizeof card->id, "c%d", i + 1);
		card->figure = t[4] < p->figures.mixed_figures ? deck[i % (FIGURE_KINDS - 1)] : p->variant;
		card->x = rounded(place->x + place->width / 2), card->y = rounded(place->y + place->height / 2);
		card->width = rounded(place->width), card->height = rounded(place->height);
		card->ground = t[0] >= p->figures.mixed_grounds ? CARD_PAPER : t[1] < 0.6 ? CARD_INK : CARD_ACCENT;
		card->reading = floor(t[2] * 1000), card->color_shift = floor(t[3] * accents);
	}
	return count;
}

/* A word in large letters, a capital 1 tall and standing on 0, from x = 0. */
typedef struct {
	Polys outlines;
	double width;
	int first[12]; /* of each letter's outlines, and after the last */
	int letters;
} Word;

static bool is_inside(Poly poly, Vec at) {
	bool inside = false;
	for (int i = 0, j = poly.n - 1; i < poly.n; j = i++) {
		const Vec a = poly.p[i], b = poly.p[j];
		if ((a.y > at.y) != (b.y > at.y) && at.x < (b.x - a.x) * (at.y - a.y) / (b.y - a.y) + a.x) inside = !inside;
	}
	return inside;
}

static Word word_of(Maker *m, const char *text, int font, double spacing) {
	static const uint8_t FONTS_OF[] = {FONT_PLAIN, FONT_GROTESK, FONT_POSTER};
	Word word = {0};
	double x = 0, left = INFINITY, right = -INFINITY;
	font = FONTS_OF[font];
	for (; text[word.letters]; word.letters++) {
		const int first = word.first[word.letters] = word.outlines.n;
		const double advance = letter_cut(m->arena, text[word.letters], font, 9, &word.outlines);
		for (int i = first; i < word.outlines.n; i++)
			for (int k = 0; k < word.outlines.v[i].n; k++) {
				Vec *at = &word.outlines.v[i].p[k];
				at->x += x, left = fmin(left, at->x), right = fmax(right, at->x);
			}
		x += advance * spacing;
	}
	word.first[word.letters] = word.outlines.n;
	for (int i = 0; i < word.outlines.n; i++)
		for (int k = 0; k < word.outlines.v[i].n; k++) word.outlines.v[i].p[k].x -= left;
	word.width = right - left;
	return word;
}

/* Letters set apart are one area; those that touch are each their own. */
static void set_word(Pen *pen, const Word *word, Vec start, double cap, bool is_upright, Rgba color, bool is_apart) {
	const Polys *all = &word->outlines;
	for (int letter = 0; letter < word->letters; letter++) {
		if (!letter || !is_apart) pen_area(pen, color);
		for (int i = word->first[letter]; i < word->first[letter + 1]; i++) {
			bool is_hole = false;
			for (int j = is_apart ? 0 : word->first[letter]; j < (is_apart ? all->n : word->first[letter + 1]); j++) is_hole |= j != i && is_inside(all->v[j], all->v[i].p[0]);
			Vec *spots = arena_alloc(pen->m->arena, (size_t)all->v[i].n * sizeof *spots);
			for (int k = 0; k < all->v[i].n; k++) {
				const Vec at = all->v[i].p[k];
				spots[k] = is_upright ? (Vec){start.x + at.y * cap, start.y - at.x * cap} : (Vec){start.x + at.x * cap, start.y + at.y * cap};
			}
			(is_hole ? pen_hole : pen_outline)(pen, spots, all->v[i].n);
		}
	}
}

typedef struct {
	double shorter, type, thin, pad;
	int cards;
} Sizes;

static void rule(Pen *pen, bool is_shown, double from, double to, double y, Rgba color, double thin) {
	if (is_shown) pen_two(pen, from, y, to, y, color, thin * 0.8);
}

static void say_fact(char *out, size_t room, const Fact *fact) {
	const int length = (int)strlen(fact->label);
	snprintf(out, room, "%s %.*s", fact->value, length - (strcmp(fact->value, "1") == 0 && fact->label[length - 1] == 'S'), fact->label);
}

static void draw_card(Pen *pen, const FigureCard *card, int number, const Sizes *sizes) {
	Maker *m = pen->m;
	const Figures *own = &m->p->figures;
	const double shorter = sizes->shorter, type = sizes->type, thin = sizes->thin, pad = sizes->pad, line = type * 1.7;
	const Inks inks = inks_of(m->p, card->ground, card->color_shift);
	const Room place_of = {card->x, card->y, card->width, card->height}, outer = card_room(m, place_of, own->gap * shorter, own->deals_cards);
	if (outer.width < 8 || outer.height < 8) return;
	/* A figure too large for its card is cut by the card, or by the next one where it has no edge. */
	const bool has_frame = own->frame != FRAMED_NONE, is_paper = card->ground == CARD_PAPER;
	const Room window = is_paper && !has_frame ? card_room(m, place_of, 0, own->deals_cards) : outer;
	if (!is_paper) draw_card_ground(pen, &outer, inks.ground);
	const Room framed = room_inside(outer, !is_paper && has_frame ? pad * 0.5 : 0);
	Inks lines = inks;
	lines.faint = inks.ink;
	draw_frame(pen, &framed, own->frame, &lines, thin * 0.8, type * 1.1);
	/* With nothing round it, a card's edge is only where the next one starts. */
	const Room inner = room_inside(framed, has_frame || !is_paper ? pad : pad * 0.3);
	if (inner.width < 6 || inner.height < 6 || pen->work > MOST_FIGURE_WORK) return;

	const double right = inner.x + inner.width, bottom = inner.y + inner.height, seed = card->reading * 919 + own_place(card->id) * 11 + 17;
	const FigureDrawing *drawing = &FIGURE_DRAWINGS[card->figure];
	int picked = card->word == WORD_AUTO ? own->word : card->word;
	if (picked == WORD_AUTO) picked = WORD_FIRST + card->figure * 4 + (int)fmod(own->deals_cards ? (double)m->p->seed + number : card->reading, 4);
	const bool has_word = picked != WORD_NONE && own->word_size != 0 && inner.height >= type * 5;
	const double aspect = inner.width / fmax(inner.height, 1);
	int place = own->word_place;
	if (place == SET_AUTO) place = !has_word ? SET_BELOW : aspect > 1.15 ? SET_STACKED : own->deals_cards && sizes->cards == 1 && aspect < 0.7 ? SET_CENTERED : SET_BELOW;
	const bool has_names = own->captions >= 0.25 && inner.height > type * 9 && letters_in(inner.width, type) >= 9, has_facts = has_names && own->captions >= 0.75;
	const bool is_centered = place == SET_CENTERED, is_upright = place == SET_BESIDE;

	/* Where the word goes, how tall its capitals are, and what's left for the figure. */
	Word word = {.width = 1};
	if (has_word) word = word_of(m, FIGURE_WORD_NAMES[picked], own->word_font, own->letter_spacing);
	const double head = has_names ? line * (own->shows_rules ? 1.9 : 1.5) : 0, fit = fmin(own->word_size, 1), grown = fmax(own->word_size, 1);
	Room room = {inner.x, inner.y + head, inner.width, inner.height - head};
	/* Facts stand at the foot: beside the word, or under it in the middle. */
	const double foot = !has_facts ? 0 : is_centered ? line * 1.5 : place == SET_BEHIND ? line * 1.6 : 0;
	double cap = 0;
	Vec start = {inner.x, bottom};
	#define FITTED(wide, tall) (has_word ? fmin((wide) * fit / word.width, tall) * grown : 0)
	if (place == SET_BELOW || is_centered) {
		const double free = has_facts && !is_centered ? inner.width - type * CHARACTER_WIDTH * 15 : inner.width;
		cap = FITTED(fmax(free, inner.width * 0.55), inner.height * 0.115);
		room.height -= cap + foot + (has_word ? fmax(cap * 0.7, line * 1.4) + line : has_facts ? line * 2.4 : 0);
		if (is_centered && has_word) start.x = inner.x + (inner.width - word.width * cap) / 2;
		start.y = bottom - foot;
	} else if (is_upright) {
		cap = FITTED(room.height, inner.width * 0.17);
		room.width -= cap * 1.35, room.height -= has_facts ? line * 1.9 : 0;
		start = (Vec){right, room.y + room.height};
		if (has_word) cap = fmin(cap, room.height / word.width * grown);
	} else if (place == SET_STACKED) {
		const double half = fmax(inner.width - inner.height * 1.02, inner.width * 0.36);
		cap = FITTED(half * 0.94, inner.height * 0.24);
		room = (Room){inner.x + half, inner.y, inner.width - half, inner.height};
		start.y = bottom - (has_facts ? line * 3.9 : 0);
	} else {
		cap = FITTED(inner.width, inner.height * 0.8);
		room.height -= foot;
		start = (Vec){inner.x + (inner.width - (has_word ? word.width : 0) * cap) / 2, room.y + room.height / 2 + cap / 2};
	}
	#undef FITTED

	const Vec at = {room.x + room.width / 2, room.y + room.height / 2};
	const double reach = fmax(fmin(room.width, room.height) / 2 * 0.96, 1);
	Bend bend;
	const bool bends = bend_make(&bend, (Bends){own->wobble, own->stepped, own->twist, own->bulge, own->sliced, own->slice_count},
		&(Room){at.x - reach, at.y - reach, reach * 2, reach * 2}, seed, thin);
	Fact facts[2];
	for (int turn = 0; turn < 2; turn++) {
		pen->window = &window;
		if (has_word && cap > 0 && turn == (place != SET_BEHIND)) {
			pen->bend = own->bends_word && bends ? &bend : NULL;
			set_word(pen, &word, start, cap, is_upright, turn ? inks.ink : color_mix(inks.ground, inks.ink, 0.16), own->letter_spacing >= 0.94);
		}
		pen->bend = bends ? &bend : NULL;
		/* The largest of the figure and its copies first. */
		const int copies = (int)own->copy_count;
		for (int i = 0; !turn && i <= copies; i++) {
			const int k = own->copy_scale < 1 ? i : copies - i;
			if (k && pen->work > MOST_FIGURE_WORK) continue;
			Fact unsaid[2];
			const double angle = (own->turn + card->turn + own->copy_turn * k) * M_PI / 180, scale = own->size * card->size * pow(own->copy_scale, k);
			const Turned turned = {at, cos(angle), sin(angle), scale};
			Figure figure = {.pen = pen, .own = own, .at = at, .reach = reach, .seed = seed, .thin = thin * part_way(1, scale, 0.5),
				/* A small figure has fewer parts, so that they stay apart. */
				.density = own->density * part_way(0.35, 1, between(reach * 2 / shorter, 0.15, 1)),
				.inks = k ? inks_faded(inks, 0.72 * (1 - k / (own->copy_count + 1)) + 0.1) : inks, .rng = rng_make(seed)};
			figure.time = m->p->finish.flow_shift * card->pace, figure.time -= floor(figure.time);
			pen->turned = &turned;
			drawing->draw(&figure, k ? unsaid : facts);
			pen->turned = NULL;
		}
		pen->window = NULL, pen->bend = NULL;
	}
	if (!has_names) return;

	const double half = place == SET_STACKED ? room.x - pad * 0.5 : right, head_y = inner.y + type * 0.5, foot_y = bottom - type * 0.42;
	const bool rules = own->shows_rules;
	char first[32], second[32], both[72];
	snprintf(both, sizeof both, "NO. %03d", (int)card->reading);
	pen_text(pen, drawing->title, (Vec){inner.x, head_y}, inks.ink, type, TO_LEFT, false, false);
	if (letters_in(half - inner.x, type) >= (int)(strlen(drawing->title) + strlen(both)) + 3) pen_text(pen, both, (Vec){half, head_y}, inks.ink, type, TO_RIGHT, false, false);
	rule(pen, rules, inner.x, half, head_y + line * 0.72, inks.ink, thin);
	if (!has_facts) return;
	say_fact(first, sizeof first, &facts[0]);
	say_fact(second, sizeof second, &facts[1]);
	const int one = (int)strlen(first), other = (int)strlen(second);
	const bool is_live = facts[1].is_live;
	if (is_centered) {
		snprintf(both, sizeof both, "%s   %s", first, second);
		const bool fits = letters_in(inner.width, type) >= one + other + 3;
		pen_text(pen, fits ? both : first, (Vec){inner.x + inner.width / 2, bottom - type * 0.4}, inks.ink, type, TO_MIDDLE, false, fits && is_live);
	} else if (place == SET_BELOW && has_word) {
		/* Beside the word, one over the other, on its foot. */
		const int free = letters_in(inner.width - word.width * cap - type * 1.5, type);
		rule(pen, rules, inner.x, right, bottom - fmax(cap, line * 1.1 + type) - line * 0.95, inks.ink, thin);
		if (free >= one) pen_text(pen, first, (Vec){right, foot_y}, inks.ink, type, TO_RIGHT, false, false);
		if (free >= other) pen_text(pen, second, (Vec){right, foot_y - line}, inks.ink, type, TO_RIGHT, false, is_live);
	} else if (place == SET_STACKED) {
		rule(pen, rules, inner.x, half, bottom - line * 2.7, inks.ink, thin);
		pen_text(pen, first, (Vec){inner.x, foot_y - line}, inks.ink, type, TO_LEFT, false, false);
		pen_text(pen, second, (Vec){inner.x, foot_y}, inks.ink, type, TO_LEFT, false, is_live);
	} else {
		rule(pen, rules, inner.x, right, bottom - line * 1.25, inks.ink, thin);
		pen_text(pen, first, (Vec){inner.x, foot_y}, inks.ink, type, TO_LEFT, false, false);
		if (letters_in(inner.width, type) >= one + other + 3) pen_text(pen, second, (Vec){right, foot_y}, inks.ink, type, TO_RIGHT, false, is_live);
	}
}

void add_figures(Maker *m) {
	const Figures *own = &m->p->figures;
	FigureCard *cards = arena_alloc(m->arena, (MOST_DEALT + MOST_FIGURE_CARDS) * sizeof *cards);
	Sizes sizes = {.shorter = fmin(m->w, m->h), .cards = own->deals_cards ? deal_cards(m, cards) : own->card_count};
	if (!own->deals_cards) memcpy(cards, own->cards, (size_t)sizes.cards * sizeof *cards);
	double narrowest = sizes.shorter * 2;
	for (int i = 0; i < sizes.cards; i++) narrowest = fmin(narrowest, fmin(cards[i].width * m->w, cards[i].height * m->h * 1.2));
	const double nearness = between(narrowest / sizes.shorter, 0, 1);
	/* Type is one size over the whole picture, and small enough for its smallest card. */
	sizes.type = fmax(between(narrowest / 30, sizes.shorter * 0.0115, sizes.shorter * 0.019) * own->text_size, 1);
	sizes.thin = fmax(sizes.shorter * 0.0021 * part_way(0.42, 1, nearness), 0.2);
	sizes.pad = own->padding * sizes.shorter * part_way(0.5, 1, nearness);
	add_backdrop(m);
	Pen pen = {.m = m};
	for (int i = 0; i < sizes.cards; i++) draw_card(&pen, &cards[i], i, &sizes);
	pen_end(&pen, 0, 0);
}
