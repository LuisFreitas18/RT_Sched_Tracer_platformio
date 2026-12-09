# `RT_Sched_Tracer`

C++ real-time task timing tracer for FreeRTOS and embedded targets. It records job arrival, start, end, execution duration, period, deadline, and slack in a RAM ring buffer, then streams tagged `CSV,` lines over serial so a host script can capture a clean `.csv` file for offline scheduling analysis without touching flash or filesystem storage on the MCU.

Made to be used with PlatformIO.

Arduino and ESP-IDF/ESP32 are supported, but the library is portable to other RTOSes or bare-metal targets with a few weak functions.

---

## 1. Import in `platformio.ini`

Add the Git repository to `lib_deps` and point `extra_scripts` to the packaged CSV capture script (the folder name under `libdeps` matches `"name"` in `library.json`):

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = espidf
monitor_speed = 115200

lib_deps =
    https://github.com/LuisFreitas18/RT_Sched_Tracer_platformio.git

extra_scripts =
    $PROJECT_LIBDEPS_DIR/$PIOENV/rt_sched_tracer/scripts/capture_csv.py

; Optional overrides (uncomment as needed):
; monitor_port = COM5
; custom_csv_output = trace.csv
; custom_csv_duration = 10
; build_flags = -DENABLE_SCHED_TRACER=0
; build_flags = -DSCHED_TRACER_RING_CAP=1024
```

---

## 2. Use in Your Firmware

Include `rt_sched_tracer.h`, register each periodic task with its period and relative deadline in microseconds, mark job boundaries, and flush queued rows from a low-priority task or loop (`// <-- TRACER` marks the library-specific lines):

```cpp
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_rom_sys.h"
#include "rt_sched_tracer.h"                         // <-- TRACER

static sched_task_ctx_t *s_ctrl_ctx = nullptr;       // <-- TRACER

static void control_task(void *arg) {
    constexpr uint32_t kPeriodMs = 20;
    constexpr uint32_t kPeriodUs = kPeriodMs * 1000;
    constexpr uint32_t kDeadlineUs = 15000;

    s_ctrl_ctx = SCHED_TRACE_REG("ctrl_loop", kPeriodUs, kDeadlineUs); // <-- TRACER

    TickType_t last_wake = xTaskGetTickCount();
    uint32_t job_id = 0;

    while (true) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(kPeriodMs));
        SCHED_TRACE_ARRIVE(s_ctrl_ctx);              // <-- TRACER
        SCHED_TRACE_START(s_ctrl_ctx);               // <-- TRACER

        // Your real-time task work here
        esp_rom_delay_us(800);

        SCHED_TRACE_END(s_ctrl_ctx, ++job_id);       // <-- TRACER
    }
}

static void trace_flush_task(void *arg) {
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(250));
        SCHED_TRACE_FLUSH(64);                       // <-- TRACER
    }
}

extern "C" void app_main(void) {
    SCHED_TRACE_INIT();                              // <-- TRACER
    xTaskCreatePinnedToCore(control_task, "ctrl_loop", 4096, nullptr, 5, nullptr, 1);
    xTaskCreatePinnedToCore(trace_flush_task, "trace_flush", 4096, nullptr, 1, nullptr, 0);
}
```

---

## 3. Capture the CSV File

1. Close any open serial monitor holding the COM port.
2. Run the custom PlatformIO target:
   ```bash
   pio run -e esp32dev -t capture_csv
   ```
3. The script filters `TRACECSV,` lines from serial output, strips the `TRACECSV,` prefix, leaves normal debug logs in the console, and writes rows to `trace.csv` (or your `custom_csv_output` path):
   ```csv
   seq,task,job_id,core,arrival_us,start_us,end_us,exec_us,period_us,deadline_us,slack_us,deadline_miss
   ```

---

## 4. Configuration & Portability

* **Ring buffer capacity:** Override `SCHED_TRACER_RING_CAP` (default `512`) via `-DSCHED_TRACER_RING_CAP=...` in `build_flags` to trade RAM for longer burst buffering.
* **Compile out tracing:** Pass `-DENABLE_SCHED_TRACER=0` in `build_flags` to turn `SCHED_TRACE_*` macros into no-ops.
* **Porting (`wd_port.cpp`):** Uses `esp_timer_get_time()` and `xPortGetCoreID()` on ESP-IDF/ESP32, `micros()` on Arduino, and `weak` functions (`sched_port_now_us`, `sched_port_core_id`, `sched_port_lock`, `sched_port_unlock`, `sched_port_print_line`) for custom or STM32 targets.