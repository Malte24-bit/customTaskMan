import struct
import time

RECORD = struct.Struct("<ddiiQQii64i")

with open("system_info.bin", "rb") as f:
    buffer = bytearray()
    while True:
        chunk = f.read(RECORD.size - len(buffer))
        if not chunk:
            time.sleep(0.2)
            continue

        buffer.extend(chunk)
        if len(buffer) < RECORD.size:
            continue

        values = RECORD.unpack(buffer)
        buffer.clear()

        gpu_usage, gpu_temp, gpu_clock, gpu_status = values[:4]
        total_phys, avail_phys, cpu_overall, core_count = values[4:8]
        core_usage = values[8:8 + core_count]

        print(
            f"GPU: {gpu_usage:.1f}% | {gpu_temp:.1f} C | {gpu_clock} MHz "
            f"(ADLX status {gpu_status})"
        )
        print(
            f"CPU: {cpu_overall}% | RAM: {avail_phys / 2**30:.2f} GB available / "
            f"{total_phys / 2**30:.2f} GB total"
        )
        print("Core usage:", ", ".join(f"{usage}%" for usage in core_usage), flush=True)