import struct
import os
import time
import sys

RECORD_FORMAT = '<ddiiQQii64i'  # little-endian, packed (no padding)
RECORD_SIZE = struct.calcsize(RECORD_FORMAT)  # should be 304

def read_record(data: bytes):
    (gpu_usage, gpu_temp, gpu_clock, gpu_status,
     total_phys, avail_phys, cpu_overall, core_count,
     *core_usage) = struct.unpack(RECORD_FORMAT, data)
    core_usage = core_usage[:core_count]  # only actual cores
    return {
        'gpu_usage': gpu_usage,
        'gpu_temp': gpu_temp,
        'gpu_clock': gpu_clock,
        'gpu_status': gpu_status,
        'total_phys': total_phys,
        'avail_phys': avail_phys,
        'cpu_overall': cpu_overall,
        'core_count': core_count,
        'core_usage': core_usage,
    }

def print_record(r: dict):
    phys_used = r['total_phys'] - r['avail_phys']
    print(f"\n{'='*50}")
    print(f"  GPU:   {r['gpu_usage']:.1f}%  |  {r['gpu_temp']:.0f}°C  |  {r['gpu_clock']} MHz  |  Status: {r['gpu_status']}")
    print(f"  CPU:   {r['cpu_overall']}%  ({r['core_count']} Kerne)")
    for i, u in enumerate(r['core_usage']):
        bar = '█' * (u // 5) + '░' * (20 - u // 5)
        print(f"    Core {i:2d}: {bar} {u:3d}%")
    print(f"  RAM:   {phys_used/1e9:.1f} / {r['total_phys']/1e9:.1f} GB  "
          f"({100*(1 - r['avail_phys']/r['total_phys']):.1f}%)")

def main():
    filename = sys.argv[1] if len(sys.argv) > 1 else 'system_info.bin'

    if not os.path.exists(filename):
        print(f"Datei nicht gefunden: {filename}")
        sys.exit(1)

    print(f"Lesen aus {filename} (Record-Größe: {RECORD_SIZE} Bytes)")
    print("Ctrl+C zum Beenden.\n")

    with open(filename, 'rb') as f:
        while True:
            data = f.read(RECORD_SIZE)
            if len(data) < RECORD_SIZE:
                # Datei noch in Schreibverarbeitung – kurz warten
                time.sleep(0.1)
                continue
            r = read_record(data)
            print_record(r)
            time.sleep(1)  # Takt: 1 Sekunde (entspricht Sleep(1000) im C-Code)

if __name__ == '__main__':
    try:
        main()
    except KeyboardInterrupt:
        print("\nBeendet.")   