#pragma once

#include <hum/dsl/Parser.hpp>

#include <span>
#include <unordered_map>

namespace hum::dsl
{
    enum class ValueKind
    {
        invalid, num, boolean, string, note, frequency, time, level, angle,
        tempo, beats, samples, callable, voice, sequence
    };

    enum class SignalRate { plain, control, audio };

    /// A scalar or vector payload and its rate. Callable arguments contain the
    /// parameter types followed by the result type.
    struct SemanticType
    {
        ValueKind kind = ValueKind::invalid;
        SignalRate rate = SignalRate::plain;
        bool vector = false;
        std::vector<SemanticType> arguments;

        bool operator==(const SemanticType&) const = default;
    };

    enum class SemanticDiagnosticKind
    {
        invalid_module_path, duplicate_module, missing_module, module_cycle,
        duplicate_symbol, unknown_symbol, private_symbol, dependency_cycle,
        invalid_type, type_mismatch, rate_mismatch, invalid_arguments,
        ambiguous_call, invalid_constant, invalid_context, analysis_limit
    };

    struct SemanticDiagnostic
    {
        SemanticDiagnosticKind kind;
        SourceSpan span;
        std::string message;
        std::vector<SourceSpan> related;
    };

    /// A host-provided logical module name and its parsed program.
    struct SemanticModule
    {
        std::string_view path;
        const ast::Program& program;
    };

    struct SemanticResult
    {
        /// Inferred expression types and effective declaration types.
        std::unordered_map<const ast::Node*, SemanticType> types;
        /// Resolved declarations. Overloaded references retain all visible
        /// candidates, and a successfully resolved call records its selection.
        std::unordered_map<const ast::Node*, std::vector<const ast::Node*>> symbols;
        std::vector<SemanticDiagnostic> diagnostics;
    };

    /// Analyze successfully parsed programs from the same SourceManager.
    /// The caller retains ownership of the trees referenced by the result.
    /// Module lookup uses only the supplied logical module set and performs no I/O.
    SemanticResult analyze(const SourceManager& sources, const ast::Program& entry,
                           std::span<const SemanticModule> modules = {});
}
