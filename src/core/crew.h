#ifndef CREW_H
#define CREW_H

/* Has `work` done by several threads at once, this one among them, and comes back when all are done: as many as there
 * are processors, but `most` at the most. It may be done by this one alone, so each takes what's left to do. */
void crew_work(void (*work)(void *with), void *with, int most);

#endif
