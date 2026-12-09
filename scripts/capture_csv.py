import os
import time
from SCons.Script import Import

Import("env")

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    serial = None
    list_ports = None


def resolve_baud_rate(env):
    board = env.BoardConfig()
    default_baud = str(board.get("monitor.speed", "115200"))
    try:
        raw_speed = env.GetProjectOption("monitor_speed")
    except Exception:
        raw_speed = None
    return int(raw_speed) if raw_speed else int(default_baud)


def resolve_port(env):
    try:
        configured = env.GetProjectOption("monitor_port")
    except Exception:
        configured = None

    if configured and configured.strip().lower() != "auto":
        return configured.strip()

    if list_ports is None:
        return None

    ports = list(list_ports.comports())
    if not ports:
        return None

    # Prefer common USB-to-serial / ESP32 USB CDC descriptors
    preferred_tokens = ("cp210", "ch340", "ch910", "ftdi", "usb serial", "jtag", "uart")
    for p in ports:
        desc = f"{p.description or ''} {p.manufacturer or ''} {p.hwid or ''}".lower()
        if any(tok in desc for tok in preferred_tokens):
            return p.device

    return ports[0].device


def capture_csv_action(source, target, env):
    if serial is None:
        print("[TRACECSV Logger] ERROR: 'pyserial' is not installed in PlatformIO's Python environment.")
        return 1

    port = resolve_port(env)
    if not port:
        print("[TRACECSV Logger] ERROR: Could not detect a serial port. Set 'monitor_port' in platformio.ini.")
        return 1

    baud = resolve_baud_rate(env)
    try:
        out_path = env.GetProjectOption("custom_csv_output")
    except Exception:
        out_path = "trace.csv"

    try:
        duration_s = float(env.GetProjectOption("custom_csv_duration"))
    except Exception:
        duration_s = 0.0

    out_dir = os.path.dirname(out_path)
    if out_dir:
        os.makedirs(out_dir, exist_ok=True)

    print(f"[TRACECSV Logger] Port={port} Baud={baud} -> {out_path}")
    t0 = time.monotonic()

    with serial.Serial(port, baud, timeout=1) as ser, open(out_path, "w", newline="") as f:
        while True:
            if duration_s > 0 and (time.monotonic() - t0) >= duration_s:
                print(f"[TRACECSV Logger] Capture complete ({duration_s}s).")
                break

            raw = ser.readline()
            if not raw:
                continue

            line = raw.decode("utf-8", errors="ignore").strip()
            if line.startswith("TRACECSV,"):
                clean_row = line[9:]
                f.write(clean_row + "\n")
                f.flush()
                print("[TRACECSV]", clean_row)
            elif line:
                print("[LOG]", line)

    return 0


env.AddCustomTarget(
    name="capture_csv",
    dependencies=None,
    actions=[capture_csv_action],
    title="Capture CSV Trace",
    description="Dynamically detect port/baud (or read platformio.ini) and save CSV, rows",
)