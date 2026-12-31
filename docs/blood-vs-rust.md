# Blood against Rust, for Logos modules

For the languages themselves, see [the readme](../README.md#rust-and-blood-what-we-learnt-about-the-languages).

**Use Rust for modules you ship. Blood is worth following, mainly for its services and its tests.** Blood's drawbacks today are mostly its age; its advantages are in the design.

The comparison is one module written twice, with the same contract and behaviour: [Blood](../modules/census/blood/census.blood) and [Rust](../compare/rust-census/rust-lib/src/lib.rs).

## Blood's advantages

- **Testing a whole module needs no host.** Tests call the real dispatcher with a fake dependency. In Rust the generated `modules()` returns a concrete client, so only the code around it can be tested, unless you write your own trait.
- **A bug does not end the module.** An index out of bounds came back as an error with file and line, and the next call worked. The same bug in Rust aborted our benchmark program, because a panic can't cross the C ABI and the generated code does not catch it.
- **Errors reach the caller.** A Blood method can fail. The generated Rust trait returns a plain `Summary`, so when the dependency failed, our Rust module could only log it and answer with nothing. This is a choice of the Rust SDK, not of Rust, and a contract can avoid it with a `result` return type.
- **No lifetimes or borrow annotations.** The compiler works out ownership, and copies are explicit.
- **One tool** checks, tests, lints, benchmarks and builds.

## Rust's advantages

- **It is stable.** Blood's first public release was on 22 December 2026 and its authors call it early pre-alpha. Expect breaking changes in each release.
- **Its memory safety has years of use behind it.** Blood checks ownership too, but its own documentation lists known gaps.
- **It has far more libraries.** Blood comes with a large standard library and its own packages for HTTP, SQL, TLS and more, but there is little from anyone else yet.
- **Logos supports it.** The builder has `codegen.rust`, and the SDK has asynchronous calls, timeouts and typed events. The Blood SDK is this experiment.
- **People, tools and AI models know it.**
- **It has more targets.** Blood needs a 2013 or newer x86-64 processor level (v3) or ARM64.

## Measurements

On a 4-core cloud machine, Blood 0.0.28 and rustc 1.98.1, release builds. Times to build are for the static library, medians of three runs.

| | Blood | Rust |
| --- | ---: | ---: |
| Handwritten lines of the module, without tests | 64 | 87 |
| Generated lines | 184 | 709 |
| Build from nothing | 2.8 s | 6.6 s |
| Build after an edit | 2.0 s | 1.1 s |
| Check after an edit | 0.49 s | 0.10 s |
| Static library | 1.4 MB | 24 MB |
| Plugin | 3.8 MB | 5.7 MB |
| Memory of the running module | 24 MB | 25 MB |
| `find`, 6 modules | 1.9 µs | 13 µs |
| `find`, 200 modules | 59 µs | 417 µs |

**Do not read the last two rows as "Blood is seven times faster".** The Rust SDK first decodes JSON into a general tree and then into types. The same work in Rust with typed `serde` took 3.6 µs and about 124 µs, which leaves Blood about twice as fast on this one JSON-heavy task. Either is small beside a call between modules, which crosses processes.

The generated Rust is longer partly because it does more: asynchronous calls, timeouts and typed events.

Memory stayed level over 90,000 calls to the Blood module and 27,000 to the Rust one. The benchmark is [`compare/bench.cpp`](../compare/bench.cpp); it drives both modules through the same C ABI with a stand-in for the protocol.

## When to look again

When Blood has a release its authors call stable, and Logos needs one of: many small modules with real tests, or a language that is easier to start with than Rust.
