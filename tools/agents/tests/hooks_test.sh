#!/usr/bin/env bash
# Tests of the commit gate, the way Claude Code runs it: takes the hook command
# from .claude/settings.json and feeds it the hook input on stdin. Runs in Git
# Bash on Windows as well.
#
#   bash tools/agents/tests/hooks_test.sh
set -u
mf=$(cd "$(dirname "$0")/../../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "${tmp:?}"' EXIT
fails=0
# Set in a git hook, for example: the tests must not touch the caller's repository
unset $(git rev-parse --local-env-vars)

native() { if command -v cygpath >/dev/null 2>&1; then cygpath -w "$1"; else printf '%s' "$1"; fi; }
json_str() { printf '%s' "$1" | sed -e 's/\\/\\\\/g' -e 's/"/\\"/g' | awk 'NR > 1 { printf "\\n" } { printf "%s", $0 }'; }

# The command string of the only hook in settings.json, JSON-unescaped
hook=$(sed -n 's/^ *"command": "\(.*\)",$/\1/p' "$mf/.claude/settings.json" | sed -e 's/\\"/"/g' -e 's/\\\\/\\/g')
[ -n "$hook" ] || { echo "no hook command in settings.json"; exit 1; }

# run <cwd> <command>: prints stdout+stderr of the hook, returns its exit code;
# the output is also kept for check() to show. A hook that fails or refuses the
# command fails the next check(), unless run() is in a subshell.
unexpected=0
run() {
    printf '{"hook_event_name":"PreToolUse","tool_name":"Bash","cwd":"%s","tool_input":{"command":"%s"}}' \
        "$(json_str "$(native "$1")")" "$(json_str "$2")" \
        | CLAUDE_PROJECT_DIR=$(native "${project:-$mf}") bash -c "$hook" > "$tmp/out" 2>&1
    local rc=$?
    cat "$tmp/out"
    if [ $rc -ne 0 ] || grep -q '"deny"' "$tmp/out"; then unexpected=1; else unexpected=0; fi
    return $rc
}
check() {
    if [ "$2" = "$3" ] && [ $unexpected -eq 0 ]; then echo "ok   $1"; return; fi
    echo "FAIL $1: want [$3], got [$2]"; [ $unexpected -eq 0 ] || echo "     the hook failed or refused the command"
    sed 's/^/     | /' "$tmp/out"; fails=$((fails + 1))
}

BAD='int f( int a ){return a;}'
GOOD='int f(int a) { return a; }'

# A consumer: C++ in src/ is checked, the rest is not
new_repo() {
    rm -rf "${tmp:?}/app"; mkdir -p "$tmp/app/src/x" "$tmp/app/other"; cd "$tmp/app" || exit 1
    git init -q .; git config user.email t@example.com; git config user.name t; git config core.autocrlf false
    git commit -q --allow-empty -m init
}
first() { git show ":$1" | head -1 | tr -d '\r'; }

new_repo; echo "$BAD" > src/x/a.cpp; git add .
run "$PWD" "git commit -m x" > /dev/null; check "staged file is formatted and staged again" "$?/$(first src/x/a.cpp)" "0/$GOOD"

new_repo; echo "$BAD" > other/a.cpp; git add .
run "$PWD" "git commit -m x" > /dev/null; check "file outside src/ is left alone" "$(first other/a.cpp)" "$BAD"

new_repo; touch src/x/.untidy; echo "$BAD" > src/x/a.cpp; git add .
run "$PWD" "git commit -m x" > /dev/null; check ".untidy is respected" "$(first src/x/a.cpp)" "$BAD"

new_repo; echo "$BAD" > src/x/a.cpp; git add .; echo "// more" >> src/x/a.cpp
out=$(run "$PWD" "git commit -m x"); case $out in *'"deny"'*) r=deny ;; *) r=allow ;; esac
check "unformatted and partly staged: refused" "$r" "deny"

new_repo; echo "$BAD" > src/x/a.cpp
run "$PWD" "git commit -m x" > /dev/null; check "plain commit: untracked file is not touched" "$(cat src/x/a.cpp)" "$BAD"
run "$PWD" "git add -A && git commit -m x" > /dev/null; check "add && commit: new file is formatted" "$(head -1 src/x/a.cpp | tr -d '\r')" "$GOOD"

new_repo; echo "$BAD" > src/x/a.cpp; git add .
run "$tmp" "git -C app commit -m x" > /dev/null; check "git -C <dir> commit" "$(first src/x/a.cpp)" "$GOOD"

new_repo; echo "$BAD" > src/x/a.cpp; git add .
run "$PWD" "git log --grep=commit" > /dev/null; check "other git command: nothing happens" "$?/$(first src/x/a.cpp)" "0/$BAD"

MM_BAD='@interface A
- (int)f:( int )a;
@end
int f( int a ){return a;}'
new_repo; echo "$MM_BAD" > src/x/a.mm; git add .
run "$PWD" "git commit -m x" > /dev/null; check "Objective-C++ file is formatted as such" "$(git show :src/x/a.mm | tail -1 | tr -d '\r')" "$GOOD"

new_repo; echo "$BAD" > "src/x/with space.cpp"; git add .
run "$PWD" "git commit -m x" > /dev/null; check "space in a file name" "$(first "src/x/with space.cpp")" "$GOOD"

# --- Which files the command itself stages

work() { head -1 "$1" | tr -d '\r'; }
two_changed() { # tracked a.cpp and b.cpp, both with unformatted unstaged changes
    new_repo; echo "$GOOD" > src/x/a.cpp; echo "$GOOD" > src/x/b.cpp; git add .; git commit -qm files
    echo "$BAD" > src/x/a.cpp; echo "$BAD" > src/x/b.cpp
}
a_b() { echo "$(work src/x/a.cpp)/$(work src/x/b.cpp)"; }

two_changed; run "$PWD" "git add src/x/a.cpp && git commit -m x" > /dev/null
check "add <file> && commit: only that file" "$(a_b)" "$GOOD/$BAD"
two_changed; run "$PWD/src/x" "git add a.cpp && git commit -m x" > /dev/null
check "add <file> from a subdirectory" "$(a_b)" "$GOOD/$BAD"
two_changed; run "$PWD" "cd src/x && git add ./b.cpp && git commit -m x" > /dev/null
check "cd <dir> && add <file> && commit" "$(a_b)" "$BAD/$GOOD"
two_changed; run "$PWD/src" 'cd "$(git rev-parse --show-toplevel)" && git add src/x/a.cpp && git commit -m x' > /dev/null
check "cd to the top level && add <file>" "$(a_b)" "$GOOD/$BAD"
two_changed; run "$PWD" "git add 'src/x/'*.cpp && git commit -m x" > /dev/null
check "add <glob> && commit" "$(a_b)" "$GOOD/$GOOD"
two_changed; run "$PWD" "git add src && git commit -m x" > /dev/null
check "add <dir> && commit" "$(a_b)" "$GOOD/$GOOD"
two_changed; echo "$BAD" > src/x/c.cpp; run "$PWD" "git add -u; git commit -m x" > /dev/null
check "add -u: tracked files only" "$(a_b)/$(work src/x/c.cpp)" "$GOOD/$GOOD/$BAD"
two_changed; run "$PWD" "git commit -m x && git add -A" > /dev/null
check "add after the commit: nothing happens" "$(a_b)" "$BAD/$BAD"
two_changed; run "$PWD" "git commit -am x" > /dev/null; check "commit -am" "$(a_b)" "$GOOD/$GOOD"
two_changed; run "$PWD" "git commit --all -m x" > /dev/null; check "commit --all" "$(a_b)" "$GOOD/$GOOD"
two_changed; run "$PWD" "git commit --allow-empty -m 'fix -a flag'" > /dev/null
check "-a in the message is not an option" "$(a_b)" "$BAD/$BAD"
two_changed; run "$PWD" "git commit --allow-empty -m \"fix; git add -A\"" > /dev/null
check "git add in the message is not a command" "$(a_b)" "$BAD/$BAD"

new_repo; echo "$BAD" > src/x/a.cpp; git add .; echo "// more" >> src/x/a.cpp
out=$(run "$PWD" "git add src/x/a.cpp && git commit -m x"); case $out in *'"deny"'*) r=deny ;; *) r=allow ;; esac
check "partly staged, but the command stages all of it" "$r/$(work src/x/a.cpp)" "allow/$GOOD"

two_changed; run "$PWD" 'git add $FILES && git commit -m x' > /dev/null
check "add of an unknown path: nothing happens" "$(a_b)" "$BAD/$BAD"
two_changed; run "$PWD" "git add -A -- ':!src/x/b.cpp' && git commit -m x" > /dev/null
check "add with a git pathspec" "$(a_b)" "$GOOD/$BAD"
two_changed; run "$PWD" "git add src/x/a.cpp 2>/dev/null && git commit -m x 2>&1" > /dev/null
check "redirections" "$?/$(a_b)" "0/$GOOD/$BAD"

two_changed; run "$PWD" "git add src ':!src/x/b.cpp' && git commit -m x" > /dev/null
check "add <dir> without an excluded file" "$(a_b)" "$GOOD/$BAD"
two_changed; run "$PWD" 'git add src ":!$SKIP" && git commit -m x' > /dev/null
check "add with an unknown exclusion: nothing happens" "$(a_b)" "$BAD/$BAD"
two_changed; run "$PWD" "git add src/* && git commit -m x" > /dev/null
check "add <glob> that matches a directory" "$(a_b)" "$GOOD/$GOOD"
decision() { case $(run "$PWD" "$1") in *'"deny"'*) echo deny ;; *) echo allow ;; esac; }
partly_staged() { new_repo; echo "$BAD" > src/x/a.cpp; git add .; echo "// more" >> src/x/a.cpp; }
partly_staged; check "add -Ap stages only a part: refused" "$(decision "git add -Ap src/x/a.cpp && git commit -m x")" "deny"
partly_staged; check "add after the first of two commits: refused" "$(decision "git commit -m x && git add src/x/a.cpp && git commit -m y")" "deny"

# --- Is it a commit, and where

staged_bad() { new_repo; echo "$BAD" > src/x/a.cpp; git add .; }

staged_bad; run "$PWD" 'echo "run git commit now"' > /dev/null
check "git commit in an argument: nothing happens" "$(first src/x/a.cpp)" "$BAD"
staged_bad; run "$PWD" "cat > notes.md <<'EOF'
Then run:
git commit -m x
EOF" > /dev/null
check "git commit in a heredoc: nothing happens" "$(first src/x/a.cpp)" "$BAD"
staged_bad; run "$PWD" "git commit -m \"\$(cat <<'EOF'
Don't \"quote\"; [this

git add -A
EOF
)\" 2>&1 | tail -3" > /dev/null
check "commit message from a heredoc" "$(first src/x/a.cpp)" "$GOOD"
staged_bad; run "$PWD" "# don't format yet
FOO=1 git -c user.name='a b' --no-pager commit -m x" > /dev/null
check "comment, variable and git options before commit" "$(first src/x/a.cpp)" "$GOOD"
staged_bad; run "$PWD" "if true; then git commit -m x; fi" > /dev/null
check "commit inside if" "$(first src/x/a.cpp)" "$GOOD"

other_repo() { # app (cwd) and other_app both have a staged unformatted file
    staged_bad; rm -rf "${tmp:?}/other_app"; cp -R "$tmp/app" "$tmp/other_app"
}
both() { echo "$(first src/x/a.cpp)/$(cd "$tmp/other_app" && first src/x/a.cpp)"; }
other_repo; run "$PWD" "git -C ../other_app commit -m x" > /dev/null
check "git -C <other>: the current repository is left alone" "$(both)" "$BAD/$GOOD"
other_repo; run "$PWD" "cd ../other_app && git commit -m x" > /dev/null
check "cd <other>: the current repository is left alone" "$(both)" "$BAD/$GOOD"
other_repo; run "$PWD" "(cd ../other_app && git status); git commit -m x" > /dev/null
check "cd in a subshell does not move the commit" "$(both)" "$GOOD/$BAD"

staged_bad; run "$PWD" "/usr/bin/git commit -m x" > /dev/null
check "git by its path" "$(first src/x/a.cpp)" "$GOOD"
new_repo; git update-ref -d HEAD; echo "$BAD" > src/x/a.cpp; git add .
run "$PWD" "git commit -m x" > /dev/null; check "first commit of a repository" "$?/$(first src/x/a.cpp)" "0/$GOOD"
staged_bad; rm -rf "${tmp:?}/tree"; git worktree add -q "$tmp/tree" 2> /dev/null; mkdir -p "$tmp/tree/src"; echo "$BAD" > "$tmp/tree/src/t.cpp"
run "$tmp/tree" "git add -A && git commit -m x" > /dev/null
check "worktree: the main checkout is left alone" "$(work "$tmp/tree/src/t.cpp")/$(first src/x/a.cpp)" "$GOOD/$BAD"
staged_bad; mkdir muse; (cd muse && git init -q . && mkdir src && echo "$BAD" > src/m.cpp && git add .)
run "$PWD" "git commit -m x" > /dev/null
check "nested repository is left alone" "$(first src/x/a.cpp)/$(cd muse && first src/m.cpp)" "$GOOD/$BAD"
staged_bad; project=$tmp/nowhere; (run "$PWD" "git commit -m x" > /dev/null)
check "a hook that fails does not block (exit code 1, not 2)" "$?" "1"
project=

# --- Module table, in a small copy of the framework

new_mf() {
    rm -rf "${tmp:?}/mf"; mkdir -p "$tmp/mf/framework/a" "$tmp/mf/framework/b"; cd "$tmp/mf" || exit 1
    cp -R "$mf/tools" "$mf/.claude" .
    printf '# MF\n<!-- modules:begin -->\n<!-- modules:end -->\n' > README.md
    echo "Old a." > framework/a/README.md; echo "Old b." > framework/b/README.md
    git init -q .; git config user.email t@example.com; git config user.name t; git config core.autocrlf false
    cmake -P tools/docs/module_index.cmake > /dev/null; git add .; git commit -qm init
    echo "New a." > framework/a/README.md; echo "New b." > framework/b/README.md
}
table() { git show :README.md | sed -n 's/^| \[.*\](.*) | \(.*\) |.*$/\1/p' | tr '\n' ' '; }
project=$tmp/mf
new_mf; git add framework/a; run "$PWD" "git commit -m x" > /dev/null
check "module table: staged README" "$(table)" "New a. Old b. "
new_mf; run "$PWD" "git add framework/a/README.md && git commit -m x" > /dev/null
check "module table: only what the command stages" "$(table)" "New a. Old b. "
new_mf; mkdir framework/c; echo "New c." > framework/c/README.md; run "$PWD" "git add -A && git commit -m x" > /dev/null
check "module table: add -A with a new module" "$(table)" "New a. New b. New c. "
new_mf; run "$PWD" "git add framework/* && git commit -m x" > /dev/null
check "module table: add <glob>" "$(table)" "New a. New b. "
new_mf; rm -r framework/b; run "$PWD" "git add framework && git commit -m x" > /dev/null
check "module table: a removed module" "$(table)" "New a. "
new_mf; run "$PWD" "git commit -am x" > /dev/null; check "module table: commit -a" "$(table)" "New a. New b. "
check "module table: the real index has only README.md" "$(git diff --cached --name-only)" "README.md"
project=

[ "$fails" -eq 0 ] || { echo "$fails failed"; exit 1; }
