#include <hum/dsl/Semantic.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <ranges>

namespace
{
    namespace dsl = hum::dsl;
    namespace ast = dsl::ast;
    using Kind = dsl::SemanticDiagnosticKind;
    using K = dsl::ValueKind;
    using R = dsl::SignalRate;

    class SemanticTest : public testing::Test
    {
    protected:
        dsl::ParseResult parse(std::string code)
        {
            const auto source = sources.add_source("test.hum", std::move(code));
            auto result = dsl::parse(sources, source);
            EXPECT_TRUE(result.lex_diagnostics.empty());
            EXPECT_TRUE(result.diagnostics.empty());
            return result;
        }

        static dsl::SemanticType type(K kind, R rate = R::plain, bool vector = false)
        {
            return {kind, rate, vector, {}};
        }

        bool has(const dsl::SemanticResult& result, Kind kind, std::string_view spelling)
        {
            return std::ranges::any_of(result.diagnostics, [&](const auto& diagnostic) {
                return diagnostic.kind == kind && sources.slice(diagnostic.span) == spelling;
            });
        }

        void clean(const dsl::SemanticResult& result)
        {
            for (const auto& diagnostic : result.diagnostics)
                ADD_FAILURE() << diagnostic.message << " at " << sources.slice(diagnostic.span);
        }

        dsl::SourceManager sources;
    };

    TEST_F(SemanticTest, ResolvesForwardReferencesAndLexicalShadowing)
    {
        const auto input = parse(R"(
            let answer = compute();
            let outer = 1s;
            fn compute() {
                let outer = outer + 250ms;
                return outer;
            }
        )");
        const auto result = dsl::analyze(sources, input.program);
        clean(result);
        ASSERT_EQ(input.program.statements.size(), 3U);
        const auto& fn = dynamic_cast<const ast::Function&>(*input.program.statements[2]);
        const auto& initializer = dynamic_cast<const ast::Binary&>(*fn.bindings.front().value);
        EXPECT_EQ(result.symbols.at(initializer.left.get()).front(), input.program.statements[1].get());
        EXPECT_EQ(result.symbols.at(fn.result.value.get()).front(), &fn.bindings.front());
        EXPECT_EQ(result.types.at(input.program.statements[0].get()), type(K::time));
    }

    TEST_F(SemanticTest, ReportsDuplicatesAndUnknownNamesTogether)
    {
        const auto input = parse(R"(
            let duplicate = 1;
            let duplicate = 2;
            fn freq(x: Hz) { return absent; }
            fn f(x: Num, x: Num) { let x = 1; return x; }
            fn f(y: Num, z: Num) { return 0; }
            let a = b;
            let b = a;
        )");
        const auto result = dsl::analyze(sources, input.program);
        EXPECT_TRUE(has(result, Kind::duplicate_symbol, "duplicate"));
        EXPECT_TRUE(has(result, Kind::duplicate_symbol, "x"));
        EXPECT_TRUE(has(result, Kind::duplicate_symbol, "f"));
        EXPECT_TRUE(has(result, Kind::unknown_symbol, "absent"));
        EXPECT_TRUE(has(result, Kind::invalid_type, "Hz"));
        EXPECT_TRUE(has(result, Kind::dependency_cycle, "a"));
    }

    TEST_F(SemanticTest, ResolvesOnlyExplicitPublicImports)
    {
        const auto entry = parse(R"(
            import lib.units;
            let good = 200Hz |> units.scale();
            let bad = units.hidden();
            let missing = units.absent();
            let unqualified = scale(200Hz);
        )");
        const auto lib = parse(R"(
            module lib.units;
            pub fn scale(x: Frequency, factor: Num = 2) { return x * factor; }
            fn hidden() { return 1; }
            fn scale(x: Num) { return x; }
        )");
        const std::array modules{dsl::SemanticModule{"lib.units", lib.program}};
        const auto result = dsl::analyze(sources, entry.program, modules);
        ASSERT_EQ(entry.program.statements.size(), 5U);
        const auto& good = dynamic_cast<const ast::Binding&>(*entry.program.statements[1]);
        const auto& pipeline = dynamic_cast<const ast::Pipeline&>(*good.value);
        ASSERT_EQ(result.symbols.at(&pipeline.target).size(), 1U);
        EXPECT_EQ(result.symbols.at(&pipeline).front(), lib.program.statements[0].get());
        EXPECT_EQ(result.symbols.at(entry.program.statements[0].get()).front(), &lib.program);
        EXPECT_EQ(result.types.at(&good), type(K::frequency));
        EXPECT_TRUE(has(result, Kind::private_symbol, "hidden"));
        EXPECT_TRUE(has(result, Kind::unknown_symbol, "absent"));
        EXPECT_TRUE(has(result, Kind::unknown_symbol, "scale"));
    }

    TEST_F(SemanticTest, RejectsImportCyclesMissingModulesAndPathEscape)
    {
        const auto entry = parse("module main; import lib.helper as h; import missing as h; import absent;");
        const auto helper = parse("module lib.helper; import main; play unknown;");
        const auto escaped = parse("pub fn f() { return 1; }");
        const auto malformed = dsl::parse(sources, sources.add_source("escape", "import ../outside;"));
        EXPECT_FALSE(malformed.diagnostics.empty());
        const std::array modules{dsl::SemanticModule{"lib.helper", helper.program},
                                 dsl::SemanticModule{"../outside", escaped.program},
                                 dsl::SemanticModule{"/outside", escaped.program}};
        const auto result = dsl::analyze(sources, entry.program, modules);
        EXPECT_TRUE(has(result, Kind::duplicate_symbol, "h"));
        EXPECT_TRUE(has(result, Kind::missing_module, "absent"));
        EXPECT_TRUE(has(result, Kind::module_cycle, "main"));
        EXPECT_TRUE(has(result, Kind::invalid_context, "play unknown;"));
        EXPECT_TRUE(has(result, Kind::invalid_module_path, "pub fn f() { return 1; }"));
        const auto cycle = std::ranges::find(result.diagnostics, Kind::module_cycle,
                                            &dsl::SemanticDiagnostic::kind);
        ASSERT_NE(cycle, result.diagnostics.end());
        ASSERT_EQ(cycle->related.size(), 1U);
        EXPECT_EQ(sources.slice(cycle->related.front()), "lib.helper");
    }

    TEST_F(SemanticTest, InfersDimensionsRatesVectorsAndContextualLambdas)
    {
        const auto input = parse(R"(
            let pitch = 1kHz + 250Hz;
            let width = 250ms + 0.75s;
            let ratio = pitch / 500Hz;
            let frames = 2samples * 3;
            let values: Vec<Note> = [];
            let element = [C4, E4][1];
            let flag = pitch > 1kHz;
            fn mix(x: Audio<Num>, y: Control<Num>) { return x * y; }
            let mixed = mix(y: 2, x: 1);
            fn apply(f: Fn<Frequency, Frequency>, x: Frequency) { return f(x); }
            let shifted = apply(|x| x + 250Hz, pitch);
            synth counter {
                let x: Audio<Num> = feedback(previous, delay: frames) { return previous + 1; };
                out [0, 1];
            }
            sequence motif { tempo 120bpm; at 0beat: chord [C4, E4] for 1beat; }
            render counter() with motif for 2s at 48kHz;
        )");
        const auto result = dsl::analyze(sources, input.program);
        clean(result);
        const auto& nodes = input.program.statements;
        ASSERT_EQ(nodes.size(), 14U);
        EXPECT_EQ(result.types.at(nodes[0].get()), type(K::frequency));
        EXPECT_EQ(result.types.at(nodes[1].get()), type(K::time));
        EXPECT_EQ(result.types.at(nodes[2].get()), type(K::num));
        EXPECT_EQ(result.types.at(nodes[3].get()), type(K::samples));
        EXPECT_EQ(result.types.at(nodes[4].get()), type(K::note, R::plain, true));
        EXPECT_EQ(result.types.at(nodes[5].get()), type(K::note));
        EXPECT_EQ(result.types.at(nodes[6].get()), type(K::boolean));
        EXPECT_EQ(result.types.at(nodes[8].get()), type(K::num, R::audio));
        EXPECT_EQ(result.types.at(nodes[10].get()), type(K::frequency));
    }

    TEST_F(SemanticTest, RejectsTypeRateArityAndConstantErrorsAtSource)
    {
        const auto input = parse(R"(
            let units = 440Hz + 250ms;
            let whole = 3samples / 2;
            let zero = 1s / 0;
            let overflow = 1e308 * 2;
            let index = [0, 1][2];
            let invalid: Audio<String> = "text";
            fn demote(x: Audio<Num>) -> Control<Num> { return x; }
            fn f(x: Num, y: Frequency = 440Hz) { return x; }
            let arity = f();
            let repeated = f(1, x: 2);
            let extra = f(1, 2Hz, 3);
            let order = f(x: 1, 2Hz);
            let argument = f(1, y: 1s);
            synth sound { out 1; }
            render sound() for 2s at 0Hz;
            sequence seq { at 0beat: note 1 for 1s velocity 1Hz; }
        )");
        const auto result = dsl::analyze(sources, input.program);
        EXPECT_TRUE(has(result, Kind::type_mismatch, "440Hz + 250ms"));
        EXPECT_TRUE(has(result, Kind::invalid_constant, "3samples / 2"));
        EXPECT_TRUE(has(result, Kind::invalid_constant, "0"));
        EXPECT_TRUE(has(result, Kind::invalid_constant, "1e308 * 2"));
        EXPECT_TRUE(has(result, Kind::invalid_constant, "2"));
        EXPECT_TRUE(has(result, Kind::invalid_type, "Audio<String>"));
        EXPECT_TRUE(has(result, Kind::rate_mismatch, "x"));
        EXPECT_TRUE(has(result, Kind::invalid_arguments, "f()"));
        EXPECT_TRUE(has(result, Kind::invalid_arguments, "x"));
        EXPECT_TRUE(has(result, Kind::invalid_arguments, "3"));
        EXPECT_TRUE(has(result, Kind::invalid_arguments, "2Hz"));
        EXPECT_TRUE(has(result, Kind::type_mismatch, "1s"));
        EXPECT_TRUE(has(result, Kind::invalid_constant, "0Hz"));
        EXPECT_TRUE(has(result, Kind::invalid_context, "0beat"));
        EXPECT_TRUE(has(result, Kind::type_mismatch, "1Hz"));
    }

    TEST_F(SemanticTest, ParsesDecimalLiteralsWithinDoubleRange)
    {
        const auto valid = parse(R"(
            let frequency = 1.25e+1kHz;
            let whole = 2.5e2samples;
            let subnormal = 5e-324;
            let zero = 0.000e-999;
        )");
        clean(dsl::analyze(sources, valid.program));

        const auto invalid = parse(R"(
            let overflow = 1e309;
            let underflow = 1.25e-999;
        )");
        const auto result = dsl::analyze(sources, invalid.program);
        EXPECT_TRUE(has(result, Kind::invalid_constant, "1e309"));
        EXPECT_TRUE(has(result, Kind::invalid_constant, "1.25e-999"));
    }

    TEST_F(SemanticTest, RanksOverloadsByEachArgumentsRateAndIsolatesCandidateTypes)
    {
        const auto input = parse(R"(
            fn pick(x: Audio<Num>) { return 1Hz; }
            fn pick(x: Control<Num>) { return 1s; }
            fn apply(f: Fn<Time, Time>) { return 1s; }
            fn apply(f: Fn<Frequency, Frequency>) { return 1Hz; }
            fn choose(x: Vec<Num>) { return 1; }
            fn choose(x: Vec<Note>) { return C4; }
            fn trade(x: Num, y: Audio<Num>) { return x; }
            fn trade(x: Control<Num>, y: Control<Num>) { return x; }
            let chosen = pick(1);
            let callback = apply(|x| x + 1Hz);
            let tied = choose([]);
            let incomparable = trade(1, 2);
        )");
        const auto result = dsl::analyze(sources, input.program);
        const auto& nodes = input.program.statements;
        ASSERT_EQ(nodes.size(), 12U);
        EXPECT_EQ(result.types.at(nodes[8].get()), type(K::time));
        EXPECT_EQ(result.types.at(nodes[9].get()), type(K::frequency));
        EXPECT_TRUE(has(result, Kind::ambiguous_call, "choose([])"));
        EXPECT_TRUE(has(result, Kind::ambiguous_call, "trade(1, 2)"));
        EXPECT_EQ(result.diagnostics.size(), 2U);
    }

    TEST_F(SemanticTest, RejectedOverloadDoesNotCacheProvisionalDeclarationFailure)
    {
        const auto input = parse(R"(
            fn entry() { return apply(|x| helper(x) + 1Hz); }
            fn apply(f: Fn<Time, Time>) { return 1s; }
            fn apply(f: Fn<Frequency, Frequency>) { return 1Hz; }
            fn helper(x: Time) { return entry(); }
            fn helper(x: Frequency) { return x; }
            let result = entry();
        )");
        const auto result = dsl::analyze(sources, input.program);
        clean(result);
        ASSERT_EQ(input.program.statements.size(), 6U);
        EXPECT_EQ(result.types.at(input.program.statements.back().get()), type(K::frequency));
    }

}
