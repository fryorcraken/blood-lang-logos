# Working on this repository

- In a Claude cloud session, before any Nix command, run `ca-session-start` in this repository if it is installed (`command -v ca-session-start`), with a 10-minute timeout. Do it once per session.
- Nix builds need the sandbox: `export NIX_CONFIG="sandbox = true"`. Without it Blood picks up the machine's LLVM and fails.
- Blood code: run `blood check`, `blood test` and `blood lint` in the root and in `sdk/gen`, which is a workspace of its own. `blood test` alone accepts some code that `blood check` refuses.
- `modules/census/blood/contract.blood` is generated. Change the `.lidl` or `sdk/gen`, then run `nix run .#generate`.
- Test a module in Basecamp too (`nix run .#ui-tests`), not only with `logosctl`: their access rules differ.
