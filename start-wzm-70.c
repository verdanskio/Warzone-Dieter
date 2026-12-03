#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <tlhelp32.h>
#include <wchar.h>
#include "dieter-package.h"

static int fail(const wchar_t *message) {
    MessageBoxW(NULL, message, L"Warzone Mobile", MB_OK | MB_ICONERROR);
    return 1;
}
static int already_running(const wchar_t *exe) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W entry = { .dwSize = sizeof entry };
    int found = 0;
    if (Process32FirstW(snap, &entry)) do {
        if (_wcsicmp(entry.szExeFile, L"wzm.exe")) continue;
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID);
        if (process) {
            wchar_t path[4096]; DWORD n = 4096;
            if (QueryFullProcessImageNameW(process, 0, path, &n) && !_wcsicmp(path, exe)) found = 1;
            CloseHandle(process);
        }
    } while (!found && Process32NextW(snap, &entry));
    CloseHandle(snap);
    return found;
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR args, int show) {
    (void)instance; (void)previous; (void)args; (void)show;
    wchar_t folder[4096], exe[4128], command[4160];
    DWORD n = GetModuleFileNameW(NULL, folder, 4096);
    if (!n || n >= 4096) return fail(L"De spelmap kon niet worden bepaald.");
    wchar_t *slash = wcsrchr(folder, L'\\');
    if (!slash) return fail(L"De spelmap kon niet worden bepaald.");
    int packaged_name = !_wcsicmp(slash + 1, L"Dieter.exe");
    *slash = 0;
    HANDLE singleton = CreateMutexW(NULL, TRUE, L"Local\\WZM-RC25-70-percent-launcher");
    if (!singleton) return fail(L"De spelstarter kon niet worden gestart.");
    if (GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(singleton); return 0; }
    int packed = prepare_package(folder, 4096);
    if (packed < 0) return fail(L"De speldata kon niet worden voorbereid. Pak Dieter.exe en Dieter.data samen uit en probeer opnieuw.");
    if (!packed && packaged_name) return fail(L"Pak eerst de volledige ZIP uit. Dieter.data moet naast Dieter.exe staan.");
    swprintf(exe, 4128, L"%ls\\wzm.exe", folder);
    if (GetFileAttributesW(exe) == INVALID_FILE_ATTRIBUTES)
        return fail(L"Zet deze starter naast wzm.exe in de spelmap.");
    if (already_running(exe)) { CloseHandle(singleton); return 0; }
    if (!SetCurrentDirectoryW(folder)) return fail(L"De spelmap kon niet worden geopend.");

    const wchar_t *settings[][2] = {
        {L"WZM_OFFLINE", L"1"}, {L"WZM_CDN_FILL", L"0"}, {L"WZM_CDN_FETCH", L"0"},
        /* Let the game's saved display settings choose fullscreen and size. */
        {L"WZM_PREFETCH", L"0"}, {L"WZM_WIDTH", NULL}, {L"WZM_HEIGHT", NULL},
        {L"WZM_WINDOW_MODE", NULL}, {L"WZM_FPS_LIMIT", L"20"},
        {L"WZM_RUN_SECONDS", L"100000000"}, {L"WZM_ZONE_SURVIVE", L"1"},
        {L"WZM_NET_BLOCK", L"codefusion"}, {L"WZM_APP_TASKS", L"1"},
        {L"WZM_NO_EXIT", L"1"}, {L"WZM_UNKNOWN_CALL", L"skip"},
        {L"WZM_EVENT_SIGNAL", L"0"},
        {L"WZM_DUMP_INDEX", L"0"}, {L"WZM_CONSOLE", L"0"},
        {L"WZM_LAB_PROBE", L"0"}, {L"WZM_SHARD_LOG", NULL}, {L"WZM_OVERLAY", L"0"}
    };
    for (unsigned i = 0; i < sizeof settings / sizeof settings[0]; i++)
        if (!SetEnvironmentVariableW(settings[i][0], settings[i][1]) &&
            !(settings[i][1] == NULL && GetLastError() == ERROR_ENVVAR_NOT_FOUND))
            return fail(L"De spelinstellingen konden niet worden toegepast.");
    HANDLE job = CreateJobObjectW(NULL, NULL);
    if (!job) return fail(L"De CPU-limiet kon niet worden ingesteld.");
    JOBOBJECT_CPU_RATE_CONTROL_INFORMATION rate = {0};
    rate.ControlFlags = JOB_OBJECT_CPU_RATE_CONTROL_ENABLE | JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP;
    rate.CpuRate = 9000;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {0};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(job, JobObjectCpuRateControlInformation, &rate, sizeof rate) ||
        !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits))
        return fail(L"De CPU-limiet kon niet worden ingesteld. Het spel is niet gestart.");
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE log = CreateFileW(L"wzm_log.txt", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    HANDLE input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (log == INVALID_HANDLE_VALUE || input == INVALID_HANDLE_VALUE)
        return fail(L"Het spellog kon niet worden geopend.");
    const char header[] = "CPU hard cap active: 90%; offline; automatic CDN downloads off; saved display settings; 20 FPS target\r\n";
    DWORD wrote; WriteFile(log, header, sizeof header - 1, &wrote, NULL);
    STARTUPINFOW si = { .cb = sizeof si, .dwFlags = STARTF_USESTDHANDLES,
                       .hStdInput = input, .hStdOutput = log, .hStdError = log };
    PROCESS_INFORMATION process = {0};
    swprintf(command, 4160, L"\"%ls\" libgame.so", exe);
    if (!CreateProcessW(exe, command, NULL, NULL, TRUE,
                        CREATE_SUSPENDED | CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS,
                        NULL, folder, &si, &process)) return fail(L"Warzone Mobile kon niet worden gestart.");
    if (!AssignProcessToJobObject(job, process.hProcess) || ResumeThread(process.hThread) == (DWORD)-1) {
        TerminateProcess(process.hProcess, 1);
        return fail(L"De CPU-limiet kon niet worden toegepast. Het spel is gestopt.");
    }
    CloseHandle(process.hThread); CloseHandle(log); CloseHandle(input);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD result = 1; GetExitCodeProcess(process.hProcess, &result);
    CloseHandle(process.hProcess); CloseHandle(job); CloseHandle(singleton);
    return (int)result;
}
