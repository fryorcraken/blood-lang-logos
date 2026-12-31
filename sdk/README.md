# The Blood SDK for Logos

You write a contract and one layer. The rest is generated or in this directory.

```blood
/// The module's own code: `Module` and `ModulesState` come from the generated contract.blood.
pub layer Module.Live: Module needs { logos.Core, ModulesState } {
    fn count() -> u64 fails { logos.Failure } {
        ModulesState.list_modules()?.modules.len()
    }
    fn ready() fails { logos.Failure } { logos.Core.watch("modules_state", "module_state_changed")? }
    fn on_event(event: logos.Event) fails { logos.Failure } {
        emit_changed(event.args.get<str>(0)?)
    }
}
```

## The parts

| Part | What it does |
| --- | --- |
| `gen/` | Turns the contract (`.lidl`) of the module and of each dependency into one `contract.blood`: record types, the `Module` service to implement, a typed service per dependency, `emit_<event>` functions, and the dispatcher. It reads the JSON of the official `lidl` tool, so it has no parser of its own |
| `logos.blood` | What modules use: `Core` (events, log, caller, data directory), `with_state`, `Failure`, `Event`, `Blob` for `bstr` and `Outcome` for `result` |
| `shim/` | C++ that exports the module C ABI and keeps what has to outlive a call: clients, subscriptions, the emit callback and the state |

## Start a module

1. Copy `modules/census`, and change the names in `metadata.json`, `CMakeLists.txt`, the `.lidl` file and `blood/package.blood`.
2. Add it to `workspace.blood`, and to `flake.nix` with `mkBloodModule`. Each dependency is a flake input with the dependency's name.
3. Build its `contract` output and copy the result to `blood/contract.blood`. The build fails if that file is out of date.
4. Write `layer Module.Live`.

## Test it

A test runs the whole module with no Logos host. Each dependency has a `.Stub` layer that fails every call; your own layer answers the ones you need, and `..` leaves the rest to the stub:

```blood
priv layer Registry.Empty: ModulesState needs { ModulesState } {
    fn list_modules() -> ModulesState.ModuleListing fails { logos.Failure } { ... }
    ..
}

test "an empty system" {
    provide { logos.Core.Memory, ModulesState.Stub, Registry.Empty, Module.Live } { ... }
}
```

## State

Blood has no mutable globals, so state goes through `logos.with_state<State, R> { mut s => ... }`. It starts at the type's default and other threads wait for it. You can't call another module inside it.

## When something fails

- `fail logos.Failure { ... }` becomes an error for the caller. The protocol only knows `unknown_method`, `invalid_args` and `dispatch_failed`; any other code is sent as `dispatch_failed` with the code in the message, because callers would take it for a result.
- A trap (index out of bounds, overflow, division by zero) ends the call and not the process. The caller gets the message with file and line. If it came inside `with_state`, the state starts over.

## Not there yet

- Calls are synchronous and use the protocol's default timeout.
- Events of dependencies arrive untyped, in `on_event`.
- `optional_depends`, interface dependencies and asynchronous unloading are not supported.
- Only x86-64 Linux has been built and run. The Nix files name ARM Linux and macOS too, untested.
