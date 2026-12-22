#include "fetch.h"

#include <windows.h>
#include <winhttp.h>

#include "core/link.h"

#define ANSWER_MOST LINK_ROOM
#define WAIT_MS 8000

typedef HINTERNET(WINAPI *Open)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
typedef HINTERNET(WINAPI *Connect)(HINTERNET, LPCWSTR, INTERNET_PORT, DWORD);
typedef HINTERNET(WINAPI *OpenRequest)(HINTERNET, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR *, DWORD);
typedef BOOL(WINAPI *SetTimeouts)(HINTERNET, int, int, int, int);
typedef BOOL(WINAPI *SendRequest)(HINTERNET, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
typedef BOOL(WINAPI *ReceiveResponse)(HINTERNET, LPVOID);
typedef BOOL(WINAPI *QueryHeaders)(HINTERNET, DWORD, LPCWSTR, LPVOID, LPDWORD, LPDWORD);
typedef BOOL(WINAPI *ReadData)(HINTERNET, LPVOID, DWORD, LPDWORD);
typedef BOOL(WINAPI *CloseHandle_)(HINTERNET);

typedef BOOL(WINAPI *QueryOption)(HINTERNET, DWORD, LPVOID, LPDWORD);

/* A request that has been answered, or not: then the status is 0. */
typedef struct {
	HMODULE library;
	HINTERNET session, server, request;
	ReadData read;
	QueryOption option;
	CloseHandle_ close;
	DWORD status;
} Asked;

static void ask(Asked *a, const wchar_t *host, const wchar_t *verb, const wchar_t *path) {
	*a = (Asked){.library = LoadLibraryExW(L"winhttp.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32)};
	if (!a->library) return;
	Open open = (Open)(void *)GetProcAddress(a->library, "WinHttpOpen");
	Connect connect = (Connect)(void *)GetProcAddress(a->library, "WinHttpConnect");
	OpenRequest open_request = (OpenRequest)(void *)GetProcAddress(a->library, "WinHttpOpenRequest");
	SetTimeouts set_timeouts = (SetTimeouts)(void *)GetProcAddress(a->library, "WinHttpSetTimeouts");
	SendRequest send = (SendRequest)(void *)GetProcAddress(a->library, "WinHttpSendRequest");
	ReceiveResponse receive = (ReceiveResponse)(void *)GetProcAddress(a->library, "WinHttpReceiveResponse");
	QueryHeaders query = (QueryHeaders)(void *)GetProcAddress(a->library, "WinHttpQueryHeaders");
	a->read = (ReadData)(void *)GetProcAddress(a->library, "WinHttpReadData");
	a->option = (QueryOption)(void *)GetProcAddress(a->library, "WinHttpQueryOption");
	a->close = (CloseHandle_)(void *)GetProcAddress(a->library, "WinHttpCloseHandle");
	if (!open || !connect || !open_request || !set_timeouts || !send || !receive || !query || !a->read ||
		!a->option || !a->close)
		return;
	/* Windows' own proxy settings, as a browser would. */
	a->session = open(L"Skifte", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
		WINHTTP_NO_PROXY_BYPASS, 0);
	if (!a->session) a->session = open(L"Skifte", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
		WINHTTP_NO_PROXY_BYPASS, 0);
	if (a->session) a->server = connect(a->session, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
	if (a->server) a->request = open_request(a->server, verb, path, NULL, WINHTTP_NO_REFERER,
		WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
	DWORD status = 0, size = sizeof status;
	if (a->request && set_timeouts(a->request, WAIT_MS, WAIT_MS, WAIT_MS, WAIT_MS) &&
		send(a->request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
		receive(a->request, NULL) &&
		query(a->request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
			&status, &size, WINHTTP_NO_HEADER_INDEX))
		a->status = status;
}

static void done_asking(Asked *a) {
	if (a->request) a->close(a->request);
	if (a->server) a->close(a->server);
	if (a->session) a->close(a->session);
	if (a->library) FreeLibrary(a->library);
}

enum Fetch fetch_short_link(const char *id, char *link, size_t room) {
	wchar_t path[64] = L"/api/user-patterns/";
	int at = lstrlenW(path);
	for (int i = 0; id[i] && at < 63; i++) path[at++] = (wchar_t)id[i];
	path[at] = 0;
	enum Fetch result = FETCH_FAILED;
	Asked a;
	ask(&a, L"linjal.app", L"GET", path);
	if (a.status == 404) result = FETCH_GONE;
	else if (a.status == 200) {
		char answer[ANSWER_MOST + 1];
		DWORD length = 0, got = 0;
		bool ok = true;
		while (length < ANSWER_MOST && (ok = a.read(a.request, answer + length, ANSWER_MOST - length, &got)) && got)
			length += got;
		answer[length] = 0;
		/* More than a link holds is not a link. */
		if (ok && length == ANSWER_MOST) result = FETCH_LARGE;
		else if (ok && link_from_short(answer, link, room)) result = FETCH_DONE;
	}
	done_asking(&a);
	return result;
}

bool fetch_latest_version(char version[VERSION_ROOM]) {
	Asked a;
	/* GitHub sends this on to the newest release, and its address says which that is. */
	ask(&a, L"github.com", L"HEAD", L"/merson316/linjal-skifte/releases/latest");
	wchar_t wide[512] = L"";
	char address[512];
	DWORD size = sizeof wide - sizeof *wide;
	bool found = a.status == 200 && a.option(a.request, WINHTTP_OPTION_URL, wide, &size);
	done_asking(&a);
	if (!found) return false;
	int i = 0;
	do address[i] = wide[i] < 128 ? (char)wide[i] : '?';
	while (wide[i++]);
	return version_of_release(address, version);
}
