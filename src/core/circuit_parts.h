#ifndef CIRCUIT_PARTS_H
#define CIRCUIT_PARTS_H
#include "cards.h"

/* How the traces of a Circuit board run, as Linjal's patternCircuitRoutes.ts. */

typedef struct {
	int count;
	const int8_t (*steps)[2]; /* that a trace can take from a place, going round */
	Vec down;                 /* where a step of 0, 1 leads, in places; one of 1, 0 leads to 1, 0 */
} Lattice;
extern const Lattice LATTICES[3];

/* A place, which step a trace sets off with from there, and the chip or bundle it belongs to. */
typedef struct {
	int column, row, heading, owner;
} Start;

typedef struct {
	const int16_t (*places)[2];
	int count, owner;
	double share; /* a number of its own, for what's dealt to it */
	bool is_from_chip;
} Route;

typedef struct {
	const Lattice *lattice;
	int columns, rows, start_count;
	const Start *starts;
	double fullness, longest, straightness, togetherness, windings, seed;
	/* Which way traces are drawn at a place, and how strongly. NULL for no way. */
	Vec (*pull)(const void *of, int column, int row);
	const void *of;
} RouteWants;

/* `taken` holds a place for each of the board, and says at first which can't be used. */
Route *routes_of(Arena *arena, const RouteWants *wants, uint8_t *taken, int *count);
int step_towards(const Lattice *lattice, Vec way); /* the step that leads closest to it */

/* What Metro takes from it too: a line whose corners are cut off by up to `reach` with a curve in short pieces, how long one is, and the part
 * from one length along it to another, or nothing where that's off its ends. */
void line_rounded(Maker *m, const Path *line, double reach, int pieces, Path *out);
double line_length(const Path *line);
void line_part(Maker *m, const Path *line, double from, double to, Path *part);

/* What's drawn, melted and swollen as if by heat. */
typedef struct {
	double melt, bulge, unit, drift, reach;
	Vec middle;
	Noise melts[2];
} Bending;
Bending bending_make(Maker *m, double melt, double bulge, double unit, double time);
Vec bending_at(const Bending *by, Vec at);

#endif
