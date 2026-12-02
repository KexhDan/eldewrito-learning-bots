// x86 console app: injects eldorado_bots.dll into eldorado.exe and calls
// its exported StartAgent() in the remote process. Offline use only.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>

#include <iostream>
#include <string>
#include <vector>

namespace {

std::wstring fileNameOf(const std::wstring& path) {
    auto pos = path.find_last_of(L"\\/");
    return pos == std::wstring::npos ? path : path.substr(pos + 1);
}

bool findProcess(const std::wstring& name, DWORD& outPid) {
    std::vector<DWORD> ids(2048);
    DWORD needed = 0;
    if (!::EnumProcesses(ids.data(), static_cast<DWORD>(ids.size() * sizeof(DWORD)), &needed)) {
        return false;
    }
    DWORD count = needed / sizeof(DWORD);
    for (DWORD i = 0; i < count; ++i) {
        if (ids[i] == 0) continue;
        HANDLE proc = ::OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ,
                                    FALSE, ids[i]);
        if (!proc) continue;

        HMODULE modules[512];
        DWORD modulesNeeded = 0;
        if (::EnumProcessModules(proc, modules, sizeof(modules), &modulesNeeded)) {
            wchar_t baseName[MAX_PATH]{};
            if (::GetModuleBaseNameW(proc, modules[0], baseName, MAX_PATH) &&
                name == baseName) {
                outPid = ids[i];
                ::CloseHandle(proc);
                return true;
            }
        }
        ::CloseHandle(proc);
    }
    return false;
}

uintptr_t remoteModuleBase(HANDLE proc, const std::wstring& dllName) {
    std::vector<HMODULE> modules(512);
    DWORD needed = 0;
    if (!::EnumProcessModules(proc, modules.data(),
                              static_cast<DWORD>(modules.size() * sizeof(HMODULE)),
                              &needed)) {
        return 0;
    }
    DWORD count = needed / sizeof(HMODULE);
    for (DWORD i = 0; i < count; ++i) {
        wchar_t baseName[MAX_PATH]{};
        if (::GetModuleBaseNameW(proc, modules[i], baseName, MAX_PATH) &&
            dllName == baseName) {
            return reinterpret_cast<uintptr_t>(modules[i]);
        }
    }
    return 0;
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) {
        std::wcerr << L"Uso: injector.exe <NombreProceso> <ruta\\a\\eldorado_bots.dll>\n"
                   << L"Ejemplo: injector.exe eldorado.exe C:\\mods\\eldorado_bots.dll\n";
        return 1;
    }

    const std::wstring processName = argv[1];
    const std::wstring dllPath = argv[2];

    DWORD pid = 0;
    if (!findProcess(processName, pid)) {
        std::wcerr << L"No se encontró el proceso " << processName << L"\n";
        return 2;
    }
    std::wcout << L"PID: " << pid << L"\n";

    HANDLE proc = ::OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (!proc) {
        std::wcerr << L"OpenProcess falló (error " << ::GetLastError() << L")\n";
        return 3;
    }

    // 1. Write the DLL path into the remote process.
    size_t bytes = (dllPath.size() + 1) * sizeof(wchar_t);
    LPVOID remotePath = ::VirtualAllocEx(proc, nullptr, bytes,
                                         MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remotePath || !::WriteProcessMemory(proc, remotePath,
                                             dllPath.c_str(), bytes, nullptr)) {
        std::wcerr << L"No se pudo escribir la ruta en el proceso remoto\n";
        ::CloseHandle(proc);
        return 4;
    }

    // 2. LoadLibraryW in the remote process.
    HMODULE kernel32 = ::GetModuleHandleW(L"kernel32.dll");
    auto loadLibrary = reinterpret_cast<LPTHREAD_START_ROUTINE>(
        ::GetProcAddress(kernel32, "LoadLibraryW"));
    HANDLE loadThread = ::CreateRemoteThread(proc, nullptr, 0, loadLibrary,
                                             remotePath, 0, nullptr);
    if (!loadThread) {
        std::wcerr << L"CreateRemoteThread (LoadLibraryW) falló\n";
        ::CloseHandle(proc);
        return 5;
    }
    ::WaitForSingleObject(loadThread, INFINITE);
    ::CloseHandle(loadThread);
    ::VirtualFreeEx(proc, remotePath, 0, MEM_RELEASE);

    const std::wstring dllName = fileNameOf(dllPath);
    uintptr_t remoteBase = remoteModuleBase(proc, dllName);
    if (!remoteBase) {
        std::wcerr << L"La DLL no aparece en la lista de módulos remotos\n";
        ::CloseHandle(proc);
        return 6;
    }

    // 3. Compute StartAgent RVA from our own copy and call it remotely.
    HMODULE local = ::LoadLibraryW(dllPath.c_str());
    if (!local) {
        std::wcerr << L"No se pudo cargar la DLL localmente para leer el export\n";
        ::CloseHandle(proc);
        return 7;
    }
    auto startLocal = reinterpret_cast<uintptr_t>(
        ::GetProcAddress(local, "StartAgent"));
    uintptr_t rva = startLocal - reinterpret_cast<uintptr_t>(local);
    ::FreeLibrary(local);

    HANDLE agentThread = ::CreateRemoteThread(
        proc, nullptr, 0,
        reinterpret_cast<LPTHREAD_START_ROUTINE>(remoteBase + rva),
        nullptr, 0, nullptr);
    if (!agentThread) {
        std::wcerr << L"CreateRemoteThread (StartAgent) falló\n";
        ::CloseHandle(proc);
        return 8;
    }

    std::wcout << L"DLL inyectada en " << processName
               << L" (base=" << std::hex << remoteBase << std::dec << L")\n";
    ::CloseHandle(agentThread);
    ::CloseHandle(proc);
    return 0;
}
