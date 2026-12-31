# `mkLogosModule` for a module written in Blood. Takes its arguments, and:
#   bloodSrc     the Blood workspace that holds the module's package
#   bloodPackage that package's directory in the workspace
# The module needs `codegen.lidl` in its metadata.json, and a CMakeLists.txt that calls
# `logos_blood_link`. Its `contract.blood` must be the one that the contract generates.
{ nixpkgs, logos-module-builder, blood-nix, logos-lidl }:
{ bloodSrc, bloodPackage, src, configFile, flakeInputs, ... }@args:
let
  inherit (nixpkgs) lib;
  config = builtins.fromJSON (builtins.readFile configFile);
  sdk = ../sdk;

  forSystem = system:
    let
      pkgs = nixpkgs.legacyPackages.${system};
      build = blood-nix.lib.${system}.buildBloodPackage;
      lidl = logos-lidl.packages.${system}.default;

      generator = build {
        pname = "logos_gen";
        version = "0.1.0";
        src = sdk + "/gen";
        doLint = true;
      };

      dependencies = map
        (name: "${flakeInputs.${name}.packages.${system}.lidl}/${name}.lidl")
        config.dependencies;

      # The package's generated half, from its contract and those of its dependencies.
      contract = pkgs.runCommand "${config.name}-contract.blood" { nativeBuildInputs = [ lidl generator ]; } ''
        lidl json --identity ${src}/${config.codegen.lidl} > module.json
        lidl fmt ${src}/${config.codegen.lidl} > module.lidl
        i=0
        for d in ${toString dependencies}; do
          lidl json --identity "$d" > "dep$((i++)).json"
        done
        logos_gen module.json module.lidl $(ls dep*.json 2>/dev/null | sort -V) > $out
      '';

      library = build {
        pname = config.name;
        version = config.version;
        src = bloodSrc;
        entry = bloodPackage;
        doLint = true;
        emit = "staticlib";
        postPatch = ''
          diff -u ${bloodPackage}/contract.blood ${contract} || {
            echo "${bloodPackage}/contract.blood is out of date. The new one is ${contract}" >&2
            exit 1
          }
        '';
      };
    in
    { inherit contract library; };

  parts = lib.genAttrs [ "x86_64-linux" "aarch64-linux" "aarch64-darwin" ] forSystem;

  # The module, with the library for one system staged beside its source.
  moduleFor = system: logos-module-builder.lib.mkLogosModule
    (removeAttrs args [ "bloodSrc" "bloodPackage" ] // {
      preConfigure = ''
        mkdir -p lib blood-sdk
        cp ${parts.${system}.library}/lib/lib${config.name}.a lib/
        cp ${sdk}/shim/* blood-sdk/
        ${args.preConfigure or ""}
      '';
    });
  modules = lib.genAttrs (lib.attrNames parts) moduleFor;
in
modules.x86_64-linux // {
  packages = lib.mapAttrs
    (system: module: module.packages.${system} // { inherit (parts.${system}) contract library; })
    modules;
}
