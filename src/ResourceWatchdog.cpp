#include "ResourceWatchdog.hpp"
#include <psapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <thread>
#include <unordered_set>

namespace VesperaDesk {

uint64_t ResourceWatchdog::fileTimeToUint64(const FILETIME& ft) {
    ULARGE_INTEGER uli{};
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    return uli.QuadPart;
}

std::string ResourceWatchdog::wideToUtf8(const std::wstring& wstr) {
    if (wstr.empty()) {
        return {};
    }
    int sizeNeeded = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), static_cast<int>(wstr.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(sizeNeeded, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), static_cast<int>(wstr.size()), utf8.data(), sizeNeeded, nullptr, nullptr);
    return utf8;
}

ResourceWatchdog::ResourceWatchdog() {
    unsigned int cores = std::thread::hardware_concurrency();
    logicalProcessors_ = (cores > 0) ? cores : 1;
    forceRefresh();
}

void ResourceWatchdog::updateIfNeeded(double currentTimeSec) {
    if (currentTimeSec - lastRefreshTime_ >= 1.5) {
        lastRefreshTime_ = currentTimeSec;
        forceRefresh();

        if ((ramLoadPercent_ >= static_cast<int>(ramAlertThreshold_) ||
             totalCpuPercent_ >= cpuAlertThreshold_) &&
            (currentTimeSec - lastAlertTimestamp_ >= 15.0)) {
            lastAlertTimestamp_ = currentTimeSec;
            std::time_t now = std::time(nullptr);
            std::tm localTm{};
            localtime_s(&localTm, &now);
            char timeStr[16] = {};
            std::strftime(timeStr, sizeof(timeStr), "%H:%M:%S", &localTm);

            std::string topProcName = processes_.empty() ? "brak" : processes_.front().name;
            char alertBuf[256] = {};
            std::snprintf(
                alertBuf,
                sizeof(alertBuf),
                "[%s] Alert obciazenia! CPU: %.1f%% | RAM: %d%% (%.1f / %.1f GB) | Lider: %s",
                timeStr,
                totalCpuPercent_,
                ramLoadPercent_,
                usedRamGb_,
                totalRamGb_,
                topProcName.c_str()
            );
            alerts_.insert(alerts_.begin(), alertBuf);
            if (alerts_.size() > 25) {
                alerts_.resize(25);
            }
        }
    }
}

void ResourceWatchdog::forceRefresh() {
    MEMORYSTATUSEX memStatus{};
    memStatus.dwLength = sizeof(MEMORYSTATUSEX);
    if (GlobalMemoryStatusEx(&memStatus)) {
        constexpr double bytesPerGb = 1024.0 * 1024.0 * 1024.0;
        totalRamGb_ = static_cast<double>(memStatus.ullTotalPhys) / bytesPerGb;
        usedRamGb_ = static_cast<double>(memStatus.ullTotalPhys - memStatus.ullAvailPhys) / bytesPerGb;
        ramLoadPercent_ = static_cast<int>(memStatus.dwMemoryLoad);
    }

    FILETIME idleFt{}, kernelFt{}, userFt{};
    uint64_t sysTimeDelta = 0;
    if (GetSystemTimes(&idleFt, &kernelFt, &userFt)) {
        uint64_t idleNow = fileTimeToUint64(idleFt);
        uint64_t kernelNow = fileTimeToUint64(kernelFt);
        uint64_t userNow = fileTimeToUint64(userFt);

        if (prevSysKernel_ > 0 || prevSysUser_ > 0) {
            uint64_t idleDiff = idleNow - prevSysIdle_;
            uint64_t kernelDiff = kernelNow - prevSysKernel_;
            uint64_t userDiff = userNow - prevSysUser_;
            sysTimeDelta = kernelDiff + userDiff;
            if (sysTimeDelta > 0) {
                double busy = static_cast<double>(sysTimeDelta - idleDiff);
                totalCpuPercent_ = std::clamp((busy / static_cast<double>(sysTimeDelta)) * 100.0, 0.0, 100.0);
            }
        }
        prevSysIdle_ = idleNow;
        prevSysKernel_ = kernelNow;
        prevSysUser_ = userNow;
    }

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return;
    }

    std::vector<ProcessMetricEntry> updatedList;
    std::unordered_set<DWORD> activePids;

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(PROCESSENTRY32W);
    if (Process32FirstW(snapshot, &pe)) {
        do {
            if (pe.th32ProcessID == 0) {
                continue;
            }
            activePids.insert(pe.th32ProcessID);

            ProcessMetricEntry entry;
            entry.pid = pe.th32ProcessID;
            entry.name = wideToUtf8(pe.szExeFile);

            HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pe.th32ProcessID);
            if (hProc != nullptr) {
                PROCESS_MEMORY_COUNTERS pmc{};
                if (GetProcessMemoryInfo(hProc, &pmc, sizeof(pmc))) {
                    entry.memoryMb = static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
                }

                entry.priorityClass = GetPriorityClass(hProc);
                if (entry.priorityClass == 0) {
                    entry.priorityClass = NORMAL_PRIORITY_CLASS;
                }

                FILETIME createFt{}, exitFt{}, pKernelFt{}, pUserFt{};
                if (GetProcessTimes(hProc, &createFt, &exitFt, &pKernelFt, &pUserFt)) {
                    uint64_t kNow = fileTimeToUint64(pKernelFt);
                    uint64_t uNow = fileTimeToUint64(pUserFt);
                    auto prevIt = prevProcessCpu_.find(pe.th32ProcessID);
                    if (prevIt != prevProcessCpu_.end() && sysTimeDelta > 0) {
                        uint64_t procDelta = (kNow - prevIt->second.kernelTime) + (uNow - prevIt->second.userTime);
                        double pct = (static_cast<double>(procDelta) / static_cast<double>(sysTimeDelta)) * 100.0;
                        entry.cpuPercent = std::clamp(pct, 0.0, 100.0);
                    }
                    prevProcessCpu_[pe.th32ProcessID] = CpuSample{ kNow, uNow };
                }

                CloseHandle(hProc);
            }

            updatedList.push_back(std::move(entry));
        } while (Process32NextW(snapshot, &pe));
    }

    CloseHandle(snapshot);

    for (auto it = prevProcessCpu_.begin(); it != prevProcessCpu_.end();) {
        if (activePids.count(it->first) == 0) {
            it = prevProcessCpu_.erase(it);
        } else {
            ++it;
        }
    }

    processes_ = std::move(updatedList);
}

double ResourceWatchdog::getTotalRamGb() const {
    return totalRamGb_;
}

double ResourceWatchdog::getUsedRamGb() const {
    return usedRamGb_;
}

int ResourceWatchdog::getRamLoadPercent() const {
    return ramLoadPercent_;
}

double ResourceWatchdog::getTotalCpuPercent() const {
    return totalCpuPercent_;
}

const std::vector<ProcessMetricEntry>& ResourceWatchdog::getProcesses() const {
    return processes_;
}

const std::vector<std::string>& ResourceWatchdog::getAlerts() const {
    return alerts_;
}

void ResourceWatchdog::clearAlerts() {
    alerts_.clear();
}

void ResourceWatchdog::setThresholds(double ramAlertPercent, double cpuAlertPercent) {
    ramAlertThreshold_ = std::clamp(ramAlertPercent, 10.0, 99.0);
    cpuAlertThreshold_ = std::clamp(cpuAlertPercent, 10.0, 99.0);
}

double ResourceWatchdog::getRamAlertThreshold() const {
    return ramAlertThreshold_;
}

double ResourceWatchdog::getCpuAlertThreshold() const {
    return cpuAlertThreshold_;
}

bool ResourceWatchdog::terminateProcessById(DWORD pid) {
    if (pid == 0 || pid == GetCurrentProcessId()) {
        return false;
    }
    HANDLE hProc = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    if (hProc == nullptr) {
        return false;
    }
    BOOL ok = TerminateProcess(hProc, 1);
    CloseHandle(hProc);
    return ok != FALSE;
}

bool ResourceWatchdog::setProcessPriorityById(DWORD pid, DWORD priorityClass) {
    if (pid == 0) {
        return false;
    }
    HANDLE hProc = OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid);
    if (hProc == nullptr) {
        return false;
    }
    BOOL ok = SetPriorityClass(hProc, priorityClass);
    CloseHandle(hProc);
    return ok != FALSE;
}

const char* ResourceWatchdog::priorityToPolishLabel(DWORD priorityClass) {
    switch (priorityClass) {
        case IDLE_PRIORITY_CLASS: return "Niski";
        case BELOW_NORMAL_PRIORITY_CLASS: return "Ponizej normy";
        case NORMAL_PRIORITY_CLASS: return "Normalny";
        case ABOVE_NORMAL_PRIORITY_CLASS: return "Powyzej normy";
        case HIGH_PRIORITY_CLASS: return "Wysoki";
        case REALTIME_PRIORITY_CLASS: return "Czas rzeczywisty";
        default: return "Normalny";
    }
}

}
