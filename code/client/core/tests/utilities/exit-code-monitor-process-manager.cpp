// <copyright file="exit-code-monitor-process-manager.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

export module Soup.Core.Tests:ExitCodeMonitorProcessManager;

import Monitor.Host;
import Opal;
import :ExitCodeProcess;

using namespace Opal;
using namespace Opal::System;

namespace Soup::Core {
	/// <summary>
	/// A thread safe process manager that ends each process with the exit code
	/// registered for its executable and can hold one until another has started
	/// </summary>
	export class ExitCodeMonitorProcessManager : public Monitor::IMonitorProcessManager {
	public:
		std::map<std::string, int> ExitCodes;

		// Executable -> the executable that must have been created before it exits
		std::map<std::string, std::string> ExitsAfterCreated;

		// Set when a process gave up waiting, the test is not valid then
		bool WaitTimedOut() {
			auto lock = std::lock_guard<std::mutex>(_mutex);
			return _waitTimedOut;
		}

		std::vector<std::string> GetRequests() {
			auto lock = std::lock_guard<std::mutex>(_mutex);
			auto result = _requests;
			std::sort(result.begin(), result.end());
			return result;
		}

		std::shared_ptr<Monitor::IMonitorProcess> CreateMonitorProcess(
			const Path &executable,
			std::vector<std::string> /*arguments*/,
			const Path & /*workingDirectory*/,
			const std::map<std::string, std::string> & /*environmentVariables*/,
			std::shared_ptr<Monitor::ISystemAccessMonitor> /*monitor*/,
			bool /*enableAccessChecks*/,
			bool /*partialMonitor*/,
			std::vector<Path> /*allowedReadAccess*/,
			std::vector<Path> /*allowedWriteAccess*/) override final {
			auto lock = std::lock_guard<std::mutex>(_mutex);
			auto request = "CreateMonitorProcess: " + executable.ToString();
			_requests.push_back(request);
			_created.notify_all();

			auto waitForExit = std::function<void()>();
			auto findExitsAfter = ExitsAfterCreated.find(executable.ToString());
			if (findExitsAfter != ExitsAfterCreated.end()) {
				auto waitRequest = "CreateMonitorProcess: " + findExitsAfter->second;
				waitForExit = [this, waitRequest]() {
					auto waitLock = std::unique_lock<std::mutex>(_mutex);
					auto wasCreated = _created.wait_for(waitLock, std::chrono::seconds(60), [&]() {
						return std::find(_requests.begin(), _requests.end(), waitRequest) !=
							   _requests.end();
					});
					if (!wasCreated)
						_waitTimedOut = true;
				};
			}

			auto findExitCode = ExitCodes.find(executable.ToString());
			return std::make_shared<ExitCodeProcess>(
				findExitCode != ExitCodes.end() ? findExitCode->second : 0, std::move(waitForExit));
		}

	private:
		std::mutex _mutex;
		std::condition_variable _created;
		std::vector<std::string> _requests;
		bool _waitTimedOut = false;
	};
} // namespace Soup::Core
