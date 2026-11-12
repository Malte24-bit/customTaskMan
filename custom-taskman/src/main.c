#include <windows.h>
#include <stdio.h>

// Helper to convert FILETIME to unsigned long long
static unsigned long long FileTimeToInt64(const FILETIME *ft) {
    ULARGE_INTEGER u;
    u.LowPart = ft->dwLowDateTime;
    u.HighPart = ft->dwHighDateTime;
    return u.QuadPart;
}

typedef enum {
    CUSTASMAN_OK            = 0,
    CUSTASMAN_ALLOC     = 1,
    CUSTASMAN_INVALID   = 2,
    CUSTASMAN_RANGE     = 3,
    CUSTASMAN_IO        = 4,
    CUSTASMAN_MAX       = 100
} mylib_err_t;   

// Returns CPU usage as a float (0.0 to 1.0)
// Must be called at regular intervals (e.g., 1 second apart)
float GetCPUUsage() {
    static ULONGLONG prevIdle = 0;
    static ULONGLONG prevTotal = 0;
    
    FILETIME idleTime, kernelTime, userTime;
    
    // Get current system times
    if (!GetSystemTimes(&idleTime, &kernelTime, &userTime)) {
        return -1.0f; // API call failed
    }
    
    ULONGLONG idle = FileTimeToInt64(&idleTime);
    ULONGLONG total = FileTimeToInt64(&kernelTime) + FileTimeToInt64(&userTime);
    
    if (prevIdle == 0 && prevTotal == 0) {
        // First call: just initialize previous values
        prevIdle = idle;
        prevTotal = total;
        return 0.0f;
    }
    
    // Calculate differences
    ULONGLONG idleDiff = idle - prevIdle;
    ULONGLONG totalDiff = total - prevTotal;
    
    // Update previous values
    prevIdle = idle;
    prevTotal = total;
    
    // Calculate percentage: (Total Time - Idle Time) / Total Time
    if (totalDiff == 0) return 0.0f;
    
    return 1.0f - ((float)idleDiff / totalDiff);
}

int main() {
    for (int i = 0; i < 5; i++) {
        Sleep(1000); // Wait 1 second between samples
        float usage = GetCPUUsage();
        if (usage >= 0) {
            printf("CPU Usage: %.2f%%\n", usage * 100.0f);
        }
        else    {
            return 
        }
    }
    return 0;
}   