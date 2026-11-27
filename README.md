# propset

A header-only C++20 library for compile-time typed property stores, composable validators, observer notifications, UI/persistence field metadata, and INI serialization.

## Features
- **Zero external dependencies** — pure standard C++20 headers.
- **`PropertySpec` & `PropertySet`**: compile-time duplicate-name checks and default-value validation (`static_assert`), typed `Get<"Key">()` / `Set<"Key">(v)`, and global + per-property observers.
- **Composable validators**: `Range`, `NonEmpty`, `LengthRange`, `AllOf`, or custom `ValidatorBase` subclasses with human-readable error formatting.
- **Opt-in field metadata (`Field.h`)**: `Editable<Spec>` and `State<Spec>` specializations with `EditorFor<>()`, `ForEachEditable`, `ForEachPersisted`, and `ForEachState` walkers.
- **INI serialization (`IniSerializer.h`)**: lossless `std::to_chars`/`std::from_chars` formatting and parsing for booleans, integers, floats, escaped strings, `std::array`, and `std::vector`.

## Building & Testing
```sh
cmake -S . -B build -DPROPSET_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```
