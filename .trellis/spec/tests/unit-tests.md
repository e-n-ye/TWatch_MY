# Unit Tests

## Scope

Unit tests should focus on:

- `utils`
- pure logic inside `components`
- local state transitions
- parsers, filters, formatters, and data transforms

## Rules

- keep tests deterministic
- test behavior, not implementation trivia
- prefer table-driven cases for state-heavy logic
- add regression tests for bug fixes

## Recommended Directory Shape

Use `Tests/Unit_Tests/` for host-side logic tests.

Suggested grouping:

- `Tests/Unit_Tests/utils/`
- `Tests/Unit_Tests/components/`
- `Tests/Unit_Tests/app/` only for orchestration logic that can run without hardware

## Naming

- test file names should track the module under test
- test case names should describe behavior, not just function names
- prefer names such as `button_core_test`, `motion_filter_test`, `battery_policy_test`

## Good Candidates

- button debounce and click-state logic
- sensor data filtering
- packet parsing
- event translation logic
- wake and sleep policy decisions that can be expressed as pure functions or local state updates

## Anti-Patterns

- host tests that pull in board drivers just to reach logic
- giant "integration-like" unit tests that hide the behavior under test
- no regression case after fixing a state-transition bug
