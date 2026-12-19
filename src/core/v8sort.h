#ifndef V8SORT_H
#define V8SORT_H

/* Sorts as JavaScript's Array.sort does in Chrome and Node, with the same comparisons in the
 * same order. That matters because Linjal shuffles by comparing at random. */
void v8_sort(int *items, int n, double (*compare)(void *ctx, int a, int b), void *ctx);

#endif
