#include "rt_sched_tracer.h"
#include <stdio.h>

namespace
{

    sched_task_ctx_t s_tasks[SCHED_TRACER_MAX_TASKS];
    size_t s_task_count = 0;

    sched_trace_row_t s_ring[SCHED_TRACER_RING_CAP];
    volatile size_t s_head = 0;
    volatile size_t s_tail = 0;
    volatile uint32_t s_seq = 0;

    sched_line_sink_t s_sink = nullptr;

    void write_line(const char *line)
    {
        if (s_sink)
        {
            s_sink(line);
        }
        else
        {
            sched_port_print_line(line);
        }
    }

    void push_row(const sched_trace_row_t &row)
    {
        sched_port_lock();
        size_t next = (s_head + 1) % SCHED_TRACER_RING_CAP;
        if (next == s_tail)
        {
            s_tail = (s_tail + 1) % SCHED_TRACER_RING_CAP; // Drop oldest on overflow
        }
        s_ring[s_head] = row;
        s_head = next;
        sched_port_unlock();
    }

    bool pop_row(sched_trace_row_t *out)
    {
        sched_port_lock();
        if (s_tail == s_head)
        {
            sched_port_unlock();
            return false;
        }
        *out = s_ring[s_tail];
        s_tail = (s_tail + 1) % SCHED_TRACER_RING_CAP;
        sched_port_unlock();
        return true;
    }

} // namespace

extern "C"
{

    void sched_tracer_init(void)
    {
        sched_port_lock();
        s_task_count = 0;
        s_head = 0;
        s_tail = 0;
        s_seq = 0;
        sched_port_unlock();

        write_line("TRACECSV,seq,task,job_id,core,arrival_us,start_us,end_us,exec_us,period_us,deadline_us,slack_us,deadline_miss");
    }

    void sched_tracer_set_sink(sched_line_sink_t sink)
    {
        sched_port_lock();
        s_sink = sink;
        sched_port_unlock();
    }

    sched_task_ctx_t *sched_tracer_register_task(const char *name,
                                                 uint32_t period_us,
                                                 uint32_t deadline_us)
    {
        sched_port_lock();
        if (s_task_count >= SCHED_TRACER_MAX_TASKS)
        {
            sched_port_unlock();
            return nullptr;
        }
        int idx = static_cast<int>(s_task_count++);
        s_tasks[idx] = sched_task_ctx_t{
            idx,
            name ? name : "task",
            period_us,
            deadline_us,
            0,
            0,
            false,
        };
        sched_task_ctx_t *ctx = &s_tasks[idx];
        sched_port_unlock();
        return ctx;
    }

    void sched_tracer_job_arrive(sched_task_ctx_t *ctx)
    {
        if (!ctx)
            return;
        ctx->arrival_us = sched_port_now_us();
        ctx->start_us = ctx->arrival_us;
        ctx->active = true;
    }

    void sched_tracer_job_start(sched_task_ctx_t *ctx)
    {
        if (!ctx || !ctx->active)
            return;
        ctx->start_us = sched_port_now_us();
    }

    void sched_tracer_job_end(sched_task_ctx_t *ctx, uint32_t job_id)
    {
        if (!ctx || !ctx->active)
            return;
        int64_t end_us = sched_port_now_us();
        int64_t exec_us = (end_us >= ctx->start_us) ? (end_us - ctx->start_us) : 0;
        int64_t abs_deadline = ctx->arrival_us + static_cast<int64_t>(ctx->deadline_us);
        int64_t slack_us = abs_deadline - end_us;
        uint8_t miss = (end_us > abs_deadline) ? 1 : 0;

        sched_port_lock();
        uint32_t seq_num = s_seq + 1;
        s_seq = seq_num;
        sched_port_unlock();

        sched_trace_row_t row{
            seq_num,
            ctx->name,
            job_id,
            sched_port_core_id(),
            ctx->arrival_us,
            ctx->start_us,
            end_us,
            exec_us,
            ctx->period_us,
            ctx->deadline_us,
            slack_us,
            miss,
        };

        push_row(row);
        ctx->active = false;
    }

    size_t sched_tracer_flush_csv(size_t max_rows)
    {
        size_t count = 0;
        char buf[256];
        sched_trace_row_t r;

        while (count < max_rows && pop_row(&r))
        {
            snprintf(buf, sizeof(buf),
                     "TRACECSV,%" PRIu32 ",%s,%" PRIu32 ",%d,%" PRId64 ",%" PRId64 ",%" PRId64 ",%" PRId64 ",%" PRIu32 ",%" PRIu32 ",%" PRId64 ",%" PRIu8,
                     r.seq, r.task_name, r.job_id, r.core_id,
                     r.arrival_us, r.start_us, r.end_us, r.exec_us,
                     r.period_us, r.deadline_us, r.slack_us, r.deadline_miss);
            write_line(buf);
            ++count;
        }
        return count;
    }

} // extern "C"