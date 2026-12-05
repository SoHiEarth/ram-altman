
#include <iostream>
#include <vector>
#include <memory>
#include <thread>
#include <chrono>
#include <cstdint>

#ifdef _WIN32
    #include <windows.h>
#elif defined(__APPLE__)
    #include <sys/types.h>
    #include <sys/sysctl.h>
    #include <mach/mach.h>
#else
    #include <unistd.h>
    #include <fstream>
    #include <string>
#endif

uint64_t getTotalRAM() {
#ifdef _WIN32
    MEMORYSTATUSEX s{};
    s.dwLength = sizeof(s);
    return GlobalMemoryStatusEx(&s) ? s.ullTotalPhys : 0;

#elif defined(__APPLE__)
    uint64_t ram = 0;
    size_t size = sizeof(ram);
    sysctlbyname("hw.memsize", &ram, &size, nullptr, 0);
    return ram;

#else
    long pages = sysconf(_SC_PHYS_PAGES);
    long pageSize = sysconf(_SC_PAGE_SIZE);

    if (pages <= 0 || pageSize <= 0) return 0;
    return uint64_t(pages) * pageSize;
#endif
}

uint64_t getAvailableRAM() {
#ifdef _WIN32
    MEMORYSTATUSEX s{};
    s.dwLength = sizeof(s);
    return GlobalMemoryStatusEx(&s) ? s.ullAvailPhys : 0;

#elif defined(__APPLE__)
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    vm_statistics64_data_t vm{};

    if (host_statistics64(
        mach_host_self(),
        HOST_VM_INFO64,
        reinterpret_cast<host_info64_t>(&vm),
        &count
    ) != KERN_SUCCESS) return 0;

    vm_size_t pageSize = 0;
    host_page_size(mach_host_self(), &pageSize);

    return uint64_t(vm.free_count + vm.inactive_count) * pageSize;

#else
    std::ifstream file("/proc/meminfo");
    std::string key;
    uint64_t value;
    std::string unit;

    while (file >> key >> value >> unit) {
        if (key == "MemAvailable:") {
            return value * 1024;
        }
    }
    return 0;
#endif
}

int main() {
    constexpr uint64_t MB = 1024ULL * 1024;
    constexpr uint64_t CHUNK = 100 * MB;
    constexpr uint64_t RESERVE = 1024 * MB;

    const uint64_t totalRAM = getTotalRAM();
    const uint64_t availableRAM = getAvailableRAM();

    if (!totalRAM || !availableRAM) {
        std::cerr << "Unable to detect system memory.\n";
        return 1;
    }

    std::cout << "================================\n";
    std::cout << "       SAM ALTMAN v1.0\n";
    std::cout << "================================\n";

    std::cout << "Physical RAM: "
              << totalRAM / MB << " MB\n";

    std::cout << "Available RAM: "
              << availableRAM / MB << " MB\n";

    // Leave at least 1 GB free.
    const uint64_t limit =
        availableRAM > RESERVE
        ? availableRAM - RESERVE
        : 0;

    std::cout << "Allocation limit: "
              << limit / MB << " MB\n\n";

    std::vector<std::unique_ptr<char[]>> memory;
    uint64_t consumed = 0;

    while (consumed < limit) {
        uint64_t chunkSize =
            std::min(CHUNK, limit - consumed);

        try {
            auto chunk = std::make_unique<char[]>(chunkSize);

            // Touch each page to commit physical memory.
            for (uint64_t i = 0; i < chunkSize; i += 4096) {
                chunk[i] = 42;
            }

            memory.push_back(std::move(chunk));
            consumed += chunkSize;

            std::cout << "Sam Altman consumed "
                      << consumed / MB
                      << " MB of RAM.\n";
        }
        catch (const std::bad_alloc&) {
            std::cout << "Allocation failed!\n";
            break;
        }
    }

    std::cout << "\nSam Altman has finished acquiring resources.\n";
    std::cout << "Press Enter to release the memory.\n";

    std::cin.get();

    return 0;
}

