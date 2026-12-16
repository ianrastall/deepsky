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

static int run_portable(wchar_t *command) {
    STARTUPINFOW start = {0};
    PROCESS_INFORMATION game = {0};
    start.cb = sizeof(start);
    start.dwFlags = STARTF_USESHOWWINDOW;
    start.wShowWindow = SW_HIDE;
    if (!CreateProcessW(L"portable copy\\Renamed game.exe", command, NULL, NULL, FALSE, 0, NULL, L"portable copy",
                        &start, &game))
        return 1;

    HWND hud = NULL;
    ULONGLONG deadline = GetTickCount64() + 15000;
    do {
        EnumThreadWindows(game.dwThreadId, check_hud, (LPARAM)&hud);
        if (hud || WaitForSingleObject(game.hProcess, 25) != WAIT_TIMEOUT) break;
    } while (GetTickCount64() < deadline);
    int icons = hud && GetClassLongPtrW(hud, GCLP_HICON) && GetClassLongPtrW(hud, GCLP_HICONSM);
    DWORD code = 1;
    if (hud && PostMessageW(hud, WM_CLOSE, 0, 0) && WaitForSingleObject(game.hProcess, 5000) == WAIT_OBJECT_0) {
        GetExitCodeProcess(game.hProcess, &code);
    } else if (WaitForSingleObject(game.hProcess, 0) == WAIT_OBJECT_0) {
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
    return 0;
}

int main(void) {
    wchar_t profile[MAX_PATH];
    DWORD n=GetFullPathNameW(L"isolated profile",MAX_PATH,profile,NULL);
    if (!n || n>=MAX_PATH || !CreateDirectoryW(profile,NULL) ||
        !SetEnvironmentVariableW(L"LOCALAPPDATA",profile)) return 1;
    wchar_t alternate[]=L"\"Renamed game.exe\" --world 8";
    if (run_portable(NULL) || run_portable(alternate)) return 1;
    puts("Portable EXE, external alternate module, and window icons passed.");
    return 0;
}
