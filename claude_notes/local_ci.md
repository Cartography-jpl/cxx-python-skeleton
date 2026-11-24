# Local CI instead of GitHub Actions (cxx-python-skeleton and geocal)

Written 2026-11-09. Status: decided; `script/ci_local.sh` written the same day (see "Status of the script" at the end).

## Decision

For repositories we own and manage ourselves, **cxx-python-skeleton** and **geocal** (`geocal-repo`), CI is a local
script that the maintainer runs when they decide a run is needed. We don't set up GitHub Actions with a self-hosted
runner for these.

**framework** is out of scope: it already has CI that is managed separately.

## What is available on github.jpl.nasa.gov (checked 2026-11-09)

- The server is GitHub Enterprise Server 3.19.7.
- `Cartography/cxx-python-skeleton` has no CI: no workflow files, no Actions workflows, no self-hosted runners, no
  webhooks (so no external CI such as Jenkins), and no commit statuses or check runs. geocal has no `.github/` either,
  and none of the 40 Cartography repositories has an Actions workflow.
- Actions is enabled for the repository with `allowed_actions: local_only`, so a workflow can only use actions that
  are on this server. The server has a copy of the standard `actions/*` repositories (`checkout`, `cache`,
  `upload-artifact`, `setup-python`, ...), but not `prefix-dev/setup-pixi`.
- Enterprise Server has no GitHub-hosted runners, so any job would need a self-hosted runner. Org-level runners
  couldn't be listed: that needs the `admin:org` scope.
- `gh` is installed in the scratch pixi environment (`/home/smyth/Local/cxx-python-skeleton-build/build-pixi`) and
  logged in to `github.jpl.nasa.gov` as `smyth`. The login is in `~/.config/gh/hosts.yml`.

## Why not a self-hosted runner

A runner on rifle would work: RHEL 8.10 is supported, the runner's dependencies are installed, and github.com is
reachable for the download. Setting it up means a registration token, unpacking the runner, `config.sh`, and running
it as a service (a system service needs sudo; a systemd user unit needs `loginctl enable-linger`).

What a runner gives you over a local script:

- Every push is tested automatically, including pushes by other people.
- Results show on GitHub as checks on commits and PRs, and a check can be required before merging.

For a repository with one maintainer, where the runner would be on the maintainer's own machine anyway, those
advantages are small. The costs:

- A service that runs all the time on a lab machine, which may need IT or sysadmin approval.
- The runner executes workflow code with the maintainer's account on rifle. The repository's visibility is "public",
  meaning visible to everyone on JPL's GitHub, so this needs care (no runs on fork PRs, no `pull_request_target`).
- Runs are triggered by GitHub events rather than when the maintainer decides a run is needed.

A local script started by hand covers the useful parts (a clean build of a given commit, several configurations, kept
logs) without these costs. If a visible check on GitHub is wanted, the script can post a commit status through `gh`
(see "Optional" below), so that is possible without a runner too.

## What the local script does

`script/ci_local.sh [ref] [config ...]`, possibly with a `make ci-local` wrapper:

1. **Clean checkout.** Clone the repository at `ref` (default `HEAD`) into a new run directory. This tests what is
   committed, not the working tree or an old build directory, so it catches files missing from `Makefile.am`, files
   not added to git, and stale generated files. An option tests the staged but uncommitted changes instead (for
   example `git stash create` gives a commit to clone). That matches the workflow here: changes are staged, then the
   maintainer reviews and commits.
2. **Environment.** Use the pixi environment from `env/linux/pixi.toml`, either a fresh one per run (this checks that
   the declared dependencies are enough) or a cached one reused while `pixi.lock` doesn't change (faster).
3. **Configurations.** Each configuration is its own build directory. They run in parallel (rifle has 40 cores), with
   a limit on how many run at once. For cxx-python-skeleton:
   - `default`: `./configure`, `make`, `make check`, `make install`, `make installcheck`
   - `no-python`: `--without-python-bindings`, `make check`
   - `no-serialization`: `--without-boost-serialization`, `make check`
   - `cmake`: the reference CMake build and its tests
   - `style`: `make format-check` and `make lint`
   - `distcheck`: `make distcheck` (slow, so optional)
4. **Output.** One log per configuration in the run directory, and a pass/fail table at the end with the path to
   each failing log. Exit status 0 only if everything passed. The script can run in the background (`nohup`) and be
   checked later.
5. **Location.** Run directories go on `/home` (for example `~/ci-runs/<repo>/<date>-<sha>/`), not on `/ldata`, which
   is 94% full. Old runs are cleaned up by count or age.

**Optional:** after a run, post the result to GitHub as a commit status:
`gh api repos/Cartography/<repo>/statuses/<sha> -f state=success|failure -f context=rifle-local -f description=...`.
This only works for commits that have been pushed.

## geocal

The same script is used for geocal, with a geocal list of configurations. geocal has more `configure` options than
the skeleton (for example ISIS and Copernicus data, `--without-boost-serialization`, `--without-documentation`), and
its test data and build times are larger. Keep the repository-specific parts (the list of configurations and their
`configure` flags, pixi manifest path, data paths) in a small configuration section or file, so that the rest of the
script is the same in both repositories. geocal may also need data directories that a clean checkout doesn't have;
these get passed in through the environment.

## Implementation plan

1. Write `script/ci_local.sh` in cxx-python-skeleton: clean checkout of a ref, one configuration (`default`), log
   and summary. Check that a clean `HEAD` passes and that a deliberately broken commit is reported as failing.
2. Add the other configurations, running in parallel with a limit on how many run at once.
3. Add the "test staged changes" option and the pixi environment options (fresh or cached).
4. Add the cleanup of old run directories and, optionally, posting the commit status through `gh`.
5. Document it in `CLAUDE.md` (Tests section) and in the README.
6. Copy it to geocal with geocal's configurations; add it to the "Notes for geocal" table in §0 of
   `implementation_plan.md`.

## Status of the script (2026-11-09, written on frenchpeas, to be tried on rifle)

`script/ci_local.sh` exists, with the pixi environments under `env/` (`env/README.md`): `linux` (default), `gcc14`
(the minimums), `newest` (the canary, unlocked), `asan`, `clang`. Run `script/ci_local.sh --list` for the
configurations: `default`, `style`, `generated` (`./bootstrap` changes nothing: catches a stale `configure`),
`no-python`, `no-serialization`, `no-stdtrace`, `minimums`, `newest` (canary: reported, doesn't fail the run), `asan`,
`clang`, `cmake`, and the optional `distcheck`. Options: `--ref`, `--staged` (the staged changes, from a tree
written with `git write-tree`), `-j`, `--fresh-env`, `--no-update`, `--status` (commit status through `gh`, untested),
`--keep`.

**Things that may need updating on rifle (written from frenchpeas; have claude there look):**
- `CI_HOME` defaults to `$HOME/ci-runs/cxx-python-skeleton`; the notes say runs go on `/home`, not `/ldata` (94% full).
  Check free space and `nproc` (40 on rifle): the make `-j` per configuration is `nproc / -j`, so `-j 4` gives 10.
- The repository root is found from the script's own location, so it works from `/home/smyth/Local/cxx-python-skeleton`.
- RHEL 8.10 has bash 4.4 (the script needs `wait -n`, 4.3) and may not have `sha256sum`/`git archive`/`nproc` in the
  same places; `pixi` and `gh` have to be on `PATH` (`gh` is in the scratch pixi environment, logged in to
  `github.jpl.nasa.gov` as `smyth`; `--status` sets `GH_HOST` itself).
- The conda environments are solved for linux-64 and need conda-forge reachable from rifle (proxy settings).
- The `clang` configuration makes the Blitz shim itself; `lint` uses `env/linux` (clang-tools 22 and clang-22).
- The scratch builds on rifle are under `/home/smyth/Local/cxx-python-skeleton-build/`; the script doesn't use them.
- `GITHUB_REPO` is `Cartography/cxx-python-skeleton`, `GITHUB_HOST` `github.jpl.nasa.gov`.

geocal gets a copy with its own "Configuration" section at the top of the script (names, environments, commands,
data paths).

**Tried on frenchpeas (12 cores), `--staged`, `-j 4`:** all eleven default configurations pass, 10 minutes in all
(the slowest, `asan`, 10 minutes; `style` 6; the others 2 to 6). A deliberately stale `configure` makes `generated`
fail and the script exit 1. Found and fixed while trying it:
- a run with `--enable-werror` made `make lint` fail: `-Werror` in the compile commands turns clang's "unknown
  warning option" for the gcc-only flags into errors. `script/make_compile_commands.py` drops `-Werror` now;
- the configurations shared one source tree, and an automake rebuild rule in one of them rewrote `configure` and
  `Makefile.in` under another (a failed link). Each configuration now has its own copy of the source, and the
  generated files get newer timestamps than their inputs after `git archive` (which gives every file the commit time).
Not tried: `--status` (needs a pushed commit), `--fresh-env`. `distcheck` passes since 2026-11-23: the
tarball had lacked the python package, its tests, the golden archives, the binding headers and `py.typed`;
`make install` now installs the python package from a copy in the build directory (the source tree is read
only in `distcheck`) and under `DESTDIR` when it is set, and `make uninstall` removes it.
