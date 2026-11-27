#pragma once

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace propset
{
    // Structural string wrapper for non-type template parameters (bare string literals are disallowed).
    // Converts to std::string_view for default-initializing std::string properties.
    template <std::size_t N>
    struct ConstString
    {
        char value[N];

        constexpr ConstString(const char (&str)[N])
        {
            std::copy_n(str, N, value);
        }

        // Excludes the null terminator.
        constexpr operator std::string_view() const { return {value, N - 1}; }

        constexpr const char* c_str() const { return value; }

        constexpr std::size_t size() const { return N - 1; }

        template <std::size_t M>
        constexpr bool operator==(const ConstString<M>& other) const
        {
            return std::string_view(*this) == std::string_view(other);
        }
    };

    template <std::size_t N>
    ConstString(const char (&)[N]) -> ConstString<N>;
}
