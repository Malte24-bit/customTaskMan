#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <windows.h>
#include <sysinfoapi.h>
#include <Windows.h>
#include <winternl.h>
#include <stdint.h>
#include "../../ADLX/SDK/ADLXHelper/Windows/C/ADLXHelper.h"
#include "../../ADLX/SDK/Include/IPerformanceMonitoring.h"

#pragma comment(lib, "setupapi.lib")

#define MB (1024 * 1024)
#define GB (1024 * 1024 * 1024)
#define MAX_CORES 64
#define STATUS_SUCCESS ((NTSTATUS)0)

typedef enum {
    SYS_OK          = 0,
    SYS_ERR_UNKNOWN_API     = 1,
    SYS_ERR_FAILED_RETRIEVAL_OF_DATA = 2,
    SYS_ERR_INVALID_VALUE = 3
} sys_err_t;

typedef enum {
    GPU_OK = 0,
    GPU_ERR_UNDEFINED_API = 1,
    GPU_ERR_FAILED_RETRIEVAL_OF_DATA = 2,
    GPU_ERR_INVALID_VALUE = 3
} gpu_err_t;

typedef enum {
    CPU_OK = 0,
    CPU_ERR_UNDEFINED_API = 1,
    CPU_ERR_FAILED_RETRIEVAL_OF_DATA = 2,
    CPU_ERR_INVALID_VALUE = 3
} cpu_sys_err_t;

typedef enum{
    RAM_OK = 0,
    RAM_ERR_UNDEFINED_API = 1,
    RAM_ERR_FAILED_RETRIEVAL_OF_DATA = 2,
    RAM_ERR_INVALID_VALUE = 3
} ram_sys_err_t;

#define SystemProcessorPerformanceInformation 8

typedef NTSTATUS (*PFN_NtQuerySystemInformation)(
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
        exit(RAM_ERR_FAILED_RETRIEVAL_OF_DATA);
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
        return CPU_ERR_FAILED_RETRIEVAL_OF_DATA;

    NTSTATUS st = pNtQuerySystemInformation(SystemProcessorPerformanceInformation,
                                  spi, sizeof(*spi) * nCores, NULL);
    if (st != STATUS_SUCCESS) {
        free(spi);
        return CPU_ERR_FAILED_RETRIEVAL_OF_DATA;
    }

    static ULONGLONG prevCoreTotal[MAX_CORES] = {0}, prevCoreIdle[MAX_CORES] = {0};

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

    if (totalDelta == 0){
        return SYS_OK;
    }

    return (int)(100.0f * (1.0f - (float)idleDelta / (float)totalDelta));
}

// return struct for GPU system info
typedef struct {
    adlx_double usage;      /* GPU-Auslastung in % */
    adlx_double temp;       /* Temperatur in °C */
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

#pragma pack(push, 1)
typedef struct {
    double gpuUsage;
    double gpuTemp;
    int32_t gpuClock;
    int32_t gpuStatus;
    uint64_t totalPhys;
    uint64_t availPhys;
    int32_t cpuOverall;
    int32_t coreCount;
    int32_t coreUsage[MAX_CORES];
    uint64_t timestamp;  /* Zeitstempel in Millisekunden seit Epoch */
} SystemInfoRecord;
#pragma pack(pop)

static LARGE_INTEGER g_qpc_freq;

void time_init(void) {
    QueryPerformanceFrequency(&g_qpc_freq);
}

uint64_t elapsed_us(LARGE_INTEGER start) {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (g_qpc_freq.QuadPart == 0)
        return 0;
    return (uint64_t)(((now.QuadPart - start.QuadPart) * 1000000ULL) / g_qpc_freq.QuadPart);
}

static uint64_t timestamp_ms(void) {
    FILETIME fileTime;
    ULARGE_INTEGER fileTimeValue;

    GetSystemTimeAsFileTime(&fileTime);
    fileTimeValue.LowPart = fileTime.dwLowDateTime;
    fileTimeValue.HighPart = fileTime.dwHighDateTime;

    return (fileTimeValue.QuadPart / 10000ULL) - 11644473600000ULL;
}

int main(void) {
    init_nt();
    if (!pNtQuerySystemInformation) {
        printf("Failed to resolve NtQuerySystemInformation\n");
        return CPU_ERR_UNDEFINED_API;
    }

    SYSTEM_INFO si;
    GetSystemInfo(&si);
    int nCores = (int)si.dwNumberOfProcessors;
    if (nCores > MAX_CORES)
        nCores = MAX_CORES;

    int *coreUsage = malloc(sizeof(int) * nCores);
    if (!coreUsage)
        return CPU_ERR_FAILED_RETRIEVAL_OF_DATA;

    FILE *file = fopen("system_info.bin", "wb");
    if (file == NULL) {
        fprintf(stderr, "Error opening file for writing.\n");
        free(coreUsage);
        return RAM_ERR_FAILED_RETRIEVAL_OF_DATA;
    }

    time_init();

    while (1) {
        MEMORYSTATUSEX mem = ram_system_info();
        GPUInfo gpu = gpu_system_info();
        SystemInfoRecord record = {0};

        if (timestamp_ms()) {
            record.timestamp = (uint64_t)timestamp_ms();
        }

        record.gpuStatus = (int32_t)gpu.status;
        if (gpu.status == ADLX_OK) {
            record.gpuUsage = gpu.usage;
            record.gpuTemp = gpu.temp;
            record.gpuClock = gpu.clock;
        }
        record.totalPhys = mem.ullTotalPhys;
        record.availPhys = mem.ullAvailPhys;
        record.cpuOverall = cpu_system_info(coreUsage, nCores);
        record.coreCount = nCores;
        record.timestamp = timestamp_ms();
        for (int i = 0; i < nCores; i++)
            record.coreUsage[i] = coreUsage[i];

        if (fwrite(&record, sizeof(record), 1, file) != 1) {
            fprintf(stderr, "Error writing system information.\n");
            fclose(file);
            free(coreUsage);
            return RAM_ERR_FAILED_RETRIEVAL_OF_DATA;
        }
        if (fflush(file) != 0) {
            fprintf(stderr, "Error flushing system information.\n");
            fclose(file);
            free(coreUsage);
            return RAM_ERR_FAILED_RETRIEVAL_OF_DATA;
        }

        Sleep(100);
    }
}

 