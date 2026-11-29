#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include <sysinfoapi.h>
#include <Windows.h>
#include "SDK/ADLXHelper/Windows/C/ADLXHelper.h"   
#include "SDK/Include/IPerformanceMonitoring.h"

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

typedef enum {
    GPU_OK = 0,
    GPU_ERR_API = 1,
    GPU_ERR_FAILED_RETRIEVAL_OF_DATA = 2,
    GPU_ERR_INVALID_VALUE = 3
} gpu_err_t;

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

// return struct for GPU system info

typedef struct {
    adlx_int usage;      /* GPU-Auslastung in % */
    adlx_int temp;       /* Temperatur in °C */
    adlx_int clock;      /* Taktrate in MHz */
    ADLX_RESULT status;  /* ADLX_OK bei Erfolg, sonst Fehlercode */
} GPUInfo;

GPUInfo gpu_system_info(void)
{
    GPUInfo info = { 0, 0, 0, ADLX_FAIL };

    ADLX_RESULT res = ADLXHelper_Initialize();
    if (!ADLX_SUCCEEDED(res)) return info;

    IADLXSystem* aldx_sys = ADLXHelper_GetSystemServices();

    IADLXPerformanceMonitoringServices* perf = NULL;
    res = aldx_sys->pVtbl->GetPerformanceMonitoringServices(aldx_sys, &perf);
    if (!ADLX_SUCCEEDED(res)) return info;

    IADLXGPUList* gpus = NULL;
    res = aldx_sys->pVtbl->GetGPUs(aldx_sys, &gpus);
    if (!ADLX_SUCCEEDED(res)) { perf->pVtbl->Release(perf); return info; }

    IADLXGPU* oneGPU = NULL;
    res = gpus->pVtbl->At_GPUList(gpus, gpus->pVtbl->Begin(gpus), &oneGPU);
    if (!ADLX_SUCCEEDED(res)) { gpus->pVtbl->Release(gpus); perf->pVtbl->Release(perf); return info; }

    IADLXGPUMetrics* metrics = NULL;
    res = perf->pVtbl->GetCurrentGPUMetrics(perf, oneGPU, &metrics);
    if (!ADLX_SUCCEEDED(res)) {
        oneGPU->pVtbl->Release(oneGPU);
        gpus->pVtbl->Release(gpus);
        perf->pVtbl->Release(perf);
        return info;
    }

    /* Werte in Struct */
    metrics->pVtbl->GPUUsage(metrics, &info.usage);
    metrics->pVtbl->GPUTemperature(metrics, &info.temp);
    metrics->pVtbl->GPUClockSpeed(metrics, &info.clock);
    info.status = ADLX_OK;

    /* Release */
    metrics->pVtbl->Release(metrics);
    oneGPU->pVtbl->Release(oneGPU);
    gpus->pVtbl->Release(gpus);
    perf->pVtbl->Release(perf);

    return info;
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
        
        GPUInfo gpuInfo = gpu_system_info();
        if (gpuInfo.status == ADLX_OK) {    
            printf("GPU Usage: %d%%\n", gpuInfo.usage);
        } else {
            fprintf(stderr, "Failed to retrieve GPU usage.\n");
        }
        

        Sleep(1000);
    }

    // free(coreUsage); und return 0;  <- unerreichbar (while(true)), egal
    free(coreUsage);
    return 0;
}   