#pragma once

#include <hum/dsl/SourceManager.hpp>

#include <string>
#include <vector>

namespace hum::dsl
{
    /// Category of a scanned token.
    enum class TokenKind
    {
        /// Invalid token retained for recovery.
        invalid,
        /// Zero-width end-of-file marker.
        eof,
        /// Identifier.
        identifier,
        /// Unsigned integer literal.
        integer,
        /// Decimal or exponent-form numeric literal.
        number,
        /// Numeric literal with a unit suffix.
        quantity,
        /// Boolean literal.
        boolean,
        /// Quoted string literal.
        string,
        /// Musical pitch literal.
        note,
        /// Keyword module.
        kw_module,
        /// Keyword import.
        kw_import,
        /// Keyword as.
        kw_as,
        /// Keyword pub.
        kw_pub,
        /// Keyword fn.
        kw_fn,
        /// Keyword synth.
        kw_synth,
        /// Keyword polyphony.
        kw_polyphony,
        /// Keyword return.
        kw_return,
        /// Keyword out.
        kw_out,
        /// Keyword let.
        kw_let,
        /// Keyword feedback.
        kw_feedback,
        /// Keyword delay.
        kw_delay,
        /// Keyword sequence.
        kw_sequence,
        /// Keyword tempo.
        kw_tempo,
        /// Keyword at.
        kw_at,
        /// Keyword note.
        kw_note,
        /// Keyword chord.
        kw_chord,
        /// Keyword for.
        kw_for,
        /// Keyword velocity.
        kw_velocity,
        /// Keyword repeat.
        kw_repeat,
        /// Keyword automate.
        kw_automate,
        /// Keyword linear.
        kw_linear,
        /// Keyword exponential.
        kw_exponential,
        /// Keyword smooth.
        kw_smooth,
        /// Keyword hold.
        kw_hold,
        /// Keyword connect.
        kw_connect,
        /// Keyword play.
        kw_play,
        /// Keyword render.
        kw_render,
        /// Keyword with.
        kw_with,
        /// Keyword to.
        kw_to,
        /// Keyword audio.
        kw_audio,
        /// Keyword tuning.
        kw_tuning,
        /// Spelling `->`.
        arrow,
        /// Spelling `|>`.
        pipeline,
        /// Spelling `||`.
        logical_or,
        /// Spelling `&&`.
        logical_and,
        /// Spelling `==`.
        equal_equal,
        /// Spelling `!=`.
        not_equal,
        /// Spelling `<=`.
        less_equal,
        /// Spelling `>=`.
        greater_equal,
        /// Spelling `+`.
        plus,
        /// Spelling `-`.
        minus,
        /// Spelling `*`.
        star,
        /// Spelling `/`.
        slash,
        /// Spelling `%`.
        percent,
        /// Spelling `!`.
        bang,
        /// Spelling `<`.
        less,
        /// Spelling `>`.
        greater,
        /// Spelling `=`.
        equal,
        /// Spelling `|`.
        pipe,
        /// Spelling `(`.
        left_paren,
        /// Spelling `)`.
        right_paren,
        /// Spelling `[`.
        left_bracket,
        /// Spelling `]`.
        right_bracket,
        /// Spelling `{`.
        left_brace,
        /// Spelling `}`.
        right_brace,
        /// Spelling `.`.
        dot,
        /// Spelling `,`.
        comma,
        /// Spelling `:`.
        colon,
        /// Spelling `;`.
        semicolon
    };

    /// Token with its source range and any decoded payload.
    struct Token
    {
        /// Lexical category.
        TokenKind kind;
        /// Half-open byte range in the registered source.
        SourceSpan span;
        /// Byte length of the numeric prefix for a quantity. Zero for other tokens.
        std::size_t numeric_size = 0;
        /// Decoded content of a valid string token.
        std::string decoded_string;
    };

    /// Reason the lexer reported a source error.
    enum class LexDiagnosticKind
    {
        /// Malformed UTF-8 byte sequence.
        malformed_utf8,
        /// Scalar valid in UTF-8 but unexpected at this position.
        unexpected_scalar,
        /// Numeric exponent without digits.
        missing_exponent_digits,
        /// Numeric suffix outside the supported unit set.
        unknown_unit,
        /// Unsupported escape in a string.
        invalid_escape,
        /// Unescaped control character in a string.
        string_control_character,
        /// String ending before its closing quote.
        unterminated_string,
        /// Comment ending before its closing delimiter.
        unterminated_comment
    };

    /// One lexical error and its source range.
    struct LexDiagnostic
    {
        /// Category of the lexical error.
        LexDiagnosticKind kind;
        /// Half-open byte range in the registered source.
        SourceSpan span;
    };

    /// Tokens and diagnostics produced by one lexer invocation.
    struct LexResult
    {
        /// Tokens in source order ending with a single EOF token.
        std::vector<Token> tokens;
        /// Lexical errors in scan order.
        std::vector<LexDiagnostic> diagnostics;
    };

    /// Tokenizes one registered source, recovering through a single EOF token.
    /// @param sources Manager holding the source bytes.
    /// @param source Source identifier issued by that manager.
    /// @return Tokens through EOF and any lexical diagnostics.
    LexResult lex(const SourceManager& sources, SourceId source);
}
