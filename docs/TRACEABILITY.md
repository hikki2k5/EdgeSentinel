# Requirements traceability

| Requirement | Implementation | Tests/checks | Evidence | Status |
|---|---|---|---|---|
| P1-01: project skeleton and CMake targets | `CMakeLists.txt`, `include/`, `src/`, `apps/`, repository directories | Clean WSL2 configure/build of all six build presets | `evidence/2026-12-04-m0/wsl-verification.txt` | PASS |
| P1-01: core builds without ORT/Qt | `edge_core` has only standard-library dependencies | dev, release, sanitizer, edge, and ARM64 builds; native dependency inspection | `evidence/2026-12-04-m0/wsl-verification.txt` | PASS |
| P1-01: GoogleTest and deterministic fixtures | `tests/unit/config_test.cpp`, `tests/fixtures/minimal.conf` | 9 tests in each of dev, release, ASan+UBSan, and TSan | `evidence/2026-12-04-m0/wsl-verification.txt` | PASS (36/36) |
| P1-01: minimal config parser | `include/edgesentinel/config.hpp`, `src/core/config.cpp` | defaults, fixture, unknown, duplicate, malformed, numeric bounds, loopback, input-size and missing-file tests | `evidence/2026-12-04-m0/wsl-verification.txt` | PASS |
| P1-01: presets and verification entry point | `CMakePresets.json`, `scripts/verify.sh` | dev/release/ASan+UBSan/TSan entry point plus edge/ARM64 builds | `evidence/2026-12-04-m0/wsl-verification.txt` | PASS |
| P1-01: formatting/lint and Python lock | `.clang-format`, `.clang-tidy`, `.editorconfig`, `python/requirements-dev.lock` | clang-format 18.1.3 check; clang-tidy executed | `evidence/2026-12-04-m0/wsl-verification.txt` | PASS |
| P1-01: Linux CI | `.github/workflows/ci.yml` | Linux core and separate sanitizer jobs defined; equivalent WSL commands passed locally | `evidence/2026-12-04-m0/wsl-verification.txt` | PASS (definition); external run NOT RUN |
| P1-01: reproducible instructions | `README.md`, `docs/KNOWN_LIMITATIONS.md` | README dev configure/build/CTest from isolated clean-source copy | `evidence/2026-12-04-m0/wsl-verification.txt` | PASS |

M1–M10 requirements and T01–T15 remain TODO and are not represented as passing M0 tests. The ARM64
compile/QEMU checks above validate only the M0 scaffold, not the M8/P2-04 acceptance gate.

