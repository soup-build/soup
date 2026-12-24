// <copyright file="main.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

// Runs a small test program under the process monitor of this platform and checks
// what the monitor reports. Usage: monitor-host-tests <path of monitor-test-target>

#if defined(__linux__)
#include <sys/wait.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

import Monitor.Host;
import Opal;
import Soup.Test.Assert;

using namespace Opal;
using namespace Soup::Test;

#include "process-tests.h"

#if defined(__linux__)
#include "linux/linux-process-tests.h"
#endif

int main(int argc, char **argv) {
	if (argc != 2) {
		std::cout << "Usage: monitor-host-tests <path of monitor-test-target>" << std::endl;
		return 2;
	}

	auto target = std::filesystem::absolute(argv[1]);
	if (!std::filesystem::exists(target)) {
		std::cout << "The test program does not exist: " << target.string() << std::endl;
		return 2;
	}

	// A fresh directory for the files the test program touches
	auto root = std::filesystem::temp_directory_path() / "soup-monitor-host-tests";
	std::filesystem::remove_all(root);
	std::filesystem::create_directories(root);
	root = std::filesystem::canonical(root);

	std::cout << "Running Tests..." << std::endl;

	auto context = Monitor::Tests::TestContext(target.generic_string(), root);
	TestState state = {0, 0};

	state += Monitor::Tests::RunProcessTests(context);
#if defined(__linux__)
	state += Monitor::Tests::RunLinuxProcessTests(context);
#endif

	std::filesystem::remove_all(root);

	std::cout << state.PassCount << " PASSED." << std::endl;
	std::cout << state.FailCount << " FAILED." << std::endl;

	return state.FailCount == 0 ? 0 : 1;
}
