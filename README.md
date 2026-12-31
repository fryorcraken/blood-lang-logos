# Blood on Logos

An experiment: building [Logos](https://logos.co) modules in [Blood](https://github.com/anomalyco/blood), the systems language from the OpenCode team.

It asked three questions:

1. **Can a Logos core module be written in Blood, and call another core module?** Yes. [`blood_census`](modules/census) reads the official `modules_state` module, listens to its events and emits its own. A [QML and C++ app](modules/census-ui) shows the result in Basecamp.
2. **What would a Blood SDK for Logos look like?** Like [`sdk/`](sdk/README.md): a C++ shim, a small library, and a generator that turns contracts into typed Blood.
3. **How does Blood compare with Rust for this job?** See [Blood against Rust](docs/blood-vs-rust.md). What we learnt on the way is in [Learnings](docs/learnings.md).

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

## Licence

Licensed under either of [Apache License, Version 2.0](LICENSE-APACHE-v2) or [MIT licence](LICENSE-MIT), at your option.
