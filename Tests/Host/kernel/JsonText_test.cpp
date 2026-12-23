/**
 ******************************************************************************
 * @file    JsonText_test.cpp
 * @brief   Decoding the escapes in a JSON string's text.
 ******************************************************************************
 */

#include <gtest/gtest.h>

#include "JsonText.hpp"

TEST(JsonText, TextWithoutEscapesIsUnchanged)
{
    EXPECT_EQ(JsonText::unescape("com.whatsapp"), "com.whatsapp");
    EXPECT_EQ(JsonText::unescape(""), "");
    EXPECT_EQ(JsonText::unescape("Caf\xC3\xA9"), "Caf\xC3\xA9");
}

TEST(JsonText, DecodesTheShortEscapes)
{
    EXPECT_EQ(JsonText::unescape(R"(a\"b\\c\/d)"), "a\"b\\c/d");
    EXPECT_EQ(JsonText::unescape(R"(\b\f\n\r\t)"), "\b\f\n\r\t");
}

TEST(JsonText, DecodesUnicodeEscapesToUtf8)
{
    EXPECT_EQ(JsonText::unescape(R"(com\u002ewhatsapp)"), "com.whatsapp");
    EXPECT_EQ(JsonText::unescape(R"(Caf\u00e9)"), "Caf\xC3\xA9");
    EXPECT_EQ(JsonText::unescape(R"(\u20AC)"), "\xE2\x82\xAC");
}

TEST(JsonText, DecodesASurrogatePair)
{
    EXPECT_EQ(JsonText::unescape(R"(\ud83d\ude00)"), "\xF0\x9F\x98\x80");
}

TEST(JsonText, ALoneSurrogateBecomesTheReplacementCharacter)
{
    EXPECT_EQ(JsonText::unescape(R"(a\ud83db)"), "a\xEF\xBF\xBD" "b");
    EXPECT_EQ(JsonText::unescape(R"(\ude00)"), "\xEF\xBF\xBD");
}

TEST(JsonText, KeepsAnInvalidEscapeAsWritten)
{
    EXPECT_EQ(JsonText::unescape(R"(a\qb)"), R"(a\qb)");
    EXPECT_EQ(JsonText::unescape(R"(\u12)"), R"(\u12)");
    EXPECT_EQ(JsonText::unescape(R"(\u12zz)"), R"(\u12zz)");
    EXPECT_EQ(JsonText::unescape("end\\"), "end\\");
}
