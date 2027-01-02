module;

#ifdef _WIN32
#include <windows.h>

#ifdef SearchPath
#undef SearchPath
#endif
#ifdef CreateProcess
#undef CreateProcess
#endif

#pragma warning(push)
#if _MSC_VER > 1400
#pragma warning(disable : 6102 6103)
#endif
#include <strsafe.h>
#pragma warning(pop)

#elif defined(__linux__)

#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/prctl.h>
#include <sys/ptrace.h>
#include <sys/reg.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <sys/user.h>
#include <sys/wait.h>
#include <unistd.h>

#include <elf.h>

#include "linux/environment.h"
#include <seccomp.h>

#endif

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#define _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <codecvt>
#include <filesystem>
#include <format>
#include <functional>
#include <iostream>
#include <locale>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

export module Monitor.Host;
#if defined(_WIN32)
import Detours;
#endif
import Monitor.Shared;
import Opal;

using namespace Opal;

#define MONITOR_IMPLEMENTATION

#include "mock/mock-monitor-process-manager.h"
#include "scoped-monitor-process-manager-register.h"

#if defined(_WIN32)
#include "windows/windows-monitor-process-manager.h"
#include "windows/windows-system-logger-monitor.h"
#include "windows/windows-system-monitor-fork.h"
#elif defined(__linux__)
#include "linux/linux-monitor-process-manager.h"
#endif
