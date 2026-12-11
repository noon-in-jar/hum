# Hum DSL source and lexer specification

This document specifies the source manager and lexer contract for [issue #49](https://github.com/noon-in-jar/hum/issues/49) and the tokenization rules for the [version 0.1 grammar](dsl-grammar.md).

## C++ API

Link against `hum::dsl` and include `<hum/dsl/Lexer.hpp>` to tokenize a source registered with `hum::dsl::SourceManager`. The caller supplies the display name and source bytes, including any embedded NULs.

```cpp
hum::dsl::SourceManager sources;
const auto id = sources.add_source("example.hum", "let pitch = 440Hz;");
const auto result = hum::dsl::lex(sources, id);
```

`lex` returns the complete token stream and structured diagnostics with a `LexDiagnosticKind` and a source span. Use `sources.slice(token.span)` for the raw spelling. For a quantity, `token.numeric_size` partitions that spelling into a numeric prefix and a unit suffix. For a valid string, `token.decoded_string` owns the decoded UTF-8 bytes. Boolean and note spellings are available through the raw span.

IDs are scoped to their issuing manager. The manager owns names and byte buffers, and views from `name`, `bytes`, and `slice` stay valid until it is destroyed. Reversed or out-of-bounds spans and offsets beyond EOF throw `std::out_of_range`. An offset inside a valid multibyte scalar maps to that scalar's column. Coordinate lookup uses a line index and scans the bytes on the selected line up to the requested offset.

Source registration and lexing can allocate and are intended for compilation before audio processing. The API accepts in-memory buffers and produces tokens and lexical diagnostics. Parsing, numeric conversion, unit validation, and diagnostic rendering are separate stages.

## Sources and spans

A source manager owns immutable byte buffers. Each registration returns a distinct opaque source ID that remains stable for the lifetime of the manager, even when two buffers share a display name. Tokens and diagnostics carry a source ID and a half-open byte range `[start, end)` into that buffer. EOF has the zero-width span at the buffer length. Source slicing returns the original bytes, including malformed input.

For diagnostic display, map byte offsets to one-based lines and one-based Unicode scalar columns. Count each malformed byte and each tab as one column. LF, CRLF, and lone CR each mark one line break. The LF byte in CRLF belongs to the same line as the preceding CR. Byte offsets are authoritative for tools that use a different column convention.

## Token boundaries

- Source encoding is UTF-8. Skip ASCII space, tab, and line breaks between tokens. Skip `//` through the end of the line and `/* ... */` through the first closing delimiter. Block comments are non-nesting. Comment delimiters inside strings are string content.
- Identifiers are case-sensitive and use the grammar's ASCII letter, digit, and underscore rules. Recognize reserved word terminals from the statement and expression productions only on a complete word. `true` and `false` are Boolean literals. Unit spellings are contextual. For example, `Hz` is an identifier on its own.
- Recognize a quantity as a single token when a complete number is immediately followed by an exact unit spelling and then a non-identifier character or EOF. Keep both the numeric spelling and the unit available to consumers. For example, `44.1kHz` is a quantity. `44.1 kHz` yields a number and identifier, so it cannot satisfy the quantity production. An adjacent unknown suffix such as `10msec` is a malformed numeric token.
- A number starts with a digit. Consume a decimal point only when followed by a digit. An immediately adjacent `e` or `E` starts an exponent and requires digits after its optional sign. Leading signs are unary operators. Preserve the integer token distinction for productions that require an integer. Numeric range and quantity domain checks belong to semantic validation.
- Try a note literal before an identifier at a token boundary. Consume one uppercase note letter, an optional accidental, an optional octave minus sign, and one or more digits. The note must end before a non-identifier character or EOF. Thus `C4`, `F#3`, and `Bb-1` are notes, while `C4_bus` and `Bb` are identifiers. `C-2` is a note, while `C - 2` is subtraction. Note and quantity components must be contiguous.
- Use longest match for multi-character operators `->`, `|>`, `||`, `&&`, `==`, `!=`, `<=`, and `>=`. Single-character tokens are `+`, `-`, `*`, `/`, `%`, `!`, `<`, `>`, `=`, `|`, `(`, `)`, `[`, `]`, `{`, `}`, `.`, `,`, `:`, and `;`. There is no combined `>>` token, so adjacent generic closers are emitted separately.
- A string character is a valid Unicode scalar other than a double quote, backslash, C0 control character, or DEL. Escapes are `\"` (quote), `\\` (backslash), `\n` (line feed), `\r` (carriage return), and `\t` (tab). Strings stop at an unescaped closing quote, a raw line break, or EOF. Preserve the raw token extent and expose the decoded value for valid strings.

## Diagnostics and recovery

Emit invalid tokens for malformed constructs outside trivia and continue scanning until exactly one EOF token has been emitted. Diagnostics carry the smallest known failing span, optionally with the enclosing construct as secondary context.

| Condition | Diagnostic span and recovery |
| --- | --- |
| Malformed UTF-8 | Report each invalid byte and advance one byte without swallowing the next potentially valid scalar. Outside comments and strings, emit an invalid token for that byte. Inside a string, mark the whole string token invalid and continue finding its boundary. |
| Unexpected scalar | Emit an invalid token spanning its complete UTF-8 encoding and resume at the next scalar. |
| Missing exponent digits or unknown adjacent numeric suffix | Emit one invalid token from the initial digit through the consumed exponent marker, optional sign, and any following identifier characters. Resume at the next boundary. |
| Invalid string escape or control character | Report the escape or control character, mark the string token invalid, and continue to the string boundary. A backslash before a raw line break or EOF is part of the unfinished string. |
| Unterminated string | Report from the opening quote to the line break or EOF, emit an invalid token, and leave the line break for trivia scanning. |
| Unterminated block comment | Report from the opening delimiter to EOF, then emit EOF. |

UTF-8 validation also applies to skipped comments. Lexing and diagnostic construction run before audio processing.

## Golden token cases

Each bracketed range is a byte span within the input in the first column. Hex bytes describe raw input without escape interpretation.

| Input | Tokens | Diagnostic |
| --- | --- | --- |
| `let x=1e3Hz;` | `let[0,3) identifier[4,5) =[5,6) quantity[6,11) ;[11,12) EOF[12,12)` | — |
| `Bb-1 C4_bus` | `note[0,4) identifier[5,11) EOF[11,11)` | — |
| `a/*x*/\|>f()` | `identifier[0,1) pipeline[6,8) identifier[8,9) ([9,10) )[10,11) EOF[11,11)` | — |
| `1e+;` | `invalid[0,3) ;[3,4) EOF[4,4)` | Missing exponent digits at `[1,3)`. |
| `@x` | `invalid[0,1) identifier[1,2) EOF[2,2)` | Unexpected scalar at `[0,1)`. |
| Bytes `61 C3 28` | `identifier[0,1) invalid[1,2) ([2,3) EOF[3,3)` | Malformed UTF-8 at `[1,2)`. |
| Bytes `22 5C 71 22 3B` | `invalid[0,4) ;[4,5) EOF[5,5)` | Invalid escape at `[1,3)`. |
