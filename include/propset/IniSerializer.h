#pragma once

#include <array>
#include <charconv>
#include <cstddef>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "propset/StringEscape.h"

namespace propset::ini
{
    template <typename T> struct is_std_array : std::false_type {};
    template <typename T, std::size_t N> struct is_std_array<std::array<T, N>> : std::true_type {};

    template <typename T> struct is_std_vector : std::false_type {};
    template <typename T, typename A> struct is_std_vector<std::vector<T, A>> : std::true_type {};

    inline std::string_view Trim(std::string_view s)
    {
        const size_t b = s.find_first_not_of(" \t\r\n");
        if (b == std::string_view::npos) return {};
        const size_t e = s.find_last_not_of(" \t\r\n");
        return s.substr(b, e - b + 1);
    }

    // Finds the next comma outside of double/single quotes (respecting backslash escapes).
    inline size_t FindUnquotedComma(std::string_view str)
    {
        char quote = '\0';
        bool escaped = false;
        for (size_t i = 0; i < str.size(); ++i)
        {
            const char c = str[i];
            if (escaped)
            {
                escaped = false;
                continue;
            }
            if (quote != '\0')
            {
                if (c == '\\') escaped = true;
                else if (c == quote) quote = '\0';
                continue;
            }
            if (c == '"' || c == '\'') quote = c;
            else if (c == ',') return i;
        }
        return std::string_view::npos;
    }

    template <typename T>
    bool Parse(std::string_view str, T& out)
    {
        str = Trim(str);

        if constexpr (is_std_vector<T>::value)
        {
            using ElemT = typename T::value_type;
            out.clear();
            if (str.empty()) return true;

            while (true)
            {
                const size_t comma = FindUnquotedComma(str);
                const std::string_view token = (comma == std::string_view::npos) ? str : str.substr(0, comma);
                ElemT elem{};
                if (!Parse(token, elem)) return false;
                out.push_back(std::move(elem));
                if (comma == std::string_view::npos) break;
                str = str.substr(comma + 1);
            }
            return true;
        }
        else if constexpr (is_std_array<T>::value)
        {
            using ElemT = typename T::value_type;
            constexpr size_t N = std::tuple_size_v<T>;
            if (str.empty()) return N == 0;

            size_t idx = 0;
            while (true)
            {
                if (idx >= N) return false;
                const size_t comma = FindUnquotedComma(str);
                const std::string_view token = (comma == std::string_view::npos) ? str : str.substr(0, comma);
                ElemT elem{};
                if (!Parse(token, elem)) return false;
                out[idx++] = std::move(elem);
                if (comma == std::string_view::npos) break;
                str = str.substr(comma + 1);
            }
            return idx == N;
        }
        else if constexpr (std::is_integral_v<T> && !std::is_same_v<T, bool>)
        {
            const char* const end = str.data() + str.size();
            auto [ptr, ec] = std::from_chars(str.data(), end, out);
            return ec == std::errc{} && ptr == end;
        }
        else if constexpr (std::is_floating_point_v<T>)
        {
            const char* const end = str.data() + str.size();
            auto [ptr, ec] = std::from_chars(str.data(), end, out);
            return ec == std::errc{} && ptr == end;
        }
        else if constexpr (std::is_same_v<T, bool>)
        {
            if (str == "1" || str == "true" || str == "on" || str == "yes")  { out = true; return true; }
            if (str == "0" || str == "false" || str == "off" || str == "no") { out = false; return true; }
            return false;
        }
        else if constexpr (std::is_same_v<T, std::string>)
        {
            if (str.empty())
            {
                out.clear();
                return true;
            }
            if (str.front() == '"')
            {
                if (str.size() < 2 || str.back() != '"')
                {
                    return false;
                }
                return UnescapeString(str.substr(1, str.size() - 2), out);
            }
            if (str.front() == '\'')
            {
                if (str.size() < 2 || str.back() != '\'')
                {
                    return false;
                }
                out = std::string(str.substr(1, str.size() - 2));
                return true;
            }
            out = std::string(str);
            return true;
        }
        return false;
    }

    template <typename T, typename Sink>
    void Format(const T& val, Sink&& sink)
    {
        if constexpr (is_std_vector<T>::value || is_std_array<T>::value)
        {
            bool first = true;
            for (const auto& item : val)
            {
                if (!first) sink(", ");
                first = false;
                Format(item, sink);
            }
        }
        else if constexpr (std::is_arithmetic_v<T> && !std::is_same_v<T, bool>)
        {
            char buf[32];
            auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), val);
            sink(std::string_view(buf, ptr - buf));
        }
        else if constexpr (std::is_same_v<T, bool>)
        {
            sink(val ? "true" : "false");
        }
        else if constexpr (std::is_same_v<T, std::string> || std::is_same_v<T, std::string_view>)
        {
            sink("\"");
            EscapeString(val, sink);
            sink("\"");
        }
    }

    template <typename Fn>
    void ForEachEntry(std::string_view iniText, Fn&& onEntry)
    {
        std::string_view currentSection;
        size_t lineNumber = 0;

        while (!iniText.empty())
        {
            ++lineNumber;
            const size_t newline = iniText.find('\n');
            std::string_view line = (newline == std::string_view::npos)
                ? iniText
                : iniText.substr(0, newline);
            iniText = (newline == std::string_view::npos)
                ? std::string_view{}
                : iniText.substr(newline + 1);

            line = Trim(line);
            if (line.empty() || line.front() == '#' || line.front() == ';')
            {
                continue;
            }

            if (line.front() == '[' && line.back() == ']')
            {
                currentSection = Trim(line.substr(1, line.size() - 2));
                continue;
            }

            const size_t equals = line.find('=');
            if (equals == std::string_view::npos)
            {
                continue;
            }

            const std::string_view key = Trim(line.substr(0, equals));
            const std::string_view value = Trim(line.substr(equals + 1));
            onEntry(lineNumber, currentSection, key, value);
        }
    }
}
