#ifndef LINK_PARTS_H
#define LINK_PARTS_H
#include "link.h"
#include "own.h"

/* Reading and writing the text of a link. Only for link.c and the kinds' own files. */

#define KEYS_MOST 64
#define NAME_ROOM 24 /* longer names are cut short, so none that's asked for may be */

typedef struct {
	const char *at;
	int depth;
} Reader;

/* An object's members: their names, and where their values start. */
typedef struct {
	char names[KEYS_MOST][NAME_ROOM];
	const char *values[KEYS_MOST];
	int count;
} Members;

bool next_is(Reader *r, char c); /* and if it is, it's passed */
bool read_string(Reader *r, char *out, size_t room); /* what doesn't fit is cut short */
bool read_number(Reader *r, double *value);
bool read_word(Reader *r, const char *word);
bool read_object(Reader *r, Members *m);
bool member(const Members *m, const char *name, Reader *r);

/* Each of these keeps the value as it is if nothing's said of it, and is false (or LINK_NOT) if what's
 * said can't be. A name that isn't among those given is LINK_NEWER. */
bool number_of(const Members *m, const char *name, double least, double most, double *value);
bool flag_of(const Members *m, const char *name, bool *value);
enum LinkRead name_of(const Members *m, const char *name, const char *const *names, int count, int *value);
bool own_of(const Members *m, const OwnGroup *group, void *held);
bool color_of(const char *text, Rgba *color);
bool color_or_none(const Members *m, const char *name, Rgba *color); /* see-through if it's null */

bool id_is_one(const char *id); /* whether one of a list can have it for its name */

/* The next object of a list, with its name: true if it could be read, `*more` false at the end. */
bool next_item(Reader *r, bool first, Members *m, char id[ID_ROOM], bool *more);

/* A list, whose items each start with their name: then what they choose of, if anything, their numbers, and
 * whether someone put them there, for those that say so. */
typedef struct {
	const char *name;
	size_t items, count, each; /* where the first is and how many there are, in what holds the list, and how large one is */
	int most;
	const void *usual;
	OwnGroup numbers;
	const char *choice;
	size_t choice_at;
	const char *const *names;
	int name_count;
	size_t placed_at;
	const char *flag; /* what that's called, if it isn't isPlaced */
} OwnList;

/* Every list that a link says something of; the others stay as they are. */
enum LinkRead lists_from(const Members *m, const OwnList *lists, int count, void *held);
/* A second choice, an int `at` in each of a list that has been read. */
enum LinkRead list_choice_from(const Members *m, const OwnList *list, void *held, const char *name, size_t at, const char *const *names, int count);

typedef struct {
	char *text;
	size_t at, room;
	bool full;
} Writer;

__attribute__((format(printf, 2, 3))) void put(Writer *w, const char *format, ...);
/* Every setting of a group by its name, `before` the first and commas between. */
void put_own(Writer *w, const OwnGroup *group, const void *held, const char *before);
void put_color(Writer *w, const char *name, Rgba color); /* the same, after a comma */
void put_lists(Writer *w, const OwnList *lists, int count, const void *held, const char *before);

#endif
