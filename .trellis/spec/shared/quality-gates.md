# Quality Gates

## Required Before Hand-Off

- Build passes
- Changed code respects the active layer contracts
- No new blocking or hidden cross-layer coupling is introduced
- Logging is sufficient for bring-up and failure diagnosis
- Tests are added or updated when logic changes

## Testing Expectations

- `utils` and pure logic in `components` should prefer host-side unit tests
- Hardware integration should add board-level tests or bring-up procedures
- Bug fixes should add the narrowest regression test that proves the fix

## Review Focus

- wrong layer ownership
- hidden dynamic allocation
- unclear lifetime or ownership
- queue/event misuse
- ISR misuse
- direct hardware access from the wrong layer

## Forbidden Patterns

- temporary hacks that bypass the architecture without a documented reason
- direct calls from UI flow to raw board drivers when a component or app contract exists
- new modules without a clear owner, input contract, and output contract
