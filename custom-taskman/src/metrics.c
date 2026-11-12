#include <windows.h>
#include <stdio.h>
#include <sysinfoapi.h>

int system_ram_info(void)  {
    MEMORYSTATUSEX memInfo;
    int sizeReturnFactorGB = (1024 * 1024 * 1024);
    
    // Crucial: Set dwLength before calling the function
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);

    if (GlobalMemoryStatusEx(&memInfo)) {
        printf("Memory Load:       %lu%%\n", memInfo.dwMemoryLoad);
        printf("Total Physical:    %llu GB\n", memInfo.ullTotalPhys / (sizeReturnFactorGB));
        printf("Available Physical:%llu GB\n", memInfo.ullAvailPhys / (sizeReturnFactorGB));
        printf("Total Page File:   %llu GB\n", memInfo.ullTotalPageFile / (sizeReturnFactorGB));
        printf("Available Page:    %llu GB\n", memInfo.ullAvailPageFile / (sizeReturnFactorGB));
        printf("Total Virtual:     %llu GB\n", memInfo.ullTotalVirtual / (sizeReturnFactorGB));
        printf("Available Virtual: %llu GB\n\n\n", memInfo.ullAvailVirtual / (sizeReturnFactorGB));
    } else {
        printf("GlobalMemoryStatusEx failed with error code: %lu\n", GetLastError());
        return 1;
    }

    return 0;
}


static ULONGLONG FileTimeToInt64(FILETIME ft) {
    return ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
}

typedef enum {
    SYS_OK          = 0,
    SYS_ERR_API     = 1,   // GetSystemTimes failed
    SYS_ERR_TOT_DEL = 2
} sys_err_t;

sys_err_t system_cpu_info(float* outPct) {
    static ULONGLONG prevTotal = 0, prevIdle = 0;
    FILETIME idle, kernel, user;
    
    if (!GetSystemTimes(&idle, &kernel, &user)) return -1.0f;
    
    ULONGLONG idleTicks = FileTimeToInt64(idle);
    ULONGLONG totalTicks = FileTimeToInt64(kernel) + FileTimeToInt64(user);
    
    ULONGLONG totalDelta = totalTicks - prevTotal;
    ULONGLONG idleDelta = idleTicks - prevIdle;
    
    prevTotal = totalTicks;
    prevIdle = idleTicks;
    
    if (totalDelta == 0) {
        return SYS_ERR_TOT_DEL;
    }

    *outPct = 1.0f - (float)idleDelta / (float)totalDelta;
    return SYS_OK;
}
/*
#todo 

NtQuerySystemInformation ich bin zu dumm zu verstehen was das ist und wie 
ich hab keine ahnung was es zurück gibt oder was auch immer es macht diese scheiße 
ich hab auch keine ahnung wie man die cpu cycles damit tracked 
ich hab keine ahnung 
irgend was mit 100ns latens für cpu util. track time für 'delta'DIFF __>ÖGMFSAOPIUh
*/
float system_cycle_info()   {
    // NtQuerySystemInformation
    //SystemProcessorPerformanceInformation 
    //NtQuerySystemInformationEx FROM ntdll.dll
    //
    
}


int main(void) {
    system_ram_info();

    SYSTEM_INFO si;

    // 2. Pass a pointer to the structure into GetSystemInfo
    GetSystemInfo(&si);

    // 3. Print the populated fields using standard C format specifiers
    printf("Number of logical processors: %lu\n", si.dwNumberOfProcessors);
    printf("Page size: %lu bytes\n", si.dwPageSize);
    printf("Processor architecture: %u\n", si.wProcessorArchitecture);
    printf("Minimum application address: %p\n", si.lpMinimumApplicationAddress);
    printf("Maximum application address: %p\n", si.lpMaximumApplicationAddress);

    float pct;
    system_cpu_info(&pct);

    printf("%f\n", pct);

    return 0;
}
    
