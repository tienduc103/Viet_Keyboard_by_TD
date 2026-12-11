# native/host — Windows hook host (VietKeyboard.exe)

`native/windows_host.cpp` was one 2,449-line file. It is now a composition root of
19 lines plus the modules below. Behavior is unchanged; see "Verification".

## Layers (dependencies only point downward)

```text
windows_host.cpp            wWinMain: build LaunchContext, run a command or the host
  cli.hpp                   one-shot commands (--status, --learn, --self-test, ...)
  app.hpp                   resident host: mutex, startup steps, message loop, shutdown
    host_window.hpp         hidden window: tray menu, WM_COMMAND, worker results, timers
      integration_harness   timer-driven foreground harness on the owned test windows
      personal_window       personal dictionary manager
      playground_window     owned test editor
      shell_shortcuts       Start Menu / Startup .lnk
      telemetry             stats records, hook watchdog, mode record
        keyboard_hook       low-level keyboard/mouse hooks, eligibility, per-key flow
          text_injection    SendInput of the Unicode delta, fail-safe on rejection
            tray            notification icon, tooltip, warning balloon
          learning          queue learned choices for PersonalWorker; apply loaded data
          focus_permit      focus epoch, permit published by the worker, focus events
    accessibility_worker    worker thread: classify focused control off the hook thread
      uia_metadata          UIA/MSAA metadata of the focused control (never text values)
    focus_inspector         --inspect-focus diagnostic
    self_test               --self-test, --benchmark-context, --benchmark-boundary
  launch.hpp                arguments, per-user paths
    storage                 state directory, legacy import, settings load/save
    platform                Win32 helpers without host state
    state                   all process-wide state, in its original definition order
    constants               classes, messages, timers, IDs, bit masks, budgets
    prelude                 Win32 + core (windows_core, input_policy, personal_store, diagnostics)
```

Core logic that does not depend on Windows UI stays outside this folder and is shared
with the TSF preview: `windows_core.hpp`, `input_policy.hpp`, `personal_store.hpp`,
`diagnostics.hpp`.

## Rules

- One translation unit. Each header includes what it uses and wraps its code in an
  anonymous namespace, so everything keeps internal linkage, as before the split.
  The build scripts and CMake still compile only `windows_host.cpp`.
- Include a module only from `windows_host.cpp` or another module here. Never from
  `tsf_service.cpp`, `bridge.cpp` or tests.
- New state goes in `state.hpp` with a comment that names the owning module.
  Do not reorder existing globals: `PersonalWorker` and `ActivityLog` own threads and
  are destroyed in reverse order on the early-return paths.
- Literal IDs and bit masks belong in `constants.hpp`. The harness drives the personal
  window through the same control IDs as the window itself.
- The hook rules in `AGENTS.md` apply unchanged: no disk, network, COM wait or log
  call in `keyboard()`; only counters and `PostMessageW`.
- `activityLog.write` calls in any file here are checked by
  `scripts/test_activity_log.py`, which scans `windows_host.cpp` and `native/host/*.hpp`.

## Verification of the split (30/11/2026, on f2e087e)

- Phase A (moving line ranges into modules) and B1 (naming constants), commit 8cd5d42:
  built with `-O2 -g0`, the exe is identical byte for byte to the one from f2e087e except
  the PE timestamp and PDB GUID, the same bytes that differ between two builds of the
  unchanged source.
- Phase B2 (helpers, CLI/startup functions, self-test sections): self-test 5,294 checks as
  before; 17 CLI cases give the same exit code and output as the f2e087e exe; Python 67,
  TSF 8, personal 64, activity log 8 + 18 calls (18 in f2e087e too), vendor 19 files;
  foreground harness `test_personal_focus.py` 6 checks and `test_integration.py` 32 cases,
  learning 17 + restart 2, log without typed text.
