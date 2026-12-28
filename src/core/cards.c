#include <string.h>

#include "cards.h"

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

void lay_places(Room *places, int count, int layout, double aspect, double seed) {
	if (layout == LAID_BOARD) lay_board(places, count, aspect, seed);
	else lay_sheet(places, count, aspect, layout == LAID_STRIP);
}

int cards_dealt(const Pattern *p) { return p->count < 1 ? 1 : p->count > MOST_DEALT ? MOST_DEALT : p->count; }

/* Worked out just as Linjal does, to the last bit: how many of a thing fit in a room goes by it. */
Room card_room(const Maker *m, Room place, double gap, bool is_dealt) {
	Room outer = {(place.x - place.width / 2) * m->w + gap / 2, (place.y - place.height / 2) * m->h + gap / 2, place.width * m->w - gap, place.height * m->h - gap};
	if (is_dealt) {
		const bool left = place.x - place.width / 2 < 0.001, top = place.y - place.height / 2 < 0.001;
		const bool right = place.x + place.width / 2 > 0.999, bottom = place.y + place.height / 2 > 0.999;
		outer.x += left ? gap / 2 : 0, outer.y += top ? gap / 2 : 0;
		outer.width -= (left + right) * (gap / 2), outer.height -= (top + bottom) * (gap / 2);
	}
	return outer;
}

Room room_inside(Room room, double by) { return (Room){room.x + by, room.y + by, room.width - by * 2, room.height - by * 2}; }
int letters_in(double room, double size) { return (int)floor(room / (size * CHARACTER_WIDTH)); }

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

Inks inks_of(const Pattern *p, int ground, double color_shift) {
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
	const Rgba accent = accents[(int)color_shift % accent_count];
	const Rgba under = ground == CARD_PAPER ? paper : ground == CARD_INK ? ink : accent;
	const Rgba over = ground == CARD_PAPER || (ground == CARD_ACCENT && contrast_of(paper, accent) <= contrast_of(ink, accent)) ? ink : paper;
	/* An accent has to be seen on its own ground too: else the one that is, or the ink itself. On its own colour the other of
	 * the two inks stands out. */
	Rgba strong = over;
	if (ground == CARD_ACCENT) accents[0] = is_same(over, paper) ? ink : paper, accent_count = 1;
	for (int i = accent_count - (ground == CARD_ACCENT); i >= 0; i--) {
		const Rgba one = ground == CARD_ACCENT ? accents[0] : i ? accents[i - 1] : accent;
		if (contrast_of(one, under) >= 1.9) strong = one;
	}
	return (Inks){under, over, color_mix(under, over, 0.55), color_mix(under, over, 0.2), strong, color_mix(under, strong, 0.24)};
}

/* The same inks as they'd be left behind, `left` of the way still there. */
Inks inks_faded(Inks inks, double left) {
	Rgba *all[] = {&inks.ink, &inks.mid, &inks.faint, &inks.accent, &inks.tint};
	for (int i = 0; i < 5; i++) *all[i] = color_mix(inks.ground, *all[i], left);
	return inks;
}

/* --- A card --- */

void draw_card_ground(Pen *pen, const Room *room, Rgba color) {
	const double right = room->x + room->width, bottom = room->y + room->height;
	pen_area(pen, color);
	pen_outline(pen, (Vec[]){{room->x, room->y}, {right, room->y}, {right, bottom}, {room->x, bottom}}, 4);
}

bool bend_make(Bend *bend, Bends by, const Room *box, double seed, double thin) {
	if (by.wobble == 0 && by.stepped == 0 && by.twist == 0 && by.bulge == 0 && by.sliced == 0) return false;
	bend->by = by;
	bend->middle = (Vec){box->x + box->width / 2, box->y + box->height / 2};
	bend->reach = fmin(box->width, box->height) / 2;
	bend->step = by.stepped * bend->reach * 0.12 + thin * 0.01;
	Rng rng = rng_make(seed * 17 + 3);
	for (int i = 0; i < 5; i++) {
		const double angle = rng_next(&rng) * TAU, from = rng_next(&rng) * TAU, way = rng_next(&rng) * TAU, size = by.wobble * bend->reach * 0.075 / (i + 1);
		bend->shakes[i].often = (i + 1) * 2.4 / bend->reach, bend->shakes[i].from = from;
		bend->shakes[i].cos = cos(angle), bend->shakes[i].sin = sin(angle);
		bend->shakes[i].across = cos(way) * size, bend->shakes[i].down = sin(way) * size;
	}
	for (int i = 0; i < (int)by.slice_count; i++) bend->slices[i] = rng_next(&rng) * 2 - 1;
	return true;
}

void draw_frame(Pen *pen, const Room *room, int style, const Inks *inks, double thin, double unit) {
	const Vec corners[] = {{room->x, room->y}, {room->x + room->width, room->y}, {room->x + room->width, room->y + room->height}, {room->x, room->y + room->height}};
	if (style == FRAMED_LINE || style == FRAMED_BOTH) pen_line(pen, corners, 4, inks->faint, thin, 0, PEN_CLOSED);
	for (int i = 0; i < 4; i++) {
		const Vec at = corners[i];
		const double x = (i == 0 || i == 3 ? 1 : -1) * unit * 1.5, y = (i < 2 ? 1 : -1) * unit * 1.5, half = unit * 0.6;
		if (style == FRAMED_CORNERS || style == FRAMED_BOTH) pen_line(pen, (Vec[]){{at.x + x, at.y}, at, {at.x, at.y + y}}, 3, inks->ink, thin * 2, 0, 0);
		if (style != FRAMED_CROSSES) continue;
		pen_two(pen, at.x - half, at.y, at.x + half, at.y, inks->ink, thin * 1.4);
		pen_two(pen, at.x, at.y - half, at.x, at.y + half, inks->ink, thin * 1.4);
	}
	const int pieces = (int)fmax(js_round(room->width / (unit * 0.5) / 10), 1) * 10;
	for (int i = 0; style == FRAMED_RULER && i <= pieces; i++) {
		const double x = room->x + room->width * i / pieces, length = unit * (i % 10 == 0 ? 0.9 : i % 5 == 0 ? 0.6 : 0.32);
		const Rgba color = i % 10 == 0 ? inks->ink : inks->mid;
		pen_two(pen, x, corners[0].y, x, corners[0].y + length, color, thin);
		pen_two(pen, x, corners[2].y, x, corners[2].y - length, color, thin);
	}
}
