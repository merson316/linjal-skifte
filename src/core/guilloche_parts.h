#ifndef GUILLOCHE_PARTS_H
#define GUILLOCHE_PARTS_H
#include "kinds.h"
#include "oneline_parts.h"

/* What a Guilloche's files share: what each design is made of (guilloche_designs.c), its lines as formulas and
 * the curves fitted to them (guilloche_lines.c), and where they're laid and what's drawn of them (guilloche.c). */

/* --- Designs --- */

/* A part's rings, its own or those its design makes: which they are among those in `*laces`. */
Span16 rosette_rings(Arena *arena, const Pattern *p, const LacePart *part, const Laces **laces);
/* `waves` of its own length along it. */
Span16 band_rings(Arena *arena, const Pattern *p, const LacePart *part, int waves, const Laces **laces);
/* And `courses` lines across it. */
Span16 field_rings(Arena *arena, const Pattern *p, const LacePart *part, int waves, double courses, const Laces **laces);

/* --- What lines are laid on --- */

enum LayOn { ON_DISK, ON_BORDER, ON_RIBBON, ON_FIELD };
typedef struct {
	enum LayOn on;
	bool closed;    /* it comes back round to where it started */
	bool stands;    /* the picture is tall: it lies on its longer side, stood on end */
	double width;   /* across it, or a disk's from its middle out */
	double length;  /* of all but a disk */
	double a, b, c, d, e, f; /* puts a disk, round 0,0 until then, on the page */
	Vec middle;
	double half_wide, half_tall, radius, flat_wide, flat_tall, quarter; /* of a border's middle line */
	double cos, sin; /* of a field */
	const Vec *corners; /* of a ribbon's line, with one more at either end */
	int pieces;
	const double *lengths, *speeds; /* up to and at each of many places along it */
} Lay;
/* Where `u` 0 to 1 once along it and `v` 0 to 1 across it is (guilloche.c). */
Vec lay_at(const Lay *lay, double u, double v);
double lay_length(const Lay *lay, double v);

/* --- Lines --- */

typedef struct {
	double spacing, line_width; /* how far apart lines lie, and how wide they are */
	double flow;
	int ink_count;              /* that lines take in turn: as many of each, so the ring stays even */
	double loop, swell, relief;
} Weaving;

/* A ring's weave, ready to be traced. */
typedef struct {
	const Lay *lay;
	const Laces *laces;
	const LineRing *ring;
	const LineWeave *weave;
	double swell, relief;
	double shift_by;           /* how far a band's lines have gone along it */
	double gone, turned;       /* how far the ring has gone, and how far round a disk its lines are turned for it */
	double wave_count, curl, pad, swing, apart, going, flow;
	int count;                 /* of its lines; some rays aren't there */
	int parts, each;           /* alike parts that a line falls into, and how many points it has to a wave */
	double points;             /* of all of them */
} Woven;
Woven woven_make(const Laces *laces, const LineRing *ring, const LineWeave *weave, const Lay *lay, const Weaving *weaving);

/* A line of curves between points, on the page. */
typedef struct {
	Vec at, into, out; /* the handles before and after it, from it */
	double share;      /* of the line's width that it has there */
} LacePoint;
typedef struct {
	LacePoint *points;
	int count;
	bool closed, straight, has_shares;
} LaceLine;
/* False if there isn't one. */
bool woven_line(Arena *arena, const Woven *woven, int number, LaceLine *line);
/* What a ring reaches to at its inner or its outer edge, `grown` further across. */
LaceLine edge_line(Arena *arena, const Laces *laces, const LineRing *ring, int side, const Lay *lay, double gone, double relief, double grown);

#endif
