#pragma once

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifndef SCHED_TRACER_MAX_TASKS
#define SCHED_TRACER_MAX_TASKS 16
#endif

#ifndef SCHED_TRACER_RING_CAP
#define SCHED_TRACER_RING_CAP 512
#endif

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct
    {
        int slot;
        const char *name;
        uint32_t period_us;
        uint32_t deadline_us;
        int64_t arrival_us;
        int64_t start_us;
        bool active;
    } sched_task_ctx_t;

    typedef struct
    {
        uint32_t seq;
        const char *task_name;
        uint32_t job_id;
        int core_id;
        int64_t arrival_us;
        int64_t start_us;
        int64_t end_us;
        int64_t exec_us;
        uint32_t period_us;
        uint32_t deadline_us;
        int64_t slack_us;      // (arrival + deadline) - end; negative means deadline miss
        uint8_t deadline_miss; // 1 if missed, 0 if met
    } sched_trace_row_t;

    typedef void (*sched_line_sink_t)(const char *line);

    void sched_tracer_init(void);
    void sched_tracer_set_sink(sched_line_sink_t sink);

    sched_task_ctx_t *sched_tracer_register_task(const char *name,
                                                 uint32_t period_us,
                                                 uint32_t deadline_us);

    void sched_tracer_job_arrive(sched_task_ctx_t *ctx);
    void sched_tracer_job_start(sched_task_ctx_t *ctx);
    void sched_tracer_job_end(sched_task_ctx_t *ctx, uint32_t job_id);

    // Flush up to max_rows as CSV lines; returns number of rows written
    size_t sched_tracer_flush_csv(size_t max_rows);

    // Port hooks (implemented in wd_port.cpp; weak defaults allow custom/STM32 overrides)
    int64_t sched_port_now_us(void);
    int sched_port_core_id(void);
    void sched_port_lock(void);
    void sched_port_unlock(void);
    void sched_port_print_line(const char *line);

#ifdef __cplusplus
}
#endif

#if defined(ENABLE_SCHED_TRACER) && (ENABLE_SCHED_TRACER == 1)
  #define SCHED_TRACE_INIT()                 sched_tracer_init()
  #define SCHED_TRACE_SET_SINK(fn)           sched_tracer_set_sink(fn)
  #define SCHED_TRACE_REG(name, per_us, dl_us) \
      sched_tracer_register_task((name), (per_us), (dl_us))
  #define SCHED_TRACE_ARRIVE(ctx)            sched_tracer_job_arrive(ctx)
  #define SCHED_TRACE_START(ctx)             sched_tracer_job_start(ctx)
  #define SCHED_TRACE_END(ctx, job_id)       sched_tracer_job_end((ctx), (job_id))
  #define SCHED_TRACE_FLUSH(max_rows)        sched_tracer_flush_csv(max_rows)
#else
  #define SCHED_TRACE_INIT()                 do {} while (0)
  #define SCHED_TRACE_SET_SINK(fn)           do {} while (0)
  #define SCHED_TRACE_REG(name, per_us, dl_us) ((sched_task_ctx_t *)0)
  #define SCHED_TRACE_ARRIVE(ctx)            do {} while (0)
  #define SCHED_TRACE_START(ctx)             do {} while (0)
  #define SCHED_TRACE_END(ctx, job_id)       do {} while (0)
  #define SCHED_TRACE_FLUSH(max_rows)        do { (void)(max_rows); } while (0)
#endif