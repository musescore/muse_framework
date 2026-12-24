# Muse Framework

[![Release](https://img.shields.io/github/v/release/musescore/muse_framework?sort=semver)](https://github.com/musescore/muse_framework/releases)
[![Unit tests](https://github.com/musescore/muse_framework/actions/workflows/check_unit_tests.yml/badge.svg?branch=main&event=schedule)](https://github.com/musescore/muse_framework/actions/workflows/check_unit_tests.yml?query=branch%3Amain+event%3Aschedule)
[![License: GPL v3](https://img.shields.io/badge/license-GPLv3-blue.svg)](LICENSE.txt)

The shared C++/Qt 6 framework of [MuseScore Studio](https://github.com/musescore/MuseScore)
and [Audacity](https://github.com/audacity/audacity): IoC and modules, UI toolkit,
audio engine, actions and shortcuts, plugins, and more. Both include it as the
`muse/` git submodule; they are its consumers.

## Versions

Every merge to `main` is a release, `v0.MINOR.PATCH`; the
[releases page](https://github.com/musescore/muse_framework/releases) is the
changelog. A minor bump means a consumer may need changes. `git -C muse describe --tags`
in a consumer shows the version it uses. Details: [docs/versioning.md](docs/versioning.md).

## Build and test

The framework builds and runs its unit tests on its own: [docs/build.md](docs/build.md).
Changes can also be checked by building the consumers against them: a maintainer
comments `/build` on the pull request.

## Contributing

- Pull requests: [docs/pull-requests.md](docs/pull-requests.md) (template, semver label).
- Code style: [docs/codestyle.md](docs/codestyle.md).
- AI-assisted contributions: [AI_POLICY.md](AI_POLICY.md).
- Coding agents start at [AGENTS.md](AGENTS.md).

## Modules

Generated from the first sentence of each module's `README.md`; update with
`cmake -P tools/docs/module_index.cmake`. CI fails if it is out of date.

<!-- modules:begin -->
| Module | Description |
|---|---|
| [accessibility](framework/accessibility/README.md) | A module for accessibility support, mainly for interaction with screen reading systems. |
| [actions](framework/actions/README.md) | The module implements the infrastructure for working with actions - sending and subscribing. |
| [audio](framework/audio/README.md) | A module implementing an audio engine - drivers, worker, sources, mixer, chains, synthesizers, etc. |
| [audioplugins](framework/audioplugins/README.md) | This module implements the infrastructure for scanning, validating and reading meta information of various audio plugins (e.g. VST). |
| [automation](framework/automation/) | _no README yet_ |
| [cloud](framework/cloud/README.md) | Module for interaction with Muse cloud services. |
| [cmake](framework/cmake/README.md) | CMake stuff of Muse Framework |
| [diagnostics](framework/diagnostics/README.md) | A module with various diagnostic tools, including a system for obtaining dumps during crashes. |
| [dockwindow](framework/dockwindow/README.md) | Module implementing the UI docking system. |
| [draw](framework/draw/README.md) | A module providing interfaces and types for drawing. |
| [extensions](framework/extensions/README.md) | A module implementing an extension system. |
| [global](framework/global/README.md) | The module provides the basic infrastructure (e.g. dependency injection, asynchronous communication, file system, etc.) and basic data types. |
| [interactive](framework/interactive/) | _no README yet_ |
| [languages](framework/languages/README.md) | Module for multilingual support. |
| [learn](framework/learn/README.md) | Module for providing learning materials |
| [media](framework/media/) | _no README yet_ |
| [midi](framework/midi/README.md) | The module implements integration with MIDI devices, sending and receiving MIDI events. |
| [midiremote](framework/midiremote/) | _no README yet_ |
| [mpe](framework/mpe/README.md) | MPE (MusePlaybackEvents) is our own event format with the utmost precision of detailing the data required for high-quality and high-realistic playback, without losing compatibility with MIDI and VST. |
| [multiwindows](framework/multiwindows/README.md) | The module implements interaction between multiple instances of the application. |
| [musesampler](framework/musesampler/README.md) | Module for interaction with MuseSampler (with MuseSounds). |
| [network](framework/network/README.md) | The module implements work with the network |
| [rcommand](framework/rcommand/) | _no README yet_ |
| [rcontrol](framework/rcontrol/) | _no README yet_ |
| [shortcuts_v2](framework/shortcuts_v2/README.md) | The module implements support for shortcuts |
| [stubs](framework/stubs/README.md) | Here are stubs for various modules. |
| [testflow](framework/testflow/README.md) | A module for implementing automatic integration tests that simulate user actions as much as possible. |
| [testing](framework/testing/README.md) | Unit testing infrastructure. |
| [toast](framework/toast/) | _no README yet_ |
| [tours](framework/tours/README.md) | The module implements a tour system, showing new possibilities. |
| [ui](framework/ui/README.md) | The module contains the UI infrastructure, opening pages and dialogs, and a navigation system. |
| [uicomponents](framework/uicomponents/README.md) | The module contains UI components such as buttons, labels, pop-ups, lists, etc. |
| [update](framework/update/README.md) | The module implements a system for updating the application and some components. |
| [vst](framework/vst/README.md) | The module implements support for VST plugins |
| [workspace](framework/workspace/README.md) | The module implements the infrastructure for supporting workspaces |
<!-- modules:end -->
