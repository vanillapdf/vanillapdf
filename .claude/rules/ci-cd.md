# CI/CD and Release

## GitHub Actions Workflows

- `sanity-check.yml` - Fast per-PR build and test gate
- `nightly-check.yml` - Full platform matrix testing (Linux, Windows, macOS, Android)
- `coverage.yml` - Code coverage with Codecov
- `sanitizers.yml` - ASan, UBSan, and TSan checks (one workflow, 3 parallel jobs after shared vcpkg-setup)
- `fuzzing.yml` - Fuzz testing (builds `vanillapdf.fuzzer`)
- `fault-injection.yml` - Fault injection sweeps (builds `vanillapdf.faulttest` with `VANILLAPDF_ENABLE_FAULT_INJECTION`, runs `ctest -L fault_injection`, Windows Debug, weekly with a random sweep offset and on changes to the testing folders). Not a required check: it stays red while the bugs it found are open, and a new red run is a finding
- `codeql.yml` - Security analysis
- `scorecard.yml` - OpenSSF Scorecard supply-chain analysis
- `dependency-review.yml` - Dependency review on pull requests
- `conformance-check.yml` - PDF conformance validation
- `signature-interop-check.yml` - Digital signature interoperability checks
- `examples-integration.yml` - Integration testing of usage examples
- `validate-workflows.yml` - Lints/validates the workflow YAML files
- `build-nuget.yml` / `nightly-nuget.yml` - NuGet package building (release / nightly)
- `build-deb-package.yml` / `build-rpm-package.yml` - Distro package building
- `verify-homebrew-build.yml` - Builds with the Homebrew formula's dependencies and options and runs all tests (release gate, PRs touching `homebrew/**` or `cmake/**`, weekly)
- `github-pages.yml` - Documentation deployment
- `update-vcpkg.yml` / `create-vcpkg-pr.yml` - vcpkg updates (vanillapdf-bot)
- `update-homebrew.yml` - Homebrew formula PRs (vanillapdf-bot)
- `create-conan-pr.yml` - Conan Center PRs (vanillapdf-bot)
- `release.yml` / `github-release.yml` - Release automation (vanillapdf-bot)
- `backport.yml` - Auto-backport merged PRs to release branches

## Build Matrix

Windows 2022/2025 (x86/x64), Windows 11 (ARM64), Linux Ubuntu 22.04/24.04/26.04, Rocky 8/9/10, Fedora 44/45 (x64/ARM64), macOS 15/26 (x64/ARM64), macOS 27 (ARM64 only, runner label `xcode-27`), Android x86_64 (built and tested on emulator)

## Release Process

- `main` → development, `release/X.Y` → release branches, tags `vX.Y.Z`
- Major/Minor: create `release/X.Y` from `main`. Patch: work on existing `release/X.Y`

## Backporting

Add label `backport release/X.Y` to a PR **before merging**. On merge, `backport.yml` cherry-picks the squash commit onto `release/X.Y` and opens a backport PR automatically.

**Label lifecycle** (driven by `backport.yml` + `.github/scripts/backport.sh`):
- `backport release/X.Y` — request: backport this PR to that branch.
- `backported release/X.Y` — applied automatically when the backport PR **merges** (removes the `backport` label). Only fires when the head branch of the backport PR starts with `backport-` and its body contains ``Backport of #<original> to `release/X.Y` `` — keep that format so the automation runs.
- `backport-failed release/X.Y` — applied automatically when the auto cherry-pick **fails**. This is the queryable signal that a manual backport is owed.

**Find backports that still need attention:**
```bash
gh pr list --state all --label "backport-failed release/2.2"
```
The label is not auto-cleared, so remove it by hand once the manual backport is done (or as part of doing it).

**Manual backport** (when the auto cherry-pick conflicts — common when the release branch predates a feature the PR was built on):
```bash
git fetch origin
git checkout -b backport-<PR>-to-release-2.2 origin/release/2.2
git cherry-pick -x <squash-merge-commit-of-original-PR>   # resolve conflicts
# Drop parts that don't belong on the older branch (e.g. code for features not on release/X.Y).
git push origin backport-<PR>-to-release-2.2
gh pr create --base release/2.2 \
  --title "<original title> (backport #<PR> to release/2.2)" \
  --body-file <body>   # body must start with: Backport of #<PR> to `release/2.2`.
```
Use the same branch name, title and body as `backport.sh`:
- The branch name `backport-<PR>-to-release-X.Y` makes `backport.yml` swap the labels when the backport PR merges. A branch named `backport/…` does not, so the labels must then be changed by hand.
- The title keeps the original Conventional Commits title first, so it passes the PR title lint.
Build and run the affected tests against the release branch before opening the PR — release branches diverge from `main`.

**When creating a new `release/X.Y` branch**, also create its three labels (`backport release/X.Y`, `backported release/X.Y`, `backport-failed release/X.Y`) — they are created manually, and `backport.sh` applies `backport-failed` with a bare `gh` call that assumes the label exists.

**Retiring a release line (EOL):** when a `release/X.Y` line is no longer supported, prune only the *actionable* labels and keep the historical one.
- **Delete** `backport release/X.Y` (a request trigger — no meaning once the line is dead) and `backport-failed release/X.Y` (an action-needed signal — moot for an EOL line).
- **Keep `backported release/X.Y` forever** — it is the historical record of what shipped where.
- **Leave the `release/X.Y` branch in place** — the `deletion` rule in the "Protect release branches" ruleset blocks removal anyway, and the branch is harmless history.

The `backported release/X.Y` label is the fast filter, but it is not the system of record: every backport also lands as a PR whose title ends with `(backport #<original> to release/X.Y)` (body ``Backport of #<original> to `release/X.Y` ``) plus a commit on the release branch, so the full trail survives even a label deletion:
```bash
gh pr list --state all --base release/2.3 --search "backport in:title"   # reconstruct a line's history without the label
```
Backports to `release/2.2` and older used the title format `[Backport release/X.Y] <original title> (#<original>)`.
Note: **deleting a label erases it from every PR it was on, and recreating the label does not restore those associations** — so never delete `backported release/X.Y`.

## Homebrew

Formula template in `homebrew/vanillapdf.rb.in` (the concrete `.rb` is generated at release time). Releases auto-PR to `Homebrew/homebrew-core` via `update-homebrew.yml`.
