#include "scanlines_parts.h"

/* What a seed puts on the screen of each style of Scanlines, from Linjal's patternScanlinesLook.ts. Each picture is
 * told a setting at a time, in the order that its throws are drawn in. */

enum { /* what a step does */
	END, /* of what's on one screen */
	SHOW,    /* one more picture, of the kind `low` */
	STARS,   /* the stars that were thrown first */
	OFTEN,   /* what follows is only there this often, in thousandths */
	IF_ACCENT, /* or only where an accent was thrown */
	ACCENT,  /* the picture is in it */
	LETTER,  /* throws one */
	/* The rest come to a number, and give it to a setting or hold it. */
	SET, PART, THROWN, WHOLE, /* `low` itself or in thousandths; between the two in thousandths, or a whole number */
	PICK     /* one of the last `low` that are held */
};
enum { /* the settings, in their order in a ScreenPicture from its x */
	X, Y, SIZE, STRETCH, ANGLE, COUNT, THICK, STRENGTH, FADE, HOUR, MINUTE, PACE,
	INKS, /* as digits: 12 is the first two */
	HELD
};
_Static_assert(offsetof(ScreenPicture, pace) == offsetof(ScreenPicture, x) + PACE * sizeof(double), "they're in this order");

typedef struct {
	uint8_t does, to;
	int16_t low, high;
} Step;

#define SHOW(kind) {SHOW, 0, SHOWN_##kind, 0}
#define DOES(what) {what, 0, 0, 0}
#define SET(to, value) {SET, to, value, 0}
#define PART(to, value) {PART, to, value, 0}
#define THROWN(to, low, high) {THROWN, to, low, high}
#define WHOLE(to, low, high) {WHOLE, to, low, high}
#define PICK(to, count) {PICK, to, count, 0}
#define OFTEN(share) {OFTEN, 0, share, 0}
#define EITHER_SIDE(low, high) THROWN(HELD, low, high), THROWN(HELD, 1000 - (high), 1000 - (low)), PICK(X, 2)
/* A clock left on: what a screen shows when there's nothing else. */
#define CLOCK SHOW(CLOCK), THROWN(SIZE, 340, 420), WHOLE(HOUR, 0, 23), WHOLE(MINUTE, 0, 59)
#define NEXT DOES(END)

static const Step CLOSEUP[] = { /* one thing as large as the screen, `place` and all */
	SHOW(CROSS), THROWN(SIZE, 820, 1250), THROWN(THICK, 500, 800), SET(HELD, 0), SET(HELD, 45), SET(HELD, 45), WHOLE(HELD, 18, 40), PICK(ANGLE, 4), NEXT,
	SHOW(LETTER), THROWN(SIZE, 1350, 1700), DOES(LETTER), NEXT,
	SHOW(HEART), THROWN(SIZE, 780, 950), NEXT,
	SHOW(STAR), THROWN(SIZE, 950, 1250), WHOLE(COUNT, 4, 6), THROWN(THICK, 300, 500), NEXT,
	SHOW(RING), THROWN(SIZE, 850, 1200), THROWN(THICK, 450, 750), NEXT,
	SHOW(POLYGON), SET(COUNT, 3), THROWN(SIZE, 950, 1200), SET(HELD, 1), THROWN(HELD, 360, 500), PICK(THICK, 2), NEXT,
	SHOW(SLASHES), PART(SIZE, 1100), PART(STRETCH, 1900), WHOLE(COUNT, 5, 8), SET(HELD, 28), SET(HELD, -28), SET(HELD, 40), PICK(ANGLE, 3), NEXT,
	SHOW(BALL), THROWN(SIZE, 850, 1100), NEXT,
}, BEHIND[] = {
	SHOW(WAVES), SET(SIZE, 1), WHOLE(COUNT, 2, 4), THROWN(STRENGTH, 240, 420), THROWN(THICK, 500, 800), WHOLE(ANGLE, -30, 30), OFTEN(600),
	SET(HELD, 12), SET(HELD, 23), SET(HELD, 13), PICK(INKS, 3), NEXT,
}, DOTTED[] = { /* a view far out */
	DOES(STARS), SHOW(BALL), THROWN(SIZE, 680, 920), THROWN(X, 400, 600), THROWN(Y, 460, 560),
	SHOW(BALL), THROWN(SIZE, 120, 240), EITHER_SIDE(160, 240), THROWN(Y, 200, 360), DOES(ACCENT), NEXT,
	SHOW(RAMP), PART(SIZE, 1050), SET(COUNT, 1), PART(THICK, 220), PART(Y, 420), PART(STRENGTH, 420),
	SHOW(SUN), THROWN(SIZE, 500, 720), THROWN(Y, 420, 500), THROWN(X, 340, 660), WHOLE(COUNT, 5, 8), DOES(ACCENT),
	SHOW(HILLS), THROWN(Y, 740, 840), THROWN(SIZE, 400, 560), WHOLE(COUNT, 2, 3), THROWN(THICK, 200, 500), NEXT,
	DOES(STARS), WHOLE(COUNT, 5, 9),
	SHOW(MOON), THROWN(SIZE, 360, 560), EITHER_SIDE(240, 360), THROWN(Y, 300, 400), THROWN(THICK, 100, 500), WHOLE(ANGLE, -40, 10), DOES(ACCENT),
	SHOW(HILLS), THROWN(Y, 720, 800), THROWN(SIZE, 440, 660), WHOLE(COUNT, 3, 4), THROWN(THICK, 300, 600), NEXT,
	SHOW(WAVES), THROWN(SIZE, 900, 1200), WHOLE(COUNT, 3, 7), WHOLE(ANGLE, -50, 50), THROWN(THICK, 600, 1000), DOES(IF_ACCENT),
	SHOW(RING), THROWN(SIZE, 600, 800), PART(THICK, 300), SET(STRENGTH, -1), NEXT,
	SHOW(SPIRAL), THROWN(SIZE, 1000, 1700), WHOLE(COUNT, 1, 3), THROWN(THICK, 400, 700), THROWN(X, 350, 650), NEXT,
	DOES(STARS), WHOLE(COUNT, 4, 8), CLOCK, PART(Y, 420), PART(HELD, 800), PART(HELD, -800), SET(HELD, 0), PICK(FADE, 3), DOES(ACCENT),
	SHOW(HILLS), PART(Y, 840), PART(SIZE, 400), SET(COUNT, 2), PART(THICK, 400), NEXT,
}, WIRED[] = { /* lines of light, a row high */
	SHOW(BOXES), THROWN(SIZE, 860, 1000), THROWN(STRETCH, 1500, 1750), SET(HELD, 9), SET(HELD, 12), SET(HELD, 16), SET(HELD, 16), SET(HELD, 20),
	SET(HELD, 25), PICK(COUNT, 6), WHOLE(ANGLE, 12, 78), PART(Y, 560), OFTEN(700),
	SHOW(MOON), THROWN(SIZE, 120, 200), EITHER_SIDE(100, 200), THROWN(Y, 140, 260), SET(INKS, 3), NEXT,
	SHOW(STARS), PART(SIZE, 2200), WHOLE(COUNT, 3, 6), PART(THICK, 50),
	SHOW(GLOBE), THROWN(SIZE, 740, 920), WHOLE(COUNT, 6, 9), WHOLE(ANGLE, -24, 24), THROWN(X, 420, 580), NEXT,
	SHOW(STARS), SET(SIZE, 2), WHOLE(COUNT, 2, 4), PART(Y, 300), SET(THICK, 0),
	SHOW(SUN), THROWN(SIZE, 520, 720), THROWN(Y, 380, 460), WHOLE(COUNT, 6, 9), SET(INKS, 3),
	SHOW(FLOOR), THROWN(Y, 600, 680), PART(SIZE, 1500), WHOLE(COUNT, 9, 14), NEXT,
	SHOW(TUNNEL), THROWN(SIZE, 1500, 2000), THROWN(STRETCH, 1200, 1700), WHOLE(COUNT, 8, 14), PART(HELD, 500), THROWN(HELD, 600, 1000),
	THROWN(HELD, 0, 400), PICK(THICK, 3), THROWN(X, 400, 600), NEXT,
	SHOW(GRID), PART(SIZE, 860), PART(STRETCH, 1620), SET(COUNT, 8), PART(STRENGTH, 300), SET(THICK, 0), SET(PACE, 0),
	SHOW(TRACE), THROWN(SIZE, 600, 780), THROWN(STRETCH, 1700, 2200), WHOLE(COUNT, 5, 11), PART(THICK, 700),
	SHOW(TRACE), THROWN(SIZE, 300, 500), THROWN(STRETCH, 1800, 2300), WHOLE(COUNT, 3, 7), PART(STRENGTH, 700), SET(PACE, 2), SET(INKS, 3), NEXT,
	SHOW(BOXES), SET(COUNT, 1), THROWN(SIZE, 700, 840), WHOLE(ANGLE, 15, 60), PART(THICK, 800),
	SHOW(BOXES), SET(COUNT, 1), THROWN(SIZE, 260, 360), WHOLE(ANGLE, 15, 60), SET(INKS, 3), SET(PACE, -2), NEXT,
}, MIXED[] = { /* lights that lie over each other */
	SHOW(SUN), THROWN(SIZE, 660, 840), THROWN(Y, 400, 480), WHOLE(COUNT, 4, 6), SET(HELD, 1), SET(HELD, 1), SET(HELD, 13), SET(HELD, 0), PICK(INKS, 4),
	SHOW(HILLS), THROWN(Y, 780, 860), THROWN(SIZE, 400, 600), SET(COUNT, 1), THROWN(THICK, 800, 1000), SET(INKS, 23), NEXT,
	SHOW(WAVES), SET(SIZE, 1), WHOLE(COUNT, 3, 5), WHOLE(ANGLE, -40, 40), THROWN(THICK, 500, 900), SET(INKS, 12),
	SHOW(WAVES), PART(SIZE, 1200), WHOLE(COUNT, 2, 4), WHOLE(ANGLE, 20, 90), THROWN(THICK, 400, 800), SET(INKS, 3), SET(PACE, -1), NEXT,
	SHOW(SPIRAL), THROWN(SIZE, 1100, 1800), WHOLE(COUNT, 2, 3), SET(HELD, 12), SET(HELD, 23), SET(HELD, 13), SET(HELD, 0), PICK(INKS, 4),
	SHOW(BALL), THROWN(SIZE, 300, 440), SET(INKS, 1), NEXT,
}, ROLLED[] = { /* a picture on its way down the screen */
	SHOW(WAVES), THROWN(SIZE, 900, 1100), WHOLE(COUNT, 3, 6), WHOLE(ANGLE, -70, 70), THROWN(THICK, 500, 900), NEXT,
	CLOCK, NEXT,
	SHOW(BALL), THROWN(SIZE, 740, 920), THROWN(X, 400, 600), PART(THICK, 300), NEXT,
	SHOW(TUNNEL), THROWN(SIZE, 1400, 1800), PART(STRETCH, 1400), WHOLE(COUNT, 5, 8), THROWN(THICK, 500, 1000), NEXT,
}, TORN[] = { /* one that doesn't quite come through */
	SHOW(BARS), PART(SIZE, 1050), SET(STRETCH, 3), SET(COUNT, 8), PART(STRENGTH, 950), SET(INKS, 0), OFTEN(500),
	SHOW(RING), THROWN(SIZE, 600, 800), PART(THICK, 200), PART(STRENGTH, -900), SET(INKS, 0), NEXT,
	SHOW(CROSS), THROWN(SIZE, 800, 950), THROWN(THICK, 500, 800), SET(ANGLE, 45), NEXT,
	SHOW(SUN), THROWN(SIZE, 760, 920), WHOLE(COUNT, 5, 8), NEXT,
	SHOW(HEART), THROWN(SIZE, 760, 900), NEXT,
};

typedef struct {
	Rng rng;
	ScreenPicture *dealt;
	int count;
	ScreenPicture usual, stars; /* what each starts as, and the stars that were thrown first */
	bool has_accent;
} Dealer;

static double thousandths(Rng *rng, double low, double high) { return js_round((low + rng_next(rng) * (high - low)) * 1000) / 1000; }
static double whole(Rng *rng, int low, int high) { return floor(low + rng_next(rng) * (high - low + 1)); }

static void ink(ScreenPicture *picture, int digits) {
	picture->ink_count = 0;
	if (digits > 9) picture->inks[picture->ink_count++] = (uint8_t)(digits / 10);
	if (digits) picture->inks[picture->ink_count++] = (uint8_t)(digits % 10);
}

/* Two of three colours' light at once, which is bright where one alone would be dim. */
static int two_inks(Rng *rng) { return (const uint8_t[]){12, 23, 13}[(int)(rng_next(rng) * 3)]; }

static void show(Dealer *d, const ScreenPicture *what) {
	ScreenPicture *picture = &d->dealt[d->count++];
	*picture = *what;
	picture->id[1] = (char)('0' + d->count);
}

/* Puts on the screen what one of a style's lists says, the `scene`th. */
static void deal(Dealer *d, const Step *step, int scene) {
	static const char LETTERS[] = "ABCDEFGHJKLMNOPQRSTUVWXYZ0123456789";
	for (; scene; step++) scene -= step->does == END;
	double held[6], value;
	int holds = 0;
	for (; step->does != END; step++) {
		ScreenPicture *last = d->count ? &d->dealt[d->count - 1] : NULL;
		switch (step->does) {
		case SHOW:
			show(d, &d->usual);
			d->dealt[d->count - 1].kind = (enum Shown)step->low;
			continue;
		case STARS: show(d, &d->stars); continue;
		case OFTEN:
			if (rng_next(&d->rng) >= step->low / 1000.0) return;
			continue;
		case IF_ACCENT:
			if (!d->has_accent) return;
			continue;
		case ACCENT: ink(last, d->has_accent ? 3 : 0); continue;
		case LETTER: last->letter = LETTERS[(int)(rng_next(&d->rng) * (sizeof LETTERS - 1))]; continue;
		case SET: value = step->low; break;
		case PART: value = step->low / 1000.0; break;
		case THROWN: value = thousandths(&d->rng, step->low / 1000.0, step->high / 1000.0); break;
		case WHOLE: value = whole(&d->rng, step->low, step->high); break;
		default:
			holds -= step->low;
			value = held[holds + (int)(rng_next(&d->rng) * step->low)];
		}
		if (step->to == HELD) held[holds++] = value;
		else if (step->to == INKS) ink(last, (int)value);
		else (&last->x)[step->to] = value;
	}
}

/* Three lights that overlap in the middle, each its own colour where they don't. */
static void deal_lights(Dealer *d) {
	Rng *rng = &d->rng;
	const enum Shown what = (const enum Shown[]){SHOWN_BALL, SHOWN_RING, SHOWN_POLYGON, SHOWN_BALL}[(int)(rng_next(rng) * 4)];
	const double turn = whole(rng, 0, 119), apart = thousandths(rng, 0.19, 0.25);
	for (int i = 0; i < 3; i++) {
		const double angle = (turn + i * 120) / 180 * M_PI;
		show(d, &d->usual);
		ScreenPicture *light = &d->dealt[i];
		light->kind = what == SHOWN_BALL ? SHOWN_POLYGON : what;
		light->count = what == SHOWN_POLYGON ? 3 : 40; /* of so many corners it's round */
		light->thickness = what == SHOWN_RING ? 0.5 : 1;
		light->size = thousandths(rng, 0.7, 0.8);
		light->x = js_round((0.5 + cos(angle) * apart * 0.62) * 1000) / 1000;
		light->y = js_round((0.5 + sin(angle) * apart) * 1000) / 1000;
		if (what == SHOWN_POLYGON) light->angle = whole(rng, 0, 120);
		ink(light, i + 1);
		light->adds_light = true;
	}
}

int scanlines_deal(const Pattern *p, ScreenPicture dealt[MOST_DEALT]) {
	Dealer d = {.rng = rng_make(p->seed * 7919.0 + 47), .dealt = dealt, .usual = scanlines_picture()};
	Rng *rng = &d.rng;
	switch (p->variant) {
	case SCANLINES_DOTS:
		d.has_accent = rng_next(rng) < 0.55;
		d.stars = d.usual;
		d.stars.kind = SHOWN_STARS;
		d.stars.size = 2;
		d.stars.count = whole(rng, 3, 7);
		d.stars.thickness = thousandths(rng, 0, 0.15);
		d.stars.x = thousandths(rng, 0.3, 0.7);
		d.stars.y = thousandths(rng, 0.35, 0.6);
		deal(&d, DOTTED, (int)(rng_next(rng) * 6));
		break;
	case SCANLINES_WIREFRAME: deal(&d, WIRED, (int)(rng_next(rng) * 6)); break;
	case SCANLINES_SLOT:
		if (rng_next(rng) < 0.45) deal(&d, MIXED, (int)(rng_next(rng) * 3));
		else deal_lights(&d);
		break;
	case SCANLINES_ROLLING:
	case SCANLINES_TORN:
		if (rng_next(rng) < 0.4) ink(&d.usual, two_inks(rng));
		deal(&d, p->variant == SCANLINES_TORN ? TORN : ROLLED, (int)(rng_next(rng) * 4));
		break;
	default: {
		const ScreenPicture usual = d.usual;
		if (rng_next(rng) < 0.3) ink(&d.usual, two_inks(rng));
		d.usual.x = thousandths(rng, 0.42, 0.58);
		d.usual.y = thousandths(rng, 0.46, 0.54);
		deal(&d, CLOSEUP, (int)(rng_next(rng) * 8));
		/* Behind something in fewer colours, more of them would be all that's seen. */
		if (d.usual.ink_count || rng_next(rng) >= 0.5) break;
		const ScreenPicture large = dealt[0];
		d.usual = usual;
		d.count = 0;
		deal(&d, BEHIND, 0);
		show(&d, &large);
	}
	}
	return d.count;
}
