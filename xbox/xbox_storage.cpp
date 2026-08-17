#include "xbox_storage.h"
#include "xbox_logging.h"

#include <SDL.h>

#include <cstdlib>
#include <cerrno>
#include <cstring>
#include <cwchar>
#include <string>

#ifdef XBOX_UWP
#include <windows.h>
#include <winrt/Windows.Storage.h>
#else
#include <direct.h>
#endif

static char *DuplicatePath(const std::string &path)
{
    char *result = static_cast<char *>(std::malloc(path.size() + 1));
    if (result != nullptr)
    {
        std::memcpy(result, path.c_str(), path.size() + 1);
    }
    return result;
}

#ifdef XBOX_UWP
static std::string Utf8Path(const winrt::hstring &path)
{
    const wchar_t *wide = path.c_str();
    int length = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
    if (length <= 1)
    {
        return std::string();
    }

    std::string result(static_cast<size_t>(length), '\0');
    if (WideCharToMultiByte(CP_UTF8, 0, wide, -1, result.data(), length,
                            nullptr, nullptr) <= 0)
    {
        return std::string();
    }
    result.resize(std::strlen(result.c_str()));
    return result;
}

static std::string ApplicationDataPath(bool roaming)
{
    try
    {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        auto data = winrt::Windows::Storage::ApplicationData::Current();
        return Utf8Path(roaming ? data.RoamingFolder().Path()
                                : data.LocalFolder().Path());
    }
    catch (...)
    {
        return std::string();
    }
}
#endif

extern "C" char *Xbox_GetLocalStatePath(void)
{
#ifdef XBOX_UWP
    std::string path = ApplicationDataPath(false);
    if (!path.empty())
    {
        return DuplicatePath(path);
    }
#endif

    char *pref = SDL_GetPrefPath("", "chocolate-doom");
    if (pref == nullptr)
    {
        return nullptr;
    }
    std::string result(pref);
    SDL_free(pref);
    while (!result.empty() && (result.back() == '\\' || result.back() == '/'))
    {
        result.pop_back();
    }
    return DuplicatePath(result);
}

extern "C" char *Xbox_GetRoamingStatePath(void)
{
#ifdef XBOX_UWP
    std::string path = ApplicationDataPath(true);
    if (!path.empty())
    {
        return DuplicatePath(path);
    }
#endif

    char *local = Xbox_GetLocalStatePath();
    if (local == nullptr)
    {
        return nullptr;
    }
    std::string result(local);
    std::free(local);
    result += "/RoamingState";
    return DuplicatePath(result);
}

extern "C" char *Xbox_GetWadDirectory(void)
{
    char *local = Xbox_GetLocalStatePath();
    if (local == nullptr)
    {
        return nullptr;
    }
    std::string result(local);
    std::free(local);
    result += "/WAD";
    return DuplicatePath(result);
}

extern "C" int Xbox_EnsureDataDirectories(void)
{
    char *wad = Xbox_GetWadDirectory();
    if (wad == nullptr)
    {
        Xbox_LogError("resolve WAD directory", "LocalState path is unavailable");
        return 0;
    }

    Xbox_LogPath("WAD directory", wad);
    int success = 0;

#ifdef XBOX_UWP
    std::wstring wide;
    int length = MultiByteToWideChar(CP_UTF8, 0, wad, -1, nullptr, 0);
    if (length > 0)
    {
        wide.resize(static_cast<size_t>(length), L'\0');
        if (MultiByteToWideChar(CP_UTF8, 0, wad, -1, wide.data(), length) > 0)
        {
            wide.resize(std::wcslen(wide.c_str()));
            if (CreateDirectoryW(wide.c_str(), nullptr) != 0 ||
                GetLastError() == ERROR_ALREADY_EXISTS)
            {
                success = 1;
            }
        }
    }
#else
    if (_mkdir(wad) == 0 || errno == EEXIST)
    {
        success = 1;
    }
#endif

    if (success)
    {
        Xbox_Log("WAD directory is ready");
    }
    else
    {
        Xbox_LogError("create WAD directory", wad);
    }
    std::free(wad);

    if (!success)
    {
        return 0;
    }

    char *local = Xbox_GetLocalStatePath();
    if (local == nullptr)
    {
        Xbox_LogError("resolve Save directory", "LocalState path is unavailable");
        return 0;
    }
    std::string savePath(local);
    std::free(local);
    savePath += "/Save";

#ifdef XBOX_UWP
    std::wstring saveWide;
    int saveLength = MultiByteToWideChar(CP_UTF8, 0, savePath.c_str(), -1,
                                         nullptr, 0);
    if (saveLength > 0)
    {
        saveWide.resize(static_cast<size_t>(saveLength), L'\0');
        if (MultiByteToWideChar(CP_UTF8, 0, savePath.c_str(), -1,
                                saveWide.data(), saveLength) > 0 &&
            (CreateDirectoryW(saveWide.c_str(), nullptr) != 0 ||
             GetLastError() == ERROR_ALREADY_EXISTS))
        {
            Xbox_Log("Save directory is ready");
            return 1;
        }
    }
#else
    if (_mkdir(savePath.c_str()) == 0 || errno == EEXIST)
    {
        Xbox_Log("Save directory is ready");
        return 1;
    }
#endif

    Xbox_LogError("create Save directory", savePath.c_str());
    return 0;
}
