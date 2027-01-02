# AGENTS.md

Muse Framework (MF) is the shared C++/Qt 6 framework used by MuseScore Studio
(`musescore/MuseScore`) and Audacity (`audacity/audacity`). Both include it as
the `muse/` git submodule; they are its consumers. A change here affects every
consumer.

Before contributing with AI assistance, read [AI_POLICY.md](AI_POLICY.md).

## Always

- Before each commit, format the C++ files you created or changed
  ([docs/codestyle.md](docs/codestyle.md)).
- Every pull request to `main` gets one `semver:minor` or `semver:patch` label,
  with the reason in the description ([docs/pull-requests.md](docs/pull-requests.md)).

## Docs

Open only what the task needs.

| Doc | Read when |
|---|---|
| [docs/layout.md](docs/layout.md) | looking for code, adding a module or a script |
| [docs/build.md](docs/build.md) | building, running unit tests |
| [docs/codestyle.md](docs/codestyle.md) | writing or formatting C++ |
| [docs/pull-requests.md](docs/pull-requests.md) | opening a pull request |
| [docs/versioning.md](docs/versioning.md) | versions, releases, updating a consumer |
| `framework/<module>/README.md` | changing that module |

When you add a doc to `docs/`, add a row here.
