# Task Model

## Responsibility

Each task should have one primary job:

- system orchestration
- display/LVGL handling
- sensor acquisition
- communications
- storage/background work

## Preferred Shape

- explicit init
- endless event loop
- well-defined inputs
- well-defined outputs

## Recommended V1 Task Set

V1 does not need many tasks. Start from the smallest stable set:

- one system orchestration task
- one display or LVGL task if the UI stack requires serialization
- optional sensor or bus worker tasks only when ownership or timing requires them
- optional communication task for BLE, radio, or storage workflows if they cannot
  live cleanly inside the system task

Add a new task only when one of these is true:

- the responsibility is long-lived and independent
- the timing constraints are materially different
- serialization or ownership is clearer with a dedicated worker
- blocking or bursty work would otherwise pollute the orchestrator

## Recommended Ownership Split

- system task
  owns power state, wake policy, cross-subsystem orchestration, and top-level events
- display task
  owns LVGL thread affinity, page flow execution, and display activity notifications
- bus worker task
  owns arbitration, retries, and recovery for a shared bus
- sensor worker task
  owns periodic sampling when the cadence is not driven by UI or app orchestration

## Communication Topology

Prefer a visible graph of queues or notifications:

- ISR -> owning task
- BSP worker -> component or system task
- component -> system task
- system task -> display task

Avoid peer-to-peer chatter between many unrelated tasks.
If many tasks need to talk to each other, the orchestration boundary is probably weak.

## File And Naming Guidance

At the app layer, prefer names that reveal responsibility:

- `app_system_task.*`
- `app_display_task.*`
- `app_power_manager.*`
- `app_events.*`

Avoid anonymous names such as `task1.c` or `manager.c`.

## Rules

- do not create tasks for trivial one-function jobs
- keep queue ownership obvious
- keep task priorities justified and documented
- prefer one orchestrator task over many peer tasks with tangled callbacks
- keep every task's public input contract in one obvious header
- document stack size and priority rationale for non-trivial tasks
- prefer timers or notifications over creating a task whose only job is waiting

## Anti-Patterns

- task-per-driver without a real need
- one task controlling unrelated subsystems
- hidden global state as the real task interface
- tasks that call directly into each other's internals instead of using contracts
- "temporary" helper tasks that become permanent architecture
