#pragma once

#include <hum/dsl/Lexer.hpp>
#include <hum/dsl/ast/Node.hpp>

#include <optional>
#include <utility>

namespace hum::dsl::ast
{
    /// A dotted path in a module, import, pipeline target, or connection.
    struct Path final : Node
    {
        /// Collect dotted path components.
        /// @param span Half-open byte range covering the full node.
        /// @param names Path components in source order.
        Path(SourceSpan span, std::vector<Token> names)
            : Node(span), names(std::move(names)) {}

        /// Path components in source order.
        std::vector<Token> names;
    };
    /// A type name with optional nested type arguments.
    struct Type final : Node
    {
        /// Build a type reference.
        /// @param span Half-open byte range covering the full node.
        /// @param name Identifier token.
        /// @param arguments Nested type arguments in source order, empty for an unparameterized type.
        Type(SourceSpan span, Token name, std::vector<Type> arguments)
            : Node(span), name(std::move(name)), arguments(std::move(arguments)) {}

        /// Identifier token.
        Token name;
        /// Nested type arguments in source order, empty for an unparameterized type.
        std::vector<Type> arguments;
    };

    /// A literal expression with its lexer payload intact.
    struct Literal final : Expression
    {
        /// Wrap a literal token.
        /// @param span Half-open byte range covering the full node.
        /// @param depth Maximum number of expression nodes along a path from this node to a leaf.
        /// @param token Original literal token.
        Literal(SourceSpan span, std::size_t depth, Token token)
            : Expression(span, depth), token(std::move(token)) {}

        /// Original literal token.
        Token token;
    };
    /// An identifier used as an expression.
    struct Name final : Expression
    {
        /// Wrap an identifier reference.
        /// @param span Half-open byte range covering the full node.
        /// @param depth Maximum number of expression nodes along a path from this node to a leaf.
        /// @param identifier Referenced identifier token.
        Name(SourceSpan span, std::size_t depth, Token identifier)
            : Expression(span, depth), identifier(std::move(identifier)) {}

        /// Referenced identifier token.
        Token identifier;
    };
    /// An expression enclosed in parentheses.
    struct Group final : Expression
    {
        /// Wrap a parenthesized expression.
        /// @param span Half-open byte range covering the full node.
        /// @param depth Maximum number of expression nodes along a path from this node to a leaf.
        /// @param value The expression supplied by the source.
        Group(SourceSpan span, std::size_t depth, Expr value)
            : Expression(span, depth), value(std::move(value)) {}

        /// The expression supplied by the source.
        Expr value;
    };
    /// An array literal with its elements in source order.
    struct Array final : Expression
    {
        /// Collect the array elements.
        /// @param span Half-open byte range covering the full node.
        /// @param depth Maximum number of expression nodes along a path from this node to a leaf.
        /// @param elements Array elements in source order.
        Array(SourceSpan span, std::size_t depth, std::vector<Expr> elements)
            : Expression(span, depth), elements(std::move(elements)) {}

        /// Array elements in source order.
        std::vector<Expr> elements;
    };
    /// A prefix operator applied to one expression.
    struct Unary final : Expression
    {
        /// Build a prefix operation.
        /// @param span Half-open byte range covering the full node.
        /// @param depth Maximum number of expression nodes along a path from this node to a leaf.
        /// @param op Operator token.
        /// @param operand Expression to which the operator applies.
        Unary(SourceSpan span, std::size_t depth, Token op, Expr operand)
            : Expression(span, depth), op(std::move(op)), operand(std::move(operand)) {}

        /// Operator token.
        Token op;
        /// Expression to which the operator applies.
        Expr operand;
    };
    /// An infix operator applied to two expressions.
    struct Binary final : Expression
    {
        /// Build an infix operation.
        /// @param span Half-open byte range covering the full node.
        /// @param depth Maximum number of expression nodes along a path from this node to a leaf.
        /// @param left Left operand.
        /// @param op Operator token.
        /// @param right Right operand.
        Binary(SourceSpan span, std::size_t depth, Expr left, Token op, Expr right)
            : Expression(span, depth), left(std::move(left)), op(std::move(op)),
              right(std::move(right)) {}

        /// Left operand.
        Expr left;
        /// Operator token.
        Token op;
        /// Right operand.
        Expr right;
    };
    /// Postfix access to a named member.
    struct Member final : Expression
    {
        /// Build named member access.
        /// @param span Half-open byte range covering the full node.
        /// @param depth Maximum number of expression nodes along a path from this node to a leaf.
        /// @param object Expression receiving the postfix operation.
        /// @param name Identifier token.
        Member(SourceSpan span, std::size_t depth, Expr object, Token name)
            : Expression(span, depth), object(std::move(object)), name(std::move(name)) {}

        /// Expression receiving the postfix operation.
        Expr object;
        /// Identifier token.
        Token name;
    };
    /// Postfix access to an indexed element.
    struct Index final : Expression
    {
        /// Build an indexed access.
        /// @param span Half-open byte range covering the full node.
        /// @param depth Maximum number of expression nodes along a path from this node to a leaf.
        /// @param object Expression receiving the postfix operation.
        /// @param index Subscript expression.
        Index(SourceSpan span, std::size_t depth, Expr object, Expr index)
            : Expression(span, depth), object(std::move(object)), index(std::move(index)) {}

        /// Expression receiving the postfix operation.
        Expr object;
        /// Subscript expression.
        Expr index;
    };
    /// One positional or named argument at a call site.
    struct Argument final : Node
    {
        /// Build a call argument.
        /// @param span Half-open byte range covering the full node.
        /// @param name Argument label token, if supplied.
        /// @param value The expression supplied by the source.
        Argument(SourceSpan span, std::optional<Token> name, Expr value)
            : Node(span), name(std::move(name)), value(std::move(value)) {}

        /// Argument label token, if supplied.
        std::optional<Token> name;
        /// The expression supplied by the source.
        Expr value;
    };
    /// A postfix call on an expression.
    struct Call final : Expression
    {
        /// Build a postfix call.
        /// @param span Half-open byte range covering the full node.
        /// @param depth Maximum number of expression nodes along a path from this node to a leaf.
        /// @param callee Expression being called.
        /// @param arguments Explicit arguments in source order.
        Call(SourceSpan span, std::size_t depth, Expr callee, std::vector<Argument> arguments)
            : Expression(span, depth), callee(std::move(callee)), arguments(std::move(arguments)) {}

        /// Expression being called.
        Expr callee;
        /// Explicit arguments in source order.
        std::vector<Argument> arguments;
    };
    /// A pipeline step with its explicit target and arguments.
    struct Pipeline final : Expression
    {
        /// Build a pipeline step and retain its target path.
        /// @param span Half-open byte range covering the full node.
        /// @param depth Maximum number of expression nodes along a path from this node to a leaf.
        /// @param input Expression passed as the implicit first argument of the target.
        /// @param target Path to the function called by the pipeline step.
        /// @param arguments Explicit arguments in source order.
        Pipeline(SourceSpan span, std::size_t depth, Expr input, Path target,
                 std::vector<Argument> arguments)
            : Expression(span, depth), input(std::move(input)), target(std::move(target)),
              arguments(std::move(arguments)) {}

        /// Expression passed as the implicit first argument of the target.
        Expr input;
        /// Path to the function called by the pipeline step.
        Path target;
        /// Explicit arguments in source order.
        std::vector<Argument> arguments;
    };
    /// An anonymous function expression.
    struct Lambda final : Expression
    {
        /// Build an anonymous function expression.
        /// @param span Half-open byte range covering the full node.
        /// @param depth Maximum number of expression nodes along a path from this node to a leaf.
        /// @param parameters Parameters in declaration order.
        /// @param body Expression evaluated when the lambda is called.
        Lambda(SourceSpan span, std::size_t depth, std::vector<Token> parameters, Expr body)
            : Expression(span, depth), parameters(std::move(parameters)), body(std::move(body)) {}

        /// Parameters in declaration order.
        std::vector<Token> parameters;
        /// Expression evaluated when the lambda is called.
        Expr body;
    };

    /// A local or top-level binding introduced by let.
    struct Binding final : Statement
    {
        /// Build a binding with its initializer.
        /// @param span Half-open byte range covering the full node.
        /// @param name Identifier token.
        /// @param type Type annotation, if supplied.
        /// @param value The expression supplied by the source.
        Binding(SourceSpan span, Token name, std::optional<Type> type, Expr value)
            : Statement(span), name(std::move(name)), type(std::move(type)), value(std::move(value)) {}

        /// Identifier token.
        Token name;
        /// Type annotation, if supplied.
        std::optional<Type> type;
        /// The expression supplied by the source.
        Expr value;
    };
    /// The terminal return in a function or feedback body.
    struct Return final : Node
    {
        /// Wrap the expression returned by the body.
        /// @param span Half-open byte range covering the full node.
        /// @param value The expression supplied by the source.
        Return(SourceSpan span, Expr value)
            : Node(span), value(std::move(value)) {}

        /// The expression supplied by the source.
        Expr value;
    };
    /// The terminal output in a synth body.
    struct Output final : Node
    {
        /// Wrap the expression emitted by the synth.
        /// @param span Half-open byte range covering the full node.
        /// @param value The expression supplied by the source.
        Output(SourceSpan span, Expr value)
            : Node(span), value(std::move(value)) {}

        /// The expression supplied by the source.
        Expr value;
    };
    /// A feedback expression with an explicit delay and recursive binding.
    struct Feedback final : Expression
    {
        /// Build a delayed feedback expression.
        /// @param span Half-open byte range covering the full node.
        /// @param depth Maximum number of expression nodes along a path from this node to a leaf.
        /// @param previous Name bound to the delayed feedback value.
        /// @param delay Feedback delay expression.
        /// @param bindings Local bindings in source order.
        /// @param result Terminal return statement.
        Feedback(SourceSpan span, std::size_t depth, Token previous, Expr delay,
                 std::vector<Binding> bindings, Return result)
            : Expression(span, depth), previous(std::move(previous)), delay(std::move(delay)),
              bindings(std::move(bindings)), result(std::move(result)) {}

        /// Name bound to the delayed feedback value.
        Token previous;
        /// Feedback delay expression.
        Expr delay;
        /// Local bindings in source order.
        std::vector<Binding> bindings;
        /// Terminal return statement.
        Return result;
    };

    /// A formal parameter with a required type and optional default.
    struct Parameter final : Node
    {
        /// Build a formal parameter.
        /// @param span Half-open byte range covering the full node.
        /// @param name Identifier token.
        /// @param type Required parameter type.
        /// @param default_value Default expression, or null when omitted.
        Parameter(SourceSpan span, Token name, Type type, Expr default_value)
            : Node(span), name(std::move(name)), type(std::move(type)),
              default_value(std::move(default_value)) {}

        /// Identifier token.
        Token name;
        /// Required parameter type.
        Type type;
        /// Default expression, or null when omitted.
        Expr default_value;
    };
    /// One key and expression in a configuration block.
    struct ConfigEntry final : Node
    {
        /// Build a key-value entry.
        /// @param span Half-open byte range covering the full node.
        /// @param name Identifier token.
        /// @param value The expression supplied by the source.
        ConfigEntry(SourceSpan span, Token name, Expr value)
            : Node(span), name(std::move(name)), value(std::move(value)) {}

        /// Identifier token.
        Token name;
        /// The expression supplied by the source.
        Expr value;
    };
    /// A brace-delimited collection of configuration entries.
    struct ConfigBlock final : Node
    {
        /// Collect a block of configuration entries.
        /// @param span Half-open byte range covering the full node.
        /// @param entries Configuration entries in source order.
        ConfigBlock(SourceSpan span, std::vector<ConfigEntry> entries)
            : Node(span), entries(std::move(entries)) {}

        /// Configuration entries in source order.
        std::vector<ConfigEntry> entries;
    };
    /// A synth's voice count and optional voice configuration.
    struct Polyphony final : Node
    {
        /// Build the synth voice declaration.
        /// @param span Half-open byte range covering the full node.
        /// @param voices Integer token specifying the voice count.
        /// @param config Voice configuration block, if supplied.
        Polyphony(SourceSpan span, Token voices, std::optional<ConfigBlock> config)
            : Node(span), voices(std::move(voices)), config(std::move(config)) {}

        /// Integer token specifying the voice count.
        Token voices;
        /// Voice configuration block, if supplied.
        std::optional<ConfigBlock> config;
    };

    /// The optional module declaration at the start of a source file.
    struct Module final : Node
    {
        /// Build the module header.
        /// @param span Half-open byte range covering the full node.
        /// @param path Module path.
        Module(SourceSpan span, Path path)
            : Node(span), path(std::move(path)) {}

        /// Module path.
        Path path;
    };
    /// An imported module path with an optional local alias.
    struct Import final : Statement
    {
        /// Build an import declaration.
        /// @param span Half-open byte range covering the full node.
        /// @param path Module path.
        /// @param alias Local alias token, if supplied.
        Import(SourceSpan span, Path path, std::optional<Token> alias)
            : Statement(span), path(std::move(path)), alias(std::move(alias)) {}

        /// Module path.
        Path path;
        /// Local alias token, if supplied.
        std::optional<Token> alias;
    };
    /// A named function declaration with a terminal return.
    struct Function final : Statement
    {
        /// Build a function declaration from its signature and body.
        /// @param span Half-open byte range covering the full node.
        /// @param exported Whether the declaration carries the pub modifier.
        /// @param name Identifier token.
        /// @param parameters Parameters in declaration order.
        /// @param return_type Return type annotation, if supplied.
        /// @param bindings Local bindings in source order.
        /// @param result Terminal return statement.
        Function(SourceSpan span, bool exported, Token name, std::vector<Parameter> parameters,
                 std::optional<Type> return_type, std::vector<Binding> bindings, Return result)
            : Statement(span), exported(exported), name(std::move(name)),
              parameters(std::move(parameters)), return_type(std::move(return_type)),
              bindings(std::move(bindings)), result(std::move(result)) {}

        /// Whether the declaration carries the pub modifier.
        bool exported;
        /// Identifier token.
        Token name;
        /// Parameters in declaration order.
        std::vector<Parameter> parameters;
        /// Return type annotation, if supplied.
        std::optional<Type> return_type;
        /// Local bindings in source order.
        std::vector<Binding> bindings;
        /// Terminal return statement.
        Return result;
    };
    /// A named synth declaration with a terminal output.
    struct Synth final : Statement
    {
        /// Build a synth declaration.
        /// @param span Half-open byte range covering the full node.
        /// @param exported Whether the declaration carries the pub modifier.
        /// @param name Identifier token.
        /// @param parameters Parameters in declaration order.
        /// @param polyphony Voice declaration, if supplied.
        /// @param bindings Local bindings in source order.
        /// @param output Terminal output statement.
        Synth(SourceSpan span, bool exported, Token name, std::vector<Parameter> parameters,
              std::optional<Polyphony> polyphony, std::vector<Binding> bindings, Output output)
            : Statement(span), exported(exported), name(std::move(name)),
              parameters(std::move(parameters)), polyphony(std::move(polyphony)),
              bindings(std::move(bindings)), output(std::move(output)) {}

        /// Whether the declaration carries the pub modifier.
        bool exported;
        /// Identifier token.
        Token name;
        /// Parameters in declaration order.
        std::vector<Parameter> parameters;
        /// Voice declaration, if supplied.
        std::optional<Polyphony> polyphony;
        /// Local bindings in source order.
        std::vector<Binding> bindings;
        /// Terminal output statement.
        Output output;
    };
    /// The optional tempo statement preceding sequence items.
    struct Tempo final : Node
    {
        /// Wrap the tempo expression.
        /// @param span Half-open byte range covering the full node.
        /// @param value The expression supplied by the source.
        Tempo(SourceSpan span, Expr value)
            : Node(span), value(std::move(value)) {}

        /// The expression supplied by the source.
        Expr value;
    };
    /// A timed note or chord in a sequence.
    struct Event final : SequenceItem
    {
        /// Build a timed sequence event.
        /// @param span Half-open byte range covering the full node.
        /// @param kind Keyword token identifying a note or chord.
        /// @param time Time expression.
        /// @param pitches Pitch expression for a note or pitches expression for a chord.
        /// @param duration Duration expression.
        /// @param velocity Velocity expression, or null when omitted.
        Event(SourceSpan span, Token kind, Expr time, Expr pitches, Expr duration, Expr velocity)
            : SequenceItem(span), kind(std::move(kind)), time(std::move(time)),
              pitches(std::move(pitches)), duration(std::move(duration)),
              velocity(std::move(velocity)) {}

        /// Keyword token identifying a note or chord.
        Token kind;
        /// Time expression.
        Expr time;
        /// Pitch expression for a note or pitches expression for a chord.
        Expr pitches;
        /// Duration expression.
        Expr duration;
        /// Velocity expression, or null when omitted.
        Expr velocity;
    };
    /// Owned sequence items, retained in source order.
    using SequenceItems = std::vector<std::unique_ptr<SequenceItem>>;
    /// A counted block of nested sequence items.
    struct Repeat final : SequenceItem
    {
        /// Build a repeat block.
        /// @param span Half-open byte range covering the full node.
        /// @param count Integer token specifying how many times the body repeats.
        /// @param items Sequence items in source order.
        Repeat(SourceSpan span, Token count, SequenceItems items)
            : SequenceItem(span), count(std::move(count)), items(std::move(items)) {}

        /// Integer token specifying how many times the body repeats.
        Token count;
        /// Sequence items in source order.
        SequenceItems items;
    };
    /// A named sequence declaration with its tempo and events.
    struct Sequence final : Statement
    {
        /// Build a sequence declaration.
        /// @param span Half-open byte range covering the full node.
        /// @param exported Whether the declaration carries the pub modifier.
        /// @param name Identifier token.
        /// @param tempo Tempo statement, if supplied.
        /// @param items Sequence items in source order.
        Sequence(SourceSpan span, bool exported, Token name, std::optional<Tempo> tempo,
                 SequenceItems items)
            : Statement(span), exported(exported), name(std::move(name)), tempo(std::move(tempo)),
              items(std::move(items)) {}

        /// Whether the declaration carries the pub modifier.
        bool exported;
        /// Identifier token.
        Token name;
        /// Tempo statement, if supplied.
        std::optional<Tempo> tempo;
        /// Sequence items in source order.
        SequenceItems items;
    };
    /// A timed automation value and its interpolation mode.
    struct AutomationPoint final : Node
    {
        /// Build an automation point.
        /// @param span Half-open byte range covering the full node.
        /// @param interpolation Keyword token selecting the interpolation mode.
        /// @param time Time expression.
        /// @param value The expression supplied by the source.
        AutomationPoint(SourceSpan span, Token interpolation, Expr time, Expr value)
            : Node(span), interpolation(std::move(interpolation)), time(std::move(time)),
              value(std::move(value)) {}

        /// Keyword token selecting the interpolation mode.
        Token interpolation;
        /// Time expression.
        Expr time;
        /// The expression supplied by the source.
        Expr value;
    };
    /// An automation declaration for a target path.
    struct Automation final : Statement
    {
        /// Collect points for a target.
        /// @param span Half-open byte range covering the full node.
        /// @param target Path to the parameter controlled by this automation.
        /// @param points Automation points in source order.
        Automation(SourceSpan span, Path target, std::vector<AutomationPoint> points)
            : Statement(span), target(std::move(target)), points(std::move(points)) {}

        /// Path to the parameter controlled by this automation.
        Path target;
        /// Automation points in source order.
        std::vector<AutomationPoint> points;
    };
    /// A connection from an expression to a named target.
    struct Connect final : Statement
    {
        /// Build a connection to a named destination.
        /// @param span Half-open byte range covering the full node.
        /// @param value The expression supplied by the source.
        /// @param target Destination path.
        Connect(SourceSpan span, Expr value, Path target)
            : Statement(span), value(std::move(value)), target(std::move(target)) {}

        /// The expression supplied by the source.
        Expr value;
        /// Destination path.
        Path target;
    };
    /// An audio configuration declaration.
    struct AudioConfig final : Statement
    {
        /// Wrap the audio configuration block.
        /// @param span Half-open byte range covering the full node.
        /// @param config Configuration entries for the declaration.
        AudioConfig(SourceSpan span, ConfigBlock config)
            : Statement(span), config(std::move(config)) {}

        /// Configuration entries for the declaration.
        ConfigBlock config;
    };
    /// A tuning configuration declaration.
    struct TuningConfig final : Statement
    {
        /// Wrap the tuning configuration block.
        /// @param span Half-open byte range covering the full node.
        /// @param config Configuration entries for the declaration.
        TuningConfig(SourceSpan span, ConfigBlock config)
            : Statement(span), config(std::move(config)) {}

        /// Configuration entries for the declaration.
        ConfigBlock config;
    };
    /// A playback statement with optional sequence and duration.
    struct Play final : Statement
    {
        /// Build a playback statement.
        /// @param span Half-open byte range covering the full node.
        /// @param voice Expression selecting the voice to play or render.
        /// @param sequence Sequence expression, or null when omitted.
        /// @param duration Playback duration expression, or null when omitted.
        Play(SourceSpan span, Expr voice, Expr sequence, Expr duration)
            : Statement(span), voice(std::move(voice)), sequence(std::move(sequence)),
              duration(std::move(duration)) {}

        /// Expression selecting the voice to play or render.
        Expr voice;
        /// Sequence expression, or null when omitted.
        Expr sequence;
        /// Playback duration expression, or null when omitted.
        Expr duration;
    };
    /// A render statement with a required duration and sample rate.
    struct Render final : Statement
    {
        /// Build a render statement.
        /// @param span Half-open byte range covering the full node.
        /// @param voice Expression selecting the voice to play or render.
        /// @param sequence Sequence expression, or null when omitted.
        /// @param duration Duration expression.
        /// @param sample_rate Required sample-rate expression.
        /// @param destination Output path string token, if supplied.
        Render(SourceSpan span, Expr voice, Expr sequence, Expr duration, Expr sample_rate,
               std::optional<Token> destination)
            : Statement(span), voice(std::move(voice)), sequence(std::move(sequence)),
              duration(std::move(duration)), sample_rate(std::move(sample_rate)),
              destination(std::move(destination)) {}

        /// Expression selecting the voice to play or render.
        Expr voice;
        /// Sequence expression, or null when omitted.
        Expr sequence;
        /// Duration expression.
        Expr duration;
        /// Required sample-rate expression.
        Expr sample_rate;
        /// Output path string token, if supplied.
        std::optional<Token> destination;
    };
    /// The syntax tree for a source file, including complete forms retained during recovery.
    struct Program final : Node
    {
        /// Collect the parsed file header and statements.
        /// @param span Byte range of the entire source, including trivia.
        /// @param module Module header, if present and successfully parsed.
        /// @param statements Successfully parsed top-level statements in source order.
        Program(SourceSpan span, std::optional<Module> module,
                std::vector<std::unique_ptr<Statement>> statements)
            : Node(span), module(std::move(module)), statements(std::move(statements)) {}

        /// Module header, if present and successfully parsed.
        std::optional<Module> module;
        /// Successfully parsed top-level statements in source order.
        std::vector<std::unique_ptr<Statement>> statements;
    };
}
