// <copyright file="tracee-gone-exception.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once

namespace Monitor::Linux {
	/// <summary>
	/// The traced task was killed between its stop and our attempt to read its state
	/// </summary>
	class TraceeGoneException : public std::runtime_error {
	public:
		TraceeGoneException() : std::runtime_error("The traced task is gone") {
		}
	};
}
