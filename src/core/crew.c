#include "crew.h"

#define MOST 8 /* each has memory of its own */

typedef struct {
	void (*work)(void *with);
	void *with;
} Job;

#ifdef _WIN32
#include <windows.h>

static DWORD WINAPI hand(void *given) {
	const Job *job = given;
	job->work(job->with);
	return 0;
}

void crew_work(void (*work)(void *with), void *with, int most) {
	Job job = {work, with};
	HANDLE hands[MOST];
	SYSTEM_INFO has;
	GetSystemInfo(&has);
	int count = 0;
	for (int i = 1; i < most && i < MOST && i < (int)has.dwNumberOfProcessors; i++) {
		HANDLE one = CreateThread(NULL, 0, hand, &job, 0, NULL);
		if (!one) break;
		/* The screen saver draws the next picture behind what moves on screen. */
		SetThreadPriority(one, GetThreadPriority(GetCurrentThread()));
		hands[count++] = one;
	}
	work(with);
	for (int i = 0; i < count; i++) {
		WaitForSingleObject(hands[i], INFINITE);
		CloseHandle(hands[i]);
	}
}
#else
#include <pthread.h>
#include <unistd.h>

static void *hand(void *given) {
	const Job *job = given;
	job->work(job->with);
	return 0;
}

void crew_work(void (*work)(void *with), void *with, int most) {
	Job job = {work, with};
	pthread_t hands[MOST];
	const long processors = sysconf(_SC_NPROCESSORS_ONLN);
	int count = 0;
	while (count + 1 < most && count + 1 < MOST && count + 1 < processors && !pthread_create(&hands[count], 0, hand, &job)) count++;
	work(with);
	for (int i = 0; i < count; i++) pthread_join(hands[i], 0);
}
#endif
