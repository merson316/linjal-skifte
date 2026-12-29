#include <math.h>

#include "kinds.h"
#include "own.h"

/* What Readouts is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "readouts.";

/* In the order that Linjal's schema has them in. */
#define HELD Readouts
static const Own SETTINGS[] = {
	PLAIN("gap", gap, 0, 0.2),
	PLAIN("padding", padding, 0, 0.2),
	PLAIN("captions", captions, 0, 1),
	PLAIN("textSize", text_size, 0.4, 4),
	PLAIN("numberSize", number_size, 0, 1),
	{"lineWeight", offsetof(Readouts, line_weight), 0.2, 8, 90, 130, 1, 100, 1, false},
	PLAIN("detail", detail, 0, 1),
	PLAIN("zoom", zoom, 0.2, 4),
	PLAIN("accentShare", accent_share, 0, 1),
	PLAIN("mixedGrounds", mixed_grounds, 0, 1),
	PLAIN("gridStrength", grid_strength, 0, 1),
	WHOLE("echoCount", echo_count, 0, 12),
	{"echoStep", offsetof(Readouts, echo_step), 0.002, 0.25, 1, 3, 0.1, 100, 1, false},
	PLAIN("overlap", overlap, 0, 1),
	PLAIN("wobble", wobble, 0, 1),
	PLAIN("stepped", stepped, 0, 1),
	PLAIN("twist", twist, -2, 2),
	PLAIN("bulge", bulge, -1, 1),
	PLAIN("glowStrength", glow_strength, 0, 2),
};
#undef HELD
#define HELD ReadoutCard
static const Own CARD[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("width", width, 0.03, 2),
	PLAIN("height", height, 0.03, 2),
	WHOLE("reading", reading, 0, 999),
	WHOLE("colorShift", color_shift, 0, 5),
	WHOLE("pace", pace, -8, 8),
};
#undef HELD
static const OwnGroup OWN = GROUP(SETTINGS), OWN_CARD = GROUP(CARD);

static const char *const NAMES[] = {"mixed", "field", "trace", "sweep", "merge", "lattice", "punch", "strata", "aperture", "orbits", "spectrum",
	"globe", "figure", "drum", "phases", "sky", "seedhead", "lens", "pendulum", "dial", "wake", "coil", "cube", "gauges", "relief"};
const char *const CARD_FRAMES[] = {"corners", "line", "both", "ruler", "crosses", "none"}, *const CARD_GROUNDS[] = {"paper", "ink", "accent"};
static const OwnList CARDS = {"cards", offsetof(Readouts, cards), offsetof(Readouts, card_count), sizeof(ReadoutCard), MOST_CARDS, &USUAL_CARD,
	GROUP(CARD), "instrument", offsetof(ReadoutCard, instrument), &NAMES[1], INSTRUMENTS, 0, NULL};

const ReadoutCard USUAL_CARD = {.instrument = READ_TRACE, .x = 0.5, .y = 0.5, .width = 0.5, .height = 0.5, .pace = 1};

Readouts readouts_default(void) {
	return (Readouts){.deals_cards = true, .gap = 0.03, .padding = 0.03, .captions = 1, .text_size = 1, .line_weight = 1, .detail = 0.5, .zoom = 1,
		.accent_share = 0.25, .echo_step = 0.02};
}

/* The paper, what's written on it, and the accents. */
static const uint32_t OWN_SETS[12][6] = {
	{0xefede6, 0x1c1c1a, 0xe4472b},                     /* Lab notebook */
	{0x111214, 0xe9e6dd, 0xff9d2e},                     /* Night bench */
	{0xe4e8e6, 0x22302f, 0x2456e0, 0xe4472b},           /* Tracing paper */
	{0x26343c, 0xdbe7ea, 0x7fe0d0},                     /* Slate board */
	{0x0c0e12, 0xdfe5ea, 0xc6ff3d, 0xff5a3c, 0x58b8ff}, /* Signal room */
	{0xe6d5b0, 0x2b2418, 0xb3361e},                     /* Manila folder */
	{0x143a8c, 0xe8efff, 0xffd45e},                     /* Deep blueprint */
	{0xd5e8dc, 0x14352b, 0xf0573c},                     /* Mint report */
	{0xf1d9d4, 0x3a1220, 0xc21f4a},                     /* Rose index */
	{0xf6f5f2, 0x111111},                               /* Plain proof */
	{0x0d0d0d, 0xf1efe9},                               /* Plain negative */
	{0xf0522a, 0x1a0d08, 0xfff1df},                     /* Orange cover */
};

static double rounded(double x) { return js_round(x * 10000) / 10000 + 0.0; }

/* One card or many, on quiet paper most of the time, and at most one thing out of the ordinary. */
void readouts_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	static const uint8_t FRAMES[] = {FRAMED_CORNERS, FRAMED_CORNERS, FRAMED_BOTH, FRAMED_LINE, FRAMED_RULER, FRAMED_CROSSES, FRAMED_NONE};
	Readouts *r = &p->readouts;
	throw_group(thrown, &OWN, r);
	double t[10];
	for (int i = 0; i < 10; i++) t[i] = rng_next(rng);
	const double layout = t[0], framed = t[3], much = t[5], detail = t[6], turned = t[7], large = t[8], grid = t[9];
	const bool single = layout < 0.3;
	p->variant = single ? V_SINGLE_CARD : layout < 0.42 ? V_CARD_STRIP : layout < 0.72 ? V_CARD_SHEET : V_CARD_BOARD;
	p->count = single ? 1 : p->variant == V_CARD_STRIP ? 3 : 4 + (int)(much * (p->variant == V_CARD_SHEET ? 9 : 6));
	if (t[2] < 0.95 && !in_set) wear_own(p, OWN_SETS[pick_by(t[1], 12)]);
	r->frame = FRAMES[pick_by(framed, sizeof FRAMES)];
	r->gap = single ? 0.09 : rounded(0.02 + framed * 0.03);
	r->detail = rounded(0.3 + detail * 0.5);
	r->accent_share = rounded(0.12 + detail * 0.25);
	if (!single && turned < 0.4) r->mixed_grounds = rounded(0.15 + turned);
	if (large < 0.3) r->number_size = rounded(0.5 + large);
	if (grid < 0.25) r->grid_strength = rounded(0.3 + grid * 2);
	switch (t[4] < 0.45 ? pick_by(t[4] / 0.45, 8) : -1) {
	case 0: r->echo_count = 2 + floor(much * 7), r->echo_step = rounded(0.008 + much * 0.02); break;
	case 1: r->overlap = rounded(0.3 + much * 0.5); break;
	case 2: r->wobble = rounded(0.15 + much * 0.5); break;
	case 3: r->stepped = rounded(0.2 + much * 0.6); break;
	case 4: r->twist = rounded((much < 0.5 ? -1 : 1) * (0.3 + much * 0.6)); break;
	case 5: r->bulge = rounded(0.4 + much * 0.6); break;
	case 6: r->zoom = rounded(1.3 + much); break;
	case 7: r->glow_strength = rounded(0.4 + much * 0.8); break;
	default: break;
	}
}

enum LinkRead readouts_from(const Members *top, Pattern *p) {
	Reader at;
	Members m;
	Readouts *r = &p->readouts;
	if (!member(top, "readouts", &at)) return LINK_READ;
	if (!read_object(&at, &m) || !flag_of(&m, "dealsCards", &r->deals_cards) || !own_of(&m, &OWN, r)) return LINK_NOT;
	enum LinkRead read = name_of(&m, "instrument", NAMES, INSTRUMENTS + 1, &r->instrument);
	if (read == LINK_READ) read = name_of(&m, "frame", CARD_FRAMES, 6, &r->frame);
	if (read == LINK_READ) read = lists_from(&m, &CARDS, 1, r);
	if (read == LINK_READ) read = list_choice_from(&m, &CARDS, r, "ground", offsetof(ReadoutCard, ground), CARD_GROUNDS, 3);
	/* Cards lying on each other, each with its echoes, may cover the picture so many times that it'd take minutes. */
	double covered = 0;
	for (int i = 0; i < r->card_count && !r->deals_cards; i++) covered += fmin(r->cards[i].width, 1) * fmin(r->cards[i].height, 1) * (1 + r->echo_count);
	return read == LINK_READ && covered > MOST_COVERED ? LINK_OTHER : read;
}

void readouts_put(Writer *w, const Pattern *p) {
	const Readouts *r = &p->readouts;
	put(w, ",\"readouts\":{\"dealsCards\":%s,\"cards\":[", r->deals_cards ? "true" : "false");
	for (int i = 0; i < r->card_count; i++) {
		const ReadoutCard *card = &r->cards[i];
		put(w, "%s{\"id\":\"%s\",\"instrument\":\"%s\",\"ground\":\"%s\"", i ? "," : "", card->id, NAMES[card->instrument + 1], CARD_GROUNDS[card->ground]);
		put_own(w, &OWN_CARD, card, ",");
		put(w, "}");
	}
	put(w, "],\"instrument\":\"%s\",\"frame\":\"%s\"", NAMES[r->instrument], CARD_FRAMES[r->frame]);
	put_own(w, &OWN, r, ",");
	put(w, "}");
}
