# Cross-Layer Thinking Guide

> Purpose: think through contracts across firmware layers before implementation.

## The Problem

Most firmware bugs happen at boundaries:

- ISR fact is translated inconsistently into app events
- BSP exposes raw details that leak into app logic
- component state duplicates app lifecycle state
- display flow reads hardware directly and bypasses contracts

## Before Implementing Cross-Layer Features

### Step 1: Map The Flow

Draw the path:

```text
ISR / Timer / Poll -> BSP -> Component -> App -> Display / Action
```

For each step, ask:

- What is the input contract?
- What is the output contract?
- Who owns retries, validation, and timing?

### Step 2: Identify Boundaries

| Boundary | Typical Issues |
|----------|----------------|
| ISR -> Task | Lost wakeups, wrong API family, too much ISR work |
| BSP -> Component | Raw register details leaking upward |
| Component -> App | Ambiguous state ownership |
| App -> Display | UI flow coupled to hardware or domain logic |

### Step 3: Define Ownership

For each boundary:

- who owns the state?
- who owns timing?
- who owns error recovery?
- who is allowed to initiate hardware access?

## Checklist

Before implementation:

- [ ] Mapped the complete layer flow
- [ ] Identified every queue/event boundary
- [ ] Defined state ownership
- [ ] Defined who may touch hardware directly

After implementation:

- [ ] Verified no layer bypasses its neighbor
- [ ] Verified ISR code stays minimal
- [ ] Verified app policy is not embedded in BSP

## Display Path Reminder

Display bugs often look like app bugs even when the root cause is in BSP panel configuration.

Before changing screen flow, ask:

- has the BSP layer proven a raw full-screen fill over the entire visible area?
- are panel RAM offsets or gaps documented for this board and controller pair?
- is the symptom tied to one physical region of the screen rather than one app state?

Example lesson from this project:

- symptom: lower ~35% of the T-Watch S3 display stayed garbled while LVGL text rendered correctly
- wrong early hypothesis: LVGL partial refresh / screen invalidation
- real cause: missing ST7789 `y_gap` configuration in BSP

Cross-layer rule:

- if a visual bug is spatially stable on the panel, verify BSP display mapping before changing app orchestration
