#!/usr/bin/env bash
# Tags every first-parent commit on main that comes after the last version tag,
# in order, and publishes a GitHub release for each (docs/versioning.md).
# The bump comes from the semver label of the pull request the commit belongs to:
# semver:minor bumps the minor version, anything else the patch version.
# The release notes of a semver:minor version include the pull request's
# Migration section. With no version tag yet, tags only HEAD, as FIRST_VERSION.
#
# A commit with a workflow file that main has changed or removed since gets no
# version of its own: with the GITHUB_TOKEN, GitHub refuses to create a release on it
# (HTTP 403) once no branch has that version of the file. This happens when a pull
# request that changes a workflow is merged before the previous merge is released.
# Such a commit goes into the version of the next one.
#
# Needs: git with the full history and tags, gh with GH_TOKEN, GITHUB_REPOSITORY.
# DRY_RUN=1 prints the versions and notes without creating anything.

set -euo pipefail

FIRST_VERSION=v0.1.0
repo="${GITHUB_REPOSITORY:?}"

# Only vMAJOR.MINOR.PATCH tags count; others (v1.2.3-rc) are ignored
last_tag=$(git tag --list 'v*' --merged HEAD --sort=-v:refname \
    | grep -E '^v[0-9]+\.[0-9]+\.[0-9]+$' | sed -n 1p || true)
if [ -z "$last_tag" ]; then
    commits=$(git rev-parse HEAD)
else
    commits=$(git rev-list --first-parent --reverse "${last_tag}..HEAD")
fi
if [ -z "$commits" ]; then
    echo "HEAD is already tagged as ${last_tag}"
    exit 0
fi

# Prints "<number>\t<semver labels, comma-separated>" of the merged pull request
# that created the commit, or nothing
find_pr() {
    local sha="$1" pr number
    # The PR whose merge or squash commit this is; the API also lists other PRs
    # that merely contain the commit
    pr=$(gh api "repos/${repo}/commits/${sha}/pulls" --jq "
        [.[] | select(.merged_at != null and .merge_commit_sha == \"${sha}\")][0] // empty
        | \"\(.number)\t\([.labels[].name | select(startswith(\"semver:\"))] | join(\",\"))\"")
    if [ -z "$pr" ]; then
        # The commit-to-PR link can lag right after a push: take the number
        # from "Merge pull request #N" or a squash title ending in "(#N)"
        number=$(git log -1 --format=%s "$sha" \
            | sed -nE 's/^Merge pull request #([0-9]+).*/\1/p; s/.*\(#([0-9]+)\)$/\1/p' | sed -n 1p)
        if [ -n "$number" ]; then
            pr=$(gh pr view "$number" --repo "$repo" --json number,labels,mergeCommit --jq "
                select(.mergeCommit.oid == \"${sha}\")
                | \"\(.number)\t\([.labels[].name | select(startswith(\"semver:\"))] | join(\",\"))\"" || true)
        fi
    fi
    printf '%s' "$pr"
}

# Prints the body of the "## Migration" section of a pull request description, up
# to the next heading of the same or a higher level. Finds the heading like
# check_semver_label.yml does: any level, any case. "#" in a code block is not a
# heading.
migration_of() {
    gh pr view "$1" --repo "$repo" --json body --jq '.body // ""' | tr -d '\r' | awk '
        # A code block ends at a fence of the same character, at least as long
        match($0, /^ *(```+|~~~+)/) {
            fence = substr($0, 1, RLENGTH); sub(/^ */, "", fence)
            rest = substr($0, RLENGTH + 1)
            if (code == "") code = fence
            else if (index(fence, code) == 1 && rest ~ /^[[:space:]]*$/) code = ""
        }
        code == "" && /^#+/ {
            match($0, /^#+/)
            if (!on && tolower($0) ~ /^#+[[:space:]]*migration[[:space:]]*$/) { on = 1; level = RLENGTH; next }
            if (on && RLENGTH <= level && /^#+[[:space:]]/) exit
        }
        on { print }'
}

prev="$last_tag"
# Collected since the last version, usually from one commit
bump=patch
reasons=""
migrations=""
for sha in $commits; do
    pr=$(find_pr "$sha")
    pr_number="${pr%%$'\t'*}"
    labels="${pr#*$'\t'}"
    [ "$labels" = "$pr" ] && labels=""

    if [ -n "$prev" ]; then
        if [ -z "$pr_number" ]; then
            echo "::warning::${sha:0:10}: no merged pull request found, patch by default"
            reason="no pull request, patch by default"
        elif [ -z "$labels" ]; then
            echo "::warning::${sha:0:10}: #${pr_number} has no semver label, patch by default"
            reason="#${pr_number}, no semver label, patch by default"
        else
            reason="#${pr_number}, ${labels}"
        fi
        reasons+="${reasons:+; }${reason}"
        # semver:minor wins if both labels are set (if in doubt, minor)
        case ",${labels}," in
            *,semver:minor,*)
                bump=minor
                migration=$(migration_of "$pr_number")
                if [ -n "${migration//[[:space:]]/}" ]; then
                    migrations+=$'\n\n'"## Migration (#${pr_number})"$'\n\n'"${migration}"
                fi
                ;;
        esac
    fi

    # Fetch each time: main can move while this runs
    git fetch --quiet origin main
    # Files that only main has don't matter, so no "D"
    changed_workflows=$(git diff --name-only --no-renames --diff-filter=d FETCH_HEAD "$sha" -- .github/workflows)
    if [ -n "$changed_workflows" ]; then
        echo "::notice::${sha:0:10}: main has changed its workflow files since, goes into the next version"
        continue
    fi

    if [ -z "$prev" ]; then
        next="$FIRST_VERSION"
        notes="First version of Muse Framework. From here on, every release lists the pull requests merged since the previous one."
    else
        IFS=. read -r major minor patch <<< "${prev#v}"
        case "$bump" in
            minor) next="v${major}.$((minor + 1)).0" ;;
            *) next="v${major}.${minor}.$((patch + 1))" ;;
        esac
        notes="Bump: ${reasons}.${migrations}"
    fi

    echo "${sha:0:10} -> ${next}"
    echo "$notes" | sed 's/^/    /'
    if [ "${DRY_RUN:-0}" != 1 ]; then
        if [ -z "$prev" ]; then
            args=(--notes "$notes")
        else
            args=(--generate-notes --notes "$notes" --notes-start-tag "$prev")
        fi
        gh release create "$next" --repo "$repo" --target "$sha" --title "$next" "${args[@]}"
    fi
    prev="$next"
    bump=patch
    reasons=""
    migrations=""
done
