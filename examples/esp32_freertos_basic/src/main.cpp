#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_rom_sys.h"
#include "rt_sched_tracer.h"

static sched_task_ctx_t *s_fast_task_ctx = nullptr;

static void fast_periodic_task(void *arg) {
    constexpr uint32_t kPeriodMs = 20;
    [[maybe_unused]] constexpr uint32_t kPeriodUs = kPeriodMs * 1000;
    [[maybe_unused]] constexpr uint32_t kDeadlineUs = 15000;

    s_fast_task_ctx = SCHED_TRACE_REG("fast_task", kPeriodUs, kDeadlineUs);

    TickType_t last_wake = xTaskGetTickCount();
    [[maybe_unused]] uint32_t job_id = 0;

    while (true) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(kPeriodMs));
        SCHED_TRACE_ARRIVE(s_fast_task_ctx);
        SCHED_TRACE_START(s_fast_task_ctx);

        esp_rom_delay_us(800);

        SCHED_TRACE_END(s_fast_task_ctx, ++job_id);
    }
}

static void trace_flusher_task(void *arg) {
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(250));
        SCHED_TRACE_FLUSH(64);
    }
}

extern "C" void app_main(void) {
    SCHED_TRACE_INIT();
    xTaskCreatePinnedToCore(fast_periodic_task, "fast_task", 4096, nullptr, 5, nullptr, 1);
    xTaskCreatePinnedToCore(trace_flusher_task, "trace_flush", 4096, nullptr, 1, nullptr, 0);
}