// <copyright file="exit-code-process.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <functional>
#include <string>
#include <vector>

export module Soup.Core.Tests:ExitCodeProcess;

import Monitor.Host;
import Opal;

using namespace Opal;
using namespace Opal::System;

namespace Soup::Core {
	/// <summary>
	/// A process that ends with the given exit code once its optional wait returns
	/// </summary>
	export class ExitCodeProcess : public Monitor::IMonitorProcess {
	public:
		ExitCodeProcess(int exitCode, std::function<void()> waitForExit)
			: _exitCode(exitCode),
			  _waitForExit(std::move(waitForExit)) {
		}

		void Start() override final {
		}
		void WaitForExit() override final {
			if (_waitForExit)
				_waitForExit();
		}
		int GetExitCode() override final {
			return _exitCode;
		}
		std::string GetStandardOutput() override final {
			return std::string();
		}
		std::string GetStandardError() override final {
			return std::string();
		}
		std::vector<Monitor::LeftBehindProcess> GetLeftBehindProcesses() override final {
			return {};
		}

	private:
		int _exitCode;
		std::function<void()> _waitForExit;
	};
} // namespace Soup::Core
