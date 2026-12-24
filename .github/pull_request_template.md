Resolves: #NNNNN <!-- Replace `NNNNN` with a GitHub issue number, or a direct link if the issue is not on GitHub -->

<!-- Add a short description of and motivation for the changes here -->

<!-- Replace `[ ]` with `[x]` to fill the checkboxes below (failure to complete this checklist accurately will result in the PR being closed) -->

- [ ] I signed the [CLA](https://musescore.org/en/cla).
- [ ] The title of the PR describes the problem it addresses.
- [ ] Each commit's message describes its purpose and effects, and references the issue it resolves. If changes are extensive, there is a sequence of easily reviewable commits.
- [ ] The code in the PR follows [the coding rules](https://github.com/musescore/dev-docs/blob/main/CodeGuidelines.md).
- [ ] The code compiles and runs on my machine, preferably after each commit individually. I have manually tested and verified that my changes fulfil their intended purpose.
- [ ] No prior attempts to resolve this problem exist, or if they do, I listed them in my PR description and described how I avoided repeating past mistakes.
- [ ] There are no unnecessary changes.

Complete only if applicable:
- [ ] I created a unit test or vtest to verify the changes I made.
- [ ] This PR was created using AI assistance; I have read, understood and complied following the [guidelines for AI-assisted contributions](https://github.com/musescore/muse_framework/blob/main/AI_POLICY.md). The AI tool(s) I used are listed below.

<!-- List all AI tools used in the creation of this PR here -->


## Version
<!--
Set one label on this pull request: semver:minor if a consumer may need changes
to take it or if it adds an API for consumers, semver:patch if not
(docs/versioning.md). Say why in one sentence.
For semver:minor, add a "## Migration" section: what a consumer has to change, or "None".
-->

## Build configuration
<!--
Comment `/build` on this PR to dispatch consumer-app builds against this
framework PR. Edit the lines below to override defaults; remove the
section entirely to use defaults.

Format: {owner}/{repo}/{branch} (any public fork works).

Available platforms (space-separated):
  audacity:  linux_x64 macos windows_x64
  musescore: linux_x64 linux_arm64 macos windows_x64 windows_portable
-->
audacity: audacity/audacity/master
audacity platforms: linux_x64
musescore: musescore/MuseScore/main
musescore platforms: linux_x64
