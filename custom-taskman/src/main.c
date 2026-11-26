#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include <sysinfoapi.h>
#include <Windows.h>
#include <d3dkmthk.h>
#include <setupapi.h>
#include <devguid.h>
#include <Ntddvdeo.h>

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
    
    HDEVINFO hDevInfo = SetupDiGetClassDevs(
        &GUID_DEVINTERFACE_DISPLAY_ADAPTER, 
        NULL, 
        NULL, 
        DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);

    if (hDevInfo == INVALID_HANDLE_VALUE)
        return SYS_ERR_INVALID_VALUE;

    SP_DEVICE_INTERFACE_DATA ifcData = {};
    ifcData.cbSize = sizeof(SP_DEVICE_INTERFACE_DATA);

    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(hDevInfo, NULL,
        &GUID_DEVINTERFACE_DISPLAY_ADAPTER, i, &ifcData); i++)
    {
        // 3a. Benötigte Buffer-Größe abfragen
        DWORD requiredSize = 0;
        SetupDiGetDeviceInterfaceDetail(hDevInfo, &ifcData,
            NULL, 0, &requiredSize, NULL);

        // 3b. DevicePath in Buffer laden
        SP_DEVICE_INTERFACE_DETAIL_DATA* detail =
            (SP_DEVICE_INTERFACE_DETAIL_DATA*)malloc(requiredSize);
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA);

        SetupDiGetDeviceInterfaceDetail(hDevInfo, &ifcData,
            detail, requiredSize, NULL, NULL);

        // 4. DevicePath verwenden (z. B. an D3DKMTOpenAdapterFromDevicename)
        wprintf(L"GPU: %s\n", detail->DevicePath);

        free(detail);
    }

    // 5. Handle freigeben
    SetupDiDestroyDeviceInfoList(hDevInfo);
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