cmake_minimum_required(VERSION 3.14)
project(BloodCensusPlugin LANGUAGES CXX)

include($ENV{LOGOS_MODULE_BUILDER_ROOT}/cmake/LogosModule.cmake)
logos_module(NAME blood_census)

# Staged by nix/mk-blood-module.nix.
include(blood-sdk/LogosBlood.cmake)
logos_blood_link(blood_census)
