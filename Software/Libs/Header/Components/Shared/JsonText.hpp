/**
 ******************************************************************************
 * @file    JsonText.hpp
 * @brief   Decode the escapes in a JSON string's text.
 ******************************************************************************
 * SDK::JsonStreamReader::get(std::string_view&) hands back a string's text as
 * it is in the file, escapes and all. A settings file edited by hand over USB
 * may use them ("com\u002ewhatsapp", "Caf\u00e9"), so text read that way is
 * decoded here before it is compared or stored.
 *
 * Decodes \" \\ \/ \b \f \n \r \t and \uXXXX, including surrogate pairs, into
 * UTF-8. An escape that is not valid JSON is kept as it is written; a lone
 * surrogate becomes U+FFFD. Text without escapes comes back unchanged.
 ******************************************************************************
 */

#ifndef JSON_TEXT_HPP
#define JSON_TEXT_HPP

#include <cstdint>
#include <string>
#include <string_view>

namespace JsonText
{

namespace Detail
{

inline bool hex4(std::string_view s, size_t at, uint32_t &out)
{
    if (at + 4 > s.size()) {
        return false;
    }
    out = 0;
    for (size_t i = at; i < at + 4; ++i) {
        const char c = s[i];
        out <<= 4;
        if (c >= '0' && c <= '9') {
            out |= static_cast<uint32_t>(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            out |= static_cast<uint32_t>(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            out |= static_cast<uint32_t>(c - 'A' + 10);
        } else {
            return false;
        }
    }
    return true;
}

inline void appendUtf8(std::string &out, uint32_t cp)
{
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

} // namespace Detail

/// The text of a JSON string (without its quotes), with its escapes decoded.
inline std::string unescape(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c != '\\' || i + 1 >= text.size()) {
            out += c;
            continue;
        }
        const char e = text[i + 1];
        switch (e) {
            case '"':  out += '"';  ++i; continue;
            case '\\': out += '\\'; ++i; continue;
            case '/':  out += '/';  ++i; continue;
            case 'b':  out += '\b'; ++i; continue;
            case 'f':  out += '\f'; ++i; continue;
            case 'n':  out += '\n'; ++i; continue;
            case 'r':  out += '\r'; ++i; continue;
            case 't':  out += '\t'; ++i; continue;
            case 'u':  break;
            default:   out += c;    continue;   // not an escape: keep the backslash
        }

        uint32_t cp = 0;
        if (!Detail::hex4(text, i + 2, cp)) {
            out += c;                            // "\u" without four hex digits
            continue;
        }
        size_t used = 6;
        if (cp >= 0xD800 && cp <= 0xDBFF) {
            uint32_t low = 0;
            if (i + 7 < text.size() && text[i + 6] == '\\' && text[i + 7] == 'u' &&
                    Detail::hex4(text, i + 8, low) && low >= 0xDC00 && low <= 0xDFFF) {
                cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                used = 12;
            } else {
                cp = 0xFFFD;
            }
        } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
            cp = 0xFFFD;
        }
        Detail::appendUtf8(out, cp);
        i += used - 1;
    }
    return out;
}

} // namespace JsonText

#endif // JSON_TEXT_HPP
