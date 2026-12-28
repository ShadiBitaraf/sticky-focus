# Sticky Focus

A small C++/Qt desktop notebook for incremental goals and focus sessions. Built for studying and job applications: keep a task visible, make one small step, and grow a plant as focus sessions finish.

**Version: 0.1.0, implementation batch 1.** Portable core tests were executed in Linux; Qt compilation, persistence integration tests, and the visual interface still require a Qt-equipped machine. See `docs/VALIDATION.md` for exact evidence. This is a development handoff, not a production-certified release.

## What's in this batch

- Tasks and counter goals (for example, ten clicks for ten applications), editing, confirmed deletion.
- One level of subtasks under collapsible groups. Empty groups are not complete.
- Focus timer: start, pause, resume, reset, and one completion event per session.
- Local JSON state, checked replacement on save, explicit failure feedback, and retry.
- Restore an interrupted running timer as paused; original bad files are preserved until you explicitly recover them.
- Notebook lock so a second process cannot edit the same state concurrently.
- Compact/expanded window, optional pin-on-top, reachable-position restoration, simple plant stages, and visual completion feedback.

Completion sounds/custom audio, badges, undo history, session analytics, tray support, and OS-specific suspend handling are follow-up work. The mute field is reserved in the version-1 state format but no sound control is exposed yet.

## Unzip into your new repository

The ZIP contains files at its root; it has no `.git` folder, compiled executables, personal notes, or dependency downloads. Extract into a **new or empty `sticky-focus` repository**. Review before overwriting an existing README/CMake file. Then run the commands below in that folder. No Git history has been manufactured and no remote repository has been published.

## Build on macOS

Requirements: Xcode Command Line Tools (C++17 compiler), CMake 3.21+, Qt 6.4+ including Qt Quick/Quick Controls, and Python 3 for the optional standalone checks. With Homebrew already installed:

```sh
brew install cmake qt
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/sticky_focus.app/Contents/MacOS/sticky_focus
```

These are target instructions, not commands already verified on the user's Mac. If using the official Qt installer instead, set `CMAKE_PREFIX_PATH` to your Qt kit's macOS directory. Qt Creator can open the root CMakeLists.txt. No Python runtime is used by the application itself.

For an isolated notebook that cannot alter your default app data:

```sh
./build/sticky_focus.app/Contents/MacOS/sticky_focus --data-dir "$PWD/.local-data/manual-test"
```

To exercise QML loading and exit after one second, always using a temporary notebook:

```sh
./build/sticky_focus.app/Contents/MacOS/sticky_focus --smoke-test
```

CTest includes that smoke test with Qt's offscreen backend. It checks root-window creation, not pixels, desktop pinning, or every interaction. Run the app normally and complete `docs/MAC_ACCEPTANCE.md` too.

## Build on Linux with Qt

Install your distribution's Qt 6 development libraries plus QML runtime modules for Quick, Controls, Layouts, Window, Templates, WorkerScript and Models, then:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/sticky_focus
```

The included GitHub Actions workflow is provided for future target verification. It has not run on GitHub as part of this handoff.

## Test the portable core without Qt

Only a C++17 compiler and Python 3 are required:

```sh
python3 scripts/check_core.py
python3 scripts/check_core.py --sanitize
python3 scripts/check_core.py --benchmark
```

For per-sample evidence, use `python3 scripts/check_core.py --benchmark --raw-csv measurements/local/my-run.csv`.

Sanitizers require compiler/runtime support. Benchmarks use a separate optimized, unsanitized build. Build products from this script go into a temporary directory and are cleaned automatically. Set `CXX` if your compiler is not named `c++`.

Alternatively, with CMake but no Qt:

```sh
cmake -S . -B build-core -DSTICKY_BUILD_APP=OFF -DCMAKE_BUILD_TYPE=Debug
cmake --build build-core --parallel 2
ctest --test-dir build-core --output-on-failure
```

## Data and recovery

The app displays its actual notebook path in the footer tooltip and accepts `--data-dir`. The default is Qt's local application-data directory for organization `StickyFocus` and app `Sticky Focus` (platform dependent).

- Task IDs are decimal strings in JSON, avoiding floating-point loss for 64-bit IDs. IDs are not reused after deletion/restart within a valid notebook sequence.
- Limits: 1,000 tasks, 200 Unicode scalar values per title in the core (the UI also applies its 200 UTF-16-unit input cap), 1–10,000 steps per target, a 5 MiB state file, and 1–180 minute sessions in the UI.
- Corrupt/unsupported files open a blocked empty view with recovery instructions. They are **not** silently replaced. Confirmed recovery renames the original to `notebook.json.recovered-...` in the same folder before creating new state.
- Save failures keep changes in memory and show a retry action. Closing with unsaved changes asks whether to keep open, retry, or discard.
- Timer transitions save immediately and running timers checkpoint every five seconds. After forced termination, recent unsaved elapsed time may be lost (normally up to the checkpoint interval, longer if saves fail or the process is suspended). Reopening resumes paused, not automatically running.
- Normal close pauses the timer and saves. A collapsed window is still running. Closing exits the app; this batch has no tray/menu-bar daemon.
- QSaveFile avoids partial destination replacement in its documented write/commit flow. There is no claim of universal power-loss durability or cross-machine synchronization.
- No network calls, accounts, AI processing, or external telemetry are implemented. Notes are plain local JSON, not encrypted storage.

## Important first-batch limits

The GUI/persistence adapter is source-complete but uncompiled here because this environment lacks Qt/CMake and package downloads were unavailable. Native macOS behavior, fonts, keyboard navigation, mixed-DPI screens, accessibility, and suspend/wake need target testing. UI operations and saves share one event loop; responsiveness at the declared maximum size is unmeasured. The plant reflects lifetime completed sessions, not calendar days or measured productivity. The memory-backed core uses standard containers and is not a microcontroller firmware implementation.

## Origin and ownership

The user's original coursework included `quest7/Pet_Store`, `quest8/Stacks.h`, and `quest9/String_List.h` in `ShadiBitaraf/CS2A-CppProjects`. This project draws on the concepts rather than copying instructor scaffolding. All application source in this batch was drafted with AI assistance; the user should build, inspect, modify, and understand it before claiming personal implementation expertise. See `docs/LEARNING_GUIDE.md` for walkthrough exercises. A project license has not been selected; choose one deliberately before inviting reuse.

Start with `docs/COMPONENTS.md`, `docs/ENGINEERING_LOG.md`, and `docs/MAC_ACCEPTANCE.md`.
