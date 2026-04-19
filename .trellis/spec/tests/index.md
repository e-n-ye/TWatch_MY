# Test Guide

> Rules for firmware verification.

## Overview

This project uses two complementary test categories:

- unit tests for host-testable logic
- hardware tests for board integration and device behavior

Recommended top-level layout:

```text
Tests/
  Unit_Tests/
  HW_Tests/
```

The exact build integration may evolve, but the semantic split should stay stable.

## Pre-Development Checklist

- [ ] Read [Unit Tests](./unit-tests.md) for host-testable logic changes
- [ ] Read [Hardware Tests](./hw-tests.md) for board-facing or integration changes
- [ ] Read [Fakes And Stubs](./fakes-stubs.md) when introducing seams for testing

## Strategy

Push as much verification as possible into repeatable unit tests.
Use hardware tests for what only the real board can prove.

## Layer Mapping

- `utils` -> unit tests by default
- pure logic inside `components` -> unit tests first
- `bsp` bring-up and driver wiring -> hardware tests
- `app` orchestration -> a mix of focused unit tests and hardware scenario tests

## Minimum Expectation Per Change

- logic-only change: add or update a unit test
- board-facing change: add or update a hardware test plan or test case
- bug fix: add the narrowest regression test available in the relevant category
