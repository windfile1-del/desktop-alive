// The sole Windows adapter. Read Explorer's desktop VIEW, not just a directory.
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
// Keep the allocated absolute PIDL typed, not the legacy unaligned LPITEMIDLIST.
#ifndef STRICT_TYPED_ITEMIDS
#define STRICT_TYPED_ITEMIDS
#endif
#define NOMINMAX
#include <windows.h>
#include <exdisp.h>
#include <shlobj.h>
#include <shlguid.h>
#include <wrl/client.h>

#include <cstring>
#include <memory>
#include "session.hpp"

namespace desktop {
namespace {
using Microsoft::WRL::ComPtr;

ComPtr<IFolderView> desktop_view() {
    ComPtr<IShellWindows> windows;
    if (CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER,
                         IID_PPV_ARGS(windows.GetAddressOf())) != S_OK || !windows)
        return {};

    VARIANT where{}, empty{};
    V_VT(&where) = VT_I4;
    V_I4(&where) = CSIDL_DESKTOP;
    long unused{};
    ComPtr<IDispatch> dispatch;
    if (windows->FindWindowSW(&where, &empty, SWC_DESKTOP, &unused,
                              SWFO_NEEDDISPATCH, dispatch.GetAddressOf()) != S_OK || !dispatch)
        return {};

    ComPtr<IServiceProvider> service;
    ComPtr<IShellBrowser> browser;
    ComPtr<IShellView> active;
    ComPtr<IFolderView> folder;
    if (dispatch.As(&service) != S_OK || !service ||
        service->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(browser.GetAddressOf())) != S_OK ||
        !browser || browser->QueryActiveShellView(active.GetAddressOf()) != S_OK || !active ||
        active.As(&folder) != S_OK || !folder)
        return {};
    return folder;
}

std::wstring name_of(IShellItem* item, SIGDN mode) {
    PWSTR name{};
    const auto hr = item->GetDisplayName(mode, &name);
    std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> guard(name, CoTaskMemFree);
    if (hr != S_OK || !name) return {};
    return name;
}

Serial combine(DWORD high, DWORD low) {
    return (static_cast<Serial>(high) << 32) | low;
}

std::optional<FileEvidence> metadata(const std::wstring& path) {
    // No UNC/device syntax or mapped network drives. Do not follow the leaf
    // reparse point, read file contents or resolve a .lnk's destination.
    if (path.size() < 4 || path[1] != L':' || path[2] != L'\\' ||
        !((path[0] >= L'A' && path[0] <= L'Z') || (path[0] >= L'a' && path[0] <= L'z')))
        return {};
    const wchar_t root[] = {path[0], L':', L'\\', 0};
    if (GetDriveTypeW(root) != DRIVE_FIXED) return {};
    constexpr DWORD unsafe = FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_OFFLINE;
    const auto flags = GetFileAttributesW(path.c_str());
    if (flags == INVALID_FILE_ATTRIBUTES || (flags & unsafe)) return {};

    HANDLE h = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_OPEN_NO_RECALL,
        nullptr);
    if (h == INVALID_HANDLE_VALUE) return {};
    FILE_ID_INFO id{};
    BY_HANDLE_FILE_INFORMATION info{};
    const bool ok = GetFileInformationByHandleEx(h, FileIdInfo, &id, sizeof(id)) &&
                    GetFileInformationByHandle(h, &info);
    CloseHandle(h);
    if (!ok || (info.dwFileAttributes & unsafe)) return {};

    FileEvidence f;
    f.key.first = id.VolumeSerialNumber;
    static_assert(sizeof(id.FileId.Identifier) == 16);
    std::memcpy(f.key.second.data(), id.FileId.Identifier, f.key.second.size());
    f.links = info.nNumberOfLinks;
    f.created = combine(info.ftCreationTime.dwHighDateTime, info.ftCreationTime.dwLowDateTime);
    f.modified = combine(info.ftLastWriteTime.dwHighDateTime, info.ftLastWriteTime.dwLowDateTime);
    f.size = combine(info.nFileSizeHigh, info.nFileSizeLow);
    return f;
}

Target describe(IShellItem* item) {
    Target t;
    t.parsing = name_of(item, SIGDN_DESKTOPABSOLUTEPARSING);
    SFGAOF flags{};
    // S_FALSE means some requested bits were absent, NOT an observation failure.
    if (FAILED(item->GetAttributes(SFGAO_FILESYSTEM | SFGAO_LINK | SFGAO_FOLDER, &flags)))
        return t;
    if (flags & SFGAO_FILESYSTEM) {
        t.kind = (flags & SFGAO_LINK) ? Kind::shortcut :
                 (flags & SFGAO_FOLDER) ? Kind::folder : Kind::file;
        t.file = metadata(name_of(item, SIGDN_FILESYSPATH));
    } else {
        t.kind = Kind::virtual_item;
        PIDLIST_ABSOLUTE pidl{};
        const auto hr = SHGetIDListFromObject(item, &pidl);
        std::unique_ptr<ITEMIDLIST_ABSOLUTE, decltype(&CoTaskMemFree)> guard(pidl, CoTaskMemFree);
        if (hr == S_OK && pidl) {
            const auto n = ILGetSize(pidl);
            const auto* data = reinterpret_cast<const unsigned char*>(pidl);
            if (n > sizeof(USHORT)) t.virtual_pidl.assign(data, data + n);
        }
    }
    return t;
}

// Keep the canonical COM identity alive within this apartment. A re-created
// view gets a new epoch, even if every visible name stayed the same.
class DesktopReader {
    ComPtr<IUnknown> previous_;
    Serial epoch_{};

    Observation lost() {
        previous_.Reset();
        return {};
    }

public:
    Observation read() {
        const HWND shell = GetShellWindow();
        if (!shell) return lost();
        auto folder = desktop_view();
        ComPtr<IUnknown> identity;
        int before{}, after{};
        if (!folder || folder.As(&identity) != S_OK || !identity ||
            folder->ItemCount(SVGIO_ALLVIEW, &before) != S_OK || before < 0 || before > 4096)
            return lost();

        Observation out;
        if (before) {
            ComPtr<IShellItemArray> items;
            DWORD count{};
            if (folder->Items(SVGIO_ALLVIEW, IID_PPV_ARGS(items.GetAddressOf())) != S_OK ||
                !items || items->GetCount(&count) != S_OK || count != static_cast<DWORD>(before))
                return lost();
            out.targets.reserve(count);
            for (DWORD i = 0; i < count; ++i) {
                ComPtr<IShellItem> item;
                if (items->GetItemAt(i, item.GetAddressOf()) != S_OK || !item) return lost();
                out.targets.push_back(describe(item.Get()));
            }
        }
        if (folder->ItemCount(SVGIO_ALLVIEW, &after) != S_OK || before != after ||
            GetShellWindow() != shell)
            return lost();
        if (identity.Get() != previous_.Get()) ++epoch_;
        previous_ = identity;
        out.view = epoch_;
        return out;
    }
};

struct Apartment {
    HRESULT hr{CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)};
    ~Apartment() { if (SUCCEEDED(hr)) CoUninitialize(); }
};
} // namespace

std::optional<Session> windows_inventory() {
    Apartment apartment;
    if (FAILED(apartment.hr)) return {};
    DesktopReader reader;
    return take_inventory([&] { return reader.read(); });
}

} // namespace desktop
