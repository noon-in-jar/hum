#include <hum/dsl/Lexer.hpp>

#include <gtest/gtest.h>

#include <initializer_list>
#include <stdexcept>
#include <string>
#include <tuple>

namespace
{
    using namespace hum::dsl;
    using K = TokenKind;
    using D = LexDiagnosticKind;

    TEST(DslSourceManager, OwnsDistinctBuffersAndPreservesViews)
    {
        SourceManager sources;
        const auto first = sources.add_source("same.hum", std::string{"a\0\xff", 3});
        const auto view = sources.bytes(first);
        const auto second = sources.add_source("same.hum", "b");
        EXPECT_NE(first, second);
        EXPECT_EQ(sources.name(first), sources.name(second));
        EXPECT_EQ(sources.bytes(first).data(), view.data());
        EXPECT_EQ(sources.slice({first, 1, 3}), (std::string_view{"\0\xff", 2}));
        EXPECT_EQ(sources.slice({second, 1, 1}), "");
        EXPECT_THROW(sources.slice({second, 1, 0}), std::out_of_range);
        EXPECT_THROW(sources.slice({second, 0, 2}), std::out_of_range);
        EXPECT_THROW(sources.location(second, 2), std::out_of_range);
    }

    TEST(DslSourceManager, MapsScalarColumnsAndMixedLineEndings)
    {
        SourceManager sources;
        const auto source = sources.add_source("mixed", "\t\xc3\xa9\xff\r\nx\ry\n");
        EXPECT_EQ(sources.location(source, 0), (SourceLocation{1, 1}));
        EXPECT_EQ(sources.location(source, 1), (SourceLocation{1, 2}));
        EXPECT_EQ(sources.location(source, 2), (SourceLocation{1, 2}));
        EXPECT_EQ(sources.location(source, 3), (SourceLocation{1, 3}));
        EXPECT_EQ(sources.location(source, 4), (SourceLocation{1, 4}));
        EXPECT_EQ(sources.location(source, 5), (SourceLocation{1, 5}));
        EXPECT_EQ(sources.location(source, 6), (SourceLocation{2, 1}));
        EXPECT_EQ(sources.location(source, 8), (SourceLocation{3, 1}));
        EXPECT_EQ(sources.location(source, 10), (SourceLocation{4, 1}));
    }

    void check_lex(std::string input,
                   std::initializer_list<std::tuple<K, std::size_t, std::size_t>> tokens,
                   std::initializer_list<std::tuple<D, std::size_t, std::size_t>> diagnostics = {})
    {
        SourceManager sources;
        const auto source = sources.add_source("test", input);
        const auto result = lex(sources, source);
        ASSERT_EQ(result.tokens.size(), tokens.size() + 1);
        ASSERT_EQ(result.diagnostics.size(), diagnostics.size());

        std::size_t index = 0;
        for (const auto& [kind, start, end] : tokens)
        {
            SCOPED_TRACE(index);
            const auto& token = result.tokens[index++];
            EXPECT_EQ(token.kind, kind);
            EXPECT_EQ(token.span, (SourceSpan{source, start, end}));
        }
        EXPECT_EQ(result.tokens.back().kind, K::eof);
        EXPECT_EQ(result.tokens.back().span, (SourceSpan{source, input.size(), input.size()}));

        index = 0;
        for (const auto& [kind, start, end] : diagnostics)
        {
            SCOPED_TRACE(index);
            const auto& diagnostic = result.diagnostics[index++];
            EXPECT_EQ(diagnostic.kind, kind);
            EXPECT_EQ(diagnostic.span, (SourceSpan{source, start, end}));
        }
    }

    TEST(DslLexer, MatchesGoldenTokenSpans)
    {
        check_lex("let x=1e3Hz;", {{K::kw_let, 0, 3}, {K::identifier, 4, 5}, {K::equal, 5, 6},
                                  {K::quantity, 6, 11}, {K::semicolon, 11, 12}});
        check_lex("Bb-1 C4_bus", {{K::note, 0, 4}, {K::identifier, 5, 11}});
        check_lex("a/*x*/|>f()", {{K::identifier, 0, 1}, {K::pipeline, 6, 8},
                                  {K::identifier, 8, 9}, {K::left_paren, 9, 10}, {K::right_paren, 10, 11}});
        check_lex("1e+;", {{K::invalid, 0, 3}, {K::semicolon, 3, 4}}, {{D::missing_exponent_digits, 1, 3}});
        check_lex("@x", {{K::invalid, 0, 1}, {K::identifier, 1, 2}}, {{D::unexpected_scalar, 0, 1}});
        check_lex("a\xc3(", {{K::identifier, 0, 1}, {K::invalid, 1, 2}, {K::left_paren, 2, 3}},
                  {{D::malformed_utf8, 1, 2}});
        check_lex("\"\\q\";", {{K::invalid, 0, 4}, {K::semicolon, 4, 5}}, {{D::invalid_escape, 1, 3}});
    }

    TEST(DslLexer, HandlesBoundariesAndLongestOperators)
    {
        check_lex("let_ true Hz 1. -2 1E-2 10msec 1e+x; C - 2 F#3 >> || &&",
                  {{K::identifier, 0, 4}, {K::boolean, 5, 9}, {K::identifier, 10, 12}, {K::integer, 13, 14},
                   {K::dot, 14, 15}, {K::minus, 16, 17}, {K::integer, 17, 18}, {K::number, 19, 23},
                   {K::invalid, 24, 30}, {K::invalid, 31, 35}, {K::semicolon, 35, 36},
                   {K::identifier, 37, 38}, {K::minus, 39, 40}, {K::integer, 41, 42}, {K::note, 43, 46},
                   {K::greater, 47, 48}, {K::greater, 48, 49}, {K::logical_or, 50, 52}, {K::logical_and, 53, 55}},
                  {{D::unknown_unit, 26, 30}, {D::missing_exponent_digits, 32, 34}});
        check_lex("", {});
    }

    TEST(DslLexer, ExposesQuantityComponentsAndDecodedString)
    {
        SourceManager sources;
        const auto source = sources.add_source("test", "44.1kHz 44.1 kHz \"///*\\\"\\\\\\n\\r\\t\xc3\xa9\"");
        const auto result = lex(sources, source);
        ASSERT_TRUE(result.diagnostics.empty());
        ASSERT_EQ(result.tokens.size(), 5u);
        const auto& quantity = result.tokens[0];
        EXPECT_EQ(quantity.kind, K::quantity);
        EXPECT_EQ(sources.slice(quantity.span).substr(0, quantity.numeric_size), "44.1");
        EXPECT_EQ(sources.slice(quantity.span).substr(quantity.numeric_size), "kHz");
        EXPECT_EQ(result.tokens[1].kind, K::number);
        EXPECT_EQ(result.tokens[2].kind, K::identifier);
        EXPECT_EQ(result.tokens[3].kind, K::string);
        EXPECT_EQ(result.tokens[3].decoded_string, "///*\"\\\n\r\t\xc3\xa9");
    }

    TEST(DslLexer, RecoversFromInvalidScalarsInsideAndOutsideTrivia)
    {
        check_lex("//\xff\r\n/*\xc2*/\"\x80\t\";\xc3\xa9",
                  {{K::invalid, 10, 14}, {K::semicolon, 14, 15}, {K::invalid, 15, 17}},
                  {{D::malformed_utf8, 2, 3}, {D::malformed_utf8, 7, 8},
                   {D::malformed_utf8, 11, 12}, {D::string_control_character, 12, 13},
                   {D::unexpected_scalar, 15, 17}});
        check_lex("\xed\xa0\x80\xf4\x90", {{K::invalid, 0, 1}, {K::invalid, 1, 2},
                  {K::invalid, 2, 3}, {K::invalid, 3, 4}, {K::invalid, 4, 5}},
                  {{D::malformed_utf8, 0, 1}, {D::malformed_utf8, 1, 2}, {D::malformed_utf8, 2, 3},
                   {D::malformed_utf8, 3, 4}, {D::malformed_utf8, 4, 5}});
        check_lex("\"x\\\r\n;/*", {{K::invalid, 0, 3}, {K::semicolon, 5, 6}},
                  {{D::unterminated_string, 0, 3}, {D::unterminated_comment, 6, 8}});
    }
}
