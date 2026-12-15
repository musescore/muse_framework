# 00113 Commands: State over MCP

Date: 2026-12-14
Tags: commands, mcp, state
Maintainers: Igor Korsukov

## Status: Accepted

## Context

A model that handles a request through MCP needs the application state (whether a project is open), the workflow state (whether note input is on), and the notation context (staves, instruments, clefs, measures, and the chords in those measures). 

A tool that returns data is an ordinary command call. An MCP resource is the other candidate. The host decides which resources to read and what to put in the model's context, and it can read nothing. A separate URI scheme for state was also in question, because a snapshot looks different from an action.

The picture goes stale. A later command, or the user, can change the state while the model is still working. A notification, a resource subscription, or an event reaches the MCP client. The model hears it only when that client forwards it. The server should not depend on who is using the MCP.

## Decision

This decision is about MCP. It has two parts.

State is returned by a tool call. A tool call is an ordinary command call. A request for state uses `command://`. There is no separate URI scheme for it, because many commands can return state in the response to an action. A read is not a different kind of URI from that action. The state comes back on the command that was called.

At this stage, MCP is not sent any notification or event that state has changed. A call that cannot be completed returns a detailed description of why, such as that the project is not open or that no element is selected... Some commands may return the new state in the response to an action.

## Consequences

* MCP exposes state as tools. A client that does not implement resources can still read it.
* A dedicated read, such as note-input state, stays a `command://` command. An action can declare an output and return state in the same response, including the state that action produced.
* MCP does not subscribe to state changes at this stage. There is no state-change notification and no state-change event on the MCP connection. Events inside the system, for the UI and other clients, are not settled here.
* The model's picture can be wrong. The next call is where it learns. The call fails with a description the model can act on, or the response carries the new state.
* A bare failure, such as "error" or `NotAllowed` with no description, is not enough for MCP. The description says which condition failed.
* Not every action has to return state. The commands that do declare that output.

## Alternatives

Give the model state through MCP resources. Not taken as the mechanism. The host chooses what to attach and may attach nothing. A resource can still be added later as an optimization. It is not a second scheme for the same request.

Add a URI scheme for state, separate from `command://`. Not taken. Many commands return state as the response to an action, so the read and the action are the same kind of URI.

Push each state change to MCP as a notification, a resource subscription, or an event. Not taken at this stage. Those messages reach the client, and the model hears them only if that client forwards them.

## Implementation

A state read is a typed command with an output. The scheme is `command://`:

```cpp
struct RequestNoteInputStateCommand {
    cprop_decl id = Command("command://notation/request-noteinput-state");
    cprop_decl title = MnemonicString("action", "Get note input state");
    cprop_decl description = TranslatableString("action", "Get note input state");
    cprop_decl availabilities = muse::rcommand::Availability::API;
    cprop_decl annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool enabled = false;
        NoteInputMethod method = NoteInputMethod::BY_NOTE_NAME;
    };

    using O = RequestNoteInputStateCommand::Output;
    cprop_decl output = std::tuple {
        Field{ "enabled", &O::enabled, "Flag indicating whether the note input mode is enabled" },
        Field{ "method", &O::method, "The method used to input the note" },
    };
};
```

An action that returns the new state uses the same output on its own command. A call that cannot run returns a result whose description says why. Where that text is stored, on the declaration or only in the handler, is not decided here.
