#pragma once

#include <hum/dsl/ast/Nodes.hpp>

namespace hum::dsl
{
    /// Upper bound for recursive parsing and expression-tree depth.
    inline constexpr std::size_t parser_nesting_limit = 128;

    /// Reason parsing stopped for a top-level form.
    enum class ParseDiagnosticKind
    {
        /// The current token does not match the grammar at this point.
        unexpected_token,
        /// Recursive parsing or expression-tree depth exceeded the limit.
        nesting_limit
    };

    /// One syntax error or nesting-limit violation.
    struct ParseDiagnostic
    {
        /// Category of the parser error.
        ParseDiagnosticKind kind;
        /// Byte range of the token at which parsing stopped.
        SourceSpan span;
        /// Category of that token, including EOF for incomplete input.
        TokenKind actual;
        /// Human-readable diagnostic text.
        std::string message;
    };

    /// Syntax tree and diagnostics produced by parsing one source.
    struct ParseResult
    {
        /// Program with successfully parsed top-level forms.
        ast::Program program;
        /// Errors reported during tokenization.
        std::vector<LexDiagnostic> lex_diagnostics;
        /// Errors reported during syntax parsing.
        std::vector<ParseDiagnostic> diagnostics;
    };

    /// Lexes and parses a registered source. Failed top-level forms are omitted.
    /// @param sources Manager holding the source bytes.
    /// @param source Source identifier issued by that manager.
    /// @return Syntax tree and both diagnostic lists, which are empty on successful parsing.
    ParseResult parse(const SourceManager& sources, SourceId source);
}
