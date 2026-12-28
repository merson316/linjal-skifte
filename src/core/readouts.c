#include <stdio.h>
#include <string.h>

#include "own.h"
#include "readouts_parts.h"

/* Readouts: cards with an instrument each, drawn in thin lines on quiet paper with one accent, and small type that says
 * what's really there. As Linjal's patternReadouts.ts has it. */

static double rounded(double x) { return js_round(x * 10000) / 10000 + 0.0; }

static int deal_cards(const Maker *m, ReadoutCard *cards) {
	const Pattern *p = m->p;
	const int count = p->variant == V_SINGLE_CARD ? 1 : cards_dealt(p), accents = p->color_count > 3 ? p->color_count - 2 : 1;
	const double aspect = m->w / fmax(m->h, 1), seed = p->seed;
	Room places[MOST_DEALT + 1];
	lay_places(places, count, p->variant == V_CARD_BOARD ? LAID_BOARD : p->variant == V_CARD_STRIP ? LAID_STRIP : LAID_SHEET, aspect, seed);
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

/* --- A card --- */

/* Graph paper under an instrument. */
static void draw_grid(Pen *pen, const Room *plot, double step, Rgba color, double width) {
	const double right = plot->x + plot->width, bottom = plot->y + plot->height;
	for (double x = plot->x + fmod(plot->width, step) / 2; x <= right + 0.01; x += step) pen_two(pen, x, plot->y, x, bottom, color, width);
	for (double y = plot->y + fmod(plot->height, step) / 2; y <= bottom + 0.01; y += step) pen_two(pen, plot->x, y, right, y, color, width);
}

typedef struct {
	double shorter, narrowest, type, thin; /* type is one size over the whole picture, and small enough for its smallest card */
} Sizes;

static void draw_card(Pen *pen, const ReadoutCard *card, int number, const Sizes *sizes) {
	const Maker *m = pen->m;
	const Readouts *own = &m->p->readouts;
	const double shorter = sizes->shorter, type = sizes->type, thin = sizes->thin, line = type * 1.7;
	const double gap = own->gap * shorter, pad = own->padding * shorter * part_way(0.45, 1, between(sizes->narrowest / shorter, 0, 1));
	const Inks inks = inks_of(m->p, card->ground, card->color_shift);
	const Room outer = card_room(m, (Room){card->x, card->y, card->width, card->height}, gap, own->deals_cards);
	if (outer.width < 8 || outer.height < 8) return;
	if (card->ground != CARD_PAPER) draw_card_ground(pen, &outer, inks.ground);
	const Room framed = room_inside(outer, card->ground != CARD_PAPER && own->frame != FRAMED_NONE ? pad * 0.5 : 0), inner = room_inside(framed, pad);
	draw_frame(pen, &framed, own->frame, &inks, thin, type * 1.1);
	if (inner.width < 6 || inner.height < 6) return;

	const Drawing *drawing = &DRAWINGS[card->instrument];
	const double seed = card->reading * 911 + own_place(card->id) * 7 + 13;
	const int across = letters_in(inner.width, type);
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
	pen->bend = bend_make(&bend, (Bends){own->wobble, own->stepped, own->twist, own->bulge, 0, 0}, &box, seed, thin) ? &bend : NULL;
	/* What lies under it is drawn the same, but for its words, which are said once. */
	pen->is_mute = true;
	if (own->overlap > 0) {
		const int other = (int)fmod(seed * 31 + 7, INSTRUMENTS - 1);
		Sheet over = sheet;
		over.seed += 401;
		over.inks.ink = over.inks.mid = inks.accent;
		over.inks = inks_faded(over.inks, own->overlap * 0.75);
		instrument_draw(other + (other >= card->instrument), over, facts);
	}
	for (int echo = (int)own->echo_count; echo > 0; echo--) {
		Sheet left_behind = sheet;
		left_behind.time -= echo * own->echo_step;
		left_behind.inks = inks_faded(inks, 0.62 * pow(1 - echo / (own->echo_count + 1), 1.3) + 0.05);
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
			pen_two(pen, room.x, y - line * 0.67, room.x + wide, y - line * 0.67, inks.faint, thin);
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
