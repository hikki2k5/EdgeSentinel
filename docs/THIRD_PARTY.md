# Third-party dependencies

## GoogleTest

- Version: upstream release tag `v1.15.2`
- Resolved commit: `b514bdc898e2951020cbdca1304b75f5950d1f59`
- Source: <https://github.com/google/googletest>
- License: BSD 3-Clause (`LICENSE` in the upstream release)
- License SHA-256: `9702de7e4117a8e2b20dafab11ffda58c198aede066406496bef670d40a22138`
- Use: test targets only, acquired by CMake `FetchContent`; not linked into production targets

The tag is explicitly pinned in `CMakeLists.txt`. A future dependency update must review the
upstream release and license before changing that pin.

## GitHub Actions checkout

CI uses `actions/checkout` v4.2.2 pinned to commit
`11bd71901bbe5b1630ceea73d27597364c9af683`. It is CI infrastructure, not a shipped dependency.
