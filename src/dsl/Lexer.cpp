#include <hum/dsl/Lexer.hpp>

#include "Utf8.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace hum::dsl
{
    namespace
    {
        struct Spelling
        {
            std::string_view text;
            TokenKind kind;
        };

        constexpr Spelling words[]{
            {"module", TokenKind::kw_module},
            {"import", TokenKind::kw_import},
            {"as", TokenKind::kw_as},
            {"pub", TokenKind::kw_pub},
            {"fn", TokenKind::kw_fn},
            {"synth", TokenKind::kw_synth},
            {"polyphony", TokenKind::kw_polyphony},
            {"return", TokenKind::kw_return},
            {"out", TokenKind::kw_out},
            {"let", TokenKind::kw_let},
            {"feedback", TokenKind::kw_feedback},
            {"delay", TokenKind::kw_delay},
            {"sequence", TokenKind::kw_sequence},
            {"tempo", TokenKind::kw_tempo},
            {"at", TokenKind::kw_at},
            {"note", TokenKind::kw_note},
            {"chord", TokenKind::kw_chord},
            {"for", TokenKind::kw_for},
            {"velocity", TokenKind::kw_velocity},
            {"repeat", TokenKind::kw_repeat},
            {"automate", TokenKind::kw_automate},
            {"linear", TokenKind::kw_linear},
            {"exponential", TokenKind::kw_exponential},
            {"smooth", TokenKind::kw_smooth},
            {"hold", TokenKind::kw_hold},
            {"connect", TokenKind::kw_connect},
            {"play", TokenKind::kw_play},
            {"render", TokenKind::kw_render},
            {"with", TokenKind::kw_with},
            {"to", TokenKind::kw_to},
            {"audio", TokenKind::kw_audio},
            {"tuning", TokenKind::kw_tuning},
            {"true", TokenKind::boolean},
            {"false", TokenKind::boolean},
        };

        constexpr Spelling operators[]{
            {"->", TokenKind::arrow},
            {"|>", TokenKind::pipeline},
            {"||", TokenKind::logical_or},
            {"&&", TokenKind::logical_and},
            {"==", TokenKind::equal_equal},
            {"!=", TokenKind::not_equal},
            {"<=", TokenKind::less_equal},
            {">=", TokenKind::greater_equal},
            {"+", TokenKind::plus},
            {"-", TokenKind::minus},
            {"*", TokenKind::star},
            {"/", TokenKind::slash},
            {"%", TokenKind::percent},
            {"!", TokenKind::bang},
            {"<", TokenKind::less},
            {">", TokenKind::greater},
            {"=", TokenKind::equal},
            {"|", TokenKind::pipe},
            {"(", TokenKind::left_paren},
            {")", TokenKind::right_paren},
            {"[", TokenKind::left_bracket},
            {"]", TokenKind::right_bracket},
            {"{", TokenKind::left_brace},
            {"}", TokenKind::right_brace},
            {".", TokenKind::dot},
            {",", TokenKind::comma},
            {":", TokenKind::colon},
            {";", TokenKind::semicolon},
        };

        constexpr std::string_view units[]{
            "Hz", "kHz", "ms", "s", "min", "dB", "deg", "rad", "bpm", "beat", "samples"
        };

        bool digit(char byte)
        {
            return byte >= '0' && byte <= '9';
        }

        bool identifier_start(char byte)
        {
            return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || byte == '_';
        }

        bool identifier_byte(char byte)
        {
            return identifier_start(byte) || digit(byte);
        }

        class Scanner
        {
        public:
            Scanner(std::string_view input, SourceId source) : input_(input), source_(source) {}

            LexResult run()
            {
                while (cursor_ < input_.size())
                {
                    if (!skip_trivia())
                        scan_token();
                }
                emit(TokenKind::eof, cursor_);
                return std::move(result_);
            }

        private:
            char byte(std::size_t offset) const
            {
                return offset < input_.size() ? input_[offset] : '\0';
            }

            void emit(TokenKind kind, std::size_t start, std::size_t numeric_size = 0,
                      std::string decoded = {})
            {
                result_.tokens.push_back({kind, {source_, start, cursor_}, numeric_size, std::move(decoded)});
            }

            void diagnose(LexDiagnosticKind kind, std::size_t start, std::size_t end)
            {
                result_.diagnostics.push_back({kind, {source_, start, end}});
            }

            bool consume_scalar()
            {
                const auto width = detail::utf8_width(input_.substr(cursor_));
                if (width == 0)
                {
                    diagnose(LexDiagnosticKind::malformed_utf8, cursor_, cursor_ + 1);
                    ++cursor_;
                    return false;
                }
                cursor_ += width;
                return true;
            }

            bool skip_trivia()
            {
                const auto current = byte(cursor_);
                if (current == ' ' || current == '\t' || detail::line_break(current))
                {
                    ++cursor_;
                    return true;
                }

                const auto remaining = input_.substr(cursor_);
                if (remaining.starts_with("//"))
                {
                    cursor_ += 2;
                    while (cursor_ < input_.size() && !detail::line_break(byte(cursor_)))
                        consume_scalar();
                    return true;
                }

                if (!remaining.starts_with("/*"))
                    return false;

                const auto start = cursor_;
                cursor_ += 2;
                while (cursor_ < input_.size())
                {
                    if (input_.substr(cursor_).starts_with("*/"))
                    {
                        cursor_ += 2;
                        return true;
                    }
                    consume_scalar();
                }
                diagnose(LexDiagnosticKind::unterminated_comment, start, cursor_);
                return true;
            }

            void scan_token()
            {
                const auto start = cursor_;
                const auto current = byte(cursor_);
                if (digit(current))
                {
                    scan_number();
                    return;
                }
                if (current == '"')
                {
                    scan_string();
                    return;
                }
                if (identifier_start(current))
                {
                    if (scan_note())
                        return;
                    do
                        ++cursor_;
                    while (identifier_byte(byte(cursor_)));
                    const auto word = input_.substr(start, cursor_ - start);
                    const auto match = std::ranges::find(words, word, &Spelling::text);
                    emit(match == std::end(words) ? TokenKind::identifier : match->kind, start);
                    return;
                }

                const auto remaining = input_.substr(cursor_);
                for (const auto& op : operators)
                {
                    if (remaining.starts_with(op.text))
                    {
                        cursor_ += op.text.size();
                        emit(op.kind, start);
                        return;
                    }
                }
                if (consume_scalar())
                    diagnose(LexDiagnosticKind::unexpected_scalar, start, cursor_);
                emit(TokenKind::invalid, start);
            }

            bool scan_note()
            {
                const auto letter = byte(cursor_);
                if (letter < 'A' || letter > 'G')
                    return false;

                auto end = cursor_ + 1;
                if (byte(end) == '#' || byte(end) == 'b')
                    ++end;
                if (byte(end) == '-')
                    ++end;
                const auto digits = end;
                while (digit(byte(end)))
                    ++end;
                if (end == digits || identifier_byte(byte(end)))
                    return false;

                const auto start = std::exchange(cursor_, end);
                emit(TokenKind::note, start);
                return true;
            }

            void scan_number()
            {
                const auto start = cursor_;
                auto kind = TokenKind::integer;
                while (digit(byte(cursor_)))
                    ++cursor_;
                if (byte(cursor_) == '.' && digit(byte(cursor_ + 1)))
                {
                    kind = TokenKind::number;
                    ++cursor_;
                    while (digit(byte(cursor_)))
                        ++cursor_;
                }
                if (byte(cursor_) == 'e' || byte(cursor_) == 'E')
                {
                    kind = TokenKind::number;
                    const auto exponent = cursor_++;
                    if (byte(cursor_) == '+' || byte(cursor_) == '-')
                        ++cursor_;
                    if (!digit(byte(cursor_)))
                    {
                        diagnose(LexDiagnosticKind::missing_exponent_digits, exponent, cursor_);
                        while (identifier_byte(byte(cursor_)))
                            ++cursor_;
                        emit(TokenKind::invalid, start);
                        return;
                    }
                    while (digit(byte(cursor_)))
                        ++cursor_;
                }

                const auto suffix = cursor_;
                while (identifier_byte(byte(cursor_)))
                    ++cursor_;
                if (cursor_ == suffix)
                    emit(kind, start);
                else if (std::ranges::find(units, input_.substr(suffix, cursor_ - suffix)) != std::end(units))
                    emit(TokenKind::quantity, start, suffix - start);
                else
                {
                    diagnose(LexDiagnosticKind::unknown_unit, suffix, cursor_);
                    emit(TokenKind::invalid, start);
                }
            }

            bool scan_escape(std::string& decoded)
            {
                const auto escape = cursor_++;
                const auto current = byte(cursor_);
                if (cursor_ == input_.size() || detail::line_break(current))
                    return false;

                switch (current)
                {
                case '"': decoded += '"'; break;
                case '\\': decoded += '\\'; break;
                case 'n': decoded += '\n'; break;
                case 'r': decoded += '\r'; break;
                case 't': decoded += '\t'; break;
                default:
                    if (consume_scalar())
                        diagnose(LexDiagnosticKind::invalid_escape, escape, cursor_);
                    return false;
                }
                ++cursor_;
                return true;
            }

            void scan_string()
            {
                const auto start = cursor_++;
                std::string decoded;
                bool valid = true;
                while (cursor_ < input_.size() && !detail::line_break(byte(cursor_)))
                {
                    const auto current = static_cast<unsigned char>(byte(cursor_));
                    if (current == '"')
                    {
                        ++cursor_;
                        if (valid)
                            emit(TokenKind::string, start, 0, std::move(decoded));
                        else
                            emit(TokenKind::invalid, start);
                        return;
                    }
                    if (current == '\\')
                    {
                        valid &= scan_escape(decoded);
                        continue;
                    }
                    const auto character = cursor_;
                    if (current < 0x20 || current == 0x7f)
                    {
                        ++cursor_;
                        diagnose(LexDiagnosticKind::string_control_character, character, cursor_);
                        valid = false;
                    }
                    else if (consume_scalar())
                        decoded.append(input_.substr(character, cursor_ - character));
                    else
                        valid = false;
                }
                diagnose(LexDiagnosticKind::unterminated_string, start, cursor_);
                emit(TokenKind::invalid, start);
            }

            std::string_view input_;
            SourceId source_;
            std::size_t cursor_ = 0;
            LexResult result_;
        };
    }

    LexResult lex(const SourceManager& sources, SourceId source)
    {
        return Scanner(sources.bytes(source), source).run();
    }
}
