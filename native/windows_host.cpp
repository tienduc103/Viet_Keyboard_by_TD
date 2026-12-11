// SPDX-License-Identifier: GPL-2.0-or-later
// Portable Windows input host. Bounded self-typed context stays only in RAM.
// Composition root of VietKeyboard.exe: the modules under native/host form one translation
// unit in dependency order (see native/host/README.md); this file only dispatches.
#include "host/prelude.hpp"
#include "host/cli.hpp"
#include "host/app.hpp"

int WINAPI wWinMain(HINSTANCE app, HINSTANCE, PWSTR, int) {
    instance = app;
    QueryPerformanceFrequency(&qpcFrequency);
    LaunchContext launch;
    launch.arguments = commandLineArguments();
    launch.argument = launch.arguments.empty() ? L"" : launch.arguments[0];
    if (!resolveLaunchPaths(launch)) { output("Personal path is too long\n"); return 30; }
    if (auto exitCode = runCommand(launch)) return *exitCode;
    return runHost(launch);
}
