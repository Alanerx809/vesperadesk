#pragma once

#include <windows.h>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace VesperaDesk {

struct ProcessMetricEntry {
    DWORD pid = 0;
    std::string name;
    double memoryMb = 0.0;
    double cpuPercent = 0.0;
    DWORD priorityClass = NORMAL_PRIORITY_CLASS;
};

class ResourceWatchdog {
public:
    ResourceWatchdog();

    void updateIfNeeded(double currentTimeSec);
    void forceRefresh();

    double getTotalRamGb() const;
    double getUsedRamGb() const;
    int getRamLoadPercent() const;
    double getTotalCpuPercent() const;

    const std::vector<ProcessMetricEntry>& getProcesses() const;
    const std::vector<std::string>& getAlerts() const;
    void clearAlerts();

    void setThresholds(double ramAlertPercent, double cpuAlertPercent);
    double getRamAlertThreshold() const;
    double getCpuAlertThreshold() const;

    static bool terminateProcessById(DWORD pid);
    static bool setProcessPriorityById(DWORD pid, DWORD priorityClass);
    static const char* priorityToPolishLabel(DWORD priorityClass);

private:
    struct CpuSample {
        uint64_t kernelTime = 0;
        uint64_t userTime = 0;
    };

    double lastRefreshTime_ = -10.0;
    unsigned int logicalProcessors_ = 1;

    double totalRamGb_ = 0.0;
    double usedRamGb_ = 0.0;
    int ramLoadPercent_ = 0;
    double totalCpuPercent_ = 0.0;

    uint64_t prevSysIdle_ = 0;
    uint64_t prevSysKernel_ = 0;
    uint64_t prevSysUser_ = 0;
    std::unordered_map<DWORD, CpuSample> prevProcessCpu_;

    double ramAlertThreshold_ = 85.0;
    double cpuAlertThreshold_ = 85.0;
    double lastAlertTimestamp_ = -60.0;

    std::vector<ProcessMetricEntry> processes_;
    std::vector<std::string> alerts_;

    static uint64_t fileTimeToUint64(const FILETIME& ft);
    static std::string wideToUtf8(const std::wstring& wstr);
};

}
