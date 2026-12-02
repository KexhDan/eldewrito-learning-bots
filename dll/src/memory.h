#pragma once
#include <windows.h>
#include <cstddef>
#include <cstdint>

// Reads/writes addresses inside the current process (eldorado.exe).
// If `base` is the module base, addresses are treated as RVA offsets;
// otherwise they are used as absolute addresses.
class Memory {
public:
    explicit Memory(uintptr_t base) : m_base(base) {}

    bool read(uintptr_t address, void* destination, size_t length) const {
        return ::ReadProcessMemory(
            ::GetCurrentProcess(),
            reinterpret_cast<LPCVOID>(m_base + address),
            destination, length, nullptr) == TRUE;
    }

    bool write(uintptr_t address, const void* source, size_t length) const {
        return ::WriteProcessMemory(
            ::GetCurrentProcess(),
            reinterpret_cast<LPVOID>(m_base + address),
            source, length, nullptr) == TRUE;
    }

    template <typename T>
    bool readValue(uintptr_t address, T& value) const {
        return read(address, &value, sizeof(T));
    }

    template <typename T>
    bool writeValue(uintptr_t address, const T& value) const {
        return write(address, &value, sizeof(T));
    }

private:
    uintptr_t m_base;
};
