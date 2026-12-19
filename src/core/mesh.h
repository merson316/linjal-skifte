#ifndef MESH_H
#define MESH_H
#include "geom.h"
#include "pattern.h"

/* The cells of a mesh pattern (triangles to rays) filling a box from 0,0 to w,h. */
Polys mesh_cells(Arena *arena, const Pattern *pattern, double w, double h);

#endif
