# Language Profile

## Default Language

Use restricted embedded C++ as the default language for the firmware.

## Allowed By Default

- classes and structs with clear ownership
- namespaces
- constructors for dependency wiring
- `enum class`
- `constexpr`
- references
- RAII only for simple, obvious scope-bounded cleanup

## Use Carefully

- inheritance
- virtual functions
- STL containers
- templates

These are allowed only when they clearly reduce complexity and do not obscure
memory cost or control flow.

## Avoid By Default

- exceptions
- RTTI
- widespread dynamic allocation
- template-heavy abstractions
- multiple inheritance for production modules
- macros used as pseudo-architecture

## C Compatibility

Pure logic in `utils` may be written in C or C-style C++ when that improves
portability or host testing.

Generated code, if introduced later, should keep a stable C-facing contract.
