# Code style

- Coding rules: [dev-docs CodeGuidelines](https://github.com/musescore/dev-docs/blob/main/CodeGuidelines.md).
- Formatting: uncrustify 0.74 with `tools/codestyle/uncrustify_muse.cfg`
  (`code_width = 140`). The pinned uncrustify is fetched from `muse_deps`.
  - one file: `cmake -P tools/codestyle/format_file.cmake <file>`
  - a directory: `cmake -P tools/codestyle/format_dir.cmake <dir>`
  - CI check: `cmake -P buildscripts/ci/checkcodestyle/checkcodestyle.cmake ./framework/`
    (formats in place, then fails if `git diff` is not empty).

## Before each commit

Format every `.h/.hpp/.cpp/.mm` file you created or changed with `format_file.cmake`
(one file per call), then stage it again. Skip files under a directory that
contains a `.untidy` file. In a consumer that includes the framework as `muse/`,
run `cmake -P muse/tools/codestyle/format_file.cmake <file>` from the consumer's
root, for files under `src/` and `muse/`.

In Claude Code, `.claude/settings.json` registers
`tools/agents/hooks/dispatch.cmake` before Bash commands. Before a `git commit`
it formats the staged C++ files and stages them again, and, if the same command
runs `git add` or `git commit -a`, the files that command is about to stage;
other changed files stay as they are. It works only in the repository being
committed to. It refuses the commit if a
staged file needs formatting but also has unstaged changes. If the hook itself
fails (no cmake, no network to fetch uncrustify), the commit goes ahead and the
codestyle CI check catches what is left. Consumers that include the framework as
`muse/` register the same dispatcher. Its tests: `bash tools/agents/tests/hooks_test.sh`.
