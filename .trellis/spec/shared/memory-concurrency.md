# Memory And Concurrency

## Memory Rules

- Prefer static storage, stack allocation, or clearly owned long-lived objects
- Avoid casual heap allocation during steady-state runtime
- If dynamic allocation is required, document ownership and lifetime explicitly

## Blocking Rules

- Do not use busy waits
- Do not spin on flags
- Use RTOS queues, task notifications, event groups, or timers instead

## Tasking Rules

- One task should own one coherent responsibility
- Cross-task communication should use explicit messages or events
- Shared mutable state must be rare, documented, and easy to audit

## Bus Access

- I2C/SPI style shared buses should default to a gatekeeper or equivalent
  serialized ownership model
- Do not let multiple modules perform ad hoc transaction races against the same bus

## ISR Rules

- ISR code only captures facts and signals follow-up work
- Use ISR-safe APIs only
- Never perform business decisions, long transfers, or UI work inside the ISR
