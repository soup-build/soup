// <copyright file="main.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

// Runs a small test program under the process monitor of this platform and checks
// what the monitor reports. Usage: monitor-host-tests <path of monitor-test-target>
// On Windows a second path follows, of the test program for the other architecture.

#if defined(__linux__)
#include <sys/wait.h>
#include <unistd.h>
#elif defined(_WIN32)
#define NOMINMAX
#include <crtdbg.h>
#include <windows.h>

// The monitor interface has methods with these names
#ifdef SearchPath
#undef SearchPath
#endif
#ifdef CreateProcess
#undef CreateProcess
#endif
#endif

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

import Monitor.Host;
import Opal;
import Soup.Test.Assert;

using namespace Opal;
using namespace Soup::Test;

#include "process-tests.h"

#if defined(__linux__)
#include "linux/linux-process-tests.h"
#elif defined(_WIN32)
#include "windows/windows-process-tests.h"
#endif

int RunTests(int argc, char **argv) {
#if defined(_WIN32)
	const int TargetCount = 2;
	auto usage = "<path of monitor-test-target> <path of the one for the other architecture>";
#else
	const int TargetCount = 1;
	auto usage = "<path of monitor-test-target>";
#endif
	if (argc != TargetCount + 1) {
		std::cout << "Usage: monitor-host-tests " << usage << std::endl;
		return 2;
	}

	auto targets = std::vector<std::string>();
	for (int i = 1; i <= TargetCount; i++) {
		auto target = std::filesystem::absolute(argv[i]);
		if (!std::filesystem::exists(target)) {
			std::cout << "The test program does not exist: " << target.string() << std::endl;
			return 2;
		}

		targets.push_back(target.generic_string());
	}

	auto missing = Monitor::Tests::Platform::FindMissingRequirement();
	if (!missing.empty()) {
		std::cout << "The monitor needs this file, see the test-monitor script: " << missing
				  << std::endl;
		return 2;
	}

	// Per-run directory, so concurrent runs do not collide
	auto root =
		std::filesystem::temp_directory_path() /
		std::format("soup-monitor-host-tests-{}", Monitor::Tests::Platform::GetOwnProcessId());
	std::error_code ignored;
	std::filesystem::remove_all(root, ignored);
	std::filesystem::create_directories(root);
	root = std::filesystem::canonical(root);

	std::cout << "Running Tests..." << std::endl;

	auto context = Monitor::Tests::TestContext(
		targets[0], TargetCount > 1 ? targets[1] : std::string(), root);
	TestState state = {0, 0};

	state += Monitor::Tests::RunProcessTests(context);
#if defined(__linux__)
	state += Monitor::Tests::RunLinuxProcessTests(context);
#elif defined(_WIN32)
	state += Monitor::Tests::RunWindowsProcessTests(context);
#endif

	std::cout << state.PassCount << " PASSED." << std::endl;
	std::cout << state.FailCount << " FAILED." << std::endl;

	// Best effort: a leftover process may still hold the directory
	std::filesystem::remove_all(root, ignored);

	return state.FailCount == 0 ? 0 : 1;
}

int main(int argc, char **argv) {
	Monitor::Tests::Platform::DisableErrorDialogs();
	try {
		return RunTests(argc, argv);
	} catch (const std::exception &error) {
		std::cout << "The tests could not run: " << error.what() << std::endl;
		return 2;
	} catch (...) {
		std::cout << "The tests could not run: unknown error" << std::endl;
		return 2;
	}
}
