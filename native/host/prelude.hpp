// SPDX-License-Identifier: GPL-2.0-or-later
// Common includes for every host module (Unicode Win32, core engine, policy, store, log).
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../windows_core.hpp"
#include "../input_policy.hpp"
#include "../personal_store.hpp"
#include "../diagnostics.hpp"
#include <shellapi.h>
#include <shlobj.h>
#include <uiautomation.h>
#include <oleacc.h>
#include <wtsapi32.h>
#include <atomic>
#include <thread>
#include <chrono>
#include <cstdio>
#include <sstream>

using namespace viet_keyboard;
