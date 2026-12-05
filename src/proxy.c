/* DLL-Stellvertreter: reicht ALLE Funktionen der echten System-DLL weiter.
 * Dieselbe Datei wird zweimal gebaut: als version.dll (Standard) und als dsound.dll
 * (für den KKnD-HiRes-Mod, der den version.dll-Import der Spielkopie durch seine eigene DLL ersetzt). */
#include <windows.h>
#include PROXY_HEADER

#define X(n) void *z_##n;
PROXY_EXPORTS
#undef X

static void lade_echt(void) {
    char pfad[MAX_PATH];
    GetSystemDirectoryA(pfad, MAX_PATH);
    lstrcatA(pfad, "\\" PROXY_DLL);
    HMODULE h = LoadLibraryA(pfad);
    if (!h) return;
#define X(n) z_##n = (void *)GetProcAddress(h, #n);
    PROXY_EXPORTS
#undef X
}

/* Sprung-Stubs: jmp [z_Name] */
#define X(n) __asm__(".text\n.globl _" #n "\n_" #n ":\n\tjmp *_z_" #n "\n");
PROXY_EXPORTS
#undef X

void patch_start(HMODULE self);

BOOL WINAPI DllMain(HINSTANCE h, DWORD grund, LPVOID r) {
    (void)r;
    if (grund == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        lade_echt();
        patch_start(h);
    }
    return TRUE;
}
