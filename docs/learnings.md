# Learnings

From building `blood_census` with Blood 0.0.28 and logos-module-builder 0.4.0, in December 2026.

## About Blood

- **It works for this today.** A static library from `blood build --emit staticlib` links into a Logos plugin, and calls, events and errors cross both ways.
- **It has no mutable globals, and the module ABI needs some.** The host hands over callbacks and expects the module to remember them. That is why the SDK has a C++ shim, and why module state goes through `std.hot` boxes.
- **Services and layers suit modules well.** A dependency becomes a service, the real client and the test double are two layers of it, and the compiler lists what each function needs. This is the feature we would miss most in another language.
- **Errors are part of the signature.** `fails { logos.Failure }` maps directly to a Logos error reply.
- **Diagnostics are good.** They nearly always named the fix. That matters more than usual, because the language is too new for much example code, or for AI models to know it.
- **A trap does not unwind.** The embedding runtime contains it, which saves the module, but nothing is released: about 64 bytes leaked per trap in our test, and a lock that was held stays held. Our first version answered every later call with an error after one trap inside `with_state`. The shim now cleans up.
- **`blood test` can pass where `blood check` fails.** It accepted a derive that the checker refuses. Run both.
- **The compiler looks for LLVM on the machine.** Outside the Nix sandbox it tried the system's `libLLVM` and the build of the compiler failed. Keep the sandbox on.

## About Logos

- **Basecamp closes `package_manager` to other apps.** It holds the trusted keys, so only Basecamp and its own Package Manager may call it. `logosctl` has no such rule, so a module that works there can fail in Basecamp. We moved to `modules_state`.
- **Only three error codes are errors.** An object with any other `code` reaches the caller as a result. A C++ caller then reads a record full of zeros. The first run in Basecamp showed this; `logosctl` had not.
- **A missing symbol links and then fails to load** on Linux. The SDK links with `--no-undefined`, so that it fails at build time.
- **`modules_state` knows less about late modules.** Type, version and dependencies come from the list that the host sends at its start. A module installed after that has a name and a state only.
- **A LIDL field in a `.rep` file must not be called `modules`.** It hides the `modules()` accessor of the backend.
- **`LogosTable` needs an item model.** With a plain list it draws the right number of empty rows.
