# propset

[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](#building--testing)
[![Header-Only](https://img.shields.io/badge/header--only-yes-brightgreen.svg)](#key-features)
[![Dependencies](https://img.shields.io/badge/dependencies-none-brightgreen.svg)](#key-features)

A header-only C++20 library for compile-time typed property stores, composable validators, observer notifications, opt-in UI/persistence field metadata, and lossless INI serialization.

```mermaid
flowchart LR
    Spec["PropertySpec&lt;T, Name, Default, Validator&gt;"] --> Store["PropertySet / Section"]
    Store --> Obs["OnChanged Observers"]
    Store --> Meta["Editable / State Field Metadata"]
    Store --> Ini["Lossless INI Format & Parse"]
```

---

## Key Features

- **Header-only, zero dependencies** — pure standard C++20 (`std::to_chars` / `std::from_chars`, `constexpr` string literals).
- **Compile-time safety** — `static_assert`s reject duplicate property names and default values that fail their own validator at compile time.
- **Typed access & observers** — `Section::Get<"Key">()`, `Section::Set<"Key">(val)`, dynamic `Resolve(name, fn)`, plus global and per-property `OnChanged` callbacks (fired only on actual value changes).
- **Composable validators** — `Range`, `NonEmpty`, `LengthRange`, `AllOf`, or custom `ValidatorBase` subclasses with human-readable error formatting.
- **Opt-in field metadata (`Field.h`)** — specialize `Editable<Spec>` or `State<Spec>` to drive dynamic UIs (`EditorFor<>()`, `ForEachEditable`, `ForEachPersisted`, `ForEachState`).
- **Lossless INI serializer (`IniSerializer.h`)** — handles booleans, integers, floats, escaped strings, `std::array`, and `std::vector` (including quoted commas).

## Quick Start

```cpp
#include "propset/PropSet.h"
#include <tuple>

struct Motion : propset::Section<std::tuple<
    propset::PropertySpec<float,   "MaxFeed",    3000.0f,    propset::Range{100.0f, 20000.0f}>,
    propset::PropertySpec<uint8_t, "Microsteps", uint8_t{16}, propset::Range{1, 64}>,
    propset::PropertySpec<bool,    "InvertDir",  false>,
    propset::PropertySpecStr<"AxisName", "X-Axis", propset::LengthRange{1, 16}>
>> {};

// Subscribe & mutate
Motion::Properties.OnChanged(Motion::Spec<"MaxFeed">, [](float v) {
    // react to change
}, false);

bool ok  = Motion::Set<"MaxFeed">(4500.0f);   // true  -> fires observer
bool bad = Motion::Set<"MaxFeed">(99999.0f);  // false -> rejected, unchanged
```

## Examples

- **[`examples/config_ini.cpp`](examples/config_ini.cpp)** — defines a validated section, attaches an observer, serializes to INI, and parses back.

```sh
cmake -S . -B build -DPROPSET_BUILD_EXAMPLES=ON
cmake --build build
./build/propset_config_ini
```

Sample output:
```text
[observer] MaxFeed changed -> 4500.0 mm/min
Set MaxFeed=4500: accepted
Set MaxFeed=99999: rejected (still 4500.0)

Serialized INI:
[Motion]
MaxFeed = 4500
Microsteps = 16
InvertDir = false
AxisName = "X-Axis"
```

## Building & Testing

```sh
cmake -S . -B build -DPROPSET_BUILD_TESTS=ON -DPROPSET_BUILD_EXAMPLES=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

### Integrating via CMake

```cmake
add_subdirectory(libs/propset)
target_link_libraries(my_app PRIVATE propset::propset)
```
