#include "core/version.h"

#include <string.h>

#include "check.h"

#define RELEASES "https://github.com/merson316/linjal-skifte/releases/"

static bool gives(const char *address, const char *wanted) {
	char version[VERSION_ROOM] = "?";
	bool read = version_of_release(address, version);
	return wanted ? read && strcmp(version, wanted) == 0 : !read;
}

int main(void) {
	CHECK(gives(RELEASES "tag/v1.4", "1.4"));
	CHECK(gives(RELEASES "tag/v1.3.1", "1.3.1"));
	CHECK(gives("https://github.com/someone/skifte/releases/tag/v12.0", "12.0")); /* moved, and followed there */
	/* No release, another site, or a name that isn't just a version. */
	CHECK(gives(RELEASES "latest", NULL));
	CHECK(gives(RELEASES, NULL));
	CHECK(gives("https://example.com/a/b/releases/tag/v9.0", NULL));
	CHECK(gives("https://github.com.example.com/a/b/releases/tag/v9.0", NULL));
	CHECK(gives("http://github.com/a/b/releases/tag/v9.0", NULL));
	CHECK(gives(RELEASES "tag/v1.4-beta", NULL));
	CHECK(gives(RELEASES "tag/v", NULL));
	CHECK(gives(RELEASES "tag/v1.", NULL));
	CHECK(gives(RELEASES "tag/v1.2.3.4", NULL));
	CHECK(gives(RELEASES "tag/v1.99999", NULL));
	CHECK(gives("", NULL));

	CHECK(version_is_newer("1.4", "1.3"));
	CHECK(version_is_newer("1.10", "1.9"));
	CHECK(version_is_newer("2.0", "1.12"));
	CHECK(version_is_newer("1.3.1", "1.3"));
	CHECK(!version_is_newer("1.3", "1.3"));
	CHECK(!version_is_newer("1.3.0", "1.3"));
	CHECK(!version_is_newer("1.2", "1.3"));
	CHECK(!version_is_newer("1.3", "1.3.1"));
	CHECK(!version_is_newer("", "1.3"));
	CHECK(!version_is_newer("newest", "1.3"));

	const int64_t now = 1800000000, day = 86400;
	CHECK(!version_check_due(now, now));
	CHECK(!version_check_due(now - 7 * day + 1, now));
	CHECK(version_check_due(now - 7 * day, now));
	CHECK(version_check_due(now + day, now)); /* the clock went back */
	/* One that failed is tried again in a day, not a week. */
	CHECK(!version_check_due(version_check_failed(now), now + day - 1));
	CHECK(version_check_due(version_check_failed(now), now + day));
	CHECK_DONE();
}
