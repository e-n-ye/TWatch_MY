# Utils Layer Guide

> Rules for portable, hardware-independent software utilities.

## Overview

`utils` contains code that should be reusable without the watch hardware.

Examples:

- ring buffers
- filters
- parsers
- small state helpers
- time and math helpers

## Pre-Development Checklist

- [ ] Read [Pure Logic Rules](./pure-logic-rules.md)
- [ ] Read [Interface Design](./interface-design.md) when adding or changing public utility APIs
- [ ] Read [Portability And Host Testing](./portability-host-testing.md)
- [ ] Read [Guides Index](../guides/index.md) if extracting shared code or changing common constants

## Ownership

`utils` must stay boring, portable, and easy to unit test.
