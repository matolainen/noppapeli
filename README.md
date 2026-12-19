# Noppapeli

Noppapeli is a dice game. You can play it in a Linux terminal, or in a browser against a local server. The rules are in `rules/game.md`.

These same instructions are printed when either program is started with `--help` or `-h`.

## Requirements

- A C++20 compiler, such as `g++` or `clang++`
- CMake 3.16 or newer
- Network access the first time CMake configures the project, so it can download GoogleTest, nlohmann/json, and cpp-httplib
- For the browser tests: Node.js 20 or newer, and npm

## Build

From the repository root:

```bash
cmake -S . -B build
cmake --build build
```

That produces:

- `build/noppapeli` — the terminal game
- `build/noppapeli_server` — the browser game server
- `build/game_tests` — the C++ unit tests

## Run the terminal game

From the repository root:

```bash
./build/noppapeli
```

The game asks for the mode, names, dice count, and round count. High scores are stored in `highscores.txt` in the current directory.

```bash
./build/noppapeli --help
```

## Run the browser game

From the repository root:

```bash
./build/noppapeli_server
```

Then open http://127.0.0.1:8080 in a browser.

The default port is 8080, and the default web root is `www` in the current directory. You can pass both:

```bash
./build/noppapeli_server 8080 www
```

```bash
./build/noppapeli_server --help
```

## Unit tests

Build first, then from the repository root:

```bash
ctest --test-dir build --output-on-failure
```

You can also run the test binary directly:

```bash
./build/game_tests
```

## Browser tests

The Playwright suite needs `build/noppapeli_server`. Build the project first, then:

```bash
cd e2e
npm install
npx playwright install chromium
npm test
```

`npm test` starts the server on port 4173 and runs the lobby, room, and solo tests.

To watch the browser while the tests run:

```bash
npm run test:headed
```

To typecheck the Playwright sources:

```bash
npx tsc --noEmit
```
