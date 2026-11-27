#pragma once

#include <charconv>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <type_traits>

namespace propset
{
    // Compact lossless numeric formatting via std::to_chars (avoids trailing zeros like ".00").
    template <typename T>
        requires (std::is_arithmetic_v<std::remove_cvref_t<T>> && !std::same_as<std::remove_cvref_t<T>, bool>)
    inline size_t FormatNumberValue(T value, char* out, size_t size)
    {
        if (out == nullptr || size == 0)
        {
            return 0;
        }

        using DecayedT = std::remove_cvref_t<T>;
        if constexpr (std::is_floating_point_v<DecayedT>)
        {
            if (value == DecayedT{0})
            {
                value = DecayedT{0}; // Normalize -0.0.
            }
        }

        char buf[32];
        auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), value);
        if (ec != std::errc{})
        {
            out[0] = '\0';
            return 0;
        }

        const size_t len = static_cast<size_t>(ptr - buf);
        const size_t copyLen = len < (size - 1) ? len : (size - 1);
        std::memcpy(out, buf, copyLen);
        out[copyLen] = '\0';
        return copyLen;
    }

    template <typename T>
        requires (std::is_arithmetic_v<std::remove_cvref_t<T>> && !std::same_as<std::remove_cvref_t<T>, bool>)
    inline size_t FormatNumberWithUnit(T value, const char* unit, char* out, size_t size)
    {
        if (out == nullptr || size == 0)
        {
            return 0;
        }

        char numBuf[32];
        FormatNumberValue(value, numBuf, sizeof(numBuf));

        const bool hasUnit = (unit != nullptr && unit[0] != '\0');
        const int written = std::snprintf(out, size, "%s%s%s",
                                          numBuf,
                                          hasUnit ? " " : "",
                                          hasUnit ? unit : "");
        return written > 0 ? static_cast<size_t>(written) : 0;
    }
}
