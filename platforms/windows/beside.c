// Epic's library and its terms lie beside the program. But an update inside of the game only brings the program itself, so that has a copy of each of
// them (beyond.rc) and puts it there when it is missing or from another version. Without online play it has none, and nothing happens here.
#include <windows.h>
#include <wchar.h>

static const wchar_t* const kFiles[] = {L"EOSSDK-Win64-Shipping.dll", L"licenses\\EULA.txt", L"licenses\\EOS\\ThirdPartySoftwareNotice.txt"};
enum { kFirst = 100, kPath = 32768 };

// Two versions of a library differ in their first bytes, where the time of their making is.
static BOOL is_there(const wchar_t* path, const void* bytes, DWORD size) {
    char begin[4096];
    DWORD got = 0;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return FALSE;
    BOOL same = GetFileSize(file, NULL) == size && ReadFile(file, begin, sizeof begin < size ? sizeof begin : size, &got, NULL) && memcmp(begin, bytes, got) == 0;
    CloseHandle(file);
    return same;
}

// Under another name until all of it is there. If that does not work, only online play is missing.
static void put(wchar_t* path, const void* bytes, DWORD size) {
    static wchar_t fresh[kPath + 4];
    DWORD done = 0;
    for (wchar_t* at = path; (at = wcschr(at, L'\\')) != NULL; *at++ = L'\\') {
        *at = 0;
        CreateDirectoryW(path, NULL);
    }
    wcscat(wcscpy(fresh, path), L".new");
    HANDLE file = CreateFileW(fresh, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return;
    BOOL whole = WriteFile(file, bytes, size, &done, NULL) && done == size;
    CloseHandle(file);
    if (!whole || !MoveFileExW(fresh, path, MOVEFILE_REPLACE_EXISTING)) DeleteFileW(fresh);
}

__attribute__((constructor)) static void put_beside(void) {
    // The launcher owns the whole installation, including the library and its terms.
    if (GetEnvironmentVariableW(L"RECOMPLAUNCHER", NULL, 0) || GetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", NULL, 0)) return;
    static wchar_t path[kPath];
    DWORD length = GetModuleFileNameW(NULL, path, kPath);
    while (length && path[length - 1] != L'\\') length--;
    for (int i = 0; i < (int)(sizeof kFiles / sizeof *kFiles) && length + wcslen(kFiles[i]) < kPath; i++) {
        HRSRC copy = FindResourceW(NULL, MAKEINTRESOURCEW(kFirst + i), MAKEINTRESOURCEW(10));
        if (!copy) return;
        const void* bytes = LockResource(LoadResource(NULL, copy));
        wcscpy(path + length, kFiles[i]);
        if (!is_there(path, bytes, SizeofResource(NULL, copy))) put(path, bytes, SizeofResource(NULL, copy));
    }
}
