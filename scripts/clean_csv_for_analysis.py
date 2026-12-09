import pandas as pd

cols = [
    "seq", "task", "job_id", "core",
    "arrival_us", "start_us", "end_us", "exec_us",
    "period_us", "deadline_us", "slack_us", "deadline_miss"
]
df = pd.read_csv("trace.csv", names=cols)

summary = (
    df.groupby("task", as_index=False)
      .agg(
          A=("arrival_us", lambda s: 0),
          C=("exec_us", "max"),
          T=("period_us", "first"),
          D=("deadline_us", "first"),
          B=("start_us", lambda s: 0),
      )
      .rename(columns={"task": "Name"})
)

summary.to_csv("sched_analyzer_tasks.csv", index=False)
print(summary.to_csv(index=False))