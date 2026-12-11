#include <hum/dsl/Parser.hpp>

#include <algorithm>
#include <utility>

namespace hum::dsl
{
    namespace
    {
        using K = TokenKind;
        using namespace ast;

        struct ParseFailure {};

        // Higher numbers bind more tightly. Pipeline has a restricted right operand.
        int precedence(K kind)
        {
            switch (kind)
            {
            case K::pipeline: return 1;
            case K::logical_or: return 2;
            case K::logical_and: return 3;
            case K::equal_equal: case K::not_equal: return 4;
            case K::less: case K::less_equal: case K::greater: case K::greater_equal: return 5;
            case K::plus: case K::minus: return 6;
            case K::star: case K::slash: case K::percent: return 7;
            default: return 0;
            }
        }

        bool starts_top_level(K kind)
        {
            switch (kind)
            {
            case K::kw_module: case K::kw_import: case K::kw_pub: case K::kw_fn:
            case K::kw_synth: case K::kw_sequence: case K::kw_let: case K::kw_automate:
            case K::kw_connect: case K::kw_audio: case K::kw_tuning: case K::kw_play:
            case K::kw_render:
                return true;
            default:
                return false;
            }
        }

        class Parser
        {
        public:
            explicit Parser(LexResult input) : input_(std::move(input)) {}

            ParseResult run()
            {
                Program program{{current().span.source, 0, input_.tokens.back().span.end},
                                {}, {}};
                while (!at(K::eof))
                {
                    const auto start = cursor_;
                    try
                    {
                        if (start == 0 && take(K::kw_module))
                        {
                            auto name = path();
                            expect(K::semicolon, "Expected ';' after the module path");
                            program.module = node<Module>(start, std::move(name));
                        }
                        else
                            program.statements.push_back(statement());
                    }
                    catch (const ParseFailure&)
                    {
                        recover(start);
                    }
                }
                return {std::move(program), std::move(input_.diagnostics), std::move(diagnostics_)};
            }

        private:
            class Nesting
            {
            public:
                explicit Nesting(Parser& parser) : parser_(parser)
                {
                    parser_.check_depth(parser_.nesting_ + 1);
                    ++parser_.nesting_;
                }

                ~Nesting() { --parser_.nesting_; }

            private:
                Parser& parser_;
            };

            LexResult input_;
            std::vector<ParseDiagnostic> diagnostics_;
            std::size_t cursor_ = 0;
            std::size_t nesting_ = 0;

            const Token& current() const { return input_.tokens[cursor_]; }
            bool at(K kind) const { return current().kind == kind; }

            Token advance() { return input_.tokens[cursor_++]; }

            bool take(K kind)
            {
                if (!at(kind))
                    return false;
                ++cursor_;
                return true;
            }

            [[noreturn]] void fail(const char* message,
                                   ParseDiagnosticKind kind = ParseDiagnosticKind::unexpected_token)
            {
                diagnostics_.push_back({kind, current().span, current().kind, message});
                throw ParseFailure{};
            }

            Token expect(K kind, const char* message)
            {
                if (!at(kind))
                    fail(message);
                return advance();
            }

            Token identifier() { return expect(K::identifier, "Expected an identifier"); }

            void check_depth(std::size_t depth)
            {
                if (depth > parser_nesting_limit)
                    fail("Parser nesting limit exceeded", ParseDiagnosticKind::nesting_limit);
            }

            SourceSpan span(std::size_t start) const
            {
                auto result = input_.tokens[start].span;
                result.end = input_.tokens[cursor_ - 1].span.end;
                return result;
            }

            template<class T, class... Args>
            T node(std::size_t start, Args&&... args) const
            {
                return T(span(start), std::forward<Args>(args)...);
            }

            template<class T, class... Args>
            Expr expr(std::size_t start, std::size_t depth, Args&&... args)
            {
                check_depth(depth);
                return std::make_unique<T>(span(start), depth, std::forward<Args>(args)...);
            }

            // Track braces already consumed by the failed form. Semicolons inside
            // that form do not end it. An unambiguous top-level starter can also
            // recover a form whose closing brace is missing.
            void recover(std::size_t start)
            {
                std::size_t braces = 0;
                const auto track = [&braces](K kind)
                {
                    if (kind == K::left_brace)
                        ++braces;
                    else if (kind == K::right_brace && braces != 0)
                        --braces;
                };
                for (auto index = start; index < cursor_; ++index)
                    track(input_.tokens[index].kind);

                if (cursor_ == start ||
                    (cursor_ == start + 1 && input_.tokens[start].kind == K::kw_pub &&
                     at(K::kw_let)))
                    track(advance().kind);

                while (!at(K::eof))
                {
                    const auto kind = current().kind;
                    if (starts_top_level(kind) && (braces == 0 || kind != K::kw_let))
                        return;
                    ++cursor_;
                    track(kind);
                    if (braces == 0 && (kind == K::semicolon || kind == K::right_brace))
                        return;
                }
            }

            Path path()
            {
                const auto start = cursor_;
                std::vector<Token> names{identifier()};
                while (take(K::dot))
                    names.push_back(identifier());
                return node<Path>(start, std::move(names));
            }

            template<class Read>
            auto list(K closing, Read read)
            {
                std::vector<decltype(read())> values;
                if (!at(closing))
                {
                    do
                        values.push_back(read());
                    while (take(K::comma));
                }
                return values;
            }

            Type type()
            {
                const Nesting nesting(*this);
                const auto start = cursor_;
                auto name = identifier();
                std::vector<Type> arguments;
                if (take(K::less))
                {
                    do
                        arguments.push_back(type());
                    while (take(K::comma));
                    expect(K::greater, "Expected '>' after type arguments");
                }
                return node<Type>(start, std::move(name), std::move(arguments));
            }

            std::vector<Parameter> parameters()
            {
                expect(K::left_paren, "Expected '(' before parameters");
                auto values = list(K::right_paren, [this]
                {
                    const auto start = cursor_;
                    auto name = identifier();
                    expect(K::colon, "Expected ':' after the parameter name");
                    auto annotation = type();
                    auto value = take(K::equal) ? expression() : nullptr;
                    return node<Parameter>(start, std::move(name), std::move(annotation),
                                           std::move(value));
                });
                expect(K::right_paren, "Expected ')' after parameters");
                return values;
            }

            std::vector<Argument> arguments()
            {
                expect(K::left_paren, "Expected '(' before arguments");
                auto values = list(K::right_paren, [this]
                {
                    const auto start = cursor_;
                    std::optional<Token> name;
                    if (at(K::identifier) && input_.tokens[cursor_ + 1].kind == K::colon)
                    {
                        name = advance();
                        ++cursor_;
                    }
                    auto value = expression();
                    return node<Argument>(start, std::move(name), std::move(value));
                });
                expect(K::right_paren, "Expected ')' after arguments");
                return values;
            }

            Expr expression()
            {
                const Nesting nesting(*this);
                const auto start = cursor_;
                std::vector<Token> names;
                if (take(K::pipe))
                {
                    names = list(K::pipe, [this] { return identifier(); });
                    expect(K::pipe, "Expected '|' after lambda parameters");
                }
                else if (!take(K::logical_or))
                    return binary(1);

                auto body = expression();
                return expr<Lambda>(start, body->depth + 1, std::move(names), std::move(body));
            }

            Expr binary(int minimum)
            {
                const auto start = cursor_;
                auto left = unary();
                for (int binding = precedence(current().kind); binding >= minimum;
                     binding = precedence(current().kind))
                {
                    auto op = advance();
                    if (op.kind == K::pipeline)
                    {
                        auto target = path();
                        auto args = arguments();
                        auto depth = left->depth;
                        for (const auto& arg : args)
                            depth = std::max(depth, arg.value->depth);
                        left = expr<Pipeline>(start, depth + 1, std::move(left), std::move(target),
                                              std::move(args));
                    }
                    else
                    {
                        auto right = binary(binding + 1);
                        left = expr<Binary>(start, std::max(left->depth, right->depth) + 1,
                                            std::move(left), std::move(op), std::move(right));
                    }
                }
                return left;
            }

            Expr unary()
            {
                if (!at(K::plus) && !at(K::minus) && !at(K::bang))
                    return postfix();

                const Nesting nesting(*this);
                const auto start = cursor_;
                auto op = advance();
                auto operand = unary();
                return expr<Unary>(start, operand->depth + 1, std::move(op), std::move(operand));
            }

            Expr postfix()
            {
                const auto start = cursor_;
                auto value = primary();
                for (;;)
                {
                    if (at(K::left_paren))
                    {
                        auto args = arguments();
                        auto depth = value->depth;
                        for (const auto& arg : args)
                            depth = std::max(depth, arg.value->depth);
                        value = expr<Call>(start, depth + 1, std::move(value), std::move(args));
                    }
                    else if (take(K::left_bracket))
                    {
                        auto index = expression();
                        expect(K::right_bracket, "Expected ']' after the index");
                        value = expr<Index>(start, std::max(value->depth, index->depth) + 1,
                                            std::move(value), std::move(index));
                    }
                    else if (take(K::dot))
                    {
                        auto name = identifier();
                        value = expr<Member>(start, value->depth + 1, std::move(value),
                                             std::move(name));
                    }
                    else
                        return value;
                }
            }

            Expr primary()
            {
                const auto start = cursor_;
                switch (current().kind)
                {
                case K::integer: case K::number: case K::quantity: case K::boolean:
                case K::string: case K::note:
                    return expr<Literal>(start, 1, advance());
                case K::identifier:
                    return expr<Name>(start, 1, advance());
                case K::left_bracket:
                {
                    ++cursor_;
                    auto elements = list(K::right_bracket, [this] { return expression(); });
                    expect(K::right_bracket, "Expected ']' after array elements");
                    std::size_t depth = 0;
                    for (const auto& element : elements)
                        depth = std::max(depth, element->depth);
                    return expr<Array>(start, depth + 1, std::move(elements));
                }
                case K::left_paren:
                {
                    ++cursor_;
                    auto value = expression();
                    expect(K::right_paren, "Expected ')' after the expression");
                    return expr<Group>(start, value->depth + 1, std::move(value));
                }
                case K::kw_feedback:
                    return feedback();
                default:
                    fail("Expected an expression");
                }
            }

            Expr feedback()
            {
                const auto start = cursor_++;
                expect(K::left_paren, "Expected '(' after 'feedback'");
                auto previous = identifier();
                expect(K::comma, "Expected ',' before feedback delay");
                expect(K::kw_delay, "Expected 'delay' in feedback header");
                expect(K::colon, "Expected ':' after 'delay'");
                auto delay = expression();
                expect(K::right_paren, "Expected ')' after feedback delay");
                expect(K::left_brace, "Expected '{' before feedback body");
                auto local = bindings();
                auto result = terminal<Return>(K::kw_return);
                expect(K::right_brace, "Expected '}' after feedback return");
                auto depth = std::max(delay->depth, result.value->depth);
                for (const auto& binding : local)
                    depth = std::max(depth, binding.value->depth);
                return expr<Feedback>(start, depth + 1, std::move(previous), std::move(delay),
                                      std::move(local), std::move(result));
            }

            Binding binding()
            {
                const auto start = cursor_++;
                auto name = identifier();
                std::optional<Type> annotation;
                if (take(K::colon))
                    annotation = type();
                expect(K::equal, "Expected '=' in the binding");
                auto value = expression();
                expect(K::semicolon, "Expected ';' after the binding");
                return node<Binding>(start, std::move(name), std::move(annotation), std::move(value));
            }

            std::vector<Binding> bindings()
            {
                std::vector<Binding> result;
                while (at(K::kw_let))
                    result.push_back(binding());
                return result;
            }

            template<class T>
            T terminal(K keyword)
            {
                const auto start = cursor_;
                expect(keyword, keyword == K::kw_return ? "Expected a final return" :
                                                          "Expected a final out");
                auto value = expression();
                expect(K::semicolon, "Expected ';' after the expression");
                return node<T>(start, std::move(value));
            }

            ConfigBlock config()
            {
                const auto start = cursor_;
                expect(K::left_brace, "Expected '{' before configuration entries");
                std::vector<ConfigEntry> entries;
                while (!at(K::right_brace))
                {
                    const auto entry_start = cursor_;
                    auto name = identifier();
                    expect(K::colon, "Expected ':' after the configuration key");
                    auto value = expression();
                    expect(K::semicolon, "Expected ';' after the configuration value");
                    entries.push_back(node<ConfigEntry>(entry_start, std::move(name),
                                                        std::move(value)));
                }
                ++cursor_;
                return node<ConfigBlock>(start, std::move(entries));
            }

            Function function(std::size_t start, bool exported)
            {
                auto name = identifier();
                auto params = parameters();
                std::optional<Type> result_type;
                if (take(K::arrow))
                    result_type = type();
                expect(K::left_brace, "Expected '{' before the function body");
                auto local = bindings();
                auto result = terminal<Return>(K::kw_return);
                expect(K::right_brace, "Expected '}' after the function return");
                return node<Function>(start, exported, std::move(name), std::move(params),
                                      std::move(result_type), std::move(local), std::move(result));
            }

            Synth synth(std::size_t start, bool exported)
            {
                auto name = identifier();
                auto params = at(K::left_paren) ? parameters() : std::vector<Parameter>{};
                expect(K::left_brace, "Expected '{' before the synth body");
                std::optional<Polyphony> polyphony;
                const auto polyphony_start = cursor_;
                if (take(K::kw_polyphony))
                {
                    auto voices = expect(K::integer, "Expected an integer voice count");
                    std::optional<ConfigBlock> options;
                    if (!take(K::semicolon))
                        options = config();
                    polyphony = node<Polyphony>(polyphony_start, std::move(voices),
                                                std::move(options));
                }
                auto local = bindings();
                auto output = terminal<Output>(K::kw_out);
                expect(K::right_brace, "Expected '}' after the synth output");
                return node<Synth>(start, exported, std::move(name), std::move(params),
                                   std::move(polyphony), std::move(local), std::move(output));
            }

            SequenceItems sequence_items()
            {
                SequenceItems items;
                while (!at(K::right_brace))
                {
                    const auto start = cursor_;
                    if (take(K::kw_repeat))
                    {
                        const Nesting nesting(*this);
                        auto count = expect(K::integer, "Expected an integer repeat count");
                        expect(K::left_brace, "Expected '{' before repeat items");
                        auto body = sequence_items();
                        items.push_back(std::make_unique<Repeat>(
                            node<Repeat>(start, std::move(count), std::move(body))));
                    }
                    else
                    {
                        expect(K::kw_at, "Expected 'at' or 'repeat' in the sequence");
                        auto time = expression();
                        expect(K::colon, "Expected ':' after the event time");
                        if (!at(K::kw_note) && !at(K::kw_chord))
                            fail("Expected 'note' or 'chord'");
                        auto kind = advance();
                        auto pitches = expression();
                        expect(K::kw_for, "Expected 'for' before the event duration");
                        auto duration = expression();
                        auto velocity = take(K::kw_velocity) ? expression() : nullptr;
                        expect(K::semicolon, "Expected ';' after the event");
                        items.push_back(std::make_unique<Event>(
                            node<Event>(start, std::move(kind), std::move(time), std::move(pitches),
                                        std::move(duration), std::move(velocity))));
                    }
                }
                ++cursor_;
                return items;
            }

            Sequence sequence(std::size_t start, bool exported)
            {
                auto name = identifier();
                expect(K::left_brace, "Expected '{' before sequence items");
                std::optional<Tempo> tempo;
                const auto tempo_start = cursor_;
                if (take(K::kw_tempo))
                {
                    auto value = expression();
                    expect(K::semicolon, "Expected ';' after tempo");
                    tempo = node<Tempo>(tempo_start, std::move(value));
                }
                auto items = sequence_items();
                return node<Sequence>(start, exported, std::move(name), std::move(tempo),
                                      std::move(items));
            }

            Automation automation(std::size_t start)
            {
                auto target = path();
                expect(K::left_brace, "Expected '{' before automation points");
                std::vector<AutomationPoint> points;
                while (!take(K::right_brace))
                {
                    const auto point_start = cursor_;
                    switch (current().kind)
                    {
                    case K::kw_at: case K::kw_linear: case K::kw_exponential:
                    case K::kw_smooth: case K::kw_hold:
                        break;
                    default:
                        fail("Expected an automation interpolation keyword");
                    }
                    auto mode = advance();
                    auto time = expression();
                    expect(K::colon, "Expected ':' after the automation time");
                    auto value = expression();
                    expect(K::semicolon, "Expected ';' after the automation point");
                    points.push_back(node<AutomationPoint>(point_start, std::move(mode),
                                                           std::move(time), std::move(value)));
                }
                return node<Automation>(start, std::move(target), std::move(points));
            }

            std::unique_ptr<Statement> statement()
            {
                const auto start = cursor_;
                const bool exported = take(K::kw_pub);
                if (take(K::kw_fn))
                    return std::make_unique<Function>(function(start, exported));
                if (take(K::kw_synth))
                    return std::make_unique<Synth>(synth(start, exported));
                if (take(K::kw_sequence))
                    return std::make_unique<Sequence>(sequence(start, exported));
                if (exported)
                    fail("Expected 'fn', 'synth', or 'sequence' after 'pub'");

                switch (current().kind)
                {
                case K::kw_module:
                    fail("A module declaration must come first");
                case K::kw_let:
                    return std::make_unique<Binding>(binding());
                case K::kw_import:
                {
                    ++cursor_;
                    auto target = path();
                    std::optional<Token> alias;
                    if (take(K::kw_as))
                        alias = identifier();
                    expect(K::semicolon, "Expected ';' after the import");
                    return std::make_unique<Import>(
                        node<Import>(start, std::move(target), std::move(alias)));
                }
                case K::kw_automate:
                    ++cursor_;
                    return std::make_unique<Automation>(automation(start));
                case K::kw_audio:
                {
                    ++cursor_;
                    auto options = config();
                    return std::make_unique<AudioConfig>(
                        node<AudioConfig>(start, std::move(options)));
                }
                case K::kw_tuning:
                {
                    ++cursor_;
                    auto options = config();
                    return std::make_unique<TuningConfig>(
                        node<TuningConfig>(start, std::move(options)));
                }
                case K::kw_connect:
                {
                    ++cursor_;
                    auto value = expression();
                    expect(K::arrow, "Expected '->' before the connection target");
                    auto target = path();
                    expect(K::semicolon, "Expected ';' after the connection");
                    return std::make_unique<Connect>(
                        node<Connect>(start, std::move(value), std::move(target)));
                }
                case K::kw_play:
                {
                    ++cursor_;
                    auto voice = expression();
                    auto score = take(K::kw_with) ? expression() : nullptr;
                    auto duration = take(K::kw_for) ? expression() : nullptr;
                    expect(K::semicolon, "Expected ';' after play");
                    return std::make_unique<Play>(
                        node<Play>(start, std::move(voice), std::move(score), std::move(duration)));
                }
                case K::kw_render:
                {
                    ++cursor_;
                    auto voice = expression();
                    auto score = take(K::kw_with) ? expression() : nullptr;
                    expect(K::kw_for, "Expected 'for' before the render duration");
                    auto duration = expression();
                    expect(K::kw_at, "Expected 'at' before the sample rate");
                    auto rate = expression();
                    std::optional<Token> destination;
                    if (take(K::kw_to))
                        destination = expect(K::string, "Expected a string destination");
                    expect(K::semicolon, "Expected ';' after render");
                    return std::make_unique<Render>(
                        node<Render>(start, std::move(voice), std::move(score), std::move(duration),
                                     std::move(rate), std::move(destination)));
                }
                default:
                    fail("Expected a top-level declaration or statement");
                }
            }
        };
    }

    ParseResult parse(const SourceManager& sources, SourceId source)
    {
        return Parser(lex(sources, source)).run();
    }
}
