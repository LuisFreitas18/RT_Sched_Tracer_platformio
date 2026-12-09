#include "rt_sched_tracer.h"
#include <stdio.h>

#if defined(ESP_PLATFORM)
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static portMUX_TYPE s_tracer_mux = portMUX_INITIALIZER_UNLOCKED;

extern "C" int64_t sched_port_now_us(void)
{
    return esp_timer_get_time();
}
extern "C" int sched_port_core_id(void)
{
    return static_cast<int>(xPortGetCoreID());
}
extern "C" void sched_port_lock(void)
{
    portENTER_CRITICAL(&s_tracer_mux);
}
extern "C" void sched_port_unlock(void)
{
    portEXIT_CRITICAL(&s_tracer_mux);
}
extern "C" void sched_port_print_line(const char *line)
{
    printf("%s\n", line);
}

#elif defined(ARDUINO)
#include <Arduino.h>

extern "C" int64_t sched_port_now_us(void)
{
    return static_cast<int64_t>(micros());
}
extern "C" int sched_port_core_id(void)
{
#if defined(ESP32)
    return static_cast<int>(xPortGetCoreID());
#else
    return 0;
#endif
}
extern "C" void sched_port_lock(void)
{
    noInterrupts();
}
extern "C" void sched_port_unlock(void)
{
    interrupts();
}
extern "C" void sched_port_print_line(const char *line)
{
    Serial.println(line);
}

#else
// Weak hooks for STM32 HAL / custom C/C++ targets
#if defined(__GNUC__) || defined(__clang__)
#define SCHED_PORT_WEAK __attribute__((weak))
#else
#define SCHED_PORT_WEAK
#endif

extern "C" SCHED_PORT_WEAK int64_t sched_port_now_us(void)
{
    return 0;
}
extern "C" SCHED_PORT_WEAK int sched_port_core_id(void)
{
    return 0;
}
extern "C" SCHED_PORT_WEAK void sched_port_lock(void) {}
extern "C" SCHED_PORT_WEAK void sched_port_unlock(void) {}
extern "C" SCHED_PORT_WEAK void sched_port_print_line(const char *line)
{
    printf("%s\n", line);
}

#undef SCHED_PORT_WEAK
#endif