# Hum DSL types, units, and signal rates

This specification defines the type contract for [issue #47](https://github.com/noon-in-jar/hum/issues/47) using the [version 0.1 grammar](dsl-grammar.md). The names below are DSL type names. The [DSP math](dsp-math.md) and [time conversion](units-and-conversions.md) references describe related C++ APIs.

## Value types

| Type | Values |
| --- | --- |
| `Num` | Dimensionless real numbers. Integer spellings also infer `Num` in expression positions. |
| `Bool`, `String`, `Note` | Boolean values, decoded strings, and spelled pitches. |
| `Frequency`, `Time`, `Level`, `Angle`, `Tempo`, `Beats`, `Samples` | Numeric quantities with the dimensions below. |
| `Vec<T>` | A homogeneous ordered vector of scalar values. Length belongs to the value. Indexing uses a zero-based integral `Num` and yields `T`. Reject invalid constant indices during validation and check dynamic indices before access. |
| `Control<T>`, `Audio<T>` | Signals carrying scalar numeric or Boolean values, or vectors of those values. |

An array literal infers its element type from its elements or an expected `Vec<T>` type. Each element must match the inferred or expected scalar type. An empty array requires an expected type. Array elements are plain values. Building a signal with a vector payload requires a declared operation or promotion of a plain vector. Vectors are passed and indexed as values. Version 0.1 defines scalar operators. Vector arithmetic and channel conversion require explicitly declared operations.

## Units

| Suffix | Type | Canonical value |
| --- | --- | --- |
| `Hz`, `kHz` | `Frequency` | Hertz, with `kHz` multiplied by 1000 |
| `ms`, `s`, `min` | `Time` | Seconds, with `ms` divided by 1000 and `min` multiplied by 60 |
| `dB` | `Level` | Decibels |
| `deg`, `rad` | `Angle` | Radians, with `deg` multiplied by π/180 |
| `bpm` | `Tempo` | Beats per minute |
| `beat` | `Beats` | Quarter-note beats |
| `samples` | `Samples` | Whole sample frames |

Unit spellings in one row normalize to the same type. Absolute sample counts used for scheduling or delay must be nonnegative and fit the engine's frame count. Operations that produce `Samples` must produce a whole number of frames. Signed sample offsets may be used in arithmetic. Reject division or remainder by zero during constant evaluation. Validate finite literals and reject a nonfinite result during constant evaluation.

- Unary `+` and `-` preserve numeric type. Unary `!` requires `Bool`.
- Addition and subtraction require matching numeric types and return that type. Adding dB values corresponds to composing amplitude gains.
- Multiplication allows two `Num` values or one `Num` and one linear quantity, preserving the quantity type. Division by `Num` preserves a linear quantity, and division of two quantities of the same linear type yields `Num`. Division of two `Num` values yields `Num`. `Level` is logarithmic and excluded from multiplication and division. Other compound dimensions require explicit operations. Remainder takes two `Num` operands.
- Ordered comparisons require matching numeric types. Equality supports matching scalar types. Logical operators take Boolean operands. These operations produce `Bool`, subject to rate promotion below.
- Explicit amplitude conversion maps `dB` to a dimensionless gain using `10^(dB/20)`. Its inverse uses `20 * log10(gain)` and requires positive finite gain. Time-to-frame conversion needs a positive finite sample rate. The caller must choose a rounding policy as described by the [time conversion API](units-and-conversions.md). Beat-to-time conversion needs a positive finite tempo and uses `seconds = beats * 60 / bpm` at constant tempo. Note-to-frequency conversion requires a tuning. These are conversion contracts. Built-in function names are specified separately.

## Rates and promotion

A plain value is available at initialization. A control signal updates once per configured control tick. An audio signal delivers one value per sample frame. The first control tick occurs at frame zero, then ticks recur at integer multiples of the configured frames per tick across block boundaries.

When a scalar operator is applied to signals, check the operator on the payload types and return the result at the highest input rate. Promote plain values by broadcasting them. Promote control values to audio by holding each control value until the next control tick. Apply the same promotions when binding an argument or assigning to an annotated type. Demotion from audio to control or from a signal to a plain value requires an explicit operation. No automatic payload conversion accompanies rate promotion. All control signals in a prepared plan share one positive integer tick interval. Logical operators on signals operate on the current payloads. Graph nodes follow the [execution schedule](dsl-execution.md) regardless of the Boolean result.

## Inference and calls

- A binding without an annotation takes the initializer type. An annotation supplies an expected type and allows rate promotion. Function parameters declare their types. A parameter default must match its parameter under the same promotion rules. A function without a return annotation infers its type from its final return expression. An annotation supplies an expected return type. Recursive return-type inference is unsupported.
- A lambda obtains parameter types from an expected callable signature and infers its result from the body. An untyped lambda without a signature supplying all parameter types is an error. Empty lambdas can infer their result without a parameter context.
- Bind positional arguments in order before named arguments. A name must match a parameter and each parameter can be bound once. Fill omitted parameters from defaults. A candidate is viable when every required parameter is bound and each supplied argument matches or promotes to the parameter type.
- An empty array or untyped lambda is checked in each candidate parameter context. Where a callable offers multiple signatures, rank each supplied argument's match by the number of rate steps required. An exact match costs zero. Select a candidate only if it is no worse on every supplied argument and better on at least one compared with every other viable candidate. A single viable candidate wins directly. Equal or incomparable matches are ambiguous. Defaults and return types do not break ties. Unit normalization carries no cost and dimensional conversions are explicit. Contextually typed plain arguments are exact matches at the plain rate.
- A synth's output expects `Audio<Num>` or `Audio<Vec<Num>>`. For scheduled operations, event positions and durations use `Beats`, `Time`, or `Samples` under the [event conversion and validation rules](dsl-execution.md). Sequence tempo expects `Tempo`, note events expect `Note`, chords expect `Vec<Note>`, event velocity expects `Num`, and the render `at` clause expects a positive finite `Frequency`. Resolve context-dependent conversions and validate configuration before processing.

## Examples

| Source or operand types | Expected result |
| --- | --- |
| `let pitch: Frequency = 1kHz + 250Hz;` | `Frequency`, 1250 Hz. |
| Explicit amplitude conversion of `-6dB` | `Num`, approximately 0.5011872336. |
| `let length: Time = 250ms + 0.75s;` | `Time`, 1 second. |
| `let level: Level = -6dB + 3dB;` | `Level`, −3 dB. |
| `let wrong = 440Hz + 250ms;` | Error at the addition, whose operands have different types. |
| `let wrong: Frequency = 440;` | Error at the initializer, which has type `Num`. |
| `1.5samples` | Error because the frame count is fractional. |
| `Audio<Num> * Control<Num>` | `Audio<Num>`, holding the control value between ticks. |
| `fn slow(x: Audio<Num>) -> Control<Num> { return x; }` | Error at the return expression because it requires rate demotion. |
| A `Control<Frequency>` argument with `Frequency` and `Audio<Frequency>` overloads | Select the audio overload by promotion. |
| `let empty: Vec<Note> = [];` | An empty `Vec<Note>`. |

## C++ semantic analysis

Include `<hum/dsl/Semantic.hpp>` and link `hum::dsl`. Pass
`analyze(sources, entry.program, modules)` a successfully parsed entry
program and an optional span of `SemanticModule` registrations. Use the
same `SourceManager` for every program. Check both diagnostic lists from
`parse` before analysis. Keep the ASTs alive while using the result's
node pointers.

`SemanticResult::types` maps expressions to their inferred type and
declarations to their effective type. For example, the expression `1`
in `let x: Audio<Num> = 1;` has type `Num`, and the binding has type
`Audio<Num>`. `SemanticResult::symbols` records declarations reached by
references, imports, and destination paths. A callable reference may
list multiple visible overloads. A successful direct call or pipeline
records its selected declaration. Results can contain partial facts
when diagnostics are present. Diagnostics carry a category, a primary
source span, and related spans for conflicts, cycles, and tied overloads.

The host registers modules by logical dotted identifier, such as
`library.voices`. A source module header, when present, must match the
registered name. Paths are case-sensitive. Absolute paths, separators
other than dots, empty components, and parent traversal are rejected.
Import lookup has no filesystem access. Analysis visits the transitive
imports of the entry module and rejects missing modules, cycles, and
imported `play` or `render` commands. A module exports only its own
`pub` declarations. Imports use the final path component as the local
alias unless an explicit alias is supplied.

A module's top-level names are visible throughout that module, with
declaration dependency cycles rejected. Parameters and local bindings are
visible in source order. A binding's initializer sees the surrounding
scope before the new name is introduced. Lambda and feedback bodies have
child scopes. Inner scopes may shadow outer names. Same-scope duplicates
are errors, except that functions or synths of the same kind can overload
by distinct ordered parameter types. Defaults, return types, and parameter
names are excluded from the overload signature.

Use `Fn<P1, P2, Result>` to annotate a callable value and provide
context for a lambda. A zero-parameter callable uses `Fn<Result>`.
Calls through callable values use positional arguments. Direct calls
to declarations support named arguments and defaults. Automation and
connection destinations resolve to a named synth parameter, which can
be qualified with an import alias.

Analysis runs on the frontend and allocates memory. It applies the
dimensional and rate rules above and folds numeric literal arithmetic
and statically known numeric bindings using finite `double` values.
Constant checks apply where the value or vector length can be established.
Module and declaration dependency depth is limited to 128, and an
expression-check budget limits speculative overload work.
The host's builtin catalog and configuration key schema are outside this
API. Graph elaboration, dynamic value checks, frame quantization, event
scheduling, resource budgets, and execution are preparation or runtime
responsibilities.
