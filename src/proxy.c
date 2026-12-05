/* VERSION.dll-Stellvertreter: reicht ALLE Funktionen der echten version.dll weiter
 * (andere Programmteile im Prozess laden wegen version=n,b ebenfalls diese DLL). */
#include <windows.h>

void *z_GetFileVersionInfoA;
void *z_GetFileVersionInfoByHandle;
void *z_GetFileVersionInfoExA;
void *z_GetFileVersionInfoExW;
void *z_GetFileVersionInfoSizeA;
void *z_GetFileVersionInfoSizeExA;
void *z_GetFileVersionInfoSizeExW;
void *z_GetFileVersionInfoSizeW;
void *z_GetFileVersionInfoW;
void *z_VerFindFileA;
void *z_VerFindFileW;
void *z_VerInstallFileA;
void *z_VerInstallFileW;
void *z_VerLanguageNameA;
void *z_VerLanguageNameW;
void *z_VerQueryValueA;
void *z_VerQueryValueW;

static void lade_echt(void) {
    char pfad[MAX_PATH];
    GetSystemDirectoryA(pfad, MAX_PATH);
    lstrcatA(pfad, "\\version.dll");
    HMODULE h = LoadLibraryA(pfad);
    if (!h) return;
    z_GetFileVersionInfoA = (void *)GetProcAddress(h, "GetFileVersionInfoA");
    z_GetFileVersionInfoByHandle = (void *)GetProcAddress(h, "GetFileVersionInfoByHandle");
    z_GetFileVersionInfoExA = (void *)GetProcAddress(h, "GetFileVersionInfoExA");
    z_GetFileVersionInfoExW = (void *)GetProcAddress(h, "GetFileVersionInfoExW");
    z_GetFileVersionInfoSizeA = (void *)GetProcAddress(h, "GetFileVersionInfoSizeA");
    z_GetFileVersionInfoSizeExA = (void *)GetProcAddress(h, "GetFileVersionInfoSizeExA");
    z_GetFileVersionInfoSizeExW = (void *)GetProcAddress(h, "GetFileVersionInfoSizeExW");
    z_GetFileVersionInfoSizeW = (void *)GetProcAddress(h, "GetFileVersionInfoSizeW");
    z_GetFileVersionInfoW = (void *)GetProcAddress(h, "GetFileVersionInfoW");
    z_VerFindFileA = (void *)GetProcAddress(h, "VerFindFileA");
    z_VerFindFileW = (void *)GetProcAddress(h, "VerFindFileW");
    z_VerInstallFileA = (void *)GetProcAddress(h, "VerInstallFileA");
    z_VerInstallFileW = (void *)GetProcAddress(h, "VerInstallFileW");
    z_VerLanguageNameA = (void *)GetProcAddress(h, "VerLanguageNameA");
    z_VerLanguageNameW = (void *)GetProcAddress(h, "VerLanguageNameW");
    z_VerQueryValueA = (void *)GetProcAddress(h, "VerQueryValueA");
    z_VerQueryValueW = (void *)GetProcAddress(h, "VerQueryValueW");
}

/* Sprung-Stubs: jmp [z_Name] */
__asm__(".text");
__asm__(".globl _GetFileVersionInfoA\n_GetFileVersionInfoA:\n\tjmp *_z_GetFileVersionInfoA\n");
__asm__(".globl _GetFileVersionInfoByHandle\n_GetFileVersionInfoByHandle:\n\tjmp *_z_GetFileVersionInfoByHandle\n");
__asm__(".globl _GetFileVersionInfoExA\n_GetFileVersionInfoExA:\n\tjmp *_z_GetFileVersionInfoExA\n");
__asm__(".globl _GetFileVersionInfoExW\n_GetFileVersionInfoExW:\n\tjmp *_z_GetFileVersionInfoExW\n");
__asm__(".globl _GetFileVersionInfoSizeA\n_GetFileVersionInfoSizeA:\n\tjmp *_z_GetFileVersionInfoSizeA\n");
__asm__(".globl _GetFileVersionInfoSizeExA\n_GetFileVersionInfoSizeExA:\n\tjmp *_z_GetFileVersionInfoSizeExA\n");
__asm__(".globl _GetFileVersionInfoSizeExW\n_GetFileVersionInfoSizeExW:\n\tjmp *_z_GetFileVersionInfoSizeExW\n");
__asm__(".globl _GetFileVersionInfoSizeW\n_GetFileVersionInfoSizeW:\n\tjmp *_z_GetFileVersionInfoSizeW\n");
__asm__(".globl _GetFileVersionInfoW\n_GetFileVersionInfoW:\n\tjmp *_z_GetFileVersionInfoW\n");
__asm__(".globl _VerFindFileA\n_VerFindFileA:\n\tjmp *_z_VerFindFileA\n");
__asm__(".globl _VerFindFileW\n_VerFindFileW:\n\tjmp *_z_VerFindFileW\n");
__asm__(".globl _VerInstallFileA\n_VerInstallFileA:\n\tjmp *_z_VerInstallFileA\n");
__asm__(".globl _VerInstallFileW\n_VerInstallFileW:\n\tjmp *_z_VerInstallFileW\n");
__asm__(".globl _VerLanguageNameA\n_VerLanguageNameA:\n\tjmp *_z_VerLanguageNameA\n");
__asm__(".globl _VerLanguageNameW\n_VerLanguageNameW:\n\tjmp *_z_VerLanguageNameW\n");
__asm__(".globl _VerQueryValueA\n_VerQueryValueA:\n\tjmp *_z_VerQueryValueA\n");
__asm__(".globl _VerQueryValueW\n_VerQueryValueW:\n\tjmp *_z_VerQueryValueW\n");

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
