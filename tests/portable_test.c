/* Launch the actual game with only its EXE in the working directory. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <wchar.h>

static BOOL CALLBACK check_hud(HWND window, LPARAM result) {
    wchar_t name[64];
    if (GetClassNameW(window, name, 64) && !wcscmp(name, L"DeepSkyV3LiveHud")) {
        *(HWND *)result = window;
        return FALSE;
    }
    return TRUE;
}

int main(void) {
    STARTUPINFOW start = {0};
    PROCESS_INFORMATION game = {0};
    wchar_t profile[MAX_PATH];
    DWORD n = GetFullPathNameW(L"isolated profile", MAX_PATH, profile, NULL);
    if (!n || n >= MAX_PATH || !CreateDirectoryW(profile, NULL) ||
        !SetEnvironmentVariableW(L"LOCALAPPDATA", profile))
        return 1;

    start.cb = sizeof(start);
    start.dwFlags = STARTF_USESHOWWINDOW;
    start.wShowWindow = SW_HIDE;
    if (!CreateProcessW(L"portable copy\\Renamed game.exe", NULL, NULL, NULL, FALSE, 0, NULL, L"portable copy",
                        &start, &game))
        return 1;

    HWND hud = NULL;
    if (WaitForInputIdle(game.hProcess, 15000) == 0) EnumThreadWindows(game.dwThreadId, check_hud, (LPARAM)&hud);
    int icons = hud && GetClassLongPtrW(hud, GCLP_HICON) && GetClassLongPtrW(hud, GCLP_HICONSM);
    DWORD code = 1;
    if (hud && PostMessageW(hud, WM_CLOSE, 0, 0) && WaitForSingleObject(game.hProcess, 5000) == WAIT_OBJECT_0) {
        GetExitCodeProcess(game.hProcess, &code);
    } else {
        TerminateProcess(game.hProcess, 1);
        WaitForSingleObject(game.hProcess, 5000);
    }
    CloseHandle(game.hThread);
    CloseHandle(game.hProcess);
    if (!icons || code) {
        fprintf(stderr, "Portable launch failed (window=%p, icons=%d, exit=%lu)\n", (void *)hud, icons, code);
        return 1;
    }
    puts("Portable EXE and window icons passed.");
    return 0;
}
