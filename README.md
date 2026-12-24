# AHHH SKIP!

Skip the intro the right way.

> **In development. Not playable yet.** There is no download so far.

"Hey, you. You're finally awake."

We've all heard it. Hundreds of times.

Whether you're starting your hundredth playthrough, testing a new mod, rebuilding your
load order, or discovering that your latest installation requires yet another new game,
there comes a point when you just want to get on with it.

AHHH SKIP! adds a simple, optional skip to Skyrim's original carriage ride.

Once Ralof finishes his opening line, a small skip prompt appears in the bottom-right
corner of your screen. Press Enter or select Skip. You pass out: the view tips
down as the screen fades to black and the audio fades away. You return just in time to hear Hadvar ask:

"Who... are you?"

Create your character and continue through Skyrim's original introduction as usual.

Want to enjoy the carriage ride? Do absolutely nothing.

## Planned features

- Optional carriage ride skipping
- Activation tied to Ralof's opening dialogue, not a timer
- Keyboard input and an unobtrusive skip prompt
- Smooth audio and visual transitions
- Original character creation, Helgen sequence and main quest kept
- No alternate starts, no replacement storyline, no forced skipping

## Status

v0.3.0 is a full test build. Nothing in it has been confirmed in game yet.

| Part | Status |
|---|---|
| Skip offered after Ralof's line, bottom right | Built, untested |
| Enter key or clicking the prompt | Built, untested |
| Passing out: view tips down, screen and sound fade | Built, untested |
| Moving to the plaza and up to "Who... are you?" | Built, untested |

Developed on Skyrim SE/AE 1.6.1170 with SKSE 2.2.6 and Address Library.
Not compatible with other mods that change the intro, by design.

## Building

- `python tools/build_plugin.py` writes `AHH_SKIP.esp`.
- Compile `Source/Scripts/ESHI_Controller.psc` with any Papyrus compiler, using the vanilla
  and SKSE script sources as headers. v0.1.0 used
  [papyrus-compiler](https://github.com/russo-2025/papyrus-compiler).

- `AHHHSkip.dll` is built with xmake by GitHub Actions.

No vanilla record is edited. If you skip, the plugin shortens Bethesda's roll-call scene in
memory and puts it back afterwards. If you don't, the original intro plays untouched.

## License

[GPL-3.0](LICENSE)

Because sometimes, you're already awake.
