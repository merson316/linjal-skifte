#include "fetch.h"

#include <stdbool.h>
#include <windows.h>
#include <winhttp.h>

#include "core/link.h"

#define ANSWER_MOST 8192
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

enum Fetch fetch_short_link(const char *id, char *link, size_t room) {
	wchar_t path[64] = L"/api/user-patterns/";
	int at = lstrlenW(path);
	for (int i = 0; id[i] && at < 63; i++) path[at++] = (wchar_t)id[i];
	path[at] = 0;
	HMODULE library = LoadLibraryExW(L"winhttp.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if (!library) return FETCH_FAILED;
	Open open = (Open)(void *)GetProcAddress(library, "WinHttpOpen");
	Connect connect = (Connect)(void *)GetProcAddress(library, "WinHttpConnect");
	OpenRequest open_request = (OpenRequest)(void *)GetProcAddress(library, "WinHttpOpenRequest");
	SetTimeouts set_timeouts = (SetTimeouts)(void *)GetProcAddress(library, "WinHttpSetTimeouts");
	SendRequest send = (SendRequest)(void *)GetProcAddress(library, "WinHttpSendRequest");
	ReceiveResponse receive = (ReceiveResponse)(void *)GetProcAddress(library, "WinHttpReceiveResponse");
	QueryHeaders query = (QueryHeaders)(void *)GetProcAddress(library, "WinHttpQueryHeaders");
	ReadData read = (ReadData)(void *)GetProcAddress(library, "WinHttpReadData");
	CloseHandle_ close = (CloseHandle_)(void *)GetProcAddress(library, "WinHttpCloseHandle");
	enum Fetch result = FETCH_FAILED;
	if (!open || !connect || !open_request || !set_timeouts || !send || !receive || !query || !read || !close) {
		FreeLibrary(library);
		return result;
	}
	/* Windows' own proxy settings, as a browser would. */
	HINTERNET session = open(L"Skifte", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
		WINHTTP_NO_PROXY_BYPASS, 0);
	if (!session) session = open(L"Skifte", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
		WINHTTP_NO_PROXY_BYPASS, 0);
	HINTERNET server = session ? connect(session, L"linjal.app", INTERNET_DEFAULT_HTTPS_PORT, 0) : NULL;
	HINTERNET request = server ? open_request(server, L"GET", path, NULL, WINHTTP_NO_REFERER,
		WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : NULL;
	DWORD status = 0, size = sizeof status;
	if (request && set_timeouts(request, WAIT_MS, WAIT_MS, WAIT_MS, WAIT_MS) &&
		send(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
		receive(request, NULL) &&
		query(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
			&status, &size, WINHTTP_NO_HEADER_INDEX)) {
		if (status == 404) result = FETCH_GONE;
		else if (status == 200) {
			char answer[ANSWER_MOST + 1];
			DWORD length = 0, got = 0;
			bool ok = true;
			while (length < ANSWER_MOST && (ok = read(request, answer + length, ANSWER_MOST - length, &got)) && got)
				length += got;
			answer[length] = 0;
			/* More than a link holds is not a link. */
			if (ok && length < ANSWER_MOST && link_from_short(answer, link, room)) result = FETCH_DONE;
		}
	}
	if (request) close(request);
	if (server) close(server);
	if (session) close(session);
	FreeLibrary(library);
	return result;
}
