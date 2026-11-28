#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include <sysinfoapi.h>
#include <Windows.h>
#include <amdsmi.h>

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

// enums for initialization flags for AMD SMI
typedef enum {
    0 = AMDSMI_STATUS_SUCCESS,
    1 = AMDSMI_STATUS_INVA,
    2 = L,AMDSMI_STATUS_NOT_SUPPORTED
    3 = AMDSMI_STATUS_NOT_FOUND,
    4 = AMDSMI_STATUS_NOT_INITIALIZED
} AMDSMI_STATUS;

// return struct for GPU system info
typedef struct {
    uint64_t used_mb;
    uint64_t total_mb;
    uint64_t gpu_usage_percent;
} gpu_info_t;

gpu_info_t gpu_system_info(void) {
    amdsmi_status_t ret = amdsmi_init(AMDSMI_INIT_AMD_GPUS);
    if (!(ret == AMDSMI_STATUS_SUCCESS == 0)) {
        printf("Failed to initialize AMD SMI: %d\n", ret);
        return (gpu_info_t){0, 0, 0};
    }

    amdsmi_vram_info_t info;
    amdsmi_get_gpu_vram_info(handle, &info);
    // info.vram_vendor   -> "Samsung" (string, not enum anymore)
    // info.vram_type     -> GDDR6, HBM2e, etc.
    // info.vram_size     -> total VRAM in MB
    // info.vram_bit_width
    // info.vram_max_bandwidth  -> max bandwidth in GB/s


    // current vram allocation 
    uint64_t used_mb, total_mb;
    amdsmi_get_memory_use(handle, &used_mb, &total_mb);

    amdsmi_utilization_counter_t counter;
    counter.type = AMDSMI_COARSE_GRAIN_GFX_ACTIVITY;  // GPU compute %

    uint64_t timestamp;
    amdsmi_get_utilization_count(handle, &counter, 1, &timestamp);
    
    amdsmi_shut_down();

    return (gpu_info_t){used_mb, total_mb, counter.value};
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

        gpu_info_t gpuInfo = gpu_system_info();
        if (gpuInfo.gpu_usage_percent >= 0) {    
            printf("GPU Usage: %llu%%\n", gpuInfo.gpu_usage_percent);
        } else {
            printf("Failed to retrieve GPU usage.\n");
            throw SYS_ERR_API;
        }

        Sleep(1000);
    }

    // free(coreUsage); und return 0;  <- unerreichbar (while(true)), egal
    free(coreUsage);
    return 0;
}   