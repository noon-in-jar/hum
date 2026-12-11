#pragma once

#include <hum/dsl/Parser.hpp>

#include <span>
#include <unordered_map>

namespace hum::dsl
{
    /// Payload categories recognized by semantic analysis.
    enum class ValueKind
    {
        /// Unresolved or invalid type.
        invalid,
        /// Dimensionless numeric value.
        num,
        /// Boolean value.
        boolean,
        /// Text value.
        string,
        /// Musical note value.
        note,
        /// Frequency quantity.
        frequency,
        /// Time quantity.
        time,
        /// Level quantity.
        level,
        /// Angle quantity.
        angle,
        /// Tempo quantity.
        tempo,
        /// Musical beat quantity.
        beats,
        /// Sample count quantity.
        samples,
        /// Callable value with a parameter and result signature.
        callable,
        /// Voice value.
        voice,
        /// Scheduled sequence value.
        sequence,
    };

    /// Evaluation rate of a DSL value.
    enum class SignalRate
    {
        /// Ordinary value without a signal rate.
        plain,
        /// Value evaluated at control rate.
        control,
        /// Value evaluated at sample rate.
        audio,
    };

    /// A scalar or vector payload and its rate. Callable arguments contain the
    /// parameter types followed by the result type.
    struct SemanticType
    {
        /// The payload category.
        ValueKind kind = ValueKind::invalid;
        /// The value evaluation rate.
        SignalRate rate = SignalRate::plain;
        /// Whether the payload is a vector.
        bool vector = false;
        /// Type arguments, including the signature for a callable.
        std::vector<SemanticType> arguments;

        bool operator==(const SemanticType&) const = default;
    };

    /// Categories of errors reported by semantic analysis.
    enum class SemanticDiagnosticKind
    {
        /// Invalid logical module path.
        invalid_module_path,
        /// Repeated logical module name.
        duplicate_module,
        /// Import of an unavailable module.
        missing_module,
        /// Cycle in the module imports.
        module_cycle,
        /// Conflicting declarations in the same scope.
        duplicate_symbol,
        /// Reference with no matching declaration.
        unknown_symbol,
        /// Reference to a symbol outside its visibility.
        private_symbol,
        /// Cycle in declaration dependencies.
        dependency_cycle,
        /// Unsupported or invalid type specification.
        invalid_type,
        /// Incompatible value types.
        type_mismatch,
        /// Incompatible signal rates.
        rate_mismatch,
        /// Call arguments do not match a valid signature.
        invalid_arguments,
        /// Multiple equally viable overloads.
        ambiguous_call,
        /// Invalid compile-time value.
        invalid_constant,
        /// Construct used outside its permitted context.
        invalid_context,
        /// Semantic analysis reached an internal limit.
        analysis_limit,
    };

    /// An error reported with its source location.
    struct SemanticDiagnostic
    {
        /// The error category.
        SemanticDiagnosticKind kind;
        /// The primary source location.
        SourceSpan span;
        /// Human-readable error description.
        std::string message;
        /// Additional source locations involved in the error.
        std::vector<SourceSpan> related;
    };

    /// A host-provided logical module name and its parsed program.
    struct SemanticModule
    {
        /// Logical name used by imports.
        std::string_view path;
        /// Parsed module program.
        const ast::Program& program;
    };

    /// Types, name resolutions, and diagnostics discovered during analysis.
    struct SemanticResult
    {
        /// Inferred expression types and effective declaration types.
        std::unordered_map<const ast::Node*, SemanticType> types;
        /// Resolved declarations. Overloaded references retain all visible
        /// candidates, and a successfully resolved call records its selection.
        std::unordered_map<const ast::Node*, std::vector<const ast::Node*>> symbols;
        /// Semantic errors in the analyzed programs.
        std::vector<SemanticDiagnostic> diagnostics;
    };

    /// Analyze successfully parsed programs from the same SourceManager.
    /// The caller retains ownership of the trees referenced by the result.
    /// Module lookup uses only the supplied logical module set and performs no I/O.
    /// @param sources Source manager shared by the entry program and modules.
    /// @param entry Parsed entry program.
    /// @param modules Logical modules available for imports.
    /// @return Inferred types, resolved names, and semantic diagnostics.
    SemanticResult analyze(const SourceManager& sources, const ast::Program& entry,
                           std::span<const SemanticModule> modules = {});
}
