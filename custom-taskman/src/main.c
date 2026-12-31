#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <windows.h>
#include <sysinfoapi.h>
#include <Windows.h>
#include <winternl.h>
#include <stdint.h>
#include <time.h>
#include "../../ADLX/SDK/ADLXHelper/Windows/C/ADLXHelper.h"
#include "../../ADLX/SDK/Include/IPerformanceMonitoring.h"
#include "../../ADLX/SDK/Include/IPerformanceMonitoring1.h"
#include "../../ADLX/SDK/Include/IPerformanceMonitoring2.h"
#include "../../ADLX/SDK/Include/IPerformanceMonitoring3.h"


#pragma comment(lib, "setupapi.lib")

#define MB (1024 * 1024)
#define GB (1024 * 1024 * 1024)
#define MAX_CORES 64
#define STATUS_SUCCESS ((NTSTATUS)0)


#pragma region component data error codes
typedef enum {
    SYS_OK          = 0,
    SYS_ERR_UNKNOWN_API,
    SYS_ERR_FAILED_RETRIEVAL_OF_DATA,
    SYS_ERR_INVALID_VALUE,
    SYS_ERR_FAILED_TO_INITIALIZE_ADLX,
    SYS_ERR_FAILED_TO_INITIALIZE_NTQUERY
} sys_err_t;

typedef enum {
    GPU_OK = 0,
    GPU_ERR_UNDEFINED_API,
    GPU_ERR_FAILED_RETRIEVAL_OF_DATA,
    GPU_ERR_INVALID_VALUE
} gpu_err_t;

typedef enum {
    CPU_OK = 0,
    CPU_ERR_UNDEFINED_API,
    CPU_ERR_FAILED_RETRIEVAL_OF_DATA,
    CPU_ERR_INVALID_VALUE
} cpu_sys_err_t;

typedef enum{
    RAM_OK = 0,
    RAM_ERR_UNDEFINED_API,
    RAM_ERR_FAILED_RETRIEVAL_OF_DATA,
    RAM_ERR_INVALID_VALUE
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
enum {
    GPU_HAS_TIMESTAMP      = 1u << 0,
    GPU_HAS_USAGE          = 1u << 1,
    GPU_HAS_CLOCK          = 1u << 2,
    GPU_HAS_VRAM_CLOCK     = 1u << 3,
    GPU_HAS_TEMP           = 1u << 4,
    GPU_HAS_TEMP_HOTSPOT   = 1u << 5,
    GPU_HAS_TEMP_INTAKE    = 1u << 6,
    GPU_HAS_POWER          = 1u << 7,
    GPU_HAS_TOTAL_POWER    = 1u << 8,
    GPU_HAS_FAN_SPEED      = 1u << 9,
    GPU_HAS_VRAM           = 1u << 10,
    GPU_HAS_VOLTAGE        = 1u << 11,
    /* IADLXGPUMetrics1 extension bits (adjust to match your SDK header) */
    GPU_HAS_M1_NPU_FREQ    = 1u << 12
};

typedef struct {
    adlx_int64  timestamp;
    adlx_double usage;
    adlx_double temp;
    adlx_double tempHotspot;
    adlx_double tempIntake;
    adlx_int    clock;
    adlx_int    vramClock;
    adlx_double power;
    adlx_double totalPower;
    adlx_int    fanSpeed;
    adlx_int    vram;
    adlx_int    voltage;

    /* Extension fields from IADLXGPUMetrics1 */
    adlx_int    npuFrequency;   /* Verify exact member name/type in your SDK header */

    adlx_uint32 supported;      /* Bitmask of fields that returned ADLX_OK */
    ADLX_RESULT status;         /* Base query/call status */
    ADLX_RESULT metrics1Status; /* QueryInterface / Metrics1 status */
} GPUInfo;


/*  Evaluate the expression once, then set the flag if it succeeded. */
#define SET_METRIC(out, flag, call)                \
    do {                                          \
        if (ADLX_SUCCEEDED((call))) {             \
            (out).supported |= (flag);            \
        }                                         \
    } while (0)


GPUInfo gpu_system_info(IADLXGPUMetrics* metrics) {
    GPUInfo out = {0};
    if (!metrics) {
        out.status = ADLX_INVALID_ARGS;
        return out;
    }

    out.status = ADLX_OK;
    SET_METRIC(out, GPU_HAS_TIMESTAMP,    metrics->pVtbl->TimeStamp(metrics, &out.timestamp));
    SET_METRIC(out, GPU_HAS_USAGE,        metrics->pVtbl->GPUUsage(metrics, &out.usage));
    SET_METRIC(out, GPU_HAS_CLOCK,        metrics->pVtbl->GPUClockSpeed(metrics, &out.clock));
    SET_METRIC(out, GPU_HAS_VRAM_CLOCK,   metrics->pVtbl->GPUVRAMClockSpeed(metrics, &out.vramClock));
    SET_METRIC(out, GPU_HAS_TEMP,         metrics->pVtbl->GPUTemperature(metrics, &out.temp));
    SET_METRIC(out, GPU_HAS_TEMP_HOTSPOT, metrics->pVtbl->GPUHotspotTemperature(metrics, &out.tempHotspot));
    SET_METRIC(out, GPU_HAS_TEMP_INTAKE,  metrics->pVtbl->GPUIntakeTemperature(metrics, &out.tempIntake));
    SET_METRIC(out, GPU_HAS_POWER,        metrics->pVtbl->GPUPower(metrics, &out.power));
    SET_METRIC(out, GPU_HAS_TOTAL_POWER,  metrics->pVtbl->GPUTotalBoardPower(metrics, &out.totalPower));
    SET_METRIC(out, GPU_HAS_FAN_SPEED,    metrics->pVtbl->GPUFanSpeed(metrics, &out.fanSpeed));
    SET_METRIC(out, GPU_HAS_VRAM,         metrics->pVtbl->GPUVRAM(metrics, &out.vram));
    SET_METRIC(out, GPU_HAS_VOLTAGE,      metrics->pVtbl->GPUVoltage(metrics, &out.voltage));

    /* QueryInterface mit IID-Funktion, nicht String */
    IADLXGPUMetrics1* metrics1 = NULL;
    out.metrics1Status = metrics->pVtbl->QueryInterface(
        metrics,
        IID_IADLXGPUMetrics1(),
        (void**)&metrics1
    );

    if (ADLX_SUCCEEDED(out.metrics1Status) && metrics1) {
        SET_METRIC(out, GPU_HAS_M1_NPU_FREQ,
                   metrics1->pVtbl->NPUFrequency(metrics1, &out.npuFrequency));
        metrics1->pVtbl->Release(metrics1);
    }

    return out;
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

#pragma region main loop

int main(void) {
    init_nt();
    if (!pNtQuerySystemInformation) return CPU_ERR_UNDEFINED_API;

    SYSTEM_INFO si;
    GetSystemInfo(&si);
    int nCores = (int)si.dwNumberOfProcessors;
    if (nCores > MAX_CORES) nCores = MAX_CORES;

    int *coreUsage = malloc(sizeof(int) * nCores);
    FILE *file = fopen("system_info.bin", "wb");
    if (!file) { free(coreUsage); return RAM_ERR_FAILED_RETRIEVAL_OF_DATA; }

    time_init();

    /* ADLX Initialization */
    ADLX_RESULT res = ADLXHelper_Initialize();
    if (!ADLX_SUCCEEDED(res)) { fclose(file); free(coreUsage); return SYS_ERR_FAILED_TO_INITIALIZE_ADLX; }

    IADLXSystem* sys = ADLXHelper_GetSystemServices();
    IADLXPerformanceMonitoringServices *perf = NULL;
    sys->pVtbl->GetPerformanceMonitoringServices(sys, &perf);

    IADLXGPUList *gpus = NULL;
    sys->pVtbl->GetGPUs(sys, &gpus);
    IADLXGPU *gpu = NULL;
    gpus->pVtbl->At_GPUList(gpus, gpus->pVtbl->Begin(gpus), &gpu);

    while (1) {
        LARGE_INTEGER start;
        QueryPerformanceCounter(&start);
        IADLXGPUMetrics *metrics = NULL;
        res = perf->pVtbl->GetCurrentGPUMetrics(perf, gpu, &metrics);

        GPUInfo gpuInfo = {0};
        if (ADLX_SUCCEEDED(res) && metrics) {
            gpuInfo = gpu_system_info(metrics);
            metrics->pVtbl->Release(metrics);  /* release Snapshot*/
        }

        SystemInfoRecord record = {0};
        record.timestamp = timestamp_ms();
        record.gpuStatus = (int32_t)gpuInfo.status;
        if (gpuInfo.status == ADLX_OK) {
            record.gpuUsage  = gpuInfo.usage;
            record.gpuTemp   = gpuInfo.temp;
            record.gpuClock  = gpuInfo.clock;
        }

        MEMORYSTATUSEX mem = ram_system_info();
        record.totalPhys = mem.ullTotalPhys;
        record.availPhys = mem.ullAvailPhys;
        record.cpuOverall = cpu_system_info(coreUsage, nCores);
        record.coreCount  = nCores;
        for (int i = 0; i < nCores; i++)
            record.coreUsage[i] = coreUsage[i];

        if (fwrite(&record, sizeof(record), 1, file) != 1) break;
        fflush(file);

        LARGE_INTEGER end;
        QueryPerformanceCounter(&end);
        double mseconds = (double)(end.QuadPart - start.QuadPart) / (double)g_qpc_freq.QuadPart * 1000.0;
        printf("Runtime: %.3f ms\n", mseconds);

        Sleep(100);
    }
    #pragma endregion main loop

    /* Aufräumen – in umgekehrter Reihenfolge */
    gpus->pVtbl->Release(gpus);
    perf->pVtbl->Release(perf);
    ADLXHelper_Terminate();

    fclose(file);
    free(coreUsage);
    return SYS_OK;
}   

 