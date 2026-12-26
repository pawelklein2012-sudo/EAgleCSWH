#pragma once
#include <Windows.h>
#include <TlHelp32.h>
#include <cstdint>
#include <iostream>
#include <vector>

// Stub - nie uzywamy - zachowane dla kompatybilnosci z bo7 kodem
namespace slime {
    inline uintptr_t base = 0;
    inline uintptr_t peb  = 0;
    inline HANDLE h_process = nullptr;

    inline bool valid_address(uint64_t addr) {
        return addr >= 0x10000 && addr <= 0x00007FFFFFFFFFFF;
    }

    inline bool rpm(uint64_t address, void* buffer, SIZE_T size) {
        if (!h_process || !valid_address(address)) return false;
        SIZE_T read = 0;
        return ReadProcessMemory(h_process, (LPCVOID)address, buffer, size, &read) && read == size;
    }

    inline bool wpm(uint64_t address, const void* buffer, SIZE_T size) {
        if (!h_process || !valid_address(address)) return false;
        SIZE_T written = 0;
        return WriteProcessMemory(h_process, (LPVOID)address, buffer, size, &written) && written == size;
    }

    inline void cleanup() {
        if (h_process) { CloseHandle(h_process); h_process = nullptr; }
    }
}

namespace mem {

    inline UINT32 get_process_id(const char* process_name) {
        PROCESSENTRY32 entry = {};
        entry.dwSize = sizeof(entry);
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) return 0;
        if (Process32First(snap, &entry)) {
            do {
                if (_stricmp(entry.szExeFile, process_name) == 0) {
                    CloseHandle(snap);
                    return entry.th32ProcessID;
                }
            } while (Process32Next(snap, &entry));
        }
        CloseHandle(snap);
        return 0;
    }

    inline uintptr_t get_module_base(UINT32 pid, const wchar_t* mod_name) {
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if (snap == INVALID_HANDLE_VALUE) return 0;
        MODULEENTRY32W me = {};
        me.dwSize = sizeof(me);
        if (Module32FirstW(snap, &me)) {
            do {
                if (_wcsicmp(me.szModule, mod_name) == 0) {
                    CloseHandle(snap);
                    return (uintptr_t)me.modBaseAddr;
                }
            } while (Module32NextW(snap, &me));
        }
        CloseHandle(snap);
        return 0;
    }

    template<typename T>
    T read(uint64_t address) {
        T value = {};
        slime::rpm(address, &value, sizeof(T));
        return value;
    }

    template<typename T>
    T read_chain(uint64_t base, const std::vector<uint64_t>& offsets) {
        uint64_t cur = base;
        for (size_t i = 0; i + 1 < offsets.size(); ++i) {
            cur = read<uint64_t>(cur + offsets[i]);
            if (!cur || !slime::valid_address(cur)) return T{};
        }
        return read<T>(cur + offsets.back());
    }

    inline bool attach(const char* process_name) {
        UINT32 pid = get_process_id(process_name);
        if (!pid) {
            std::cout << "Process not found: " << process_name << std::endl;
            return false;
        }
        slime::h_process = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION, FALSE, pid);
        if (!slime::h_process || slime::h_process == INVALID_HANDLE_VALUE) {
            std::cout << "OpenProcess failed" << std::endl;
            return false;
        }
        slime::base = get_module_base(pid, L"client.dll");
        if (!slime::base) {
            std::cout << "client.dll not found" << std::endl;
            return false;
        }
        return true;
    }
}
