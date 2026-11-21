# Conventions

**Maturity: Binding** for new code.

How the firmware's source is written, so that one screen reads like another.
`constraints.md` holds the rules the hardware and the toolchain impose; these are the ones
the project chose. A change to one of them is a change to this file first.

## 1. Screens

### 1.1 Lifecycle

A screen that overrides `open()`, `close()` or `loop()` calls the same function of its
**direct** base class - the class it derives from, not `Screen`.

| Override | Base call | Why |
| --- | --- | --- |
| `loop()` | first | `ContentScreen::loop()` is where a notification times out |
| `close()` | last | the screen gives back what it holds (bus, LED, pins) while it is still whole |
| `open()` | where the first frame allows | the base draws the screen at once |

`open()` needs the remark. `Screen::open()` draws immediately, so anything the first frame
shows has to be in place before the base is called, and anything that needs an active screen
comes after it. The existing screens differ in which side they do their work on, each for
that reason, and were left as they are.

A screen that draws for itself (a `ContentScreen` subclass) draws from `loop()` and nowhere
else. A button handler changes state and sets a flag. A pass of `loop()` that drew something
ends with one `M1Shield.display()`: the OLED panels are buffered and show nothing without it.
`_drawContent()` draws the whole content area and does not flush; the framework does that
after it has called it.

A screen does not replace itself. Leaving happens by returning the next screen from
`actionTaken()` or from a menu's item handler. The one exception is the boot chain's timer
(`AutoForward.h`), and it has to be the last thing its `loop()` does: the call deletes the
screen it is made from.

Screens are created with `makeScreen<T>()` (`ScreenFactory.h`), never with a bare `new`.

### 1.2 Input

`actionTaken()` has one shape:

1. `BUTTON_MENU` first. It returns the screen above.
2. Directions use the `*_ANY` masks (`UP_ANY`, `LEFT_ANY`, ...). They include the joystick,
   so a screen works the same with and without one. An exact `BUTTON_*` mask is for a
   combination of buttons only.
3. Every branch returns. One press is one action.
4. A screen that leaves on any button tests `BUTTON_ANY`, and its text says "any button".

In a menu, the item handler either returns a new screen, or runs one action and returns
`nullptr`. Items are named by a private `enum Item` whose first enumerator is
`ITEM_BACK = -1`, and a `static_assert` ties the number of labels to `ITEM_COUNT`.

### 1.3 Class layout

One section of each, in this order:

1. `public` - types the interface needs, the constructor, the overridden public virtuals.
2. `protected` - overrides of the base's protected virtuals (`_executeOnce()`,
   `_drawContent()`, `_getSelectedMenuItemScreen()`, ...). An inherited virtual keeps the
   access level it has in the base class.
3. `private` - types, helpers, data.

A helper that touches no member is `static`, or a free function in the source file. A member
function that changes nothing is `const`.

### 1.4 Names

- Types are `PascalCase`. Enumerations are `enum class` with a fixed underlying type and
  `UPPER_SNAKE` enumerators.
- Public methods are `camelCase`. Everything that is not public starts with an underscore:
  `_camelCase` for methods and for data members.
- A screen class says what kind it is: `...Menu` for a `MenuScreen`, `...Console` for a
  `ConsoleScreen`. A `ContentScreen` subclass is named for what it is (`KeyboardTester`,
  `SignalOscilloscope`).
- Names at file scope: see `constraints.md`, section 11.

### 1.5 Headers

A header is guarded by `<FILE_NAME>_H` and closed with `#endif  // <FILE_NAME>_H`.
`config.h` uses `HARNESS_CONFIG_H`, like the options it defines. A class has a comment above
it that says what the screen is for, what it does to the Model I (the bus, the refresh, what
it overwrites) and how it is left.

### 1.6 Folders

| Where | What |
| --- | --- |
| `M1TestHarness/screens/` | The boot chain - `WelcomeConsole`, `DiagnosticConsole`, `HardwareDetectionConsole` - and `MainMenu`. Two of the boot screens are main-menu entries as well. |
| `screens/<entry>/` | One folder for each other entry of the main menu: `about`, `advanced`, `board`, `cassette`, `dram`, `keyboard`, `rom`, `video`. It holds the entry's menu, the screens reached from it, and a module that only they use (the signal controller, the song data). |
| `screens/common/` | A class that the screens of several folders use or derive from: `RAMTestSuiteConsole`, `MemoryViewerConsole`. |
| `M1TestHarness/` | Everything that is not a screen. Most of it is headers without an Arduino dependency, which the host tests compile. |

Every `.cpp` under `screens/` is listed in `arduino_ide_includes.h`, and a `.cpp` next to the
sketch is not (`constraints.md`, section 11). Local includes are written relative to the
including file and start with `./` or `../`.

### 1.7 Formatting

The sources are formatted by `clang-format` with the repository's `.clang-format`: Google
style, 100 columns, pointers and references bound to the type (`Screen* next`). The reference
version is 19.1.7 (`pip install clang-format==19.1.7`); `scripts/check.sh` compares against it
and CI fails on a file that is not formatted. With another version installed, the check is
skipped locally.
