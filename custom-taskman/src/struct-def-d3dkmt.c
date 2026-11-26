#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>

typedef struct _D3DKMT_QUERYSTATISTICS_PREEMPTION_INFORMATION {
    ULONG PreemptionCounter[16];
} D3DKMT_QUERYSTATISTICS_PREEMPTION_INFORMATION;

typedef struct _D3DKMT_QUERYSTATISTICS_PACKET_INFORMATION {
    ULONG PacketCounter[32];
} D3DKMT_QUERYSTATISTICS_PACKET_INFORMATION;

typedef struct _D3DKMT_QUERYSTATISTICS_PROCESS_NODE_INFORMATION {
    LARGE_INTEGER RunningTime; // 100ns ticks
    ULONG         ContextSwitch;
    D3DKMT_QUERYSTATISTICS_PREEMPTION_INFORMATION PreemptionStatistics;
    D3DKMT_QUERYSTATISTICS_PACKET_INFORMATION     PacketStatistics;
    UINT64      Reserved[8];
} D3DKMT_QUERYSTATISTICS_PROCESS_NODE_INFORMATION;

typedef struct _D3DKMT_QUERYSTATISTICS_NODE_INFORMATION {
    D3DKMT_QUERYSTATISTICS_PROCESS_NODE_INFORMATION GlobalInformation;
    D3DKMT_QUERYSTATISTICS_PROCESS_NODE_INFORMATION SystemInformation;
    UINT64 Reserved[8];
} D3DKMT_QUERYSTATISTICS_NODE_INFORMATION;

typedef union _D3DKMT_QUERYSTATISTICS_RESULT {
    D3DKMT_QUERYSTATISTICS_NODE_INFORMATION NodeInformation;
    D3DKMT_QUERYSTATISTICS_PROCESS_NODE_INFORMATION ProcessNodeInformation;
} D3DKMT_QUERYSTATISTICS_RESULT;

typedef struct _D3DKMT_QUERYSTATISTICS {
    ULONG  Type;          // 5 = NODE, 6 = PROCESS_NODE
    LUID   AdapterLuid;
    HANDLE hProcess;
    D3DKMT_QUERYSTATISTICS_RESULT QueryResult;
    union {
        struct { ULONG SegmentId; } QuerySegment;
        struct { ULONG NodeId; }    QueryNode;
    };
} D3DKMT_QUERYSTATISTICS;

typedef NTSTATUS (WINAPI *PD3DKMTQueryStatistics)(const D3DKMT_QUERYSTATISTICS*);

// ---- Helper: get adapter LUID via DXGI ----
static LUID GetAdapterLuid() {
    IDXGIFactory* factory = nullptr;
    IDXGIAdapter* adapter = nullptr;
    CreateDXGIFactory(__uuidof(IDXGIFactory), (void**)&factory);
    factory->EnumAdapters(0, &adapter);
    DXGI_ADAPTER_DESC desc;
    adapter->GetDesc(&desc);
    adapter->Release();
    factory->Release();
    return desc.AdapterLuid;
}

// ---- Helper: get node count ----
static ULONG GetNodeCount(const LUID& luid) {
    D3DKMT_QUERYSTATISTICS stats = {};
    stats.Type = 0; // D3DKMT_QUERYSTATISTICS_ADAPTER
    stats.AdapterLuid = luid;

    PD3DKMTQueryStatistics pQuery = (PD3DKMTQueryStatistics)
        GetProcAddress(GetModuleHandleW(L"gdi32.dll"), "D3DKMTQueryStatistics");

    // Adapter info struct: first field is NbSegments, second is NodeCount
    // We'll just use a raw buffer to avoid full adapter struct layout
    typedef struct {
        ULONG NbSegments;
        ULONG NodeCount;
        // ... we don't care about the rest, just need NodeCount at offset 4
    } ADAPTER_INFO_MIN;

    // Actually the adapter result is complex; simplest reliable approach:
    // just try nodes 0..7 and stop when the call fails.
    return 8; // max nodes to probe
}