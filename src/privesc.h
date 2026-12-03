// language: C++17, file: privesc.h, target: Windows 10/11, MSVC
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>

// UAC bypass techniques
bool UACBypassFodHelper(const char* payload);  // FodHelper registry hijack (no prompt)
bool UACBypassEventvwr(const char* payload);    // Event Viewer mmc.exe COM hijack

// Token manipulation
bool TokenSteal(DWORD sourcePid);              // duplicate SYSTEM token, impersonate
bool TokenImpersonation();                      // SeImpersonatePrivilege -> SYSTEM (Potato)

// Named pipe escalation
bool NamedPipeEscalation();                     // create pipe, trick SYSTEM to connect, impersonate

// Service abuse
bool ServiceAbuse();                            // find writable service binary, replace, trigger

// Utility
void PrintCurrentToken();
bool EnablePrivilege(HANDLE hToken, const wchar_t* privName);
HANDLE DuplicateSystemToken();
bool SpawnWithToken(HANDLE hToken, const char* cmd);
