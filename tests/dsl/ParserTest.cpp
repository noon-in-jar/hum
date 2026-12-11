#include <hum/dsl/Parser.hpp>

#include <gtest/gtest.h>

#include <string_view>

namespace
{
    using namespace hum::dsl;

    TEST(Parser, ParsesGrammarCorpus)
    {
        SourceManager sources;
        const auto id = sources.add_source("score.hum", R"hum(
module demo.score;
import library.voices as voices;
pub fn duration(base: List<List<Time>, Num> = []) -> Time {
    let factor: Num = +2;
    return base[0][0] * factor;
}
pub synth tone(level: Num = 0.25) {
    polyphony 8 { stealing: true; }
    let dry = voices.sine(440Hz);
    out feedback(previous, delay: 1samples) {
        let signal = dry + previous;
        return signal * level;
    };
}
synth simple { polyphony 2; out 0; }
pub sequence motif {
    tempo 120bpm;
    at 0beat: note A4 for 1beat;
    repeat 2 {
        repeat 3 { at 0beat: chord [C4, E4, G4] for 1beat velocity 0.8; }
    }
}
sequence empty {}
automate tone.level {
    at 0s: 0;
    linear 1s: 1;
    exponential 2s: 2;
    smooth 3s: 3;
    hold 4s: 4;
}
connect tone() -> mixer.input;
audio { rate: 48kHz; }
tuning {}
play simple();
play tone() with motif for 2s;
render tone() with motif for 2s at 48kHz to "motif\\take.wav";
render simple() for 1s at 48kHz;
)hum");
        const auto result = parse(sources, id);
        ASSERT_TRUE(result.lex_diagnostics.empty());
        ASSERT_TRUE(result.diagnostics.empty())
            << (result.diagnostics.empty() ? "" : result.diagnostics.front().message);
        ASSERT_TRUE(result.program.module);
        EXPECT_EQ(sources.slice(result.program.module->path.span), "demo.score");
        EXPECT_EQ(sources.slice(result.program.span), sources.bytes(id));
        ASSERT_EQ(result.program.statements.size(), 14u);
        const auto* synth = dynamic_cast<const ast::Synth*>(result.program.statements[2].get());
        ASSERT_NE(synth, nullptr);
        ASSERT_TRUE(synth->polyphony && synth->polyphony->config);
        EXPECT_EQ(synth->polyphony->config->entries.size(), 1u);
        EXPECT_NE(dynamic_cast<const ast::Feedback*>(synth->output.value.get()), nullptr);
        const auto* render = dynamic_cast<const ast::Render*>(result.program.statements[12].get());
        ASSERT_NE(render, nullptr);
        ASSERT_TRUE(render->destination);
        EXPECT_EQ(render->destination->decoded_string, "motif\\take.wav");
    }

    std::string snapshot(const SourceManager& sources, const ast::Expression& expr)
    {
        const auto text = [&sources](const Token& token)
        {
            return std::string(sources.slice(token.span));
        };
        const auto child = [&sources](const ast::Expr& value) { return snapshot(sources, *value); };
        if (const auto* binary = dynamic_cast<const ast::Binary*>(&expr))
            return "(" + text(binary->op) + " " + child(binary->left) + " " +
                   child(binary->right) + ")";
        if (const auto* unary = dynamic_cast<const ast::Unary*>(&expr))
            return "(" + text(unary->op) + " " + child(unary->operand) + ")";
        if (const auto* pipeline = dynamic_cast<const ast::Pipeline*>(&expr))
        {
            std::string result = "(|> " + child(pipeline->input) + " " +
                                 std::string(sources.slice(pipeline->target.span));
            for (const auto& arg : pipeline->arguments)
                result += " (" + (arg.name ? text(*arg.name) + ": " : "") + child(arg.value) + ")";
            return result + ")";
        }
        if (const auto* lambda = dynamic_cast<const ast::Lambda*>(&expr))
        {
            std::string result = "(lambda (";
            for (const auto& name : lambda->parameters)
                result += text(name);
            return result + ") " + child(lambda->body) + ")";
        }
        if (const auto* member = dynamic_cast<const ast::Member*>(&expr))
            return "(. " + child(member->object) + " " + text(member->name) + ")";
        if (const auto* index = dynamic_cast<const ast::Index*>(&expr))
            return "([] " + child(index->object) + " " + child(index->index) + ")";
        if (const auto* call = dynamic_cast<const ast::Call*>(&expr))
        {
            std::string result = "(call " + child(call->callee);
            for (const auto& arg : call->arguments)
                result += " " + child(arg.value);
            return result + ")";
        }
        if (const auto* group = dynamic_cast<const ast::Group*>(&expr))
            return "(group " + child(group->value) + ")";
        if (const auto* name = dynamic_cast<const ast::Name*>(&expr))
            return text(name->identifier);
        if (const auto* literal = dynamic_cast<const ast::Literal*>(&expr))
            return text(literal->token);
        return "unexpected node";
    }

    TEST(Parser, ExpressionAstSnapshots)
    {
        struct Case { std::string_view input; std::string_view expected; };
        for (const auto& [input, expected] : {
            Case{"a - b - c * -+f(1)[0].gain |> dsp.mix(amount: 2) |> g()",
                 "(|> (|> (- (- a b) (* c (- (+ (. ([] (call f 1) 0) gain))))) dsp.mix (amount: 2)) g)"},
            Case{"|| a || b && c == d < e + f % g",
                 "(lambda () (|| a (&& b (== c (< d (+ e (% f g)))))))"},
            Case{"|x| x |> f()", "(lambda (x) (|> x f))"},
            Case{"(| | true)()", "(call (group (lambda () true)))"},
        })
        {
            SCOPED_TRACE(input);
            SourceManager sources;
            const auto id = sources.add_source("snapshot", "let value = " + std::string(input) + ";");
            const auto result = parse(sources, id);
            ASSERT_TRUE(result.lex_diagnostics.empty());
            ASSERT_TRUE(result.diagnostics.empty());
            ASSERT_EQ(result.program.statements.size(), 1u);
            const auto* binding = dynamic_cast<const ast::Binding*>(result.program.statements[0].get());
            ASSERT_NE(binding, nullptr);
            EXPECT_EQ(snapshot(sources, *binding->value), expected);
            EXPECT_EQ(sources.slice(binding->value->span), input);
        }
    }

    TEST(Parser, RecoversAtTopLevelBoundaries)
    {
        SourceManager sources;
        const auto id = sources.add_source("broken", R"hum(
let missing = [1,];
module late;
pub let private = 1;
fn broken() { let x = ; let local = 1; }
synth broken { out 0; out 1; }
let chain = 1 |> missing;
let illegal = $;
render voice() for 2s
fn intact() { return 1; }
sequence broken { repeat 2 {
audio { rate: 48kHz; }
let tail = 2;
let unfinished =
)hum");
        const auto result = parse(sources, id);
        EXPECT_FALSE(result.program.module);
        ASSERT_EQ(result.lex_diagnostics.size(), 1u);
        ASSERT_EQ(result.diagnostics.size(), 10u);
        EXPECT_EQ(result.diagnostics[0].actual, TokenKind::right_bracket);
        EXPECT_EQ(sources.slice(result.diagnostics[0].span), "]");
        EXPECT_EQ(result.diagnostics.back().actual, TokenKind::eof);
        EXPECT_EQ(result.diagnostics.back().span.start, sources.bytes(id).size());
        ASSERT_EQ(result.program.statements.size(), 3u);
        EXPECT_NE(dynamic_cast<const ast::Function*>(result.program.statements[0].get()), nullptr);
        EXPECT_NE(dynamic_cast<const ast::AudioConfig*>(result.program.statements[1].get()), nullptr);
        EXPECT_EQ(sources.slice(result.program.statements[2]->span), "let tail = 2;");
    }

    TEST(Parser, HandlesEmptyAndTruncatedSources)
    {
        SourceManager sources;
        const auto empty = sources.add_source("empty", "// comment");
        const auto result = parse(sources, empty);
        EXPECT_TRUE(result.diagnostics.empty());
        EXPECT_TRUE(result.program.statements.empty());
        EXPECT_EQ(sources.slice(result.program.span), "// comment");

        const std::string corpus = "pub fn foo(x: Array<Num> = [1]) { "
                                   "return feedback(last, delay: 1samples) { return last; }; }";
        for (std::size_t end = 0; end < corpus.size(); ++end)
        {
            const auto prefix = sources.add_source("prefix", corpus.substr(0, end));
            const auto partial = parse(sources, prefix);
            EXPECT_TRUE(partial.program.statements.empty()) << end;
        }
    }

    TEST(Parser, BoundsRecursiveNestingAndExpressionChains)
    {
        const auto limit = parser_nesting_limit;
        std::string binary = "let x = 1";
        std::string postfix = "let x = object";
        std::string type = "let x: ";
        std::string repeat = "sequence score { ";
        for (std::size_t i = 0; i <= limit; ++i)
        {
            binary += " + 1";
            postfix += ".field()";
            type += "Nested<";
            repeat += "repeat 2 { ";
        }
        type += "Num" + std::string(limit + 1, '>') + " = 1;";
        repeat += std::string(limit + 2, '}');

        SourceManager sources;
        for (const auto& statement : {binary + ";", postfix + ";", type, repeat,
                                     "let x = " + std::string(limit, '!') + "true;",
                                     "let x = " + std::string(limit, '(') + "1" +
                                         std::string(limit, ')') + ";"})
        {
            const auto id = sources.add_source("deep", statement + " let tail = 1;");
            const auto result = parse(sources, id);
            ASSERT_EQ(result.diagnostics.size(), 1u);
            EXPECT_EQ(result.diagnostics[0].kind, ParseDiagnosticKind::nesting_limit);
            ASSERT_EQ(result.program.statements.size(), 1u);
            EXPECT_EQ(sources.slice(result.program.statements.front()->span), "let tail = 1;");
        }

        const auto id = sources.add_source("limit", "let x = " + std::string(limit - 1, '!') + "true;");
        const auto result = parse(sources, id);
        EXPECT_TRUE(result.diagnostics.empty());
        EXPECT_EQ(result.program.statements.size(), 1u);
    }
}
