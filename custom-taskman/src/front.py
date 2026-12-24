from collections import deque
import os
import struct
import sys
import time
import matplotlib.pyplot as plt

# Must match your C struct layout & packing (here: 64 cores + trailing uint64 timestamp_ms)
RECORD_FORMAT = "<ddiiQQii64iQ"
RECORD_SIZE = struct.calcsize(RECORD_FORMAT)


def read_record(data: bytes) -> dict:
    (
        gpu_usage,
        gpu_temp,
        gpu_clock,
        gpu_status,
        total_phys,
        avail_phys,
        cpu_overall,
        core_count,
        *rest,
    ) = struct.unpack(RECORD_FORMAT, data)

    core_usage = rest[:64][:core_count]
    timestamp_ms = rest[64]

    return {
        "gpu_usage": gpu_usage,
        "gpu_temp": gpu_temp,
        "gpu_clock": gpu_clock,
        "gpu_status": gpu_status,
        "total_phys": total_phys,
        "avail_phys": avail_phys,
        "cpu_overall": cpu_overall,
        "core_count": core_count,
        "core_usage": core_usage,
        "timestamp": timestamp_ms,
    }


def print_record(r: dict) -> None:
    phys_used = r["total_phys"] - r["avail_phys"]
    print(f"\n{'=' * 50}")
    print(
        f"  GPU:   {r['gpu_usage']:.1f}%  |  {r['gpu_temp']:.0f}°C  |  "
        f"{r['gpu_clock']} MHz  |  Status: {r['gpu_status']}"
    )
    print(f"  CPU:   {r['cpu_overall']}%  ({r['core_count']} Kerne)")
    for i, u in enumerate(r["core_usage"]):
        bar = "█" * (u // 5) + "░" * (20 - u // 5)
        print(f"    Core {i:2d}: {bar} {u:3d}%")
    print(
        f"  RAM:   {phys_used / 1e9:.1f} / {r['total_phys'] / 1e9:.1f} GB  "
        f"({100 * (1 - r['avail_phys'] / r['total_phys']):.1f}%)"
    )
    ts_sec = r["timestamp"] / 1000.0
    print(
        f"record timestamp: {time.strftime('%Y-%m-%d %H:%M:%S', time.localtime(ts_sec))}"
    )


def main() -> None:
    filename = sys.argv[1] if len(sys.argv) > 1 else "system_info.bin"
    if not os.path.exists(filename):
        print(f"Datei nicht gefunden: {filename}")
        sys.exit(1)

    print(f"Lesen aus {filename} (Record-Größe: {RECORD_SIZE} Bytes)")
    print("Ctrl+C zum Beenden.\n")

    plt.ion()
    fig, ax = plt.subplots(3, 1, sharex=True, figsize=(9, 7))

    specs = [
        ("GPU Usage", "GPU %", "b-"),
        ("CPU Usage", "CPU %", "r-"),
        ("RAM Usage", "RAM %", "g-"),
    ]
    lines = []
    for axis, (title, ylabel, style) in zip(ax, specs):
        axis.set_title(title)
        axis.set_ylabel(ylabel)
        axis.set_ylim(0, 100)
        axis.grid(True, alpha=0.3)
        (line,) = axis.plot([], [], style, linewidth=1)
        lines.append(line)

    ax[-1].set_xlabel("Elapsed time (s)")
    ax[-1].xaxis.set_major_locator(plt.MultipleLocator(10))

    window_sec = 60.0
    keep_sec = 65.0

    t_data = deque()
    gpu_data = deque()
    cpu_data = deque()
    ram_data = deque()

    t0_ms = None
    last_draw = 0.0
    draw_interval = 0.05  # cap UI redraws at ~20 FPS while draining backlog

    with open(filename, "rb") as f:
        while True:
            pos = f.tell()
            data = f.read(RECORD_SIZE)
            if len(data) < RECORD_SIZE:
                f.seek(pos)
                time.sleep(0.02)
                continue

            r = read_record(data)
            print_record(r)

            if t0_ms is None:
                t0_ms = r["timestamp"]
            t_rel = (r["timestamp"] - t0_ms) / 1000.0

            ram_pct = 100.0 * (1.0 - r["avail_phys"] / r["total_phys"])

            t_data.append(t_rel)
            gpu_data.append(r["gpu_usage"])
            cpu_data.append(r["cpu_overall"])
            ram_data.append(ram_pct)

            cutoff = t_rel - keep_sec
            while t_data and t_data[0] < cutoff:
                t_data.popleft()
                gpu_data.popleft()
                cpu_data.popleft()
                ram_data.popleft()

            lines[0].set_data(t_data, gpu_data)
            lines[1].set_data(t_data, cpu_data)
            lines[2].set_data(t_data, ram_data)

            if t_rel > window_sec:
                ax[-1].set_xlim(t_rel - window_sec, t_rel)
            else:
                ax[-1].set_xlim(0.0, max(1.0, t_rel))

            now = time.monotonic()
            if now - last_draw >= draw_interval:
                fig.canvas.draw_idle()
                fig.canvas.flush_events()
                last_draw = now


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nBeendet.")
        plt.ioff()
        plt.close()
