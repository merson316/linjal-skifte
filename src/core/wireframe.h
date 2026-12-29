#ifndef WIREFRAME_H
#define WIREFRAME_H
#include "basics.h"

/* What only Wireframe goes by (WireframeSchema in Linjal's wireframe/wireframeSchema.ts). */
enum WireStyle { WIRE_SOLID, WIRE_NESTED, WIRE_SWARM, WIRE_PLANET, WIRE_RINGED, WIRE_KNOTTED, WIRE_VASES, WIRE_SHELLS, WIRE_LANDS, WIRE_RIPPLING, WIRE_WELL,
	WIRE_TUNNELS, WIRE_CITIES, WIRE_HYPERCUBES, WIRE_GYROSCOPE, WIRE_SPIRALS, WIRE_ROWS };
enum WireShape { WIRE_CUBE, WIRE_PYRAMID, WIRE_OCTAHEDRON, WIRE_DODECAHEDRON, WIRE_ICOSAHEDRON, WIRE_CRYSTAL, WIRE_GLOBE, WIRE_RING, WIRE_KNOT, WIRE_BAND,
	WIRE_VASE, WIRE_SHELL, WIRE_DISC, WIRE_SPIRAL, WIRE_FUNNEL, WIRE_TUNNEL, WIRE_LAND, WIRE_RIPPLES, WIRE_CITY, WIRE_HYPERCUBE, WIRE_SUN, WIRE_SHAPES };
enum WireColoring { WIRE_BY_THING, WIRE_BY_DEPTH, WIRE_BY_HEIGHT };
enum { MOST_WIRE_THINGS = 60 };

typedef struct {
	char id[ID_ROOM];
	int shape;
	double x, y, size, nearness, tilt, turn, roll, line_count, form, tallness, twist, color_number, spin;
} WireThing;

typedef struct {
	bool deals_things; /* the style and the seed put them in: then `things` aren't there */
	int colored_by, thing_count;
	double zoom, tilt, turn, perspective, line_width, outline_width, behind, fade, thinning, shade, light_angle, point_size, roundness, burst, melt, loss,
		echo_count, echo_strength, echo_turn, echo_shift, echo_angle, star_count, wear, shake, misprint, washed;
	WireThing things[MOST_WIRE_THINGS];
} Wireframe;

extern const WireThing USUAL_WIRE_THING;

#endif
