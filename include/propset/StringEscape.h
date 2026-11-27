#pragma once

#include <cstdio>
#include <string>
#include <string_view>

namespace propset
{
    // JSON/C-style string escaping shared by INI/JSON serializers.
    // Escapes control chars (< 0x20) as \u00xx and passes UTF-8 bytes verbatim.
    template <typename Sink>
    inline void EscapeString(std::string_view input, Sink&& sink)
    {
        for (char raw : input)
        {
            const unsigned char c = static_cast<unsigned char>(raw);
            switch (c)
            {
                case '"':  sink("\\\""); break;
                case '\\': sink("\\\\"); break;
                case '\b': sink("\\b");  break;
                case '\f': sink("\\f");  break;
                case '\n': sink("\\n");  break;
                case '\r': sink("\\r");  break;
                case '\t': sink("\\t");  break;
                default:
                    if (c < 0x20)
                    {
                        char buf[7];
                        std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                        sink(std::string_view(buf, 6));
                    }
                    else
                    {
                        sink(std::string_view(&raw, 1));
                    }
                    break;
            }
        }
    }

    inline void AppendEscapedString(std::string& out, std::string_view input)
    {
        EscapeString(input, [&](std::string_view chunk) { out.append(chunk); });
    }

    inline bool UnescapeString(std::string_view input, std::string& out)
    {
        auto hexValue = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };

        out.clear();
        out.reserve(input.size());

        for (size_t i = 0; i < input.size(); ++i)
        {
            const char c = input[i];
            if (c != '\\')
            {
                out.push_back(c);
                continue;
            }

            if (i + 1 >= input.size())
            {
                return false;
            }

            const char esc = input[++i];
            switch (esc)
            {
                case '"':  out.push_back('"');  break;
                case '\\': out.push_back('\\'); break;
                case '/':  out.push_back('/');  break;
                case 'b':  out.push_back('\b'); break;
                case 'f':  out.push_back('\f'); break;
                case 'n':  out.push_back('\n'); break;
                case 'r':  out.push_back('\r'); break;
                case 't':  out.push_back('\t'); break;
                case 'u':
                {
                    if (i + 4 >= input.size())
                    {
                        return false;
                    }

                    unsigned int codepoint = 0;
                    for (size_t k = 0; k < 4; ++k)
                    {
                        const int digit = hexValue(input[++i]);
                        if (digit < 0)
                        {
                            return false;
                        }
                        codepoint = (codepoint << 4) | static_cast<unsigned int>(digit);
                    }

                    if (codepoint <= 0x7Fu)
                    {
                        out.push_back(static_cast<char>(codepoint));
                    }
                    else if (codepoint <= 0x7FFu)
                    {
                        out.push_back(static_cast<char>(0xC0u | (codepoint >> 6)));
                        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
                    }
                    else
                    {
                        out.push_back(static_cast<char>(0xE0u | (codepoint >> 12)));
                        out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
                        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
                    }
                    break;
                }
                default:
                    return false;
            }
        }

        return true;
    }
}
