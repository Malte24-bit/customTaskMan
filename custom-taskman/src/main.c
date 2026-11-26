#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include <sysinfoapi.h>
#include <Windows.h>
#include "struct-def-d3dkmt.c"

#pragma comment(lib, "setupapi.lib")

#define MB (1024 * 1024)
#define GB (1024 * 1024 * 1024)
#define STATUS_SUCCESS ((NTSTATUS)0)

typedef enum {
    SYS_OK          = 0,
    SYS_ERR_API     = 1,
    SYS_ERR_FAILED_RETRIEVAL_OF_DATA = 2,
    SYS_ERR_INVALID_VALUE = 3
} sys_err_t;

#define SystemProcessorPerformanceInformation 8

typedef struct _SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION {
    LARGE_INTEGER IdleTime;
    LARGE_INTEGER KernelTime;
    LARGE_INTEGER UserTime;
    LARGE_INTEGER DpcTime;
    LARGE_INTEGER InterruptTime;
    ULONG         InterruptCount;
} SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION;

typedef NTSTATUS (NTAPI *PFN_NtQuerySystemInformation)(
    ULONG SystemInformationClass,
    PVOID SystemInformation,
    ULONG SystemInformationLength,
    PULONG ReturnLength
);

static PFN_NtQuerySystemInformation pNtQuerySystemInformation = NULL;

static void init_nt(void) {
    pNtQuerySystemInformation = (PFN_NtQuerySystemInformation)
        GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQuerySystemInformation");
}

MEMORYSTATUSEX ram_system_info(void) {
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(memInfo);

    if (!GlobalMemoryStatusEx(&memInfo)) {
        printf("GlobalMemoryStatusEx failed: %lu\n", GetLastError());
        exit(SYS_ERR_API);
    }
    return memInfo;
}

int cpu_system_info(int *coreUsage, int maxCores) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    int nCores = (int)si.dwNumberOfProcessors;
    if (nCores > maxCores)
        nCores = maxCores;

    SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION *spi =
        malloc(sizeof(*spi) * nCores);
    if (!spi)
        return SYS_ERR_API;

    NTSTATUS st = pNtQuerySystemInformation(SystemProcessorPerformanceInformation,
                                  spi, sizeof(*spi) * nCores, NULL);
    if (st != STATUS_SUCCESS) {
        free(spi);
        return SYS_ERR_API;
    }

    static ULONGLONG prevCoreTotal[64] = {0}, prevCoreIdle[64] = {0};

    ULONGLONG totalTime = 0, idleTime = 0;
    for (int i = 0; i < nCores; i++) {
        ULONGLONG t  = (ULONGLONG)spi[i].KernelTime.QuadPart + (ULONGLONG)spi[i].UserTime.QuadPart;
        ULONGLONG id = (ULONGLONG)spi[i].IdleTime.QuadPart;
        totalTime += t;
        idleTime  += id;

        if (prevCoreTotal[i] == 0) {
            prevCoreTotal[i] = t;
            prevCoreIdle[i]  = id;
            coreUsage[i] = 0;
        } else {
            ULONGLONG dT = t - prevCoreTotal[i];
            ULONGLONG dI = id - prevCoreIdle[i];
            prevCoreTotal[i] = t;
            prevCoreIdle[i]  = id;
            coreUsage[i] = (dT == 0) ? 0 : (int)(100.0f * (1.0f - (float)dI / (float)dT));
        }
    }
    free(spi);

    static ULONGLONG prevTotal = 0, prevIdle = 0;

    if (prevTotal == 0) {
        prevTotal = totalTime;
        prevIdle  = idleTime;
        return SYS_OK;
    }

    ULONGLONG totalDelta = totalTime - prevTotal;
    ULONGLONG idleDelta  = idleTime  - prevIdle;

    prevTotal = totalTime;
    prevIdle  = idleTime;

    if (totalDelta == 0)
        return SYS_OK;

    return (int)(100.0f * (1.0f - (float)idleDelta / (float)totalDelta));
}

int gpu_system_info(void) {
    typedef NTSTATUS (WINAPI *PD3DKMTQueryStatistics)(const D3DKMT_QUERYSTATISTICS*);
    HMODULE hGdi32 = GetModuleHandleW(L"gdi32.dll");
    auto pQuery = (PD3DKMTQueryStatistics)GetProcAddress(hGdi32, "D3DKMTQueryStatistics");
    if (!pQuery) return -1;

    LUID luid = GetAdapterLuid();

    auto sampleNode = [&](ULONG nodeId) -> ULONGLONG {
        D3DKMT_QUERYSTATISTICS q = {};
        q.Type = 5; // D3DKMT_QUERYSTATISTICS_NODE
        q.AdapterLuid = luid;
        q.QueryNode.NodeId = nodeId;

        if (NT_SUCCESS(pQuery(&q)))
            return q.QueryResult.NodeInformation.GlobalInformation.RunningTime.QuadPart;
        return 0;
    };

    // Sample 1
    ULONGLONG totalPrev = 0;
    for (ULONG i = 0; i < 8; i++)
        totalPrev += sampleNode(i);

    Sleep(1000);

    // Sample 2
    ULONGLONG totalNew = 0;
    for (ULONG i = 0; i < 8; i++)
        totalNew += sampleNode(i);

    ULONGLONG delta = totalNew - totalPrev;
    double elapsed = 10'000'000.0; // 1 second in 100ns ticks
    float usage = (float)(delta / elapsed * 100.0f);

    return (int)usage;
}




int main(void) {
    init_nt();
    if (!pNtQuerySystemInformation) {
        printf("Failed to resolve NtQuerySystemInformation\n");
        return SYS_ERR_API;
    }

    SYSTEM_INFO si;
    GetSystemInfo(&si);
    int nCores = (int)si.dwNumberOfProcessors;

    int *coreUsage = malloc(sizeof(int) * nCores);
    if (!coreUsage)
        return SYS_ERR_API;

    while ( 0 < 1) {
        MEMORYSTATUSEX mem = ram_system_info();

        printf("Total Physical Memory: %llu GB\n", mem.ullTotalPhys / GB);
        printf("Available Physical Memory: %llu GB\n", mem.ullAvailPhys / GB);
        printf("Total Page File: %llu GB\n", mem.ullTotalPageFile / GB);
        printf("Available Page File: %llu GB\n", mem.ullAvailPageFile / GB);
        printf("Total Virtual Memory: %llu GB\n", mem.ullTotalVirtual / GB);
        printf("Available Virtual Memory: %llu GB\n", mem.ullAvailVirtual / GB);
        printf("Available Extended Virtual Memory: %llu GB\n", mem.ullAvailExtendedVirtual / GB);

        int overall = cpu_system_info(coreUsage, nCores);

        if (overall >= 0) {
            printf("CPU Usage (overall): %d%%\n", overall);
            for (int i = 0; i < nCores; i++)
                printf("  Core %d: %d%%\n", i, coreUsage[i]);
        } else {
            printf("Failed to retrieve CPU usage.\n");
        }

        Sleep(1000);
    }

    // free(coreUsage); und return 0;  <- unerreichbar (while(true)), egal
    free(coreUsage);
    return 0;
}   