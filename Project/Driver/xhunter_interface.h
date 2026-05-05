#pragma once
#include <windows.h>
#include <cstdint>
#include <vector>
#include <iostream>
#include <string>

#define XHUNTER_DEVICE_NAME L"\\\\.\\xhunter1"
#define XH_CMD_LEN       624
#define XH_RSP_LEN       762
#define XH_REQUEST_MAGIC 0x345821ABu

#pragma pack(push, 1)
struct XH_CMD {
    uint32_t in_size;
    uint32_t magic;
    uint32_t nonce;
    uint32_t command;
    void* response_va;
    uint8_t  args[XH_CMD_LEN - 24];
};
#pragma pack(pop)

class XhunterDriver {
    HANDLE dev = INVALID_HANDLE_VALUE;
    alignas(16) uint8_t rsp_buf[768]{};

public:
    bool open() {
        dev = CreateFileW(XHUNTER_DEVICE_NAME,
            GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            NULL, OPEN_EXISTING, 0, NULL);

        if (dev == INVALID_HANDLE_VALUE) {
            std::wcerr << L"[Xhunter] Failed to open device " << XHUNTER_DEVICE_NAME
                << L", error " << GetLastError() << std::endl;
            return false;
        }
        return true;
    }
    void close() {
        if (dev != INVALID_HANDLE_VALUE) {
            CloseHandle(dev);
            dev = INVALID_HANDLE_VALUE;
        }
    }
    ~XhunterDriver() { close(); }

    int call(uint32_t cmd, const void* args = nullptr, size_t args_len = 0) {
        if (dev == INVALID_HANDLE_VALUE) return -2;
        if (args_len > sizeof(XH_CMD::args)) return -3;

        XH_CMD packet = {};
        packet.in_size = XH_CMD_LEN;
        packet.magic = XH_REQUEST_MAGIC;
        packet.nonce = 0xC0FFEE00u | cmd;
        packet.command = cmd;
        packet.response_va = rsp_buf;
        if (args && args_len)
            memcpy(packet.args, args, args_len);
        memset(rsp_buf, 0, sizeof(rsp_buf));
        DWORD wrote = 0;
        if (!WriteFile(dev, &packet, XH_CMD_LEN, &wrote, NULL)) {
            std::cerr << "[Xhunter] WriteFile failed: " << GetLastError() << std::endl;
            return -1;
        }
        return 0;
    }
    int32_t rsp_status() const { return *(int32_t*)(rsp_buf + 12); }
    uint32_t rsp_extra() const { return *(uint32_t*)(rsp_buf + 16); }
    const uint8_t* rsp_data() const { return rsp_buf; }
};