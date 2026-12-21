// <copyright file="format-utils.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <chrono>
#include <string>

export module Soup.Core:FormatUtils;

namespace Soup::Core {
	/// <summary>
	/// A utility class for formatting string values
	/// </summary>
	export class FormatUtils {
	public:
		static std::string FormatBool(bool value) {
			return value ? "true" : "false";
		}
		
		static std::string FormatTime(std::chrono::time_point<std::chrono::file_clock> time) {
			auto sys_time = std::chrono::floor<std::chrono::microseconds>(
				std::chrono::clock_cast<std::chrono::system_clock>(time));
			return std::format("{:%Y-%m-%d %H:%M:%S}", sys_time);
		}
	};
}
