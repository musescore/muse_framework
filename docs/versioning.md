# Versioning

Muse Framework is versioned with [semantic versioning](https://semver.org/) tags
`vMAJOR.MINOR.PATCH`. The first version, `v0.1.0`, is the commit on `main` that the
release workflow first runs on; earlier commits have no version. From then on, every
commit on `main` gets one (rarely, [two share one](#releases)): when a pull request
is merged, the [release workflow](../.github/workflows/release.yml) tags the merge
commit and publishes a GitHub release with the list of changes. Nobody tags by hand.

The framework has no stable public API yet, so the major version stays `0`.
Changes that require changes in the consumers bump the minor version.

A consumer is a project that includes the framework, such as MuseScore Studio or
Audacity (both as the `muse/` submodule).

## Labels

Every pull request to `main` has exactly one of these labels before it is merged.
The [label check](../.github/workflows/check_semver_label.yml) fails without it.

| Label | Bump | When |
|---|---|---|
| `semver:minor` | `0.4.2` → `0.5.0` | A consumer may need changes to take this version: a changed or removed interface, class, function, signal, QML type or property, CMake option or target; changed behavior a consumer relies on; a new module or a new API that consumers are meant to use |
| `semver:patch` | `0.4.2` → `0.4.3` | Consumers need no changes: bug fixes, internal refactoring, tests, docs, CI, code style |

If in doubt, pick `semver:minor`. Say why you picked the label in one sentence in the
`## Version` section of the description (see the pull request template).

A `semver:minor` pull request has a `## Migration` section in its description: what
a consumer has to change to take it (for example "replace `CommandState(bool)` with
`CommandState(make_ret(cond))`"), or "None" for a new API that needs no changes in
the consumers. The label check fails without the section.

Labels are set on the pull request, not on the issue. Contributors without write
access can't set labels; the reviewer sets one before merging.

## Releases

- The release workflow runs on every push to `main`. It tags each new first-parent
  commit since the last tag, in order: the bump comes from the label of the pull
  request that the commit belongs to, `semver:patch` if there is none.
- Two pull requests can share a version. GitHub does not let the workflow create a
  release on a commit with an outdated version of a file in `.github/workflows/`, so
  if a pull request that changes such a file is merged before the previous merge is
  released, both go into one version, a minor one if either is `semver:minor`.
- The GitHub release lists the merged pull request and links to the full diff
  since the previous version; a `semver:minor` release also carries the pull
  request's Migration section. The releases page is the changelog.
- A commit without a pull request or without a label gets a patch version and a
  warning in the workflow log. Merges into `main` go through pull requests, and
  the label check is meant to be a required check, so this should not happen.
- Tags are never moved or deleted.

## Using a version in a consumer

MuseScore Studio and Audacity include the framework as the `muse/` submodule.

- `git -C muse describe --tags` tells which version a consumer uses.
- To move a consumer to a newer framework, update the submodule to a tag and read the
  `semver:minor` releases in between: their Migration sections say what to change.
