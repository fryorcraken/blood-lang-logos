{
  description = "Logos modules written in Blood, and the SDK they share";

  inputs = {
    logos-module-builder.url = "github:logos-co/logos-module-builder/0.4.0";
    nixpkgs.follows = "logos-module-builder/nixpkgs";
    modules_state.url = "github:logos-co/logos-modules-state-module";
    blood-nix.url = "github:grisetio/blood-nix";
    # The builder locks an older one, without the `lidl` command.
    logos-lidl.url = "github:logos-co/logos-lidl";
  };

  outputs = inputs@{ self, nixpkgs, logos-module-builder, blood-nix, logos-lidl, ... }:
    let
      inherit (nixpkgs) lib;
      mkBloodModule = import ./nix/mk-blood-module.nix { inherit nixpkgs logos-module-builder blood-nix logos-lidl; };

      blood_census = mkBloodModule {
        src = ./modules/census;
        configFile = ./modules/census/metadata.json;
        flakeInputs = inputs;
        bloodSrc = lib.fileset.toSource {
          root = ./.;
          fileset = lib.fileset.unions [ ./workspace.blood ./sdk ./modules/census/blood ];
        };
        bloodPackage = "modules/census/blood";
      };

      blood_census_ui = logos-module-builder.lib.mkLogosQmlModule {
        src = ./modules/census-ui;
        configFile = ./modules/census-ui/metadata.json;
        # A flake input is what a dependency usually is, so it needs a source too.
        flakeInputs = inputs // { blood_census = blood_census // { inherit (self) outPath; }; };
      };
    in
    {
      lib = { inherit mkBloodModule; };

      packages = lib.mapAttrs
        (system: census: {
          default = census.default;
          census = census.default;
          census-lgx = census.lgx;
          census-library = census.library;
          census-contract = census.contract;
          census-ui = blood_census_ui.packages.${system}.default;
          census-ui-lgx = blood_census_ui.packages.${system}.lgx;
          census-ui-install = blood_census_ui.packages.${system}.install;
        })
        blood_census.packages;

      # `nix run` opens the UI module in Basecamp.
      apps = lib.genAttrs (lib.attrNames blood_census.packages) (system: blood_census_ui.apps.${system});
    };
}
