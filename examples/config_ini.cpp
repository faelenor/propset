// Demonstrates typed PropertySet definitions, composable validators, observers,
// and lossless INI serialization/deserialization.

#include "propset/PropSet.h"

#include <cstdio>
#include <string>
#include <tuple>

namespace
{
    struct Motion : propset::Section<std::tuple<
        propset::PropertySpec<float,   "MaxFeed",    3000.0f,   propset::Range{100.0f, 20000.0f}>,
        propset::PropertySpec<uint8_t, "Microsteps", uint8_t{16}, propset::Range{1, 64}>,
        propset::PropertySpec<bool,    "InvertDir",  false>,
        propset::PropertySpecStr<"AxisName", "X-Axis", propset::LengthRange{1, 16}>
    >> {};
}

int main()
{
    // Subscribe to changes on MaxFeed
    Motion::Properties.OnChanged(Motion::Spec<"MaxFeed">, [](float newFeed) {
        std::printf("[observer] MaxFeed changed -> %.1f mm/min\n", newFeed);
    }, false);

    // Valid write triggers observer
    const bool ok1 = Motion::Set<"MaxFeed">(4500.0f);
    std::printf("Set MaxFeed=4500: %s\n", ok1 ? "accepted" : "rejected");

    // Out-of-range write is rejected and value stays unchanged
    const bool ok2 = Motion::Set<"MaxFeed">(99999.0f);
    std::printf("Set MaxFeed=99999: %s (still %.1f)\n", ok2 ? "accepted" : "rejected", Motion::Get<"MaxFeed">());

    // Serialize section to INI text
    std::string ini = "[Motion]\n";
    Motion::Properties.ForEach([&](auto spec, const auto& value) {
        ini += decltype(spec)::Name.c_str();
        ini += " = ";
        propset::ini::Format(value, [&](std::string_view s) { ini.append(s); });
        ini += '\n';
    });

    std::printf("\nSerialized INI:\n%s\n", ini.c_str());

    // Reset and parse back from INI
    Motion::Set<"MaxFeed">(1000.0f);
    propset::ini::ForEachEntry(ini, [](size_t, std::string_view, std::string_view key, std::string_view val) {
        Motion::Properties.Resolve(key, [&](auto spec) -> bool {
            using Spec = decltype(spec);
            typename Spec::Type parsed{};
            if (!propset::ini::Parse(val, parsed))
            {
                return false;
            }
            if constexpr (propset::HasValidator<Spec>)
            {
                return Motion::Properties.Set(spec, parsed);
            }
            else
            {
                Motion::Properties.Set(spec, parsed);
                return true;
            }
        });
    });

    std::printf("Restored MaxFeed = %.1f, AxisName = \"%s\"\n",
                Motion::Get<"MaxFeed">(), Motion::Get<"AxisName">().c_str());
    return 0;
}
