# Hum DSL grammar

Version 0.1 is the draft syntax for [issue #46](https://github.com/noon-in-jar/hum/issues/46). The version labels this specification. Source files begin with an optional module declaration.

In the EBNF, quoted text is literal, commas denote concatenation, square brackets denote optional elements, braces denote repetition, and vertical bars separate alternatives. `EOF` marks the end of the source. The [lexical specification](dsl-lexer.md) defines token boundaries and the string components referenced below. The [type specification](dsl-types.md) defines semantic constraints on syntactically valid expressions.

## Programs and modules

```makefile
program          = [ module_decl ],
                   { top_level }, EOF ;

top_level        = import_decl
                 | declaration
                 | let_stmt
                 | automation_decl
                 | connect_stmt
                 | audio_config
                 | tuning_config
                 | play_stmt
                 | render_stmt ;

declaration      = [ "pub" ],
                   ( function_decl
                   | synth_decl
                   | sequence_decl ) ;

module_decl      = "module", path, ";" ;

import_decl      = "import", path,
                   [ "as", identifier ], ";" ;

path             = identifier,
                   { ".", identifier } ;
```

## Functions, synths, and bindings

```makefile
function_decl    = "fn", identifier,
                   "(", [ parameters ], ")",
                   [ "->", type ],
                   "{", { let_stmt }, return_stmt, "}" ;

synth_decl       = "synth", identifier,
                   [ "(", [ parameters ], ")" ],
                   "{",
                       [ polyphony_decl ],
                       { let_stmt },
                       out_stmt,
                   "}" ;

parameters       = parameter, { ",", parameter } ;

parameter        = identifier, ":", type,
                   [ "=", expression ] ;

type             = identifier,
                   [ "<", type, { ",", type }, ">" ] ;

polyphony_decl   = "polyphony", integer,
                   ( ";" | config_block ) ;

return_stmt      = "return", expression, ";" ;

out_stmt         = "out", expression, ";" ;

let_stmt         = "let", identifier,
                   [ ":", type ],
                   "=", expression, ";" ;
```

## Expressions

```makefile
expression       = lambda | pipeline ;

lambda           = "|", [ identifiers ], "|",
                   expression ;

identifiers      = identifier, { ",", identifier } ;

pipeline         = logical_or, { "|>", call_target } ;

logical_or       = logical_and, { "||", logical_and } ;

logical_and      = equality, { "&&", equality } ;

equality         = comparison,
                   { ("==" | "!="), comparison } ;

comparison       = additive,
                   { ("<" | ">" | "<=" | ">="), additive } ;

additive         = multiplicative,
                   { ("+" | "-"), multiplicative } ;

multiplicative   = unary,
                   { ("*" | "/" | "%"), unary } ;

unary            = ("+" | "-" | "!"), unary
                 | postfix ;

postfix          = primary, {
                       "(", [ arguments ], ")"
                     | "[", expression, "]"
                     | ".", identifier
                   } ;

primary          = literal
                 | identifier
                 | array
                 | feedback_expr
                 | "(", expression, ")" ;

call_target      = path, "(", [ arguments ], ")" ;

arguments        = argument, { ",", argument } ;

argument         = [ identifier, ":" ], expression ;

array            = "[", [ expression,
                   { ",", expression } ], "]" ;
```

## Feedback

```makefile
feedback_expr    = "feedback",
                   "(",
                       identifier, ",",
                       "delay", ":", expression,
                   ")",
                   "{",
                       { let_stmt },
                       return_stmt,
                   "}" ;
```

## Sequences

```makefile
sequence_decl    = "sequence", identifier,
                   "{",
                       [ tempo_stmt ],
                       { sequence_item },
                   "}" ;

tempo_stmt       = "tempo", expression, ";" ;

sequence_item    = note_event
                 | chord_event
                 | repeat_block ;

note_event       = "at", expression, ":",
                   "note", expression,
                   "for", expression,
                   [ "velocity", expression ],
                   ";" ;

chord_event      = "at", expression, ":",
                   "chord", expression,
                   "for", expression,
                   [ "velocity", expression ],
                   ";" ;

repeat_block     = "repeat", integer,
                   "{", { sequence_item }, "}" ;
```

## Automation and connections

```makefile
automation_decl  = "automate", path,
                   "{", { automation_point }, "}" ;

automation_point = interpolation,
                   expression, ":",
                   expression, ";" ;

interpolation    = "at"
                 | "linear"
                 | "exponential"
                 | "smooth"
                 | "hold" ;

connect_stmt     = "connect", expression,
                   "->", path, ";" ;
```

## Playback, rendering, and configuration

```makefile
play_stmt        = "play", expression,
                   [ "with", expression ],
                   [ "for", expression ],
                   ";" ;

render_stmt      = "render", expression,
                   [ "with", expression ],
                   "for", expression,
                   "at", expression,
                   [ "to", string ],
                   ";" ;

audio_config     = "audio", config_block ;

tuning_config    = "tuning", config_block ;

config_block     = "{",
                       { identifier, ":",
                         expression, ";" },
                   "}" ;
```

## Literals and identifiers

```makefile
literal          = quantity
                 | number
                 | boolean
                 | string
                 | note_literal ;

quantity         = number, unit ;

unit             = "Hz" | "kHz"
                 | "ms" | "s" | "min"
                 | "dB"
                 | "deg" | "rad"
                 | "bpm"
                 | "beat"
                 | "samples" ;

note_literal     = note_name,
                   [ accidental ], octave ;

note_name        = "A" | "B" | "C" | "D"
                 | "E" | "F" | "G" ;

accidental       = "#" | "b" ;

octave           = [ "-" ], integer ;

number           = integer,
                   [ ".", integer ],
                   [ exponent ] ;

exponent         = ("e" | "E"),
                   [ "+" | "-" ], integer ;

integer          = digit, { digit } ;

boolean          = "true" | "false" ;

string           = '"',
                   { string_character | escape_sequence },
                   '"' ;

identifier       = (letter | "_"),
                   { letter | digit | "_" } ;

letter           = "a" ... "z" | "A" ... "Z" ;

digit            = "0" ... "9" ;
```

## Declaration and parsing rules

- A module header may occur once, before all other statements. Imports may appear among top-level statements. An alias gives an import its local name. `pub` marks a function, synth, or sequence for export.
- Functions end in one `return` and synths in one `out`. Both may have preceding local bindings. A synth may declare polyphony before its bindings. A sequence may declare tempo before its events. Comma-delimited lists forbid trailing commas.
- Postfix calls, indexing, and member access chain left to right and bind more tightly than prefix operators. Prefix operators nest right to left. Binary groups bind from multiplicative through additive, comparison, equality, logical AND, logical OR, then pipeline. Each binary group folds left. For example, `a - b - c` groups as `(a - b) - c` and `a + b |> f()` groups as `(a + b) |> f()`.
- Each pipeline step inserts the previous result as the first positional argument of its target. `x |> dsp.gain(amount: 2)` is equivalent to `dsp.gain(x, amount: 2)`. A pipeline target requires a dotted or single-name path followed by an argument list.
- A lambda body consumes a full expression. `|x| x |> f()` puts the pipeline inside the body. Parenthesize a lambda to use it as a pipeline input or postfix operand. An adjacent `||` is one token, interpreted as an empty lambda header at the start of an expression and as logical OR after a left operand. The spaced `| |` also forms an empty lambda header.
- In an argument list, an identifier followed by a colon starts a named argument. After a type name in a type position, `<` opens type arguments. In an expression it introduces a comparison after a left operand. Dots in paths separate names, and dots in postfix expressions access members.

## Examples

```text
module demo.score;
import library.voices as voices;

pub fn duration(base: Time = 250ms) -> Time {
    return base * 2;
}

pub synth tone(level: Num = 0.25) {
    polyphony 8;
    out voices.sine(440Hz) * level;
}

pub sequence motif {
    tempo 120bpm;
    at 0beat: note A4 for 1beat;
    repeat 2 {
        at 0beat: chord [C4, E4, G4] for 1beat velocity 0.8;
    }
}

render tone() with motif for 2s at 48kHz to "motif.wav";
```

| Invalid syntax | Reason |
| --- | --- |
| `let x = 1; module demo;` | A module header must come first. |
| `pub let x = 1;` | Bindings cannot use `pub`. |
| `fn f() { let x = 1; }` | The function needs a final return. |
| `synth s { out 0; out 1; }` | Exactly one final output is required. |
| `let x = [1,];` | Trailing commas are forbidden. |
| `let x = 1 |> f;` | A pipeline target needs parentheses. |
| `render tone() for 2s;` | Rendering requires an `at` clause. |

The [execution specification](dsl-execution.md) defines module lookup, feedback, and scheduling behavior. Configuration keys and the built-in function catalog are specified separately.

## C++ parser and AST

Include `<hum/dsl/Parser.hpp>` and link `hum::dsl`. Register the source with
`SourceManager::add_source`, then call `hum::dsl::parse(sources, source)`.
The result owns an `ast::Program` and two diagnostic lists. Check both
`lex_diagnostics` and `diagnostics` before using the program as valid input.

Concrete node classes are defined in `<hum/dsl/ast/Nodes.hpp>` and derive
from `ast::Node`. The program contains an optional module header and a
source-ordered list of statements. Polymorphic children use unique ownership.
Inspect their concrete types with `dynamic_cast`. Optional expression children
use null pointers, and other optional fields use `std::optional`. A
`Pipeline` retains its input, target path, and explicit arguments. A `Group`
retains a parenthesized expression.

Every node carries a half-open byte span in its original source. A node span
includes the delimiters belonging to the node, and the program span covers
the entire file. Tokens retain their lexer payloads, including decoded string
values and the numeric prefix length of quantities. Keep the original
`SourceManager` available to resolve spans with `slice` or `location`.

A syntax diagnostic identifies the unexpected token and its span, or EOF for
an incomplete form. Recovery discards the malformed top-level form and
resumes at a top-level starter or statement boundary. A form with a missing
brace can consume subsequent `let` statements because they can also occur
inside the form. Recovered trees can contain later complete forms even
when diagnostics are present.

The parser limits recursive nesting and expression-tree depth to
`parser_nesting_limit` (128). Long left-associated binary, pipeline, and
postfix chains count toward the tree limit. Expression depth counts expression
nodes along a path. Type nesting and sequence repeats count toward the
recursive limit. Excess depth produces a `nesting_limit` diagnostic and
triggers normal recovery.

Parsing allocates memory and belongs on the frontend, outside the render
thread. The [semantic analysis API](dsl-types.md#c-semantic-analysis) checks parsed programs before execution preparation.
