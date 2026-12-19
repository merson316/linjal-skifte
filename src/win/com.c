#include "com.h"

#include <objbase.h>

static HRESULT(WINAPI *initialize)(void *, DWORD);
static HRESULT(WINAPI *create)(REFCLSID, IUnknown *, DWORD, REFIID, void **);
static void(WINAPI *release_memory)(void *);

bool com_start(void) {
	HMODULE ole = LoadLibraryExW(L"ole32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if (!ole) return false;
	initialize = (void *)GetProcAddress(ole, "CoInitializeEx");
	create = (void *)GetProcAddress(ole, "CoCreateInstance");
	release_memory = (void *)GetProcAddress(ole, "CoTaskMemFree");
	return initialize && create && release_memory &&
		SUCCEEDED(initialize(NULL, COINIT_APARTMENTTHREADED));
}

HRESULT com_create(const CLSID *what, const IID *as, void **made) {
	*made = NULL;
	return create(what, NULL, CLSCTX_INPROC_SERVER | CLSCTX_LOCAL_SERVER, as, made);
}

void com_free(void *memory) { release_memory(memory); }
