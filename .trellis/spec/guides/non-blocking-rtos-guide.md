# Non-Blocking RTOS Guide

## Goal

Preserve responsiveness and debuggability in a message-driven firmware.

## Before Implementing

- [ ] Can this flow be event-driven instead of delay-driven?
- [ ] Is a queue, notification, or timer a better fit than polling?
- [ ] Does this code block a shared bus or hot task longer than necessary?
- [ ] Is the work being done in task context instead of ISR context?

## Preferred Patterns

- software timers instead of ad hoc delays
- task notifications for cheap single-consumer signaling
- queues for structured hand-off
- explicit timeout handling instead of indefinite waiting when failure matters

## Anti-Patterns

- busy loops
- polling hardware state in app code when interrupts or events exist
- long synchronous work inside high-priority tasks
- mixing sleep control with unrelated periodic work in hidden ways
