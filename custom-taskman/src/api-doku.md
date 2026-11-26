# API Überblick

Dokumentation der CPU/GPU/RAM minimal Overhead APIs

## 1. GetSystemTimes 

- Header: processthreadsapi.h
```c
    #include <processthreadsapi.h>
```
- DLL: kernel32.lib
- [Doku der API](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getsystemtimes)

## 2. GetProcessTimes

- Header: processthreadsapi.h
 ```c
 #include <processthreadsapi.h>
 ```

- DLL: kernel32.lib
- [Doku der API](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocesstimes)

### RAM

## 1. GlobalMemoryStatusEx

- Header: sysinfoapi.h
 ```c
 #include <sysinfoapi.h>
 ```

- DLL: kernel32.lib
- [Doku der API](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-globalmemorystatusex)

```c
    typedef struct _MEMORYSTATUSEX {
    DWORD dwLength;
    DWORD dwMemoryLoad;
    DWORDLONG ullTotalPhys;
    DWORDLONG ullAvailPhys;
    DWORDLONG ullTotalPageFile;
    DWORDLONG ullAvailPageFile;
    DWORDLONG ullTotalVirtual;
    DWORDLONG ullAvailVirtual;
    DWORDLONG ullAvailExtendedVirtual;
  } MEMORYSTATUSEX,*LPMEMORYSTATUSEX;
  ```
    Definition des _MEMORYSTATUSEX structs

## 2. GetProcessMemoryInfo

- Header: psapi.h
```c
 #include <psapi.h>
 ```

- DLL: psapi32.lib
- [Doku der API](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getprocessmemoryinfo)

### GPU

## D3DKMTQueryStatistics

- Header: d3dkmthk.h
```c
 #include <d3dkmthk.h>
 ```

 - DLL: gdi32.dll
 - [Doku der API](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dkmthk/nf-d3dkmthk-d3dkmtquerystatistics)

 - Hinweis: D3DKMTQueryStatistics ist offiziell als „Reserved for system use. Do not use in your driver." markiert – es ist eine interne API, die aber von Tools wie dem Task-Manager, Firefox und Process Hacker genutzt wird. Die Doku ist daher dünn; die beste Referenz ist der Process Hacker-Quellcode (siehe unten). 

### PdhCollectQueryData function

- [pdh.h](https://learn.microsoft.com/en-us/windows/win32/api/pdh/nf-pdh-pdhcollectquerydata)

- Beispiel: [[]](https://learn.microsoft.com/en-us/windows/win32/perfctrs/writing-performance-data-to-a-log-file) 

```c
#include <windows.h>
#include <stdio.h>
#include <pdh.h>
#include <pdhmsg.h>

#pragma comment(lib, "pdh.lib")

CONST PWSTR COUNTER_PATH    = L"\\Processor(0)\\% Processor Time";
CONST ULONG SAMPLE_INTERVAL_MS = 1000;

void DisplayCommandLineHelp(void)
{
    wprintf(L"The command line must include a valid log file name.\n"); 
}

void wmain(int argc, WCHAR **argv)
{
    HQUERY hQuery = NULL;
    HLOG hLog = NULL;
    PDH_STATUS pdhStatus;
    DWORD dwLogType = PDH_LOG_TYPE_CSV;
    HCOUNTER hCounter;
    DWORD dwCount;

    if (argc != 2) 
    {
        DisplayCommandLineHelp();
        goto cleanup;
    }

    // Open a query object.
    pdhStatus = PdhOpenQuery(NULL, 0, &hQuery);

    if (pdhStatus != ERROR_SUCCESS)
    {
        wprintf(L"PdhOpenQuery failed with 0x%x\n", pdhStatus);
        goto cleanup;
    }

    // Add one counter that will provide the data.
    pdhStatus = PdhAddCounter(hQuery,
        COUNTER_PATH,
        0,
        &hCounter);

    if (pdhStatus != ERROR_SUCCESS)
    {
        wprintf(L"PdhAddCounter failed with 0x%x\n", pdhStatus);
        goto cleanup;
    }

    // Open the log file for write access.
    pdhStatus = PdhOpenLog(argv[1], 
        PDH_LOG_WRITE_ACCESS | PDH_LOG_CREATE_ALWAYS,
        &dwLogType,
        hQuery,
        0, 
        NULL,
        &hLog);

    if (pdhStatus != ERROR_SUCCESS)
    {
        wprintf(L"PdhOpenLog failed with 0x%x\n", pdhStatus);
        goto cleanup;
    }
 
    // Write 10 records to the log file.
    for (dwCount = 0; dwCount < 10; dwCount++) 
    {
        wprintf(L"Writing record %d\n", dwCount);

        pdhStatus = PdhUpdateLog (hLog, NULL);
        if (ERROR_SUCCESS != pdhStatus)
        {
            wprintf(L"PdhUpdateLog failed with 0x%x\n", pdhStatus);
            goto cleanup;
        }

        // Wait one second between samples for a counter update.
        Sleep(SAMPLE_INTERVAL_MS); 
    }

cleanup:

    // Close the log file.
    if (hLog)
        PdhCloseLog (hLog, 0);

    // Close the query object.
    if (hQuery)
        PdhCloseQuery (hQuery);
}
```


D3DKMTQueryAdapterInfo – GPU-Eigenschaften abfragen
Die Funktion D3DKMTQueryAdapterInfo (aus gdi32.dll) nimmt eine D3DKMT_QUERYADAPTERINFO-Struktur entgegen:

Feld	Richtung	Zweck
hAdapter	in	Adapter-Handle (aus D3DKMTOpenAdapterFromDevicename)
Type	in	KMTQUERYADAPTERINFOTYPE – bestimmt, was abgefragt wird
pPrivateDriverData	in/out	Zeiger auf den Ziel-Buffer, dessen Layout vom Type abhängt
PrivateDriverDataSize	in/out	Größe des Buffers in Bytes

Rückgabe: NTSTATUS (STATUS_SUCCESS bei Erfolg).

Relevante Type-Werte und ihre Ergebnis-Strukturen
Type	Ergebnis-Struktur	Liefert
KMTQAITYPE_GETSEGMENTSIZE	D3DKMT_SEGMENTSIZEINFO	VRAM-Größen: DedicatedVideoMemorySize, DedicatedSystemMemorySize, SharedSystemMemorySize (alle in Bytes)
KMTQAITYPE_ADAPTERADDRESS	D3DKMT_ADAPTERADDRESS	PCIe-Adresse: BusNumber, DeviceNumber, FunctionNumber
KMTQAITYPE_ADAPTERREGISTRYINFO	D3DKMT_ADAPTERREGISTRYINFO	Registry-Strings (je MAX_PATH WCHAR): AdapterString (z. ⁠ B. „NVIDIA GeForce RTX 4090"), BiosString, DacType, ChipType
KMTQAITYPE_ADAPTERTYPE	D3DKMT_ADAPTERTYPE	Bitfelder: RenderSupported, DisplaySupported, HybridDiscrete, HybridIntegrated, ComputeOnly, Paravirtualized, …
KMTQAITYPE_DRIVERVERSION	D3DKMT_DRIVERVERSION	Treiber-Versionsnummer (Major.Minor)
KMTQAITYPE_UMD_DRIVER_VERSION	D3DKMT_UMDFILENAMEINFO	UMD-Treibername (Dateiname) und Version
KMTQAITYPE_ADAPTERGUID	GUID (16 Bytes)	Eindeutige GUID des Adapters
KMTQAITYPE_DRIVER_DESCRIPTION	D3DKMT_DRIVER_DESCRIPTION	Menschlesbarer Name des Adapters (neuer, Windows 11+)
KMTQUITYPE_GPUVERSION	D3DKMT_GPUVERSION	GPU-Architektur-Version (neuer, Windows 11+)
KMTQAITYPE_ADAPTERPERFDATA	D3DKMT_ADAPTER_PERFDATA	Performance-Daten pro Adapter (Intervalle)