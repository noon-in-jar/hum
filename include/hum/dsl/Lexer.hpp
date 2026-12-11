#pragma once

#include <hum/dsl/SourceManager.hpp>

#include <string>
#include <vector>

namespace hum::dsl
{
    enum class TokenKind
    {
        invalid, eof, identifier, integer, number, quantity, boolean, string, note,
        kw_module, kw_import, kw_as, kw_pub, kw_fn, kw_synth, kw_polyphony,
        kw_return, kw_out, kw_let, kw_feedback, kw_delay, kw_sequence, kw_tempo,
        kw_at, kw_note, kw_chord, kw_for, kw_velocity, kw_repeat, kw_automate,
        kw_linear, kw_exponential, kw_smooth, kw_hold, kw_connect, kw_play,
        kw_render, kw_with, kw_to, kw_audio, kw_tuning,
        arrow, pipeline, logical_or, logical_and, equal_equal, not_equal,
        less_equal, greater_equal, plus, minus, star, slash, percent, bang,
        less, greater, equal, pipe, left_paren, right_paren, left_bracket,
        right_bracket, left_brace, right_brace, dot, comma, colon, semicolon
    };

    struct Token
    {
        TokenKind kind;
        SourceSpan span;
        /// Byte length of the numeric prefix for a quantity. Zero for other tokens.
        std::size_t numeric_size = 0;
        /// Decoded content of a valid string token.
        std::string decoded_string;
    };

    enum class LexDiagnosticKind
    {
        malformed_utf8, unexpected_scalar, missing_exponent_digits, unknown_unit,
        invalid_escape, string_control_character, unterminated_string, unterminated_comment
    };

    struct LexDiagnostic
    {
        LexDiagnosticKind kind;
        SourceSpan span;
    };

    struct LexResult
    {
        std::vector<Token> tokens;
        std::vector<LexDiagnostic> diagnostics;
    };

    /// Tokenizes one registered source, recovering through a single EOF token.
    LexResult lex(const SourceManager& sources, SourceId source);
}
