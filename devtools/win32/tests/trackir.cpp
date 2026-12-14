// Isolate driver discovery and dispatch from the user's registry and hardware.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "npsclient.h"

static LONG WINAPI Open(HKEY, LPCWSTR, DWORD, REGSAM, PHKEY);
static LONG WINAPI Query(HKEY, LPCWSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
static LONG WINAPI Close(HKEY) { return ERROR_SUCCESS; }
static HMODULE WINAPI Load(LPCWSTR);
static FARPROC WINAPI Resolve(HMODULE, LPCSTR);
static BOOL WINAPI Unload(HMODULE);
#define RegOpenKeyExW Open
#define RegQueryValueExW Query
#define RegCloseKey Close
#define LoadLibraryW Load
#define GetProcAddress Resolve
#define FreeLibrary Unload
#include "npsclient.cpp"

static bool installed, valid, failStart;
static int loaded, registrations;
static unsigned short requested, profileID;
static HWND window = reinterpret_cast<HWND>(1);

static LONG WINAPI Open(HKEY key, LPCWSTR name, DWORD, REGSAM, PHKEY out)
{
    if (!installed || key != HKEY_CURRENT_USER ||
        wcscmp(name, L"Software\\NaturalPoint\\NATURALPOINT\\NPClient Location")) return ERROR_FILE_NOT_FOUND;
    *out = key;
    return ERROR_SUCCESS;
}

static LONG WINAPI Query(HKEY, LPCWSTR key, LPDWORD, LPDWORD type, LPBYTE value, LPDWORD length)
{
    const wchar_t path[] = L"C:\\Fixture\\";
    if (wcscmp(key, L"Path") || *length < sizeof(path)) return ERROR_INVALID_DATA;
    *type = REG_SZ;
    memcpy(value, path, sizeof(path));
    *length = sizeof(path);
    return ERROR_SUCCESS;
}

static HMODULE WINAPI Load(LPCWSTR path)
{
    if (wcscmp(path, L"C:\\Fixture\\NPClient.dll")) return NULL;
    ++loaded;
    return reinterpret_cast<HMODULE>(1);
}
static BOOL WINAPI Unload(HMODULE) { --loaded; return TRUE; }
static NPRESULT WINAPI GetSignature(Signature *s)
{
    if (valid)
    {
        strcpy_s(s->client, "precise head tracking\n put your head into the game\n"
                            " now go look around\n\n Copyright EyeControl Technologies");
        strcpy_s(s->application, "hardware camera\n software processing data\n"
                                 " track user movement\n\n Copyright EyeControl Technologies");
    }
    return NP_OK;
}
static NPRESULT WINAPI Register(HWND w)
{
    if (w != window) return NP_ERR_INVALID_ARG;
    ++registrations;
    return NP_OK;
}
static NPRESULT WINAPI Unregister() { --registrations; return NP_OK; }
static NPRESULT WINAPI Version(unsigned short *p) { *p = 1; return NP_OK; }
static NPRESULT WINAPI Request(unsigned short n) { requested = n; return NP_OK; }
static NPRESULT WINAPI Profile(unsigned short n) { profileID = n; return NP_OK; }
static NPRESULT WINAPI Ok() { return NP_OK; }
static NPRESULT WINAPI Start() { return failStart ? NP_ERR_NO_DATA : NP_OK; }
static NPRESULT WINAPI Read(LPTRACKIRDATA p) { p->fNPYaw = 1024; return NP_OK; }

static FARPROC WINAPI Resolve(HMODULE, LPCSTR name)
{
#define ENTRY(key, value) if (!strcmp(name, key)) return reinterpret_cast<FARPROC>(value)
    ENTRY("NP_GetSignature", GetSignature);
    ENTRY("NP_RegisterWindowHandle", Register);
    ENTRY("NP_UnregisterWindowHandle", Unregister);
    ENTRY("NP_QueryVersion", Version);
    ENTRY("NP_RequestData", Request);
    ENTRY("NP_RegisterProgramProfileID", Profile);
    ENTRY("NP_StopCursor", Ok);
    ENTRY("NP_StartDataTransmission", Start);
    ENTRY("NP_StopDataTransmission", Ok);
    ENTRY("NP_GetData", Read);
#undef ENTRY
    return NULL;
}

int main()
{
    TRACKIRDATA data = {};
    if (sizeof(data) != 68 || NPS_Init(window) != NP_ERR_DLL_NOT_FOUND) return 1;
    installed = true;
    if (NPS_Init(window) != NP_ERR_DLL_NOT_FOUND || loaded) return 2;
    valid = failStart = true;
    if (NPS_Init(window) != NP_ERR_NO_DATA || registrations || loaded) return 3;
    failStart = false;
    if (NPS_Init(window) != NP_OK || registrations != 1 || requested != 0x77 || profileID != 0x1e7e) return 4;
    if (NPS_Init(window) != NP_ERR_ALREADY_REGISTERED || loaded != 1) return 5;
    if (NPS_GetData(&data) != NP_OK || data.fNPYaw != 1024) return 6;
    if (NPS_Shutdown() != NP_OK || loaded || registrations) return 7;
    if (NPS_GetData(&data) != NP_ERR_DLL_NOT_FOUND || NPS_Shutdown() != NP_OK) return 8;
    puts("TrackIR discovery, registration, data, rollback and shutdown passed with simulated driver");
    return 0;
}
