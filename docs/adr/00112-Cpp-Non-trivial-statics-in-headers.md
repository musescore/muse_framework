# 00112 C++: Non-trivial statics in headers

Date: 2026-12-11
Tags: cpp, static, initialization, headers
Maintainers: Igor Korsukov

## Status: Accepted

## Context

The order of dynamic initialization of namespace-scope static objects is not specified across translation units. It depends on the linker, the set of translation units, and the runtime. The same binary can initialize these objects in one order natively and in another in the wasm runtime.

A trivial object (an integer, an enum, a pointer) is safe: its initialization is constant and finishes before any dynamic initialization. A non-trivial object is not. A container, a string, or a struct that owns them starts uninitialized. Its constructor is what makes it usable.

If one such object is used while another is still being constructed, the access hits storage whose constructor has not run. That is undefined behavior: a crash, or a bad memory access that shows up far from the definition.

Headers are where this happens. A static defined in a header is initialized from every translation unit that includes it, and two headers do not agree on which object is constructed first. A constructor in one header calls a function that reads a map or a string defined in another, and nothing in the language fixes that order.

`PlaybackSetupData` is built from `soundIdToString`, and `soundIdToString` reads the sound-id map. A namespace-scope `GENERIC_SETUP_DATA` can therefore be constructed before that map exists.

The same order applies when the reader lives in a `.cpp`. A command declaration is a non-trivial static in a header. A namespace-scope list of `CommandInfo` that copies those commands can run before they are constructed.

## Decision

A static defined in a header, whose type is not trivial, is initialized inside a function. The object is a function-local static. The function returns a const reference to it.

The object is constructed the first time the function is called, so a caller always observes it after its constructor. The order between two such objects is the order of those calls, which follows the dependency, on every runtime.

Trivial statics stay as namespace-scope constants. They have no constructor to run too early.

When the static itself cannot live in a function, or a function would be a poor fit, the objects that read it are wrapped instead. Command declarations are that case. Turning each declaration into a function would put a call at every use. The declaration stays a namespace-scope static. A list built from those commands does not. The `CommandInfo` vector in a register is a function-local static, built on first use, after dynamic initialization has constructed the commands it copies.

## Consequences

* A container or a string defined in a header is never read before it is constructed, including from another static's constructor, and including under the wasm runtime.
* Construction moves from startup to first use. A table that nothing touches is never built. The first caller pays for it.
* Since C++11 the compiler guards that first call, so two threads racing into the function construct the object once.
* Call sites use a function: `SOME_CONST_VAR()` rather than `SOME_CONST_VAR`.
* Destruction still runs in reverse order of completed construction. That order is now the order of first use. A destructor of one of these objects must not use another: the other may already have been destroyed.
* A named constant that stays at namespace scope, such as a command declaration, pushes the function onto whatever reads it. That reader is not itself a namespace-scope static.
* A non-trivial namespace-scope static in a header is a defect, apart from a named constant whose readers are wrapped. Review treats a bare one as a defect.

## Alternatives

Define the objects in one `.cpp`, in a fixed order. Rejected: the tables sit next to the enums they describe, and a single translation unit does not help once two headers depend on each other and are used from many others. The order is then back in the hands of the linker.

Use a C++17 inline variable:

```cpp
inline const std::unordered_map<SoundId, String> ID_STRINGS = { /* ... */ };
```

Rejected: an inline variable is still dynamically initialized. The order between inline variables from different headers is only partially specified, and it follows include order, which differs per translation unit. The wasm runtime has been observed to pick a different order. The crash stays.

Initialize everything from one function called at the start of `main`. Rejected: the failure is a use during another static's constructor, and that runs before `main`. Every new object would also have to be registered by hand.

Keep only constexpr data: an array of string literals, no `String` and no container. Rejected for these tables: the rest of the code looks them up by key and returns a `String`. The types we store them in are not constant-initialized.

## Implementation

`ID_STRINGS` is the map. `GENERIC_SETUP_DATA` is built from it, through `soundIdToString`. `GENERIC_SETUP_DATA_STRING` is built from `GENERIC_SETUP_DATA`. Each is a function, so the first one to run pulls the ones it needs, in dependency order.

```cpp
inline const std::unordered_map<SoundId, String>& ID_STRINGS()
{
    static const std::unordered_map<SoundId, String> map = {
        { SoundId::Undefined, String(u"undefined") },
        { SoundId::Unknown, String(u"unknown") },
        // ...
    };
    return map;
}

inline const String& soundIdToString(const SoundId id)
{
    auto search = ID_STRINGS().find(id);
    if (search == ID_STRINGS().cend()) {
        return ID_STRINGS().at(SoundId::Unknown);
    }
    return search->second;
}
```

```cpp
inline const PlaybackSetupData& GENERIC_SETUP_DATA()
{
    static const PlaybackSetupData data = {
        SoundId::Last,
        SoundCategory::Last,
        { SoundSubCategory::Last }
    };
    return data;
}

inline const String& GENERIC_SETUP_DATA_STRING()
{
    static const String str = GENERIC_SETUP_DATA().toString();
    return str;
}
```

`PlaybackSetupData`'s constructor calls `soundIdToString`, which calls `ID_STRINGS()`. Constructing `data` therefore constructs the map first, on the same call stack, whatever order the runtime chose for dynamic initialization.

Command declarations stay namespace-scope. 

```cpp
struct TogglePlayCommand {
    cprop_decl id = Command("command://playback/toggle-play");
    cprop_decl title = MnemonicString("playback", "Play");
    cprop_decl description = TranslatableString("playback", "Play");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::PLAY);
    cprop_decl availabilities = Availability::All;
};
...
```

The register is what reads them, so the register's list is the function. A namespace-scope `std::vector<CommandInfo>` in this `.cpp` could be constructed before those commands. `s_commandInfos()` runs later, on first use, when they already exist:

```cpp
static const std::vector<CommandInfo>& s_commandInfos()
{
    static const std::vector<CommandInfo> infos = {
        makeCommandInfo<TogglePlayCommand>(),
        // ...
    };
    return infos;
}
```
