# LVGL Integration

## Placement

LVGL integration belongs to `app`, with only the minimal hardware bridge in `bsp`.

## Rules

- keep LVGL tick, flush, and input bridge code thin
- isolate board-specific display and touch calls behind `bsp`
- keep screen creation and lifecycle in app-owned modules
- avoid spreading LVGL setup across unrelated files

## Recommended Boundaries

- `bsp`: flush primitive, touch read primitive, backlight primitive
- `app`: LVGL init, task loop, theme/style setup, screen routing

## Display Bring-Up Order

When a new LCD path is being brought up, validate in this order:

1. `bsp` panel init can clear the whole visible area with a raw full-screen color fill
2. panel orientation and panel RAM gap are verified before suspecting LVGL dirty-area behavior
3. only after raw full-screen fills are correct, add LVGL flush and screen routing
4. only after LVGL full-screen background is correct, debug widget placement and page flow

This ordering matters because a partially-correct screen can easily mislead debugging:

- text may render correctly
- the top region may look valid
- the bottom region may retain stale panel RAM or garbage

In that situation, do not assume LVGL invalidation is the root cause.
First verify panel memory mapping and panel gap.

## T-Watch S3 ST7789 Bring-Up Pitfall

For the TTGO T-Watch S3, the ST7789 path should treat panel mapping as a hardware contract,
not as a UI concern.

Observed failure mode:

- top portion of the display updates correctly
- bottom roughly one-third remains garbled across screen changes
- LVGL labels and centered text still appear to work

Root cause for this project:

- the panel needed an explicit `esp_lcd_panel_set_gap(panel, 0, 80)` during BSP init

Debug rule:

- if a `240x240` watch display shows stable corruption on a fixed lower region,
  check panel RAM geometry and `x_gap/y_gap` before changing LVGL render flow

Temporary verification helpers are acceptable during bring-up:

- raw `lcd_fill_color()` full-screen clear in `bsp`
- placeholder full-screen black background before loading a screen

But these helpers should support diagnosis, not replace correct panel configuration.

## Anti-Patterns

- direct sensor or bus transactions inside LVGL callbacks
- screen code that knows raw pin or driver details
- touching LVGL from the wrong task without a clear serialization rule

## Scenario: Drag Feedback For Edge-Back Gesture

### 1. Scope / Trigger

- Trigger: adding visual feedback during left-edge back gesture
- Scope: temporary LVGL object transforms owned entirely by `DisplayTask`

### 2. Signatures

Current display-owned feedback objects for `PowerMenu`:

```cpp
lv_obj_t* power_menu_content_;
lv_obj_t* power_menu_edge_hint_;
```

Display-side helper shape:

```cpp
void update_edge_swipe_visuals(int16_t dx);
void clear_edge_swipe_visuals();
```

Current V1 visual tuning:

```cpp
kEdgeSwipeVisualMaxDx = 84;
kEdgeSwipeVisualContentShift = 22;
kEdgeSwipeVisualHintWidth = 28;
```

### 3. Contracts

- only `DisplayTask` may mutate LVGL objects related to gesture feedback
- drag feedback must be visual only; it must not commit navigation by itself
- content shift uses LVGL style translation on the page content container
- edge hint uses a dedicated visual object with width and opacity derived from drag distance
- failed release must call `clear_edge_swipe_visuals()` before leaving the gesture session
- successful release may still clear visuals first, then let `SystemTask` drive the actual page transition

### 4. Validation & Error Matrix

| Visual Element | During Drag | On Failed Release | On Successful Release |
|-------|-------------|-------------------|-----------------------|
| `power_menu_content_` | translate right slightly | return to `0` | return to `0` before/while screen changes |
| `power_menu_edge_hint_` | width and opacity grow with `dx` | width `0`, transparent | width `0`, transparent |

### 5. Good/Base/Bad Cases

#### Good

- drag feedback makes it obvious that the current touch is a back gesture
- visual deformation scale follows drag amount but remains subtle

#### Base

- V1 uses simple translation + hint bar instead of heavier transform matrices or full-page physics

#### Bad

- using visual feedback only after commit
- leaving transformed LVGL styles active after cancel or page change

### 6. Tests Required

- entering `PowerMenu` starts with zero translation and hidden edge hint
- dragging from left edge visibly shifts the content and reveals the hint
- releasing below threshold restores original layout with no stuck transform

### 7. Wrong vs Correct

#### Wrong

```cpp
// callback commits app navigation and mutates LVGL from mixed contexts
post_ui_action(UiAction::NavigateBack);
lv_obj_set_x(screen, 20);
```

#### Correct

```cpp
// DisplayTask owns visuals during drag
lv_obj_set_style_translate_x(power_menu_content_, content_shift, 0);
lv_obj_set_width(power_menu_edge_hint_, hint_width);
lv_obj_set_style_bg_opa(power_menu_edge_hint_, hint_opa, 0);
```
