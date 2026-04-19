# Portability And Host Testing

## Goal

The best `utils` modules should build and run outside the target hardware.

## Rules

- avoid board-specific includes
- isolate time sources or inject them
- prefer plain data types and plain structs
- keep interfaces simple enough for host-side tests

## Good Candidates

- debouncing logic
- step filtering
- data smoothing
- packet parsing
- local state transitions
