# 00111 Commands: Aliases

Date: 2026-12-02
Tags: commands, ui, menu, redirect
Maintainers: Igor Korsukov

## Status: Accepted

## Context

Command-first architecture says that only a command has a declaration (title, description, icon) and state. A query passes data. It is not a menu item, a shortcut, or a state key.

The UI still needs many items that are one operation with one argument fixed. Paste is one command with a pasting type. The Edit menu needs Paste, Paste half, and Paste double, each with its own title, mnemonic, icon, and shortcut. The same shape appears for selection targets, clefs, frets, and other fixed choices.

A menu item built as a query (`command://notation/paste?type=default`) cannot carry that declaration. Giving each variant its own handler copies the same call into many places and hides the fixed argument outside the declaration.

## Decision

The UI uses alias commands.

An alias is a command, usually with no parameters, that redirects to another command with fixed parameters. The menu or toolbar item is the alias, so it has its own declaration and state. The operation is implemented once, on the target command. Dispatch follows the redirect and calls that handler with the fixed parameters. It does not follow a second redirect.

```text
command://notation/paste/default  ->  command://notation/paste?type=default
```

The parameterized command remains the command that accepts the value. Aliases are the UI-facing names for the fixed cases.

## Consequences

* A menu or toolbar item is a real command: title, mnemonic, icon, enabled and checked state, shortcut, and availability.
* One handler serves the operation. Aliases do not register their own handlers.
* The fixed argument is visible on the alias declaration, next to its title.
* The registry grows by one command per UI item. Notation has hundreds of these aliases.
* Callers that need to pass the argument, such as an API or MCP tool, call the parameterized command. They do not need an alias per value.

## Alternatives

Make the menu item a query with the parameter set on the item. Rejected: a query has no declaration, state, or shortcut. That is the command-first decision.

Register a separate handler for each UI item, and fix the argument inside the handler. Rejected: the handlers repeat each other, and the fixed argument is no longer part of the command declaration.

## Implementation

On a typed command the alias stores the target value:

```cpp
struct PasteDefaultCommand {
    cprop_decl id = Command("command://notation/paste/default");
    cprop_decl title = MnemonicString("action", "Past&e");
    cprop_decl description = TranslatableString("action", "Paste the current notation element");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::PASTE);
    cprop_decl availabilities = Availability::UI;
    cprop_decl redirect = PasteCommand(PastingType::Default);
};
```

`makeCommandInfo` copies `redirect` onto `CommandInfo` as the target command plus the fixed parameters. `CommandDispatcher::dispatch` replaces the request with that command and those parameters, then dispatches once more with redirect disabled.
