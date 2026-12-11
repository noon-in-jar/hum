#include <hum/dsl/Semantic.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <numbers>

#if defined(__APPLE__)
#include <locale.h>
#include <stdlib.h>
#include <xlocale.h>
#endif

namespace hum::dsl
{
namespace
{
    using Kind = SemanticDiagnosticKind;
    using Type = SemanticType;
    using K = ValueKind;
    using R = SignalRate;
    using T = TokenKind;
    using Node = ast::Node;
    using Expr = ast::Expression;

    bool parse_decimal(std::string_view spelling, double& number)
    {
#if defined(__APPLE__)
        // Apple libc++ does not provide floating-point from_chars on all supported runners.
        const std::string terminated(spelling);
        const auto locale = newlocale(LC_NUMERIC_MASK, "C", nullptr);
        if (!locale)
            return false;
        char* end = nullptr;
        number = strtod_l(terminated.c_str(), &end, locale);
        freelocale(locale);
        if (end == terminated.c_str() || end != terminated.c_str() + terminated.size()
            || !std::isfinite(number))
            return false;

        // A nonzero significand rounded to zero is outside the double range.
        const auto significand = spelling.substr(0, spelling.find_first_of("eE"));
        return number != 0 || significand.find_first_of("123456789") == std::string_view::npos;
#else
        const auto end = spelling.data() + spelling.size();
        const auto parsed = std::from_chars(spelling.data(), end, number);
        return parsed.ec == std::errc{} && parsed.ptr == end;
#endif
    }

    Type scalar(K kind) { return {kind, R::plain, false, {}}; }
    Type vector(K kind) { return {kind, R::plain, true, {}}; }
    bool valid(const Type& type) { return type.kind != K::invalid; }
    bool numeric(K kind) { return kind == K::num || (kind >= K::frequency && kind <= K::samples); }
    bool scalar_payload(K kind) { return numeric(kind) || kind == K::boolean ||
                                        kind == K::note || kind == K::string; }
    bool signal_payload(K kind) { return numeric(kind) || kind == K::boolean; }

    struct Value
    {
        Type type;
        std::optional<double> number;
        std::optional<std::size_t> length;

        Value(Type type = {}, std::optional<double> number = {},
              std::optional<std::size_t> length = {})
            : type(std::move(type)), number(number), length(length) {}
    };

    const char* type_name(K kind)
    {
        switch (kind)
        {
        case K::num: return "Num";
        case K::boolean: return "Bool";
        case K::string: return "String";
        case K::note: return "Note";
        case K::frequency: return "Frequency";
        case K::time: return "Time";
        case K::level: return "Level";
        case K::angle: return "Angle";
        case K::tempo: return "Tempo";
        case K::beats: return "Beats";
        case K::samples: return "Samples";
        case K::callable: return "Fn";
        case K::voice: return "Voice";
        case K::sequence: return "Sequence";
        default: return "<unknown>";
        }
    }

    std::string describe(const Type& type)
    {
        std::string name = type_name(type.kind);
        if (type.kind == K::callable)
        {
            name += '<';
            for (std::size_t i = 0; i < type.arguments.size(); ++i)
            {
                if (i != 0) name += ", ";
                name += describe(type.arguments[i]);
            }
            name += '>';
        }
        if (type.vector) name = "Vec<" + name + ">";
        if (type.rate == R::control) name = "Control<" + name + ">";
        if (type.rate == R::audio) name = "Audio<" + name + ">";
        return name;
    }

    std::optional<int> promotion(Type actual, const Type& expected)
    {
        const auto cost = static_cast<int>(expected.rate) - static_cast<int>(actual.rate);
        actual.rate = expected.rate;
        if (cost < 0 || actual != expected) return {};
        return cost;
    }

    bool module_path(std::string_view path)
    {
        bool first = true;
        for (const char ch : path)
        {
            const bool letter = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_';
            if (first && !letter) return false;
            if (ch == '.') first = true;
            else if (letter || (ch >= '0' && ch <= '9')) first = false;
            else return false;
        }
        return !first;
    }

    enum class State { unseen, active, done };
    struct Module;

    struct Decl
    {
        const ast::Statement* node;
        Module* module;
        const Token* name;
        bool exported;
        const std::vector<ast::Parameter>* parameters = nullptr;
        std::vector<Type> parameter_types;
        Value value;
        State state = State::unseen;
    };

    struct Symbol
    {
        const Node* node = nullptr;
        Value value;
        std::vector<Decl*> declarations;
        const ast::Import* import = nullptr;
        Module* imported = nullptr;
        std::optional<SourceSpan> declaration_span;
    };

    using Symbols = std::unordered_map<std::string_view, Symbol>;
    struct Module
    {
        const ast::Program* program;
        bool entry;
        Symbols symbols;
        std::deque<Decl> declarations;
        State state = State::unseen;

        Module(const ast::Program& program, bool entry) : program(&program), entry(entry) {}
    };

    struct Scope
    {
        Module& module;
        const Scope* parent = nullptr;
        Symbols locals;

        Scope(Module& module, const Scope* parent = nullptr) : module(module), parent(parent) {}

        const Symbol* lookup(std::string_view name) const
        {
            for (auto scope = this; scope; scope = scope->parent)
            {
                const auto found = scope->locals.find(name);
                if (found != scope->locals.end()) return &found->second;
            }
            const auto found = module.symbols.find(name);
            return found == module.symbols.end() ? nullptr : &found->second;
        }
    };

    // Speculative argument checks write into a temporary result. Declaration
    // checks always write into the main result and are cached independently.
    struct ResultScope
    {
        SemanticResult*& current;
        SemanticResult* previous;

        ResultScope(SemanticResult*& current, SemanticResult& result)
            : current(current), previous(std::exchange(current, &result)) {}
        ~ResultScope() { current = previous; }
    };

    struct Argument
    {
        const Token* label;
        const Expr* expression;
    };

    class Analyzer
    {
    public:
        explicit Analyzer(const SourceManager& sources) : sources_(sources) {}

        SemanticResult run(const ast::Program& entry, std::span<const SemanticModule> modules)
        {
            modules_.emplace_back(entry, true);
            auto& root = modules_.back();
            if (entry.module)
                paths_.emplace(path(entry.module->path.names), &root);
            for (const auto& module : modules)
            {
                const auto& program = module.program;
                const auto span = program.module ? program.module->path.span : program.span;
                if (!module_path(module.path) ||
                    (program.module && path(program.module->path.names) != module.path))
                {
                    report(Kind::invalid_module_path, span, "Invalid logical module path");
                    continue;
                }
                if (const auto existing = paths_.find(std::string(module.path)); existing != paths_.end())
                {
                    report(Kind::duplicate_module, span, "Duplicate logical module path",
                           {existing->second->program->span});
                    continue;
                }
                modules_.emplace_back(program, false);
                paths_.emplace(module.path, &modules_.back());
            }
            visit_imports(root);
            for (auto& module : modules_)
            {
                if (module.state == State::unseen) continue;
                for (auto& decl : module.declarations) check(decl, decl.name->span);
                Scope scope(module);
                for (const auto& statement : module.program->statements)
                    check_statement(*statement, scope);
            }
            return std::move(result_);
        }

    private:
        std::string_view text(const Token& token) const { return sources_.slice(token.span); }

        std::string path(std::span<const Token> names) const
        {
            std::string result;
            for (const auto& name : names)
            {
                if (!result.empty()) result += '.';
                result += text(name);
            }
            return result;
        }

        void report(Kind kind, SourceSpan span, std::string message,
                    std::vector<SourceSpan> related = {})
        {
            output_->diagnostics.push_back({kind, span, std::move(message), std::move(related)});
        }

        Type read_type(const ast::Type& node)
        {
            const auto name = text(node.name);
            Type type;
            if (node.arguments.empty())
            {
                for (auto kind : {K::num, K::boolean, K::string, K::note, K::frequency, K::time,
                                  K::level, K::angle, K::tempo, K::beats, K::samples})
                    if (name == type_name(kind)) return scalar(kind);
            }
            if (name == "Fn" && !node.arguments.empty())
            {
                type = scalar(K::callable);
                for (const auto& arg : node.arguments)
                {
                    auto parameter = read_type(arg);
                    if (!valid(parameter)) type.kind = K::invalid;
                    type.arguments.push_back(std::move(parameter));
                }
                return type;
            }
            if ((name == "Vec" || name == "Control" || name == "Audio") &&
                node.arguments.size() == 1)
            {
                type = read_type(node.arguments.front());
                if (!valid(type)) return {};
                if (type.rate == R::plain)
                {
                    if (name == "Vec" && !type.vector && scalar_payload(type.kind))
                        return vector(type.kind);
                    if (name != "Vec" && signal_payload(type.kind))
                    {
                        type.rate = name == "Control" ? R::control : R::audio;
                        return type;
                    }
                }
            }
            report(Kind::invalid_type, node.span, "Invalid type " + std::string(name));
            return {};
        }

        void duplicate(const Token& name, const Symbol& previous)
        {
            report(Kind::duplicate_symbol, name.span, "Duplicate symbol " + std::string(text(name)),
                   {*previous.declaration_span});
        }

        void collect(Module& module)
        {
            for (const auto& item : module.program->statements)
            {
                if (const auto* import = dynamic_cast<const ast::Import*>(item.get()))
                {
                    const auto& alias = import->alias ? *import->alias : import->path.names.back();
                    auto [it, inserted] = module.symbols.try_emplace(text(alias));
                    if (!inserted)
                    {
                        duplicate(alias, it->second);
                        continue;
                    }
                    it->second.import = import;
                    it->second.declaration_span = alias.span;
                    continue;
                }
                if (const auto* fn = dynamic_cast<const ast::Function*>(item.get()))
                    declare(module, *fn, fn->name, fn->exported, &fn->parameters);
                else if (const auto* synth = dynamic_cast<const ast::Synth*>(item.get()))
                    declare(module, *synth, synth->name, synth->exported, &synth->parameters);
                else if (const auto* binding = dynamic_cast<const ast::Binding*>(item.get()))
                    declare(module, *binding, binding->name, false, nullptr);
                else if (const auto* sequence = dynamic_cast<const ast::Sequence*>(item.get()))
                    declare(module, *sequence, sequence->name, sequence->exported, nullptr);
            }
        }

        void declare(Module& module, const ast::Statement& node, const Token& name, bool exported,
                     const std::vector<ast::Parameter>* parameters)
        {
            auto [it, inserted] = module.symbols.try_emplace(text(name));
            auto& symbol = it->second;
            if (!inserted && (!parameters || symbol.import || !symbol.declarations.front()->parameters ||
                (dynamic_cast<const ast::Function*>(&node) == nullptr) !=
                (dynamic_cast<const ast::Function*>(symbol.declarations.front()->node) == nullptr)))
            {
                duplicate(name, symbol);
                return;
            }

            Decl decl{&node, &module, &name, exported, parameters, {}, {}, State::unseen};
            if (parameters)
                for (const auto& parameter : *parameters)
                    decl.parameter_types.push_back(read_type(parameter.type));
            if (!inserted)
            {
                for (const auto* existing : symbol.declarations)
                {
                    if (existing->parameter_types == decl.parameter_types)
                    {
                        report(Kind::duplicate_symbol, name.span, "Duplicate overload signature",
                               {existing->name->span});
                        return;
                    }
                }
            }
            if (inserted) symbol.declaration_span = name.span;
            module.declarations.push_back(std::move(decl));
            symbol.declarations.push_back(&module.declarations.back());
        }

        void visit_imports(Module& module)
        {
            module.state = State::active;
            collect(module);
            for (const auto& statement : module.program->statements)
            {
                const auto* import = dynamic_cast<const ast::Import*>(statement.get());
                if (!import) continue;
                const auto& alias = import->alias ? *import->alias : import->path.names.back();
                auto& symbol = module.symbols.at(text(alias));
                if (symbol.import != import) continue;
                const auto name = path(import->path.names);
                const auto found = paths_.find(name);
                if (found == paths_.end())
                {
                    report(Kind::missing_module, import->path.span, "Unknown module " + name);
                    continue;
                }
                auto& target = *found->second;
                symbol.imported = &target;
                output_->symbols[import] = {target.program};
                if (target.state == State::active)
                {
                    auto edge = std::find_if(import_stack_.begin(), import_stack_.end(),
                                             [&](const auto& item) { return item.first == &target; });
                    std::vector<SourceSpan> chain;
                    for (; edge != import_stack_.end(); ++edge) chain.push_back(edge->second);
                    report(Kind::module_cycle, import->path.span, "Module dependency cycle", std::move(chain));
                }
                else if (target.state == State::unseen)
                {
                    if (import_stack_.size() == parser_nesting_limit)
                    {
                        report(Kind::analysis_limit, import->path.span, "Module dependency depth exceeded");
                        continue;
                    }
                    import_stack_.emplace_back(&module, import->path.span);
                    visit_imports(target);
                    import_stack_.pop_back();
                }
            }
            module.state = State::done;
        }

        void local(Scope& scope, const Token& name, const Node& node, Value value)
        {
            auto [it, inserted] = scope.locals.try_emplace(text(name));
            if (!inserted)
            {
                duplicate(name, it->second);
                return;
            }
            it->second.node = &node;
            it->second.value = value;
            it->second.declaration_span = name.span;
        }

        Value expect(const Expr& expr, Scope& scope, const Type& type)
        {
            auto value = infer(expr, scope, type);
            return convert(value, type, expr.span);
        }

        Value convert(Value value, const Type& expected, SourceSpan span)
        {
            if (!valid(value.type) || !valid(expected)) return {};
            if (!promotion(value.type, expected))
            {
                auto payload = value.type;
                payload.rate = expected.rate;
                const auto kind = payload == expected ? Kind::rate_mismatch : Kind::type_mismatch;
                report(kind, span, "Expected " + describe(expected) + ", got " + describe(value.type));
                return {};
            }
            value.type = expected;
            return value;
        }

        Value binding(const ast::Binding& node, Scope& scope)
        {
            const auto value = node.type ? expect(*node.value, scope, read_type(*node.type))
                                         : infer(*node.value, scope);
            if (valid(value.type)) output_->types[&node] = value.type;
            return value;
        }

        void bindings(const std::vector<ast::Binding>& nodes, Scope& scope)
        {
            for (const auto& node : nodes) local(scope, node.name, node, binding(node, scope));
        }

        Value check(Decl& decl, SourceSpan reference)
        {
            if (decl.state == State::done) return decl.value;
            if (decl.state == State::active)
            {
                const auto start = std::find(decl_stack_.begin(), decl_stack_.end(), &decl);
                std::vector<SourceSpan> chain;
                for (auto it = start; it != decl_stack_.end(); ++it) chain.push_back((*it)->name->span);
                report(Kind::dependency_cycle, reference, "Recursive declaration dependency", std::move(chain));
                return {};
            }
            if (decl_stack_.size() == parser_nesting_limit)
            {
                report(Kind::analysis_limit, reference, "Declaration dependency depth exceeded");
                return {};
            }
            if (output_ == &result_) return check_body(decl);

            // A declaration reached while checking a candidate can itself
            // depend on that candidate's enclosing declaration. Keep that
            // provisional result out of the declaration cache.
            SemanticResult facts;
            Value value;
            {
                ResultScope use_probe(output_, facts);
                value = check_body(decl);
            }
            decl.state = State::unseen;
            decl.value = {};
            std::ranges::move(facts.diagnostics, std::back_inserter(output_->diagnostics));
            return value;
        }

        Value check_body(Decl& decl)
        {
            decl.state = State::active;
            decl_stack_.push_back(&decl);
            Scope scope(*decl.module);
            if (decl.parameters)
            {
                for (std::size_t i = 0; i < decl.parameters->size(); ++i)
                {
                    const auto& parameter = (*decl.parameters)[i];
                    const auto& type = decl.parameter_types[i];
                    if (parameter.default_value) expect(*parameter.default_value, scope, type);
                    if (valid(type)) output_->types[&parameter] = type;
                    local(scope, parameter.name, parameter, type);
                }
            }
            if (const auto* fn = dynamic_cast<const ast::Function*>(decl.node))
            {
                bindings(fn->bindings, scope);
                decl.value = fn->return_type ? expect(*fn->result.value, scope, read_type(*fn->return_type))
                                             : infer(*fn->result.value, scope);
            }
            else if (const auto* synth = dynamic_cast<const ast::Synth*>(decl.node))
            {
                if (synth->polyphony)
                {
                    count(synth->polyphony->voices, true);
                    if (synth->polyphony->config) config(*synth->polyphony->config, scope);
                }
                bindings(synth->bindings, scope);
                auto expected = scalar(K::num);
                expected.rate = R::audio;
                auto value = infer(*synth->output.value, scope, expected);
                expected.vector = value.type.vector;
                if (valid(convert(value, expected, synth->output.value->span).type))
                    decl.value = scalar(K::voice);
            }
            else if (const auto* node = dynamic_cast<const ast::Binding*>(decl.node))
                decl.value = binding(*node, scope);
            else if (const auto* sequence = dynamic_cast<const ast::Sequence*>(decl.node))
            {
                if (sequence->tempo)
                {
                    const auto value = expect(*sequence->tempo->value, scope, scalar(K::tempo));
                    positive(value, sequence->tempo->value->span);
                }
                events(sequence->items, scope, sequence->tempo.has_value());
                decl.value = scalar(K::sequence);
            }
            if (valid(decl.value.type))
            {
                auto type = decl.value.type;
                if (decl.parameters)
                {
                    type = scalar(K::callable);
                    type.arguments = decl.parameter_types;
                    type.arguments.push_back(decl.value.type);
                }
                output_->types[decl.node] = std::move(type);
            }
            decl_stack_.pop_back();
            decl.state = State::done;
            return decl.value;
        }

        const Symbol* lookup(Scope& scope, std::span<const Token* const> names)
        {
            const auto* symbol = scope.lookup(text(*names.front()));
            if (!symbol)
            {
                report(Kind::unknown_symbol, names.front()->span,
                       "Unknown symbol " + std::string(text(*names.front())));
                return nullptr;
            }
            if (names.size() == 1) return symbol;
            const auto& member = *names[1];
            if (!symbol->import)
            {
                report(Kind::unknown_symbol, member.span, "Only module aliases support member access here");
                return nullptr;
            }
            if (!symbol->imported) return nullptr;
            const auto found = symbol->imported->symbols.find(text(member));
            if (found == symbol->imported->symbols.end())
            {
                report(Kind::unknown_symbol, member.span,
                       "Unknown module member " + std::string(text(member)));
                return nullptr;
            }
            if (std::ranges::none_of(found->second.declarations,
                                     [](const Decl* decl) { return decl->exported; }))
            {
                report(Kind::private_symbol, member.span, "Module member is private",
                       {*found->second.declaration_span});
                return nullptr;
            }
            if (names.size() > 2)
            {
                report(Kind::unknown_symbol, names[2]->span, "Unexpected member after module export");
                return nullptr;
            }
            return &found->second;
        }

        static bool name_path(const Expr& expr, std::vector<const Token*>& names)
        {
            if (const auto* name = dynamic_cast<const ast::Name*>(&expr))
            {
                names.push_back(&name->identifier);
                return true;
            }
            if (const auto* group = dynamic_cast<const ast::Group*>(&expr))
                return name_path(*group->value, names);
            if (const auto* member = dynamic_cast<const ast::Member*>(&expr))
            {
                if (!name_path(*member->object, names)) return false;
                names.push_back(&member->name);
                return true;
            }
            return false;
        }

        static std::vector<const Token*> tokens(const ast::Path& path)
        {
            std::vector<const Token*> names;
            for (const auto& token : path.names) names.push_back(&token);
            return names;
        }

        std::vector<Decl*> resolve(const Symbol& symbol, const Node& reference, bool exported)
        {
            std::vector<Decl*> visible;
            auto& nodes = output_->symbols[&reference];
            if (symbol.node) nodes.push_back(symbol.node);
            if (symbol.import) nodes.push_back(symbol.import);
            for (auto* decl : symbol.declarations)
            {
                if (exported && !decl->exported) continue;
                visible.push_back(decl);
                nodes.push_back(decl->node);
            }
            return visible;
        }

        Value reference(const Symbol& symbol, const Expr& expr, bool exported)
        {
            const auto declarations = resolve(symbol, expr, exported);
            if (symbol.import || declarations.size() > 1)
            {
                report(Kind::invalid_context, expr.span, "Module aliases and overload sets require a member or call");
                return {};
            }
            if (declarations.empty()) return symbol.value;
            auto& decl = *declarations.front();
            auto value = check(decl, expr.span);
            if (decl.parameters && valid(value.type))
            {
                auto signature = scalar(K::callable);
                signature.arguments = decl.parameter_types;
                signature.arguments.push_back(std::move(value.type));
                return signature;
            }
            return value;
        }

        Value literal(const Token& token)
        {
            if (token.kind == T::boolean) return scalar(K::boolean);
            if (token.kind == T::string) return scalar(K::string);
            if (token.kind == T::note) return scalar(K::note);

            auto spelling = text(token);
            auto kind = K::num;
            double scale = 1;
            if (token.kind == T::quantity)
            {
                const auto suffix = spelling.substr(token.numeric_size);
                spelling = spelling.substr(0, token.numeric_size);
                if (suffix == "Hz" || suffix == "kHz")
                {
                    kind = K::frequency;
                    if (suffix == "kHz") scale = 1000;
                }
                else if (suffix == "ms" || suffix == "s" || suffix == "min")
                {
                    kind = K::time;
                    if (suffix == "ms") scale = 0.001;
                    if (suffix == "min") scale = 60;
                }
                else if (suffix == "dB") kind = K::level;
                else if (suffix == "deg" || suffix == "rad")
                {
                    kind = K::angle;
                    if (suffix == "deg") scale = std::numbers::pi / 180;
                }
                else if (suffix == "bpm") kind = K::tempo;
                else if (suffix == "beat") kind = K::beats;
                else if (suffix == "samples") kind = K::samples;
            }
            double number = 0;
            if (!parse_decimal(spelling, number))
            {
                report(Kind::invalid_constant, token.span, "Numeric literal is outside the supported range");
                return {};
            }
            return number_value(scalar(kind), number * scale, token.span);
        }

        Value number_value(Type type, double number, SourceSpan span)
        {
            if (!std::isfinite(number) || (type.kind == K::samples && std::trunc(number) != number))
            {
                report(Kind::invalid_constant, span, "Expected a finite value and whole frames for Samples");
                return {};
            }
            return {type, number};
        }

        Value unary(const ast::Unary& node, Scope& scope)
        {
            auto operand = infer(*node.operand, scope);
            if (!valid(operand.type)) return {};
            const bool allowed = node.op.kind == T::bang ? operand.type.kind == K::boolean
                                                         : numeric(operand.type.kind);
            if (!operand.type.vector && allowed)
            {
                if (operand.number && node.op.kind == T::minus) *operand.number = -*operand.number;
                return operand;
            }
            report(Kind::type_mismatch, node.span, "Invalid unary operand " + describe(operand.type));
            return {};
        }

        static K binary_kind(T op, K left, K right)
        {
            const bool same = left == right;
            const bool both_numeric = numeric(left) && numeric(right);
            const bool linear = both_numeric && left != K::level && right != K::level;
            switch (op)
            {
            case T::plus: case T::minus:
                return same && both_numeric ? left : K::invalid;
            case T::star:
                if (linear && left == K::num) return right;
                if (linear && right == K::num) return left;
                break;
            case T::slash:
                if (linear && right == K::num) return left;
                if (linear && same) return K::num;
                break;
            case T::percent:
                if (same && left == K::num) return K::num;
                break;
            case T::less: case T::less_equal: case T::greater: case T::greater_equal:
                if (same && both_numeric) return K::boolean;
                break;
            case T::equal_equal: case T::not_equal:
                if (same && scalar_payload(left)) return K::boolean;
                break;
            case T::logical_and: case T::logical_or:
                if (same && left == K::boolean) return K::boolean;
                break;
            default: break;
            }
            return K::invalid;
        }

        Value binary(const ast::Binary& node, Scope& scope)
        {
            const auto left = infer(*node.left, scope);
            const auto right = infer(*node.right, scope);
            if (!valid(left.type) || !valid(right.type)) return {};
            auto type = scalar(binary_kind(node.op.kind, left.type.kind, right.type.kind));
            if (!valid(type) || left.type.vector || right.type.vector)
            {
                report(Kind::type_mismatch, node.span, "Invalid operands " + describe(left.type) +
                       " and " + describe(right.type));
                return {};
            }
            type.rate = std::max(left.type.rate, right.type.rate);
            if (right.number && *right.number == 0 &&
                (node.op.kind == T::slash || node.op.kind == T::percent))
            {
                report(Kind::invalid_constant, node.right->span, "Division or remainder by zero");
                return {};
            }
            if (left.number && right.number)
            {
                const auto x = *left.number;
                const auto y = *right.number;
                switch (node.op.kind)
                {
                case T::plus: return number_value(type, x + y, node.span);
                case T::minus: return number_value(type, x - y, node.span);
                case T::star: return number_value(type, x * y, node.span);
                case T::slash: return number_value(type, x / y, node.span);
                case T::percent: return number_value(type, std::fmod(x, y), node.span);
                default: break;
                }
            }
            return type;
        }

        Value array(const ast::Array& node, Scope& scope, const Type& expected)
        {
            auto element = expected.vector ? scalar(expected.kind) : Type{};
            bool ok = true;
            for (const auto& expr : node.elements)
            {
                const auto value = valid(element) ? expect(*expr, scope, element) : infer(*expr, scope);
                if (!valid(value.type))
                {
                    ok = false;
                    continue;
                }
                if (value.type.vector || value.type.rate != R::plain || !scalar_payload(value.type.kind))
                {
                    report(Kind::type_mismatch, expr->span, "Vector elements must be plain scalar values");
                    ok = false;
                }
                else if (!valid(element)) element = value.type;
            }
            if (node.elements.empty() && !valid(element))
            {
                report(Kind::invalid_type, node.span, "Empty vector requires an expected vector type");
                return {};
            }
            return ok ? Value{vector(element.kind), {}, node.elements.size()} : Value{};
        }

        Value index(const ast::Index& node, Scope& scope)
        {
            const auto object = infer(*node.object, scope);
            const auto i = expect(*node.index, scope, scalar(K::num));
            if (!valid(object.type) || !valid(i.type)) return {};
            if (!object.type.vector || object.type.rate != R::plain)
            {
                report(Kind::type_mismatch, node.object->span, "Indexing requires a plain vector");
                return {};
            }
            if (i.number && (*i.number < 0 || std::trunc(*i.number) != *i.number ||
                (object.length && *i.number >= static_cast<double>(*object.length))))
            {
                report(Kind::invalid_constant, node.index->span, "Invalid constant vector index");
                return {};
            }
            return scalar(object.type.kind);
        }

        Value lambda(const ast::Lambda& node, Scope& parent, const Type& expected)
        {
            const bool contextual = expected.kind == K::callable;
            if ((contextual && node.parameters.size() + 1 != expected.arguments.size()) ||
                (!contextual && !node.parameters.empty()))
            {
                report(Kind::invalid_type, node.span, "Lambda requires a matching parameter signature");
                return {};
            }
            Scope scope(parent.module, &parent);
            auto type = scalar(K::callable);
            for (std::size_t i = 0; i < node.parameters.size(); ++i)
            {
                local(scope, node.parameters[i], node, expected.arguments[i]);
                type.arguments.push_back(expected.arguments[i]);
            }
            const auto result = contextual ? expect(*node.body, scope, expected.arguments.back())
                                           : infer(*node.body, scope);
            if (!valid(result.type)) return {};
            type.arguments.push_back(result.type);
            return type;
        }

        void merge(SemanticResult& facts)
        {
            output_->types.merge(facts.types);
            output_->symbols.merge(facts.symbols);
            std::ranges::move(facts.diagnostics, std::back_inserter(output_->diagnostics));
        }

        Value feedback(const ast::Feedback& node, Scope& parent, Type expected)
        {
            const auto delay = expect(*node.delay, parent, scalar(K::samples));
            if (valid(delay.type) && (!delay.number || *delay.number < 1 ||
                                      *delay.number >= std::ldexp(1.0, 64)))
                report(Kind::invalid_constant, node.delay->span, "Feedback delay requires a positive constant frame count");

            if (!valid(expected))
            {
                SemanticResult probe;
                {
                    ResultScope use_probe(output_, probe);
                    Scope scope(parent.module, &parent);
                    local(scope, node.previous, node, {});
                    bindings(node.bindings, scope);
                    expected = infer(*node.result.value, scope).type;
                }
                if (!valid(expected))
                {
                    merge(probe);
                    report(Kind::invalid_type, node.span, "Feedback requires a known result type");
                    return {};
                }
            }
            if (!numeric(expected.kind))
            {
                report(Kind::type_mismatch, node.span, "Feedback requires a numeric audio payload");
                return {};
            }
            expected.rate = R::audio;
            Scope scope(parent.module, &parent);
            local(scope, node.previous, node, expected);
            bindings(node.bindings, scope);
            return expect(*node.result.value, scope, expected);
        }

        struct Match
        {
            Decl* declaration = nullptr;
            std::vector<int> costs;
            SemanticResult facts;
        };

        bool match(Match& attempt, Scope& scope, SourceSpan span, std::span<const Argument> args,
                   std::span<const Type> types, const std::vector<ast::Parameter>* parameters)
        {
            ResultScope use_attempt(output_, attempt.facts);
            std::vector<bool> used(types.size());
            bool named = false;
            std::size_t positional = 0;
            for (const auto& argument : args)
            {
                auto i = positional;
                if (argument.label)
                {
                    named = true;
                    i = types.size();
                    if (parameters)
                    {
                        const auto found = std::ranges::find_if(*parameters, [&](const auto& parameter) {
                            return text(parameter.name) == text(*argument.label);
                        });
                        i = static_cast<std::size_t>(found - parameters->begin());
                    }
                }
                else if (!named) ++positional;
                else i = types.size();

                if (i >= types.size() || used[i])
                {
                    report(Kind::invalid_arguments, argument.label ? argument.label->span : argument.expression->span,
                           "Unexpected or repeated argument");
                    infer(*argument.expression, scope);
                    continue;
                }
                used[i] = true;
                const auto value = infer(*argument.expression, scope, types[i]);
                const auto cost = promotion(value.type, types[i]);
                if (!valid(value.type) || !valid(types[i])) continue;
                if (cost) attempt.costs.push_back(*cost);
                else convert(value, types[i], argument.expression->span);
            }
            for (std::size_t i = 0; i < types.size(); ++i)
                if (!used[i] && !(parameters && (*parameters)[i].default_value))
                    report(Kind::invalid_arguments, span, parameters
                           ? "Missing argument " + std::string(text((*parameters)[i].name))
                           : "Missing positional argument");
            return attempt.facts.diagnostics.empty() && attempt.costs.size() == args.size();
        }

        static bool dominates(const Match& a, const Match& b)
        {
            bool better = false;
            for (std::size_t i = 0; i < a.costs.size(); ++i)
            {
                if (a.costs[i] > b.costs[i]) return false;
                better = better || a.costs[i] < b.costs[i];
            }
            return better;
        }

        Value call(const Node& site, const Node& target, Scope& scope,
                   std::span<const Argument> arguments, std::vector<Decl*> candidates, Value callee)
        {
            if (candidates.empty() && callee.type.kind != K::callable)
            {
                if (valid(callee.type))
                    report(Kind::invalid_context, target.span, "Expression is not callable");
                for (const auto& arg : arguments) infer(*arg.expression, scope);
                return {};
            }
            if (candidates.empty())
            {
                const auto signature = std::span(callee.type.arguments);
                Match attempt;
                const bool ok = match(attempt, scope, site.span, arguments,
                                      signature.first(signature.size() - 1), nullptr);
                merge(attempt.facts);
                return ok ? Value{signature.back()} : Value{};
            }

            std::vector<Match> viable;
            std::vector<SourceSpan> related;
            std::optional<Match> best_failure;
            bool tied_failure = false;
            for (auto* candidate : candidates)
            {
                related.push_back(candidate->name->span);
                Match attempt;
                attempt.declaration = candidate;
                if (match(attempt, scope, site.span, arguments, candidate->parameter_types,
                          candidate->parameters))
                    viable.push_back(std::move(attempt));
                else if (!best_failure || attempt.costs.size() > best_failure->costs.size())
                {
                    best_failure = std::move(attempt);
                    tied_failure = false;
                }
                else if (attempt.costs.size() == best_failure->costs.size()) tied_failure = true;
            }
            if (viable.empty())
            {
                if (best_failure && !tied_failure) merge(best_failure->facts);
                else
                {
                    // Preserve diagnostics independent of an overload's expected
                    // type, such as a misspelled argument reference.
                    if (best_failure)
                        for (const auto& diagnostic : best_failure->facts.diagnostics)
                            if (diagnostic.kind == Kind::unknown_symbol || diagnostic.kind == Kind::private_symbol)
                                output_->diagnostics.push_back(diagnostic);
                    report(Kind::invalid_arguments, site.span, "No matching overload", std::move(related));
                }
                return {};
            }
            const auto best = std::ranges::find_if(viable, [&](const Match& candidate) {
                return std::ranges::all_of(viable, [&](const Match& other) {
                    return &candidate == &other || dominates(candidate, other);
                });
            });
            if (best == viable.end())
            {
                related.clear();
                for (const auto& candidate : viable) related.push_back(candidate.declaration->name->span);
                report(Kind::ambiguous_call, site.span, "Ambiguous overload", std::move(related));
                return {};
            }
            merge(best->facts);
            output_->symbols[&site] = {best->declaration->node};
            const auto value = check(*best->declaration, site.span);
            if (valid(value.type))
            {
                auto signature = best->declaration->parameter_types;
                signature.push_back(value.type);
                output_->types[&target] = {K::callable, R::plain, false, std::move(signature)};
            }
            return value;
        }

        Value named_call(const Node& site, const Node& target, Scope& scope,
                         std::span<const Token* const> names, std::span<const Argument> arguments)
        {
            const auto* symbol = lookup(scope, names);
            const auto visible = symbol ? resolve(*symbol, target, names.size() > 1)
                                        : std::vector<Decl*>{};
            if (!visible.empty() && visible.front()->parameters)
                return call(site, target, scope, arguments, visible, {});
            Value callee;
            if (symbol)
            {
                if (symbol->import)
                    report(Kind::invalid_context, target.span, "Module alias is not callable");
                else if (!visible.empty()) callee = check(*visible.front(), target.span);
                else callee = symbol->value;
                if (valid(callee.type)) output_->types[&target] = callee.type;
            }
            return call(site, target, scope, arguments, {}, callee);
        }

        static std::vector<Argument> arguments(const std::vector<ast::Argument>& explicit_args,
                                               const Expr* input = nullptr)
        {
            std::vector<Argument> args;
            if (input) args.push_back({nullptr, input});
            for (const auto& arg : explicit_args)
                args.push_back({arg.name ? &*arg.name : nullptr, arg.value.get()});
            return args;
        }

        Value infer(const Expr& expr, Scope& scope, const Type& expected = {})
        {
            // Bound speculative work across nested overloaded calls.
            if (++steps_ >= expression_budget)
            {
                if (steps_ == expression_budget)
                    result_.diagnostics.push_back({Kind::analysis_limit, expr.span, "Semantic analysis work limit exceeded", {}});
                return {};
            }
            auto value = expression(expr, scope, expected);
            if (valid(value.type)) output_->types[&expr] = value.type;
            return value;
        }

        Value expression(const Expr& expr, Scope& scope, const Type& expected)
        {
            if (const auto* node = dynamic_cast<const ast::Literal*>(&expr)) return literal(node->token);
            if (const auto* node = dynamic_cast<const ast::Group*>(&expr)) return infer(*node->value, scope, expected);
            if (const auto* node = dynamic_cast<const ast::Array*>(&expr)) return array(*node, scope, expected);
            if (const auto* node = dynamic_cast<const ast::Index*>(&expr)) return index(*node, scope);
            if (const auto* node = dynamic_cast<const ast::Unary*>(&expr)) return unary(*node, scope);
            if (const auto* node = dynamic_cast<const ast::Binary*>(&expr)) return binary(*node, scope);
            if (const auto* node = dynamic_cast<const ast::Lambda*>(&expr)) return lambda(*node, scope, expected);
            if (const auto* node = dynamic_cast<const ast::Feedback*>(&expr)) return feedback(*node, scope, expected);
            if (const auto* node = dynamic_cast<const ast::Pipeline*>(&expr))
                return named_call(expr, node->target, scope, tokens(node->target),
                                  arguments(node->arguments, node->input.get()));
            std::vector<const Token*> names;
            if (const auto* node = dynamic_cast<const ast::Call*>(&expr))
            {
                const auto args = arguments(node->arguments);
                if (name_path(*node->callee, names))
                    return named_call(expr, *node->callee, scope, names, args);
                return call(expr, *node->callee, scope, args, {}, infer(*node->callee, scope));
            }
            if (name_path(expr, names))
            {
                const auto* symbol = lookup(scope, names);
                return symbol ? reference(*symbol, expr, names.size() > 1) : Value{};
            }
            if (const auto* node = dynamic_cast<const ast::Member*>(&expr))
            {
                infer(*node->object, scope);
                report(Kind::unknown_symbol, node->name.span, "Member access requires a module alias");
            }
            return {};
        }

        void positive(const Value& value, SourceSpan span)
        {
            if (value.number && *value.number <= 0)
                report(Kind::invalid_constant, span, "Expected a positive value");
        }

        void position(const Expr& expr, Scope& scope, bool duration, bool tempo_available)
        {
            const auto value = infer(expr, scope);
            if (!valid(value.type)) return;
            const auto kind = value.type.kind;
            if (value.type.vector || (kind != K::time && kind != K::beats && kind != K::samples))
                report(Kind::type_mismatch, expr.span, "Expected Time, Beats or Samples");
            else if (value.type.rate != R::plain)
                report(Kind::rate_mismatch, expr.span, "Event timing requires a plain value");
            else if (kind == K::beats && !tempo_available)
                report(Kind::invalid_context, expr.span, "Beat timing requires a sequence tempo");
            else if (value.number && (*value.number < 0 || (duration && *value.number == 0) ||
                     (kind == K::samples && *value.number >= std::ldexp(1.0, 64))))
                report(Kind::invalid_constant, expr.span, "Invalid event position or duration");
        }

        void events(const ast::SequenceItems& items, Scope& scope, bool tempo_available)
        {
            for (const auto& item : items)
            {
                if (const auto* repeat = dynamic_cast<const ast::Repeat*>(item.get()))
                {
                    count(repeat->count, false);
                    events(repeat->items, scope, tempo_available);
                }
                else if (const auto* event = dynamic_cast<const ast::Event*>(item.get()))
                {
                    position(*event->time, scope, false, tempo_available);
                    const bool chord = event->kind.kind == T::kw_chord;
                    expect(*event->pitches, scope, chord ? vector(K::note) : scalar(K::note));
                    position(*event->duration, scope, true, tempo_available);
                    if (event->velocity) expect(*event->velocity, scope, scalar(K::num));
                }
            }
        }

        void count(const Token& token, bool nonzero)
        {
            const auto spelling = text(token);
            std::uint64_t number = 0;
            const auto end = spelling.data() + spelling.size();
            const auto parsed = std::from_chars(spelling.data(), end, number);
            if (parsed.ec != std::errc{} || parsed.ptr != end || (nonzero && number == 0))
                report(Kind::invalid_constant, token.span, "Invalid count");
        }

        void config(const ast::ConfigBlock& block, Scope& scope)
        {
            Symbols entries;
            for (const auto& entry : block.entries)
            {
                auto value = infer(*entry.value, scope);
                auto [it, inserted] = entries.try_emplace(text(entry.name));
                if (!inserted) duplicate(entry.name, it->second);
                else it->second.declaration_span = entry.name.span;
                if (valid(value.type) && value.type.rate != R::plain)
                    report(Kind::rate_mismatch, entry.value->span, "Configuration requires a plain value");
            }
        }

        Type destination(const ast::Path& path, Scope& scope)
        {
            const auto names = tokens(path);
            const auto* first = scope.lookup(text(*names.front()));
            const bool imported = first && first->import;
            const auto qualifiers = imported ? std::size_t{2} : std::size_t{1};
            const auto prefix = std::span(names).first(std::min(names.size(), qualifiers));
            const auto* symbol = lookup(scope, prefix);
            if (!symbol) return {};
            const auto visible = resolve(*symbol, path, imported);
            std::vector<std::pair<const ast::Parameter*, Type>> matches;
            if (names.size() == qualifiers + 1)
            {
                for (const auto* decl : visible)
                {
                    if (!dynamic_cast<const ast::Synth*>(decl->node)) continue;
                    for (std::size_t i = 0; i < decl->parameters->size(); ++i)
                    {
                        const auto& parameter = (*decl->parameters)[i];
                        if (text(parameter.name) == text(*names.back()))
                            matches.emplace_back(&parameter, decl->parameter_types[i]);
                    }
                }
            }
            if (matches.size() == 1)
            {
                output_->symbols[&path] = {matches.front().first};
                return matches.front().second;
            }
            if (matches.empty())
                report(Kind::unknown_symbol, names.back()->span, "Expected a synth parameter destination");
            else
            {
                std::vector<SourceSpan> related;
                for (const auto& match : matches) related.push_back(match.first->name.span);
                report(Kind::ambiguous_call, names.back()->span, "Ambiguous destination parameter", std::move(related));
            }
            return {};
        }

        void command(const Node& node, const Expr& voice, const Expr* sequence,
                     const Expr* duration, Scope& scope)
        {
            if (!scope.module.entry)
                report(Kind::invalid_context, node.span, "Host commands are allowed only in the entry module");
            expect(voice, scope, scalar(K::voice));
            if (sequence) expect(*sequence, scope, scalar(K::sequence));
            if (duration) position(*duration, scope, true, sequence != nullptr);
        }

        void check_statement(const ast::Statement& stmt, Scope& scope)
        {
            if (const auto* node = dynamic_cast<const ast::Connect*>(&stmt))
                expect(*node->value, scope, destination(node->target, scope));
            else if (const auto* node = dynamic_cast<const ast::Automation*>(&stmt))
            {
                auto expected = destination(node->target, scope);
                expected.rate = R::plain;
                for (const auto& point : node->points)
                {
                    position(*point.time, scope, false, false);
                    expect(*point.value, scope, expected);
                }
            }
            else if (const auto* node = dynamic_cast<const ast::AudioConfig*>(&stmt))
                config(node->config, scope);
            else if (const auto* node = dynamic_cast<const ast::TuningConfig*>(&stmt))
                config(node->config, scope);
            else if (const auto* node = dynamic_cast<const ast::Play*>(&stmt))
                command(*node, *node->voice, node->sequence.get(), node->duration.get(), scope);
            else if (const auto* node = dynamic_cast<const ast::Render*>(&stmt))
            {
                command(*node, *node->voice, node->sequence.get(), node->duration.get(), scope);
                const auto rate = expect(*node->sample_rate, scope, scalar(K::frequency));
                positive(rate, node->sample_rate->span);
            }
        }

        const SourceManager& sources_;
        SemanticResult result_;
        SemanticResult* output_ = &result_;
        std::deque<Module> modules_;
        std::unordered_map<std::string, Module*> paths_;
        std::vector<std::pair<Module*, SourceSpan>> import_stack_;
        std::vector<Decl*> decl_stack_;
        static constexpr std::size_t expression_budget = 1'000'000;
        std::size_t steps_ = 0;
    };
}

SemanticResult analyze(const SourceManager& sources, const ast::Program& entry,
                       std::span<const SemanticModule> modules)
{
    return Analyzer(sources).run(entry, modules);
}
}
