# Pixi environments

`linux/` is the default development environment (see CLAUDE.md, "Build system"). The others exist for the checks of
`script/ci_local.sh` (see `claude_notes/local_ci.md`) and for running the same builds by hand. Each is the default
manifest with the changes marked `CHANGED` in its `pixi.toml`; if you change `linux/pixi.toml`, carry the change over.

| Directory | Purpose | Locked |
|---|---|---|
| `linux/` | Default: gcc from conda's `compilers`, current Boost, python >= 3.13, clang-format and clang-tidy 22 | yes |
| `gcc14/` | The minimums: gcc 14, Boost 1.84, python 3.13 | yes |
| `newest/` | The canary: gcc 16, and the newest Boost, python, numpy and nanobind from conda-forge. A failure here is a finding to look at, not a broken tree | no, on purpose (`pixi update` before each use; the CI script does it) |
| `asan/` | AddressSanitizer and UndefinedBehaviorSanitizer builds (`--enable-sanitizers`), with conda's gcc 15 compiler activation | yes |
| `clang/` | The clang 22 build, using conda gcc's libstdc++ | yes |
| `gcc16/` | gcc 16, where `md` is `std::mdspan` (framework's compiler; `framework_prototype_plan.md` P0) | yes |
| `clang16/` | clang 22 with gcc 16's libstdc++ (`std::mdspan`), and clang-tidy against it | yes |

Use one by hand with `pixi run --manifest-path env/gcc14/pixi.toml <command>` (the environment is created under the
directory of the manifest, in `.pixi/`; that is ignored by git). To refresh a lock: `pixi lock --manifest-path
env/<name>/pixi.toml`.

The scratch build directories next to the repository (`cxx-python-skeleton-build/build`, `build-gcc14`, `build-newest`,
`build-rpath`) have their own, older copies of these manifests; they are disposable and don't have to match.
