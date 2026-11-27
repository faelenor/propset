#pragma once

#include <array>
#include <concepts>
#include <cstdio>
#include <functional>
#include <ranges>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "propset/ConstString.h"
#include "propset/FormatNumber.h"

namespace propset
{
    template <typename T>
    concept CharacterType = std::same_as<T, char>
                         || std::same_as<T, wchar_t>
                         || std::same_as<T, char8_t>
                         || std::same_as<T, char16_t>
                         || std::same_as<T, char32_t>;

    template <typename T>
    concept CharacterRange = std::ranges::input_range<T>
                          && CharacterType<std::remove_cvref_t<std::ranges::range_value_t<T>>>;

    template <typename T>
    concept StringLike = std::convertible_to<T, std::string_view> || CharacterRange<T>;

    // Structural base for compile-time validators (no virtuals so validators work as NTTPs).
    // Derived validators override Title() and FormatError() to explain rejected values.
    struct ValidatorBase
    {
        constexpr const char* Title() const noexcept
        {
            return "Invalid value";
        }

        void FormatError(char* out, size_t size, const char* = nullptr) const
        {
            if (out != nullptr && size > 0)
            {
                std::snprintf(out, size, "Invalid value");
            }
        }
    };

    template <typename V>
    concept IsValidator = std::derived_from<std::remove_cvref_t<V>, ValidatorBase> &&
        requires(const V& v, char* buf, size_t size, const char* unit) {
            { v.Title() } -> std::convertible_to<const char*>;
            v.FormatError(buf, size, unit);
        };

    // Inclusive numeric range validator (deduced via CTAD); validates containers element-wise
    // and rejects strings, characters, and booleans.
    template <typename T>
        requires (std::is_arithmetic_v<T> && !std::same_as<T, bool>)
    struct Range : ValidatorBase
    {
        using ValueType = T;

        T minimum{};
        T maximum{};

        constexpr Range(T min = T{}, T max = T{}) : minimum(min), maximum(max) {}

        constexpr const char* Title() const noexcept
        {
            return "Out of range";
        }

        void FormatError(char* out, size_t size, const char* unit = nullptr) const
        {
            if (out == nullptr || size == 0)
            {
                return;
            }

            char minBuf[32];
            char maxBuf[32];
            FormatNumberValue(minimum, minBuf, sizeof(minBuf));
            FormatNumberValue(maximum, maxBuf, sizeof(maxBuf));

            const bool hasUnit = (unit != nullptr && unit[0] != '\0');
            std::snprintf(out, size, "%s to %s%s%s",
                          minBuf, maxBuf,
                          hasUnit ? " " : "",
                          hasUnit ? unit : "");
        }

        template <typename ValT>
        constexpr bool operator()(const ValT& value) const
        {
            using DecayedT = std::remove_cvref_t<ValT>;

            // Reject text types so character ASCII codes aren't compared as numbers.
            if constexpr (StringLike<ValT> || CharacterType<DecayedT>)
            {
                return false;
            }
            else if constexpr (std::ranges::input_range<ValT>)
            {
                for (const auto& element : value)
                {
                    if (!(*this)(element))
                    {
                        return false;
                    }
                }
                return true;
            }
            else if constexpr ((std::is_arithmetic_v<DecayedT> || std::is_enum_v<DecayedT>) &&
                               !std::same_as<DecayedT, bool>)
            {
                if constexpr (std::is_enum_v<DecayedT>)
                {
                    return (*this)(static_cast<std::underlying_type_t<DecayedT>>(value));
                }
                else if constexpr (std::integral<T> && std::integral<DecayedT>)
                {
                    return std::cmp_greater_equal(value, minimum) &&
                           std::cmp_less_equal(value, maximum);
                }
                else
                {
                    using Common = std::common_type_t<T, DecayedT>;
                    const auto v = static_cast<Common>(value);
                    return v >= static_cast<Common>(minimum) && v <= static_cast<Common>(maximum);
                }
            }
            else
            {
                return false;
            }
        }
    };

    template <typename A, typename B>
    Range(A, B) -> Range<std::common_type_t<A, B>>;

    template <typename V>
    struct IsRange : std::false_type {};

    template <typename T>
    struct IsRange<Range<T>> : std::true_type {};

    template <typename V>
    inline constexpr bool IsRangeV = IsRange<std::remove_cvref_t<V>>::value;

    struct NonEmpty : ValidatorBase
    {
        constexpr const char* Title() const noexcept
        {
            return "Cannot be empty";
        }

        void FormatError(char* out, size_t size, const char* = nullptr) const
        {
            if (out == nullptr || size == 0)
            {
                return;
            }
            std::snprintf(out, size, "At least one value is required");
        }

        template <typename T>
        constexpr bool operator()(const T& value) const
        {
            if constexpr (std::ranges::input_range<T>)
            {
                return !std::ranges::empty(value);
            }
            else
            {
                return false;
            }
        }
    };

    // Inclusive string length validator, with optional empty-string allowance.
    struct LengthRange : ValidatorBase
    {
        size_t minimum = 0;
        size_t maximum = 0;
        bool allowEmpty = false;

        constexpr LengthRange(size_t minLen = 0, size_t maxLen = 0, bool emptyOk = false)
            : minimum(minLen), maximum(maxLen), allowEmpty(emptyOk) {}

        constexpr const char* Title() const noexcept
        {
            return "Invalid length";
        }

        void FormatError(char* out, size_t size, const char* = nullptr) const
        {
            if (out == nullptr || size == 0)
            {
                return;
            }
            if (allowEmpty)
            {
                std::snprintf(out, size, "%u to %u characters, or empty",
                              static_cast<unsigned>(minimum), static_cast<unsigned>(maximum));
            }
            else
            {
                std::snprintf(out, size, "%u to %u characters",
                              static_cast<unsigned>(minimum), static_cast<unsigned>(maximum));
            }
        }

        constexpr bool operator()(const std::string_view& value) const
        {
            return (allowEmpty && value.empty()) || (value.size() >= minimum && value.size() <= maximum);
        }
    };

    // Composes two validators; delegates error reporting to whichever validator rejects.
    template <IsValidator V1, IsValidator V2>
    struct AllOf : ValidatorBase
    {
        V1 first{};
        V2 second{};

        constexpr AllOf(V1 a = {}, V2 b = {}) : first(a), second(b) {}

        constexpr const char* Title() const noexcept
        {
            return second.Title();
        }

        void FormatError(char* out, size_t size, const char* unit = nullptr) const
        {
            second.FormatError(out, size, unit);
        }

        template <typename T>
        constexpr bool operator()(const T& value) const
        {
            return first(value) && second(value);
        }

        template <typename T>
        constexpr const char* TitleFor(const T& value) const noexcept
        {
            return !first(value) ? first.Title() : second.Title();
        }

        template <typename T>
        void FormatErrorFor(const T& value, char* out, size_t size, const char* unit = nullptr) const
        {
            if (!first(value))
            {
                first.FormatError(out, size, unit);
            }
            else
            {
                second.FormatError(out, size, unit);
            }
        }
    };

    template <IsValidator V1, IsValidator V2>
    AllOf(V1, V2) -> AllOf<V1, V2>;

    template <IsValidator V, typename T>
    constexpr const char* ValidationTitleFor(const V& validator, const T& value) noexcept
    {
        if constexpr (requires { validator.TitleFor(value); })
        {
            return validator.TitleFor(value);
        }
        else
        {
            (void)value;
            return validator.Title();
        }
    }

    template <IsValidator V, typename T>
    inline void FormatValidationErrorFor(const V& validator, const T& value,
                                         char* out, size_t size, const char* unit = nullptr)
    {
        if constexpr (requires { validator.FormatErrorFor(value, out, size, unit); })
        {
            validator.FormatErrorFor(value, out, size, unit);
        }
        else
        {
            (void)value;
            validator.FormatError(out, size, unit);
        }
    }

    // Default no-op validator so every PropertySpec has a uniform Validator member.
    struct NoValidator : ValidatorBase
    {
        constexpr bool operator()(const auto&) const
        {
            return true;
        }
    };

    // Stateless property descriptor binding type, compile-time name/ID, default, and validator.
    template <typename T, ConstString NameLiteral, auto DefaultValueLiteral, IsValidator auto validator = NoValidator{}>
    struct PropertySpec
    {
        using Type = T;
        static constexpr auto Name = NameLiteral;
        static constexpr auto Default = DefaultValueLiteral;
        static constexpr auto Validator = validator;
    };

    // Convenience alias for std::string specs with a ConstString literal default.
    template <ConstString NameLiteral, ConstString Default, IsValidator auto validator = NoValidator{}>
    using PropertySpecStr = PropertySpec<std::string, NameLiteral, Default, validator>;

    template <typename T>
    concept IsPropertySpec = requires {
        typename T::Type;
        { T::Name } -> std::convertible_to<std::string_view>;
        T::Default;
        T::Validator;
    };

    // True when the spec uses a validator other than NoValidator.
    template <typename Spec>
    concept HasValidator = IsPropertySpec<Spec> &&
        !std::is_same_v<std::remove_cvref_t<decltype(Spec::Validator)>, NoValidator>;

    template <size_t N>
    constexpr bool has_unique_names(const std::array<std::string_view, N>& names)
    {
        for (size_t i = 0; i < N; ++i)
        {
            for (size_t j = i + 1; j < N; ++j)
            {
                if (names[i] == names[j]) return false;
            }
        }
        return true;
    }

    template <IsPropertySpec... Specs>
    class PropertySet
    {
    public:
        using SpecList = std::tuple<Specs...>;

        static_assert(has_unique_names(std::array<std::string_view, sizeof...(Specs)>{ Specs::Name... }),
                      "Error: Duplicate Property Names/IDs detected! Each property must have a unique Name.");

        static_assert((Specs::Validator(Specs::Default) && ...),
                      "Error: a property's default value is one its own validator refuses!");

        using GlobalCallback = std::function<void(std::string_view propertyName)>;

        template <typename T>
        using TargetCallback = std::function<void(const T& newValue)>;

        using ObserverTuple = std::tuple<std::vector<TargetCallback<typename Specs::Type>>...>;

        PropertySet() = default;
        virtual ~PropertySet() = default;

        template <typename Spec>
        static constexpr bool ContainsSpec()
        {
            return (std::is_same_v<std::remove_cvref_t<Spec>, std::remove_cvref_t<Specs>> || ...);
        }

        template <typename Spec>
        static auto MakeDefault()
        {
            using T = typename Spec::Type;
            constexpr auto defaultVal = Spec::Default;

            // Support container construction from fixed-size default seeds (e.g. std::array -> std::vector).
            if constexpr (requires { T(defaultVal.begin(), defaultVal.end()); }) {
                return T(defaultVal.begin(), defaultVal.end());
            } else {
                return static_cast<T>(defaultVal);
            }
        }

        template <typename T, typename Spec>
        static void AssignDefault(T& value, Spec)
        {
            value = MakeDefault<Spec>();
        }

        void SetDefaults()
        {
            std::apply([&](auto&... values) {
                ((values = MakeDefault<Specs>()), ...);
            }, m_values);
        }

        // Resets all properties via Store() so observers are notified (unlike SetDefaults()).
        void ResetDefaults()
        {
            (Store(Specs{}, MakeDefault<Specs>()), ...);
        }

        template <IsPropertySpec Spec>
        static constexpr size_t IndexOf()
        {
            using U = std::remove_cvref_t<Spec>;
            size_t index = 0;
            bool found = false;
            auto f = [&]<typename T>() {
                if constexpr (std::is_same_v<U, std::remove_cvref_t<T>>) {
                    found = true;
                    return true;
                }
                if (!found) index++;
                return false;
            };
            (f.template operator()<Specs>() || ...);
            static_assert(((std::is_same_v<U, std::remove_cvref_t<Specs>>) || ...),
                          "Error: PropertySpec does not belong to this PropertySet!");
            return index;
        }

        template <ConstString Key>
        static constexpr size_t IndexOf()
        {
            constexpr std::array<std::string_view, sizeof...(Specs)> names{ Specs::Name... };
            for (size_t i = 0; i < names.size(); ++i)
            {
                if (names[i] == std::string_view(Key)) return i;
            }
            return sizeof...(Specs);
        }

        template <IsPropertySpec Spec>
        bool Store(Spec, const typename Spec::Type& value)
        {
            if (!Spec::Validator(value))
            {
                return false;
            }

            constexpr size_t idx = IndexOf<Spec>();
            typename Spec::Type& currentVal = std::get<idx>(m_values);

            if (currentVal != value)
            {
                currentVal = value;
                for (const auto& callback : m_globalObservers) { if (callback) callback(Spec::Name); }
                for (const auto& callback : std::get<idx>(m_targetObservers)) { if (callback) callback(currentVal); }
            }

            return true;
        }

        void OnChanged(GlobalCallback callback)
        {
            m_globalObservers.push_back(callback);
        }

        template <IsPropertySpec Spec>
        void OnChanged(Spec, TargetCallback<typename Spec::Type> callback, bool callNow = true)
        {
            constexpr size_t idx = IndexOf<Spec>();
            std::get<idx>(m_targetObservers).push_back(callback);

            if (callNow)
            {
                callback(std::get<idx>(m_values));
            }
        }

        template <IsPropertySpec Spec>
        const typename Spec::Type& Get(Spec) const
        {
            return std::get<IndexOf<Spec>()>(m_values);
        }

        template <ConstString Key>
        const auto& Get() const
        {
            constexpr size_t idx = IndexOf<Key>();
            static_assert(idx < sizeof...(Specs), "Error: Property key not found in PropertySet!");
            return std::get<idx>(m_values);
        }

        template <IsPropertySpec Spec> requires HasValidator<Spec>
        [[nodiscard]] bool Set(Spec spec, const typename Spec::Type& value)
        {
            return Store(spec, value);
        }

        // Unvalidated properties cannot reject writes, so Set() returns void.
        template <IsPropertySpec Spec> requires (!HasValidator<Spec>)
        void Set(Spec spec, const typename Spec::Type& value)
        {
            (void)Store(spec, value);
        }

        template <ConstString Key, typename ValT>
        bool Set(const ValT& value)
        {
            constexpr size_t idx = IndexOf<Key>();
            static_assert(idx < sizeof...(Specs), "Error: Property key not found in PropertySet!");
            using SelectedSpec = std::tuple_element_t<idx, std::tuple<Specs...>>;
            return Store(SelectedSpec{}, value);
        }

        template <typename F>
        void ForEach(F&& callback) const
        {
            auto processItem = [&](auto spec, const auto& value) {
                callback(spec, value);
            };
            std::apply([&](const auto&... values) {
                (processItem(Specs{}, values), ...);
            }, m_values);
        }

        template <typename F>
        void ForEach(F&& callback)
        {
            auto processItem = [&](auto spec, auto& value) {
                callback(spec, value);
            };
            std::apply([&](auto&... values) {
                (processItem(Specs{}, values), ...);
            }, m_values);
        }

        template <typename Invoker>
        bool Resolve(std::string_view name, Invoker&& invoker)
        {
            auto tryMatch = [&]<typename Spec>() -> bool {
                if (name == std::string_view(Spec::Name))
                {
                    return invoker(Spec{});
                }
                return false;
            };
            return (tryMatch.template operator()<Specs>() || ...);
        }

    private:
        std::tuple<typename Specs::Type...> m_values{MakeDefault<Specs>()...};
        std::vector<GlobalCallback> m_globalObservers;
        ObserverTuple m_targetObservers;
    };
}
