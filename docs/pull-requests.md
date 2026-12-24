# Pull requests

- Follow [the pull request template](../.github/pull_request_template.md) and,
  for AI-assisted work, [AI_POLICY.md](../AI_POLICY.md).
- Every pull request to `main` needs exactly one label, `semver:minor` or
  `semver:patch`, set on the pull request (rules in [versioning.md](versioning.md)).
  Merging tags `main` with the next version.
  - `semver:minor`: a consumer (MuseScore Studio, Audacity) may need changes to
    take it, e.g. a changed or removed interface, function, signal, QML type or
    property, CMake option; changed behavior consumers rely on; new API for consumers.
  - `semver:patch`: consumers need no changes: fixes, internal refactoring, tests,
    docs, CI.
  - If in doubt, `semver:minor`.
- When you open a pull request: set the label (`gh pr create --label semver:...`,
  or `gh pr edit --add-label` if the PR already exists) and add a `## Version`
  section to the description with one sentence on why you chose it. For
  `semver:minor`, also add a `## Migration` section: what a consumer has to change,
  or "None". If you can't set labels (no write access), say which label you
  propose in the `## Version` section.
