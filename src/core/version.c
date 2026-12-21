#include "version.h"

#include <string.h>

#define DAY 86400
#define PARTS 3

/* Two or three numbers of up to four digits, with points between, and nothing else. */
static bool parts_of(const char *text, int parts[PARTS]) {
	int count = 0;
	memset(parts, 0, PARTS * sizeof *parts);
	for (;; text++) {
		int digits = 0;
		for (; *text >= '0' && *text <= '9'; text++, digits++) {
			if (digits == 4) return false;
			parts[count] = parts[count] * 10 + (*text - '0');
		}
		if (!digits) return false;
		count++;
		if (!*text) return count > 1;
		if (*text != '.' || count == PARTS) return false;
	}
}

bool version_of_release(const char *address, char version[VERSION_ROOM]) {
	static const char site[] = "https://github.com/", before[] = "/releases/tag/v";
	int parts[PARTS];
	if (strncmp(address, site, sizeof site - 1) != 0) return false;
	const char *found = strstr(address, before);
	if (!found) return false;
	found += sizeof before - 1;
	if (strlen(found) >= VERSION_ROOM || !parts_of(found, parts)) return false;
	strcpy(version, found);
	return true;
}

bool version_is_newer(const char *version, const char *than) {
	int a[PARTS], b[PARTS];
	if (!parts_of(version, a) || !parts_of(than, b)) return false;
	for (int i = 0; i < PARTS; i++)
		if (a[i] != b[i]) return a[i] > b[i];
	return false;
}

bool version_check_due(int64_t last, int64_t now) { return now < last || now - last >= 7 * DAY; }

int64_t version_check_failed(int64_t now) { return now - 6 * DAY; }
