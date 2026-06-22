#include <iostream>
#include <string>
#include <windows.h>
#include <psapi.h>
#include <iomanip>

uint64_t fileTimeToUint64(const FILETIME& time) {
    ULARGE_INTEGER value{};
    value.LowPart = time.dwLowDateTime;
    value.HighPart = time.dwHighDateTime;
    return value.QuadPart;
}

int main(int argc, char* argv[]) {
    // 资源
    std::wstring commandLine = L"..\\test\\icon.exe";
    STARTUPINFOW startupInfo{};
    PROCESS_INFORMATION processInfo{};
    startupInfo.cb = sizeof(startupInfo);
    FILETIME creationTime{};
    FILETIME exitTime{};
    FILETIME kernelTime{};
    FILETIME userTime{};
    PROCESS_MEMORY_COUNTERS_EX memoryCounters{};
    memoryCounters.cb = sizeof(memoryCounters);

    // 指令
    BOOL success = CreateProcessW(
        nullptr,
        commandLine.data(),
        nullptr,
        nullptr,
        FALSE,
        0,
        nullptr,
        nullptr,
        &startupInfo,
        &processInfo
    );
    /**
     * lpApplicationName: 程序文件所在位置
     * lpCommandLine: 执行的指令
     * lpProcessAttributes: 进程的安全配置
     * lpThreadAttributes: 线程的安全配置
     * bInheritHandles: 是否继承父进程的某些权柄
     * dwCreationFlags: 以哪种方法创建进程
     * lpEnvironment: 进程的环境变量
     * lpCurrentDirectory: 进程的工作目录
     */
    if (!success) {
        std::cerr << "Error: " << GetLastError() << '\n';
        return 1;
    }
    SIZE_T peakPrivateUsage = 0;

    while (true) {
        // 最多等待 10ms
        DWORD waitResult = WaitForSingleObject(
            processInfo.hProcess,
            10
        );
        // 查询当前内存
        if (GetProcessMemoryInfo(
                processInfo.hProcess,
                reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memoryCounters),
                sizeof(memoryCounters)
            )) {
                    if (memoryCounters.PrivateUsage > peakPrivateUsage) {
                    peakPrivateUsage = memoryCounters.PrivateUsage;
                }
            } else {
                std::cerr << "GetProcessMemoryInfo failed: "
                          << GetLastError() << '\n';
            }
        // 如果子进程结束，退出循环
        if (waitResult == WAIT_OBJECT_0) break;
        // 如果等待 API 出错
        if (waitResult == WAIT_FAILED) {
            std::cerr << "Wait failed: " << GetLastError() << '\n';
            break;
        }
    }
    if (!GetProcessTimes(
            processInfo.hProcess,
            &creationTime,
            &exitTime,
            &kernelTime,
            &userTime
    )) {
        std::cerr << "GetProcessTimes failed: " << GetLastError() << '\n';
    }

    // 计算CPU时间
    uint64_t kernel = fileTimeToUint64(kernelTime);
    uint64_t user = fileTimeToUint64(userTime);
    uint64_t cpuTime100ns = kernel + user;
    uint64_t cpuTimeMs = cpuTime100ns / 10000;

    // 计算内存消耗
    double peakMemoryMB = static_cast<double>(peakPrivateUsage) / 1024 / 1024;

    std::cout << "=============================\n";
    std::cout << "PID: " << processInfo.dwProcessId << '\n';
    std::cout << "Time: " << cpuTimeMs << " ms\n";
    std::cout << "Memory: " << std::fixed << std::setprecision(2) << peakMemoryMB << " MB\n";

    CloseHandle(processInfo.hThread);
    CloseHandle(processInfo.hProcess);
    // 避免Handle Leak，要关闭Handle
    return 0;
}