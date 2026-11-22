# KrossMath

KrossMath is a puzzle game by KDE. It is built from interlocking arithmetic
equations. Place the tiles from the pool into the blank cells so that every
equation on the board holds. Each puzzle has exactly one solution. There are
four difficulty levels.

## Building

KrossMath needs Qt 6.9, KDE Frameworks 6.28 and libkdegames.

```sh
cmake -B build
cmake --build build
ctest --test-dir build
```

## Source layout

- `src/core` – puzzle generation, rules, scoring and saved games. No UI code.
- `src/board` – the QML board and its models.
- `src/desktop` – the main window.
- `doc` – the handbook.
- `autotests` – unit tests.

## License

KrossMath is licensed under GPL-2.0-or-later. See the `LICENSES` directory.
