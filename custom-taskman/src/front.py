import struct
import os
import time
import sys

import matplotlib.pyplot as plt
import numpy as np

RECORD_FORMAT = '<ddiiQQii64i'
RECORD_SIZE = struct.calcsize(RECORD_FORMAT)

def read_record(data: bytes):
    (gpu_usage, gpu_temp, gpu_clock, gpu_status,
     total_phys, avail_phys, cpu_overall, core_count,
     *core_usage) = struct.unpack(RECORD_FORMAT, data)
    core_usage = core_usage[:core_count]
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

# --- plot setup (once) ---
plt.ion()  # interactive mode
fig, ax = plt.subplots(2, 1)
ax[0].set_title('GPU Usage')
ax[0].set_xlabel('Zeit (s)')
ax[0].set_ylabel('GPU %')
ax[0].set_ylim(0, 100)

ax[1].set_title('CPU Usage')
ax[1].set_xlabel('Zeit (s)')
ax[1].set_ylabel('CPU %')
ax[1].set_ylim(0, 100)

xdata_gpu_usage, ydata_gpu_usage = [], []
xdata_cpu_usage, ydata_cpu_usage = [], []
line_gpu_usage, = ax[0].plot([], [], 'b-', linewidth=1)
line_cpu_usage, = ax[1].plot([], [], 'r-', linewidth=1)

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
                time.sleep(0.1)
                continue

            r = read_record(data)
            print_record(r)

            # --- update plot ---
            xdata_gpu_usage.append(len(xdata_gpu_usage))          # x = record index
            ydata_gpu_usage.append(r['gpu_usage'])      # y = GPU %
            line_gpu_usage.set_data(xdata_gpu_usage, ydata_gpu_usage)

            xdata_cpu_usage.append(len(xdata_cpu_usage))          # x = record index
            ydata_cpu_usage.append(r['cpu_overall'])    # y = CPU %
            line_cpu_usage.set_data(xdata_cpu_usage, ydata_cpu_usage)



            # sliding window: show last 60 points
            if len(xdata_gpu_usage) > 60:
                ax[0].set_xlim(xdata_gpu_usage[-60], xdata_gpu_usage[-1])
                ax[1].set_xlim(xdata_cpu_usage[-60], xdata_cpu_usage[-1])
            else:
                ax[0].set_xlim(0, max(10, len(xdata_gpu_usage)))
                ax[1].set_xlim(0, max(10, len(xdata_cpu_usage)))

            fig.canvas.draw()
            fig.canvas.flush_events()

            time.sleep(1)

if __name__ == '__main__':
    try:
        main()
    except KeyboardInterrupt:
        print("\nBeendet.")
        plt.ioff()   