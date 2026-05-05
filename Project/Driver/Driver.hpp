#ifndef DRIVER_HPP
#define DRIVER_HPP

#include <windows.h>
#include <cstdint>

// Global variables used throughout the project
extern uint64_t virtualaddy;
extern uint64_t base_address;

namespace Kernel {
    // Global variables
    extern DWORD pid;
    extern uint64_t g_process_base;

    // Driver initialization and communication
    bool checkload();
    void autth(int code);
    DWORD getpid(const wchar_t* process_name);
    uint64_t getbase();

    // Memory operations - MOUSE
    void simmousemov1(long x, long y);

    // Memory operations - READ/WRITE
    void rmem(PVOID address, PVOID buffer, size_t size);
    void wmem(PVOID address, PVOID buffer, size_t size);
}

#endif // DRIVER_HPP