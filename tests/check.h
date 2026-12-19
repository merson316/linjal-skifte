#ifndef CHECK_H
#define CHECK_H
#include <stdio.h>

static int check_failures;

#define CHECK(x) \
	((x) ? (void)0 : (void)(check_failures++, printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x)))
#define CHECK_NEAR(a, b, by) \
	do { \
		double got_ = (a), want_ = (b); \
		if (got_ < want_ - (by) || got_ > want_ + (by)) { \
			check_failures++; \
			printf("FAIL %s:%d: %s is %g, not %g\n", __FILE__, __LINE__, #a, got_, want_); \
		} \
	} while (0)
#define CHECK_DONE() return check_failures != 0

#endif
