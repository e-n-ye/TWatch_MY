# Power Lifecycle

## Principle

Wake, sleep, charging, and display idle flow must be centralized and explicit.

## Rules

- keep lifecycle transitions in one app-owned flow
- define which events can wake the system
- define which conditions block sleep
- separate "request sleep" from "sleep completed"

## Canonical State Model

The baseline lifecycle should distinguish at least these phases:

- `Running`
- `GoingToSleep`
- `Sleeping`
- optional `AodSleeping` or `DisplayDimmed`
- `Waking`

Do not collapse "requested", "in progress", and "finished" into one boolean.

## Ownership

One app-owned orchestration module or task should own:

- current power state
- wake source handling
- sleep veto rules
- ordering of subsystem suspend and resume

Other modules may request state changes, but should not unilaterally declare them complete.

## Request And Completion Flow

Recommended pattern:

1. a module raises `SleepRequest` or `WakeRequest`
2. orchestrator validates conditions
3. orchestrator sends suspend/resume commands to affected subsystems
4. subsystems report completion or readiness
5. orchestrator commits the new state

This avoids hidden partial-sleep states.

## Wake Locks And Sleep Vetoes

If sleep can be blocked, the project should use explicit wake-lock or veto ownership:

- each blocker must have a named owner
- acquisition and release must be balanced
- long-lived blockers should be visible in logs or diagnostics

Never hide sleep prevention behind unrelated booleans.

## Wake Sources

Document which sources can wake which states:

- button
- touch
- RTC/timer
- charger insertion
- motion sensor
- communication or OTA flow

For each source, define:

- whether it wakes display only or the whole system
- whether it is valid in deep sleep, light sleep, or app sleep only
- what debounce or qualification rules apply

## Suspend And Resume Ordering

The order should be explicit for any subsystem that matters:

- display path
- touch path
- sensor sampling
- storage or flash access
- radio stack
- shared buses

Resume ordering should be reviewed separately from suspend ordering.

## Review Checklist

- [ ] Are lifecycle states explicit and non-overlapping?
- [ ] Is there one owner of the state machine, even though it is handwritten?
- [ ] Are request and completion phases distinct?
- [ ] Are sleep veto owners explicit?
- [ ] Is subsystem suspend/resume order documented?

## Review Questions

- who decides the device can sleep?
- who vetoes sleep?
- what resources must be paused before sleep?
- what resources must resume before UI becomes interactive?

## Anti-Patterns

- multiple modules directly forcing sleep or wake without a contract
- mixing display dimming and full system sleep as one uncontrolled flag
- hidden wake locks with unclear owners
- changing global power state from BSP callbacks without app orchestration
