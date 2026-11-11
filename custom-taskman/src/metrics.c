#include <windows.h>
#include <stdio.h>

int main(void) {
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
        printf("Available Virtual: %llu GB\n", memInfo.ullAvailVirtual / (sizeReturnFactorGB));
    } else {
        printf("GlobalMemoryStatusEx failed with error code: %lu\n", GetLastError());
        return 1;
    }

    return 0;
}
