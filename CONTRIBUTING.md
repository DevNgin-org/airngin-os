# Contributing

Start with the [build guide](docs/BUILD.md) and [runtime contract](docs/RUNTIME.md). Keep a change focused. Include a test that would fail without the change, document public behavior and update the changelog. Keep GPIO access in the port, avoid heap growth in periodic callbacks and document queue or flash costs.

1. Work on a branch in a private development checkout until release approval.
2. Run sh tests/channels.sh and build the affected profiles. Use clang-format 18 with the root style for owned C/C++ sources. Do not reformat vendored cJSON.
3. Include compiler, board, SDK, profile and actual test results in your pull request. Mark untested hardware clearly.
4. Remove device identifiers, passwords, production binaries, serial dumps and build directories. Run the clean archive check in [release preparation](docs/RELEASE.md).
5. Report sensitive findings through the [security policy](SECURITY.md).

Submit only material you are authorized to distribute. Contributions are subject to the [Apache License 2.0](LICENSE).
