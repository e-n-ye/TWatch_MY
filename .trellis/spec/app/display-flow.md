# Display Flow

## Ownership

Display, page flow, and LVGL orchestration belong to `app`.

## Rules

- `bsp` exposes display and touch capabilities, not product navigation rules
- page transitions should be driven by explicit app events
- wake, dim, idle, and sleep behavior should be centralized
- button and touch input should be translated before screen logic consumes it

## Recommended Split

- low-level display flush and input drivers in `bsp`
- LVGL setup and task integration in `app`
- screen/page selection in `app`
- reusable domain formatting in `components` or `utils`

## Display Debugging Heuristic

When the screen is only partially wrong, separate these two classes of bugs early:

- hardware mapping bugs: wrong panel gap, wrong orientation, wrong byte order, wrong SPI timing
- app/UI bugs: wrong screen selection, wrong invalidation, wrong widget placement

Use symptom-based triage:

- fixed lower or upper region always corrupted across multiple screens:
  suspect BSP panel config first
- text visible but background or cleared regions wrong:
  suspect panel mapping or full-screen flush before suspecting page logic
- corruption changes with business state only:
  then inspect app screen flow and LVGL object lifecycle

For this firmware, a stable lower-region corruption on T-Watch S3 was caused by missing ST7789 panel gap,
not by app event routing or LVGL task ownership.

## Anti-Patterns

- LVGL objects manipulated directly from ISR context
- business navigation embedded in display drivers
- screen code directly reading sensors or buses

## Scenario: Left-Edge Swipe Back On Watch UI

### 1. Scope / Trigger

- Trigger: pages that should support "swipe right from left edge to go back"
- Scope: watch-sized pages where touch precision is lower than phone-sized UIs

### 2. Signatures

Relevant display-side entry point:

```cpp
namespace twatch::app::display {
bool notify_touch_interrupt(uint32_t tick, uint32_t level);
}
```

Relevant UI action emitted back to app:

```cpp
UiAction::NavigateBack
```

Current V1 gesture thresholds:

```cpp
kEdgeSwipeStartMaxX = 24;
kEdgeSwipeCommitDx = 56;
kEdgeSwipeCancelDx = -18;
kEdgeSwipeMaxDy = 120;
```

### 3. Contracts

- edge swipe is app/display behavior, not BSP behavior
- only pages that are explicitly back-navigable should enable the gesture
- once a touch starts inside the left-edge window, that touch stream becomes a back-gesture session candidate
- while the candidate session is active, underlying buttons must not receive accidental clicks from that same touch stream
- commit decision happens on release, not immediately during drag
- release commits back only if:
  - horizontal distance `dx >= 56`
  - vertical drift `dy <= 120`
  - horizontal intent dominates: `dx * 2 >= dy`
- release below threshold must restore visuals and produce no navigation

### 4. Validation & Error Matrix

| Interaction | Expected Behavior | Wrong Behavior |
|-------|---------|-------------|
| left-edge drag, short release | visual feedback then restore | triggers button click underneath |
| left-edge drag, long enough release | emits `NavigateBack` | returns immediately before finger release |
| non-edge tap on power-menu button | button click works normally | gesture system steals all touches |
| left-edge candidate moving left/backward | candidate cancels quietly | app gets random `NavigateBack` |

### 5. Good/Base/Bad Cases

#### Good

- swipe-back is forgiving for one-handed watch use
- failed swipe does not trigger destructive buttons

#### Base

- gesture is enabled for `PowerMenu` first and can be generalized later

#### Bad

- using strict phone-like vertical tolerance that makes watch swipes hard to trigger
- letting failed swipe attempts click `Power Off` or `Restart`

### 6. Tests Required

- from `PowerMenu`, a clear left-edge right swipe returns to watchface
- from `PowerMenu`, a short left-edge drag does not return and does not click buttons
- non-edge taps still activate `Power Off / Restart / Cancel`

### 7. Wrong vs Correct

#### Wrong

```cpp
if (dx >= threshold) {
  post_ui_action(UiAction::NavigateBack);  // commits before release
}
```

#### Correct

```cpp
// drag updates visuals only
edge_swipe_commit_ready_ =
    dx >= kEdgeSwipeCommitDx &&
    dy <= kEdgeSwipeMaxDy &&
    (dx * 2) >= dy;

// release decides whether to emit NavigateBack
```
