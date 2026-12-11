# Hum DSL state and execution

This is the execution contract for [version 0.1](dsl-grammar.md) and [issue #48](https://github.com/noon-in-jar/hum/issues/48). It specifies the planned language. The C++ library provides DSP primitives, and the native test suite runs selected reference cases using prepared data. Source-level name resolution and type checking are available through the [semantic analysis API](dsl-types.md#c-semantic-analysis). Preparing and executing a render plan require later stages.

## Node identity and lifecycle

A stateful operation owns one state slot for each elaborated call site and synth instance. The elaborated site includes the chain of enclosing call sites and any statically expanded iteration index. Two calls to the same helper therefore get separate state, even when both invoke the same stateful primitive with identical arguments. References to one `let` binding reuse its node and its computed value. Optimizations must preserve observable state and must retain distinct state slots for distinct stateful sites.

Each polyphonic voice has its own synth instance. Prepare all instances, buffers, and node state before rendering. New instances start from the primitive's documented initial state. Reset restores that state, including feedback history, and a reused voice resets before computing its new note. Processing consecutive blocks preserves state and the global frame cursor. Stop and start of a new render resets both. Version 0.1 provides no state transfer between compiled plans.

## Dependencies and delayed feedback

Validate dependencies on the elaborated graph. Remove edges that read previously committed values through a validated delay, then require the remaining graph to be acyclic, including self-edges. Schedule producers before same-frame consumers. Reject a cycle even when its output is unused. Every cycle must cross at least one delayed edge.

In `feedback(previous, delay: D) { ... return value; }`, `D` is a preparation-time `Samples` constant with a whole frame count of at least one. Its storage must fit the configured budget. The body produces an audio-rate numeric scalar or fixed-length numeric vector. The recursive binding `previous` has the same type as that result. Infer the payload from the enclosing expected type or from the body without relying on the recursive binding. If neither determines a unique type, require an annotation on the containing binding. Vector length must be known during preparation. Delay length and payload shape stay fixed for the prepared plan.

At frame `n`, `previous` reads the feedback result at frame `n - D`, or zero of the result shape before frame zero. The expression outputs the current body result. All delayed reads observe committed history. Compute the current frame and then commit its feedback writes. This applies across block boundaries and independent feedback paths.

```text
synth count {
    let count: Audio<Num> = feedback(previous, delay: 2samples) {
        return previous + 1;
    };
    out count;
}
```

Frames 0 through 5 are `[1, 1, 2, 2, 3, 3]` with any block partition. A second instance started at its own frame zero begins with `[1, 1]`. A delay of `0samples` is rejected at the delay argument. A pair of connections where each node consumes the other's current output is rejected at a connection in the cycle.

## Events and repeats

Convert authored positions to absolute frames during preparation. Samples are exact. Convert time using the configured sample rate, and beats using the sequence's constant tempo and the same sample rate. Round positions and durations independently to the nearest frame, with ties rounded up. Reject missing tempo for beat positions or durations, negative positions, durations quantizing to fewer than one frame, and frame arithmetic overflow. The end frame is the checked sum of start and duration. Automation lanes require strictly increasing positions after quantization.

Within a sequence or repeat body, positions are relative to that body's start. Traverse statements in source order. A chord expands in pitch list order, retaining distinct identities for its notes. A repeat count is a nonnegative integer literal. The body extent is the maximum of its event end frames and nested repeat extents, or zero when empty. Iteration `i` starts at `i * extent` relative to the containing body's start. A repeat starts at the containing body's origin, and subsequent statements still use positions relative to that origin. Repeats use the quantized body extent, so iteration offsets are exact frame counts. A zero count emits no events and contributes zero extent.

Order prepared events by absolute frame, then by kind (note-off, automation update, note-on), then by source order within each kind. For multiple inputs, use their prepared input order, followed by expansion order within each input. A note-off targets its expanded note identity. Apply events before processing that frame. A block covers `[start, end)`, so events exactly at the end belong to the next block. For instance, at 1 kHz, a note at `0ms` for `2ms` ends at frame 2. At frame 2 its note-off precedes the automation update and the note-ons for `[E4, G4]`, in that order. Repeating a note at `1samples` for `2samples` twice yields start frames 1 and 4 and end frames 3 and 6.

## Bounds and capabilities

Before processing, the host supplies finite limits for graph nodes, voices, state bytes, event count, events per frame, and work per frame. Validate the entire plan against those limits. Include call expansion, voice replication, nested repeat counts, chord sizes, feedback storage, and primitive cost bounds. Check sums and products before expanding or allocating. Reject recursion in the elaborated call graph, including mutual recursion. Sequence repetition is the only user-written loop in version 0.1 and expands during preparation. A primitive with data-dependent work needs a validated finite worst-case bound. Reject plans whose bounds cannot be established or exceed a host limit. A host may reject even a finite repeat if expansion exceeds its limits.

Resolve imports during preparation from the host-provided module set. Resolve names through explicit imports and expose only public declarations. Reject import cycles, missing modules, ambiguous local aliases, and access to private declarations. Module declarations and imports grant no capabilities. Pure math and prepared DSP are permitted on the render thread. File and device access, resource loading, and output destinations require explicit host authorization during preparation. Top-level `play` and `render` are host commands in the entry module. Imported modules cannot execute host commands. A node may read a prepared resource handle if its primitive allows it. Imports and module code cannot open resources dynamically during rendering.

Render work uses prepared state and fixed-capacity storage. It must remain bounded and must avoid allocation, locks, I/O, and exceptions. Reject invalid fixed configuration before handing the plan to the render thread. For a dynamic vector index, validate it before accessing storage. On an invalid index, terminate processing of the plan, zero the unprocessed output including the failing frame, and record a fixed-size fault status for the host to read outside rendering.

## Diagnostics and versioning

Preparation errors prevent a plan from being published. Include a stable diagnostic category, primary source span, and the pertinent expected type, actual type, dependency chain, or configured limit. Use related spans for conflicting declarations, tied overloads, and other edges of a cycle. Diagnostic categories include type mismatch, rate mismatch, instantaneous cycle, invalid delay, invalid event, unbounded work, resource limit, and denied capability. Runtime fault status identifies the category, source site, and failing frame. The host can format messages outside processing.

The language version is selected by the host for the complete module set. Source syntax carries no version directive in 0.1. Hosts must reject unsupported versions and incompatible module versions. Changing the meaning of previously valid source, including event tie order, promotion, or feedback initialization, requires a new language version. Corrections that implement this contract may retain the version. Prepared plans and node state are process-local. Their binary format and elaborated identities are not a compatibility interface.

The native reference tests in `tests/dsl/ContractTest.cpp` exercise representative type and execution examples without invoking a source parser.
