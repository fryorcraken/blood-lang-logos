# Blood on Logos

An experiment: building [Logos](https://logos.co) modules in [Blood](https://github.com/anomalyco/blood), the systems language from the OpenCode team.

It asked three questions:

1. **Can a Logos core module be written in Blood, and call another core module?** Yes. [`blood_census`](modules/census) reads the official `modules_state` module, listens to its events and emits its own. A [QML and C++ app](modules/census-ui) shows the result in Basecamp.
2. **What would a Blood SDK for Logos look like?** Like [`sdk/`](sdk/README.md): a C++ shim, a small library, and a generator that turns contracts into typed Blood.
3. **How does Blood compare with Rust for this job?** Shorter and easier to test, but far too young to ship. See [what we learnt about the languages](#rust-and-blood-what-we-learnt-about-the-languages), and the other [learnings](docs/learnings.md) about Blood and Logos.

Blood is early pre-alpha, and so is everything here. Do not use it in production.

## Try it

You need Nix with flakes and its sandbox on (`sandbox = true`, the default on Linux).

```sh
nix run                    # the app, in Basecamp
nix run .#ui-tests         # its tests, in Basecamp
nix build .#census-lgx     # the core module, as a package for logosctl; runs its tests and linter
```

To work on the Blood code, install Blood 0.0.28 and run `blood check`, `blood test` and `blood lint` here. The generator in `sdk/gen` is a workspace of its own, so run them there too. After changing a contract, run `nix run .#generate`.

## Layout

| Path | What it is |
| --- | --- |
| `sdk/` | The SDK: [how to write a module with it](sdk/README.md) |
| `modules/census/` | The core module. `blood/census.blood` is all of its handwritten code |
| `modules/census-ui/` | The app: a QML view and a C++ backend |
| `nix/mk-blood-module.nix` | `mkLogosModule` for a module written in Blood |
| `compare/` | The same core module in Rust, and the benchmark for both |

## Rust and Blood: what we learnt about the languages

We wrote [the same module in both](compare/), and checked the language differences below with small matching programs, on Blood 0.0.28 and rustc 1.98.1. For Logos itself, see the [module comparison and measurements](docs/blood-vs-rust.md).

**In short:** Blood keeps Rust's central idea, one writer or many readers, and removes most of its notation. It then adds what Rust leaves to convention: which services a function uses and how it can fail are in its signature. Rust answers with ten years of proof, a far larger ecosystem and more ways to abstract. We would ship in Rust today.

| | Blood | Rust |
| --- | --- | --- |
| Borrowing | Same rule, no lifetime syntax | Lifetimes where the compiler can't infer them |
| Read, change, take | `x: T`, `mut x: T`, `move x: T` | `x: &T`, `x: &mut T`, `x: T` |
| Clean-up | `defer`, and `linear` types that must be consumed | `Drop`, automatic |
| Errors | `fails { E }` in the signature | `Result<T, E>` as a value |
| Side effects | `needs { S }` in the signature | Not tracked |
| Swapping a dependency | Services and layers, built in | A trait and a parameter that you add |
| Overflow in a release build | Stops the program or call | Wraps silently by default |
| After a bug | A trap, with no clean-up | A panic, which unwinds and runs `Drop` by default |
| Shared or global state | No mutable globals | `static` with `Mutex`, `OnceLock` or atomics |
| Polymorphism | Generics, enums, services. No `dyn` or associated types | Generics, enums, `dyn`, associated types |
| Code generation | A fixed `@derive`, or a generator you run | Macros and build scripts |
| Unsafe code | Not allowed in packages you download | Allowed anywhere, marked `unsafe` |

### Ownership: the same rule, with less to write

Both compilers refuse to push to a list while a reference to its first item is in use, and both explain it well. The difference shows when a type holds a reference. This is complete in Blood:

```blood
struct Line { text: view str }
fn first(text: str) -> Line { Line { text: text[0..1] } }
```

Rust refuses the same shape until the lifetime has a name:

```rust
struct Line<'a> { text: &'a str }
fn first(text: &str) -> Line<'_> { Line { text: &text[0..1] } }
```

Blood works out where each view came from. The cost is that you sometimes can't see from a signature why a view is still alive, and have to read the error. Copies are visible in both, with `.clone()`.

The guarantee is not equal. Rust's checker has been tested for a decade. Blood says that its own [still accepts some unsafe programs](https://github.com/anomalyco/blood/blob/dev/.github/SECURITY.md).

### Services: what we would miss most

A Blood function says which services it uses, and the compiler refuses the call if it doesn't:

```blood
priv fn census() -> Vec<Entry> needs { ModulesState } fails { logos.Failure } { ... }
```

A test then provides another layer, and the code under test does not change:

```blood
provide { logos.Core.Memory, ModulesState.Stub, Registry.Three, Module.Live } { ... }
```

Rust can do this with a trait and a generic parameter, but somebody has to plan for it. The generated Rust client is a concrete type, so our Rust module has no such seam. It also means that in Blood you can read from a signature that a function can't reach the network or the clock. In Rust you have to read the body and everything it calls.

### Errors: the same idea, stricter by default

`fails` and `Result` both put errors in the signature, and both use `?`. Ignoring an error is refused in Blood, and a warning in Rust. A Blood function can list several error types, where Rust needs an enum or a boxed error. Rust's `Result` is an ordinary value, which makes it easier to store, collect and transform; Blood has `Result` too, and `try` converts to it.

### Bugs: Blood stops earlier, Rust tidies up better

Adding 10 to a `u8` of 250 stops a Blood release build with file and line. Rust printed 4, because release builds wrap unless you turn `overflow-checks` on.

After that, Rust has the better story in general. A panic unwinds, runs every `Drop` and poisons locks. A Blood trap skips `defer` and releases nothing. The Blood runtime does contain a trap at the C boundary, which saved our module where the Rust one aborted, but we had to release the held lock ourselves. In Rust, `catch_unwind` at the boundary would give containment and clean-up.

### Clean-up: explicit against automatic

Blood's `linear` types must be consumed, so a forgotten `close` does not compile, and closing can return an error. Rust closes files and frees locks for you, which is less to write, but `Drop` can't report a failure. We found Rust's way more convenient and Blood's more honest.

### What we missed from Rust

- **`dyn`, associated types and generic trait methods.** Blood points to enums and services instead. That was enough for this module.
- **Iterators.** There are comprehensions, `map` and `filter`, but no lazy chains. Our `summary` is a chain in Rust and three loops in Blood.
- **Macros.** We wrote a generator, which Rust's Logos SDK does too.
- **Imports.** Blood has none, so everything outside its prelude is written in full, such as `std.json.decode`.
- **A formatter, documentation and answers.** `cargo fmt`, docs.rs and years of questions have no equal in Blood yet.

### What we would take from Blood

- Services in signatures, and tests that replace them.
- Overflow checks in release builds.
- Unsafe code kept out of downloaded packages.

### Working in each

- **Speed of work:** Rust checks an edit in 0.1 s against Blood's 0.5 s. Blood builds from nothing in 2.8 s against 6.6 s, mostly because Rust compiles its dependencies.
- **Speed of code:** on our one JSON-heavy task, Blood was about twice as fast as idiomatic Rust. One task proves little.
- **Learning it:** somebody who knows Rust can read Blood at once. Writing it means unlearning `&`, and looking up the names in the standard library.
- **Safe maps:** Blood's default `Map` has a predictable hash, so untrusted keys need `std.SecureMap`. Rust's `HashMap` is safe by default.

### Which to choose

| Choose Rust when | Consider Blood when |
| --- | --- |
| People will depend on it | It is an experiment, or you can rewrite it |
| It handles keys, money or untrusted input | It mostly glues services together and needs many tests |
| You need libraries beyond HTTP, SQL and JSON | Its own packages cover what you need |
| It has to build unchanged in a year | You can follow breaking changes |

## Licence

Licensed under either of [Apache License, Version 2.0](LICENSE-APACHE-v2) or [MIT licence](LICENSE-MIT), at your option.
