// <copyright file="locked-trace-listener.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <mutex>
#include <string>
#include <vector>

export module Soup.Core.Tests:LockedTraceListener;

import Opal;

using namespace Opal;
using namespace Opal::System;

namespace Soup::Core {
	/// <summary>
	/// A trace listener that can be written to from several worker threads
	/// </summary>
	export class LockedTraceListener : public TraceListener {
	public:
		LockedTraceListener()
			: TraceListener("", nullptr, true, false, false) {
		}

		std::vector<std::string> GetMessages() {
			auto lock = std::lock_guard<std::mutex>(_mutex);
			return _messages;
		}

		void WriteLine(const std::string &message) override final {
			auto lock = std::lock_guard<std::mutex>(_mutex);
			_messages.push_back(message);
		}

	private:
		std::mutex _mutex;
		std::vector<std::string> _messages;
	};
} // namespace Soup::Core
