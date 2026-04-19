# Fakes And Stubs

## Goal

Use doubles to test logic without dragging hardware into every test.

## Rules

- fake at the boundary, not in the middle of pure logic
- keep doubles small and purpose-built
- prefer simple interfaces over complex mocking frameworks

## Good Uses

- fake sensor samples
- fake time source
- fake bus responses
- fake event producer inputs
