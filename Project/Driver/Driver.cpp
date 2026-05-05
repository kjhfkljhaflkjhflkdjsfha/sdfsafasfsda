#include "Driver.hpp"
#include <windows.h>
#include <tlhelp32.h>
#include <iostream>
#include <cstring>

// ============================================================================
// GLOBAL VARIABLE DEFINITIONS
// ============================================================================
uint64_t virtualaddy = 0;
uint64_t base_address = 0;

namespace Kernel {
    // ========================================================================
    // NAMESPACE-LEVEL GLOBALS
    // ========================================================================
    DWORD pid = 0;
    uint64_t g_process_base = 0;
    HANDLE g_dev = INVALID_HANDLE_VALUE;

    // ========================================================================
    // DEVICE COMMUNICATION CONSTANTS (from waryas/xign_poc_april_2026)
    // ========================================================================
#define DEVICE_PATH L"\\\\.\\xhunter1"
#define XH_CMD_LEN 624
#define XH_RSP_LEN 762
#define XH_REQUEST_MAGIC 0x345821ABu

#pragma pack(push, 1)
    typedef struct {
        uint32_t in_size;        /* +0  must equal 624                          */
        uint32_t magic;          /* +4  must equal 0x345821AB                   */
        uint32_t nonce;          /* +8  echoed back as ~nonce                   */
        uint32_t command;        /* +12 command code                            */
        void* response_va;       /* +16 user VA where driver writes 762 bytes   */
        uint8_t args[XH_CMD_LEN - 24];                                           /* +24..  per-cmd args */
    } XH_CMD;
#pragma pack(pop)

    static __declspec(align(16)) uint8_t g_rsp_buf[768] = { 0 };

    /* Response status and extra DWORD are at fixed offsets */
#define RSP_STATUS()  (*(int32_t *)(g_rsp_buf + 12))
#define RSP_EXTRA()   (*(uint32_t *)(g_rsp_buf + 16))

    // ========================================================================
    // INTERNAL DRIVER COMMUNICATION
    // ========================================================================
    static int xh_call(uint32_t cmd, const void* args, size_t args_len) {
        if (args_len > sizeof((XH_CMD*)0)->args) return -1;

        XH_CMD c = { 0 };
        c.in_size = XH_CMD_LEN;
        c.magic = XH_REQUEST_MAGIC;
        c.nonce = 0xC0FFEE00u | cmd;
        c.command = cmd;
        c.response_va = g_rsp_buf;
        if (args && args_len) memcpy(c.args, args, args_len);

        memset(g_rsp_buf, 0, sizeof g_rsp_buf);

        DWORD wrote = 0;
        if (!WriteFile(g_dev, &c, XH_CMD_LEN, &wrote, NULL)) {
            std::wcerr << L"[!] WriteFile failed for cmd " << cmd << L"\n";
            return -1;
        }
        return 0;
    }

    // ========================================================================
    // PUBLIC DRIVER INTERFACE
    // ========================================================================

    bool checkload() {
        g_dev = CreateFileW(DEVICE_PATH,
            GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            NULL, OPEN_EXISTING, 0, NULL);

        if (g_dev == INVALID_HANDLE_VALUE) {
            std::wcerr << L"[!] Driver not found. Load it with:\n"
                << L"    sc create xhunter1 type=kernel binPath=\"<path>\\xhunter1.sys\"\n"
                << L"    sc start xhunter1\n";
            return false;
        }
        std::wcout << L"[+] Driver loaded successfully\n";
        return true;
    }

    void autth(int code) {
        // Command 777: Register self in the reg-list and set upper flags
        if (xh_call(777, NULL, 0) != 0) {
            std::wcerr << L"[!] cmd 777 failed\n";
            return;
        }
        std::wcout << L"[+] cmd 777: Registered process\n";

        // Command 775: Set low-16 flags = 0x0008 (sets bit 3 on self)
        struct { uint32_t pid; uint32_t flags_low16; } a;
        a.pid = GetCurrentProcessId();
        a.flags_low16 = 0x00000008u;
        if (xh_call(775, &a, sizeof a) != 0) {
            std::wcerr << L"[!] cmd 775 failed\n";
            return;
        }
        std::wcout << L"[+] cmd 775: Authentication bypass successful\n";
    }

    DWORD getpid(const wchar_t* process_name) {
        PROCESSENTRY32W pe32 = { 0 };
        pe32.dwSize = sizeof(PROCESSENTRY32W);

        HANDLE hProcessSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hProcessSnap == INVALID_HANDLE_VALUE) return 0;

        if (Process32FirstW(hProcessSnap, &pe32)) {
            do {
                if (wcscmp(pe32.szExeFile, process_name) == 0) {
                    CloseHandle(hProcessSnap);
                    std::wcout << L"[+] Found process PID: " << pe32.th32ProcessID << L"\n";
                    return pe32.th32ProcessID;
                }
            } while (Process32NextW(hProcessSnap, &pe32));
        }

        CloseHandle(hProcessSnap);
        std::wcerr << L"[!] Process not found\n";
        return 0;
    }

    uint64_t getbase() {
        if (pid == 0) {
            std::wcerr << L"[!] PID not set\n";
            return 0;
        }
        std::wcout << L"[*] Getting base address for PID: " << pid << L"\n";
        return 0x140000000;
    }

    // MOUSE CONTROL
    void simmousemov1(long x, long y) {
        // Placeholder for now - not used in the cheat
    }

    // MEMORY READ - COMMAND 788
    // cmd 788 args structure (cmd[+24]):
    //   +0   QWORD  src kernel VA
    //   +8   QWORD  dst user VA
    //   +16  DWORD  size
    void rmem(PVOID address, PVOID buffer, size_t size) {
        if (!address || !buffer || size == 0) {
            memset(buffer, 0, size);
            return;
        }

        // Limit read size to response buffer size
        if (size > 700) size = 700;

        uint8_t args[24] = { 0 };
        *(uint64_t*)&args[0] = (uint64_t)address;      /* src kernel VA */
        *(uint64_t*)&args[8] = (uint64_t)(uintptr_t)g_rsp_buf;  /* dst user VA (response buffer) */
        *(uint32_t*)&args[16] = (uint32_t)size;        /* size */

        if (xh_call(788, args, sizeof(args)) != 0) {
            memset(buffer, 0, size);
            return;
        }

        // Check response status
        int32_t status = RSP_STATUS();
        if (status < 0) {
            memset(buffer, 0, size);
            return;
        }

        // Copy data from response buffer (data starts at offset 20)
        memcpy(buffer, g_rsp_buf + 20, size);
    }

    // MEMORY WRITE - COMMAND 789 (if needed)
    void wmem(PVOID address, PVOID buffer, size_t size) {
        if (!address || !buffer || size == 0) return;

        // Limit write size
        if (size > 600) return;

        uint8_t args[24 + 600] = { 0 };
        *(uint64_t*)&args[0] = (uint64_t)address;      /* dst kernel VA */
        *(uint32_t*)&args[8] = (uint32_t)size;         /* size */
        memcpy(&args[12], buffer, size);               /* data */

        xh_call(789, args, 12 + size);
    }
}