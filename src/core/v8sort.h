#ifndef V8SORT_H
#define V8SORT_H

/* Sorts as JavaScript's Array.sort does in Node 26 (V8 14.6), with the same comparisons in the
 * same order. Linjal shuffles by comparing at random, so that order decides the shuffle. Newer
 * Chrome sorts differently, and there the same seed gives other splinters. */
void v8_sort(int *items, int n, double (*compare)(void *ctx, int a, int b), void *ctx);

#endif
