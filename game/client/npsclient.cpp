// Simple TrackIR client for the three entry points used by in_trackir.cpp.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "npsclient.h"

namespace
{
struct Signature
{
    char client[200];
    char application[200];
};

typedef NPRESULT (WINAPI *Command)();
typedef NPRESULT (WINAPI *SetWord)(unsigned short);

struct Driver
{
    HMODULE module;
    NPRESULT (WINAPI *signature)(Signature *);
    NPRESULT (WINAPI *registerWindow)(HWND);
    NPRESULT (WINAPI *version)(unsigned short *);
    SetWord request, profile;
    Command stopCursor, start, stop, unregisterWindow;
    PF_NPS_GETDATA getData;
};

Driver active = {};

HMODULE LoadDriver()
{
    // Use only the registered installation directory, never a bare DLL name.
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\NaturalPoint\\NATURALPOINT\\NPClient Location",
                      0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
        return NULL;
    wchar_t path[MAX_PATH] = {};
    const wchar_t suffix[] = L"\\NPClient.dll";
    DWORD bytes = sizeof(path) - sizeof(suffix);
    DWORD type = 0;
    LONG result = RegQueryValueExW(key, L"Path", NULL, &type, reinterpret_cast<BYTE *>(path), &bytes);
    RegCloseKey(key);
    if (result != ERROR_SUCCESS || type != REG_SZ || !path[0] || path[1] != L':' || path[2] != L'\\')
        return NULL;
    size_t length = wcslen(path);
    if (path[length - 1] == L'\\') --length;
    memcpy(path + length, suffix, sizeof(suffix));
    return LoadLibraryW(path);
}

template <typename T>
bool Bind(HMODULE module, const char *name, T &entry)
{
    entry = reinterpret_cast<T>(GetProcAddress(module, name));
    return entry != NULL;
}

bool Connect(Driver &d)
{
    if (!Bind(d.module, "NP_GetSignature", d.signature) ||
        !Bind(d.module, "NP_RegisterWindowHandle", d.registerWindow) ||
        !Bind(d.module, "NP_UnregisterWindowHandle", d.unregisterWindow) ||
        !Bind(d.module, "NP_QueryVersion", d.version) ||
        !Bind(d.module, "NP_RequestData", d.request) ||
        !Bind(d.module, "NP_RegisterProgramProfileID", d.profile) ||
        !Bind(d.module, "NP_StopCursor", d.stopCursor) ||
        !Bind(d.module, "NP_StartDataTransmission", d.start) ||
        !Bind(d.module, "NP_StopDataTransmission", d.stop) ||
        !Bind(d.module, "NP_GetData", d.getData))
        return false;

    // The TrackIR protocol returns two fixed-width, NUL-terminated identifiers.
    const char client[] = "precise head tracking\n put your head into the game\n"
                          " now go look around\n\n Copyright EyeControl Technologies";
    const char application[] = "hardware camera\n software processing data\n"
                               " track user movement\n\n Copyright EyeControl Technologies";
    Signature id = {};
    return d.signature(&id) == NP_OK && !memcmp(id.client, client, sizeof(client)) &&
           !memcmp(id.application, application, sizeof(application));
}
}

NPRESULT WINAPI NPS_Init(HWND window)
{
    if (active.module) return NP_ERR_ALREADY_REGISTERED;
    Driver driver = {};
    driver.module = LoadDriver();
    if (!driver.module) return NP_ERR_DLL_NOT_FOUND;
    if (!Connect(driver))
    {
        FreeLibrary(driver.module);
        return NP_ERR_DLL_NOT_FOUND;
    }

    NPRESULT result = driver.registerWindow(window);
    if (result == NP_OK)
    {
        unsigned short version = 0;
        driver.version(&version);
        driver.request(0x77); // Rotation and translation on all three axes.
        driver.profile(0x1e7e);
        driver.stopCursor();
        result = driver.start();
        if (result == NP_OK)
        {
            active = driver;
            return NP_OK;
        }
        driver.unregisterWindow();
    }
    FreeLibrary(driver.module);
    return result;
}

NPRESULT WINAPI NPS_GetData(LPTRACKIRDATA data)
{
    if (!active.module) return NP_ERR_DLL_NOT_FOUND;
    return data ? active.getData(data) : NP_ERR_INVALID_ARG;
}

NPRESULT WINAPI NPS_Shutdown()
{
    if (active.module)
    {
        active.stop();
        active.unregisterWindow();
        FreeLibrary(active.module);
        active = Driver();
    }
    return NP_OK;
}
