#pragma once
#include <string>
#include <cstdlib>
#include <Windows.h>
#include <iostream>

namespace DriverLoader {

    // Returns true on successful mapping, false otherwise
    inline bool MapKernelDriver(const std::string& kdmapperPath, const std::string& driverPath) {
        std::string command = "\"" + kdmapperPath + "\" \"" + driverPath + "\" > driverlog.txt";
        std::cout << "[DriverLoader] Mapping driver with: " << command << std::endl;
        int result = system(command.c_str());

        if (result != 0) {
            std::cerr << "[DriverLoader] Failed to map driver! kdmapper exited with code " << result << std::endl;
            return false;
        }

        // Optional: Parse driverlog.txt for confirmation if you want robust checking.

        std::cout << "[DriverLoader] Driver mapped successfully!" << std::endl;
        return true;
    }
}