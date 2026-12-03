# Windows PrivEsc Toolkit

Collection of Windows privilege escalation techniques in one CLI.

## Techniques

| Technique | Method | Requirement |
|---|---|---|
| `uac-fodhelper` | FodHelper.exe registry hijack (HKCU `ms-settings`) | Medium integrity |
| `uac-eventvwr` | Event Viewer `mscfile` COM hijack | Medium integrity |
| `token-steal <pid>` | Duplicate token from SYSTEM process | Admin (SeDebugPrivilege) |
| `named-pipe` | Named pipe impersonation | SeImpersonatePrivilege |
| `service-abuse` | Writable service binary replacement | Write access to service binary |
| `token-impersonate` | SeImpersonatePrivilege → SYSTEM | Service account |
| `whoami` | Show current token + all privileges | — |

## Build

```bat
cl.exe /std:c++17 /W4 /EHsc ^
    src\main.cpp src\uac_bypass.cpp ^
    src\token_theft.cpp src\named_pipe.cpp src\service_abuse.cpp ^
    /link advapi32.lib shell32.lib ^
    /OUT:privesc.exe
```

## Usage

```bat
privesc.exe whoami
privesc.exe uac-fodhelper "C:\payload.exe"
privesc.exe uac-eventvwr
privesc.exe token-steal 4       # PID 4 = System
privesc.exe named-pipe
privesc.exe service-abuse
privesc.exe token-impersonate
```

## UAC Bypass Details

### FodHelper
- Target: `C:\Windows\System32\fodhelper.exe` (auto-elevate manifest)
- Registry: `HKCU\Software\Classes\ms-settings\shell\open\command` (default value + DelegateExecute)
- Works on: Windows 10 1703+ through 24H2 (not patched as of 2024)
- Detection: Sysmon Event 13 (registry value set) on the ms-settings key

### EventVwr
- Target: `eventvwr.msc` → `mmc.exe` (auto-elevate)
- Registry: `HKCU\Software\Classes\mscfile\shell\open\command`
- Works on: Windows 10 1507–22H2 (some builds patched)

## Token Techniques

- **Token steal**: requires `SeDebugPrivilege` (admin). Opens winlogon/lsass, duplicates primary token, spawns new process
- **Named pipe**: create pipe → coerce SYSTEM to connect (PrintSpoofer/Potato-style) → `ImpersonateNamedPipeClient` → spawn shell
- **SeImpersonatePrivilege**: common on service accounts (IIS, SQL Server) — escalate from service to SYSTEM
