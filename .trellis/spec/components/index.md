# Components Layer Guide

> Rules for reusable domain modules above `bsp`.

## Overview

`components` contains reusable modules that combine hardware facts, app requests,
and pure logic into domain behavior.

Examples:

- battery service
- motion interpretation
- haptics patterns
- sensor processing

## Pre-Development Checklist

- [ ] Read [Component Contracts](./component-contracts.md)
- [ ] Read [Interface Design](./interface-design.md) when creating or changing public component APIs
- [ ] Read [Component Testing](./component-testing.md)
- [ ] Read [Guides Index](../guides/index.md) if changing shared data flow or cross-layer contracts

## Ownership

`components` should not know board pins or raw ISR details.
It may keep local state when that state is intrinsic to the feature.
