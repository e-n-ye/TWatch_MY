# Component Testing

## Goal

Test domain logic as close to the logic boundary as possible.

## Rules

- pure computations should have host-side tests
- stateful logic should have transition-oriented tests
- hardware-dependent behavior should be separated from what can be tested offline

## Preferred Strategy

1. extract pure math, filtering, parsing, and state update logic
2. cover it with unit tests
3. keep the hardware binding thin
4. add hardware verification only for the binding and real-device timing
