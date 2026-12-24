#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "core/num.h"

static void same(const char *text) {
	char *end, *wanted_end;
	double value = number_at(text, &end), wanted = strtod(text, &wanted_end);
	if (memcmp(&value, &wanted, sizeof value) || end != wanted_end) printf("%s: %.17g, not %.17g\n", text, value, wanted);
	CHECK(!memcmp(&value, &wanted, sizeof value) && end == wanted_end);
}

int main(void) {
	const char *some[] = {"0", "-0", "0.0", "1", "-1", ".5", "-.5", "5.", ".", "-", "", "x", "1e", "1e+", "1e3", "1E-3", "1.5.2", "24.7-5",
		"9007199254740993", "18446744073709551616", "0.1", "0.30000000000000004", "1e400", "1e-400", "123456789012345678901234567890",
		"0.00000000000000000000000001", "1.00000000000000000000000000", "1.2345678901234567e-7", "9.8765432109876543e-20", "1.7976931348623157e30", "9999999999999999999", "0.9999999999999999999", "00012.50"};
	for (size_t i = 0; i < sizeof some / sizeof *some; i++) same(some[i]);
	Rng rng = rng_make(1);
	for (int i = 0; i < 300000; i++) {
		char text[64];
		double size = i % 3 == 0 ? 1 : i % 3 == 1 ? 1e4 : 1e-5;
		snprintf(text, sizeof text, "%.*g", 1 + i % 20, (rng_next(&rng) + rng_next(&rng) / 4294967296.0 - 0.5) * size);
		same(text);
	}
	/* Halfway between two doubles, and next to it. */
	for (int i = 0; i < 20000; i++) {
		char text[64];
		unsigned long long whole = (1ull << 53) + 2 * (unsigned long long)(rng_next(&rng) * 4294967296.0) + 1;
		snprintf(text, sizeof text, "%llu.%s", whole, i % 3 == 0 ? "0" : i % 3 == 1 ? "001" : "000");
		same(text);
	}
	/* No size of anything: near is enough. */
	double least = number_at("2.2250738585072011e-308", NULL);
	CHECK(least > 2.22507385850720e-308 && least < 2.22507385850721e-308);
	CHECK_DONE();
}
