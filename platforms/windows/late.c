// Three of Windows' libraries are loaded at the first call of one of their functions (docker/windows.Dockerfile), and come from Windows' own folder.
#include <windows.h>

#include <delayimp.h>

static FARPROC WINAPI load(unsigned moment, PDelayLoadInfo library) {
    wchar_t path[MAX_PATH + 32];
    DWORD before;
    // The linker keeps the places of the functions read-only, and the helper is about to write there.
    if (moment == dliStartProcessing) VirtualProtect(library->ppfn, sizeof *library->ppfn, PAGE_READWRITE, &before);
    if (moment != dliNotePreLoadLibrary) return NULL;
    UINT end = GetSystemDirectoryW(path, MAX_PATH);
    path[end++] = L'\\';
    for (const char* letter = library->szDll; *letter && end < MAX_PATH + 31; letter++) path[end++] = (wchar_t)*letter;
    path[end] = 0;
    return (FARPROC)(void*)LoadLibraryW(path);
}

PfnDliHook __pfnDliNotifyHook2 = load;
