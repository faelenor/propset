#include "propset/PropSet.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
    int g_passed = 0;
    int g_failed = 0;

    void Check(const char* name, bool ok)
    {
        if (ok)
        {
            ++g_passed;
            std::printf("  ok   %s\n", name);
        }
        else
        {
            ++g_failed;
            std::printf("  FAIL %s\n", name);
        }
    }

    struct DemoSection : propset::Section<std::tuple<
        propset::PropertySpec<uint8_t, "Brightness", uint8_t{80}, propset::Range{10, 100}>,
        propset::PropertySpec<bool, "Enabled", true>,
        propset::PropertySpecStr<"Name", "demo">,
        propset::PropertySpecStr<"Secret", "", propset::LengthRange{8, 63, true}>,
        propset::PropertySpec<uint8_t, "Mode", uint8_t{0}, propset::Range{0, 2}>,
        propset::PropertySpec<std::vector<float>, "Items", std::array{1.0f, 2.0f},
                              propset::AllOf{propset::NonEmpty{}, propset::Range{0.1f, 50.0f}}>,
        propset::PropertySpecStr<"Version", "1.0">,
        propset::PropertySpec<uint8_t, "LastTab", uint8_t{0}, propset::Range{0, 4}>,
        propset::PropertySpec<int, "RuntimeOnly", 0>
    >> {};
}

namespace propset
{
    template <> struct Editable<DemoSection::SpecType<"Brightness">> { static constexpr Field value{"UI", "Brightness", "%", Editor::Slider}; };
    template <> struct Editable<DemoSection::SpecType<"Enabled">>    { static constexpr Field value{"UI", "Enabled"}; };
    template <> struct Editable<DemoSection::SpecType<"Name">>       { static constexpr Field value{"UI", "Name", nullptr, Editor::Custom, false, false, false, nullptr, "picker"}; };
    template <> struct Editable<DemoSection::SpecType<"Secret">>     { static constexpr Field value{"UI", "Secret", nullptr, Editor::Auto, true, false, false}; };
    template <> struct Editable<DemoSection::SpecType<"Mode">>       { static constexpr Field value{"UI", "Mode", nullptr, Editor::Auto, false, false, true, "A\nB\nC"}; };
    template <> struct Editable<DemoSection::SpecType<"Items">>      { static constexpr Field value{"UI", "Items", "mm", Editor::List}; };
    template <> struct Editable<DemoSection::SpecType<"Version">>    { static constexpr Field value{"UI", "Version", nullptr, Editor::Auto, false, true, false}; };
    template <> struct State<DemoSection::SpecType<"LastTab">> : std::true_type {};

    template <> struct Dependency<DemoSection::SpecType<"Enabled">>
        : EnabledWhen<Equals<DemoSection, "Mode", uint8_t{0}>, false> {};
}

int main()
{
    // ConstString
    constexpr propset::ConstString a = "hello";
    constexpr propset::ConstString b = "hello";
    constexpr propset::ConstString c = "world";
    Check("ConstString size, string_view, and equality",
          a.size() == 5 && std::string_view(a) == "hello" && (a == b) && !(a == c));

    // FormatNumber
    char buf[32];
    propset::FormatNumberValue(-0.0f, buf, sizeof(buf));
    const bool negZeroOk = std::string(buf) == "0";
    propset::FormatNumberWithUnit(12.5f, "mm", buf, sizeof(buf));
    Check("FormatNumber normalizes -0.0 and formats units", negZeroOk && std::string(buf) == "12.5 mm");

    // StringEscape
    std::string esc, unesc;
    propset::AppendEscapedString(esc, "a\"b\\c\n\t\x01");
    const bool unescOk = propset::UnescapeString(esc, unesc) && unesc == std::string("a\"b\\c\n\t\x01", 8);
    Check("StringEscape round-trips quotes, backslashes, and control chars", unescOk);

    // Validators
    constexpr propset::Range r{1, 10};
    constexpr propset::LengthRange lr{8, 63, true};
    constexpr propset::AllOf comp{propset::NonEmpty{}, propset::Range{0.5f, 10.0f}};
    Check("Range, LengthRange, and AllOf validate expected values",
          r(1) && r(10) && !r(0) && !r("5") &&
          lr("") && lr("12345678") && !lr("short") &&
          comp(std::vector<float>{1.0f, 5.0f}) && !comp(std::vector<float>{}) && !comp(std::vector<float>{99.0f}));

    // PropertySet observers, validation, and Resolve
    int globalHits = 0;
    int targetHits = 0;
    DemoSection::Properties.OnChanged([&](std::string_view) { ++globalHits; });
    DemoSection::Properties.OnChanged(DemoSection::Spec<"Brightness">, [&](const uint8_t&) { ++targetHits; }, false);
    const bool rejected = !DemoSection::Set<"Brightness">(uint8_t{5});
    const bool accepted = DemoSection::Set<"Brightness">(uint8_t{50});
    const bool sameNoNotify = DemoSection::Set<"Brightness">(uint8_t{50});
    bool resolved = DemoSection::Properties.Resolve("Enabled", [&](auto spec) {
        if constexpr (std::is_same_v<typename decltype(spec)::Type, bool>)
        {
            return DemoSection::Properties.Get(spec) == true;
        }
        return false;
    });
    Check("PropertySet validates writes, fires observers only on change, and resolves by name",
          rejected && accepted && sameNoNotify && globalHits == 1 && targetHits == 1 && resolved);

    // Field traits & walkers
    Check("Field traits infer EditorFor, IsGrowable, and partition Editable/Persisted/State",
          propset::EditorFor<DemoSection::SpecType<"Brightness">>() == propset::Editor::Slider &&
          propset::EditorFor<DemoSection::SpecType<"Enabled">>() == propset::Editor::Switch &&
          propset::EditorFor<DemoSection::SpecType<"Name">>() == propset::Editor::Custom &&
          propset::EditorFor<DemoSection::SpecType<"Secret">>() == propset::Editor::Password &&
          propset::EditorFor<DemoSection::SpecType<"Mode">>() == propset::Editor::Choice &&
          propset::EditorFor<DemoSection::SpecType<"Version">>() == propset::Editor::ReadOnly &&
          propset::IsGrowable<DemoSection::SpecType<"Items">>() &&
          propset::EditableCount<DemoSection::Store>() == 7 &&
          propset::PersistedCount<DemoSection::Store>() == 4 &&
          propset::StateCount<DemoSection::Store>() == 1);

    // INI serializer
    std::string formatted;
    std::vector<std::string> srcVec{"one, two", "three, four"};
    propset::ini::Format(srcVec, [&](std::string_view s) { formatted.append(s); });
    std::vector<std::string> parsedVec;
    const bool vecOk = propset::ini::Parse(formatted, parsedVec) && parsedVec == srcVec;

    int entries = 0;
    propset::ini::ForEachEntry("[Sec]\n# comment\nKey = 42\n", [&](size_t, std::string_view sec, std::string_view key, std::string_view val) {
        if (sec == "Sec" && key == "Key" && val == "42") ++entries;
    });
    Check("INI serializer round-trips quoted-comma vectors and iterates entries", vecOk && entries == 1);

    // Dependency traits, IsEnabled, ApplyDependencies, and OptionAt
    const bool depInitiallyEnabled = propset::IsEnabled<DemoSection::SpecType<"Enabled">>() &&
                                     propset::IsEnabled<DemoSection::SpecType<"Brightness">>();
    DemoSection::Set<"Mode">(uint8_t{1});
    const bool depDisabled = !propset::IsEnabled<DemoSection::SpecType<"Enabled">>();
    const size_t depApplied = propset::ApplyDependencies(DemoSection::Properties);
    const bool depForcedFalse = !DemoSection::Get<"Enabled">();
    const size_t depIdempotent = propset::ApplyDependencies(DemoSection::Properties);
    DemoSection::Set<"Mode">(uint8_t{0});
    const bool depReEnabled = propset::IsEnabled<DemoSection::SpecType<"Enabled">>();
    Check("Dependency specializer gates IsEnabled and enforces ForcedValue",
          propset::HasDependency<DemoSection::SpecType<"Enabled">> &&
          !propset::HasDependency<DemoSection::SpecType<"Brightness">> &&
          depInitiallyEnabled && depDisabled && depApplied == 1 && depForcedFalse &&
          depIdempotent == 0 && depReEnabled);

    Check("OptionAt extracts newline-separated choice labels",
          propset::OptionAt("UART\nWi-Fi\nUSB", 0) == "UART" &&
          propset::OptionAt("UART\nWi-Fi\nUSB", 1) == "Wi-Fi" &&
          propset::OptionAt("UART\nWi-Fi\nUSB", 2) == "USB" &&
          propset::OptionAt("UART\nWi-Fi\nUSB", 3).empty());

    std::printf("\n%d check(s), %d failed\n", g_passed + g_failed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
