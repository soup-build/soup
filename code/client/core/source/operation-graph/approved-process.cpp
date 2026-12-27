// <copyright file="approved-process.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

export module Soup.Core:ApprovedProcess;

export namespace Soup::Core {
	/// <summary>
	/// A process an operation is known to leave running, and why it has to exist
	/// </summary>
	class ApprovedProcess {
	public:
		// The file name of the executable, without a directory
		std::string Name;
		std::string Reason;

	public:
		ApprovedProcess()
			: Name(),
			  Reason() {
		}

		ApprovedProcess(std::string name, std::string reason)
			: Name(std::move(name)),
			  Reason(std::move(reason)) {
		}

		/// <summary>
		/// Check if the approval is for an executable with this file name. Windows does
		/// not tell file names apart by case. Only ASCII letters are compared that way, any
		/// other difference is not a match.
		/// </summary>
		bool IsMatch(std::string_view executableName) const {
#if defined(_WIN32)
			auto toLower = [](char value) {
				return value >= 'A' && value <= 'Z' ? static_cast<char>(value - 'A' + 'a') : value;
			};
			return std::ranges::equal(Name, executableName, {}, toLower, toLower);
#else
			return Name == executableName;
#endif
		}

		/// <summary>
		/// Combine the names and reasons that a build extension passed as two lists
		/// </summary>
		static std::vector<ApprovedProcess> Combine(
			std::vector<std::string> names, std::vector<std::string> reasons) {
			if (names.size() != reasons.size())
				throw std::runtime_error("Approved processes must have a name and a reason each.");

			auto result = std::vector<ApprovedProcess>();
			for (size_t i = 0; i < names.size(); i++)
				result.push_back(ApprovedProcess(std::move(names[i]), std::move(reasons[i])));
			return result;
		}

		/// <summary>
		/// Check the approvals of one operation, throws for the first one that is not valid
		/// </summary>
		static void Validate(const std::vector<ApprovedProcess> &approvedProcesses) {
			for (auto current = approvedProcesses.begin(); current != approvedProcesses.end();
				 ++current) {
				auto &name = current->Name;
				if (IsBlank(name))
					throw std::runtime_error("Approved process name must not be empty.");

				// A separator of either platform, an extension can run on both
				if (name.find_first_of("/\\") != std::string::npos || name == "." || name == "..") {
					throw std::runtime_error(
						std::format(
							"Approved process name must be a file name without a directory: \"{}\"",
							name));
				}

				if (IsBlank(current->Reason)) {
					throw std::runtime_error(
						std::format(
							"Approved process \"{}\" must have a reason why it has to exist.",
							name));
				}

				auto isDuplicate = std::any_of(
					approvedProcesses.begin(), current, [&](const ApprovedProcess &previous) {
						return previous.IsMatch(name);
					});
				if (isDuplicate) {
					throw std::runtime_error(
						std::format("Approved process \"{}\" is listed more than once.", name));
				}
			}
		}

		bool operator==(const ApprovedProcess &rhs) const = default;

	private:
		static bool IsBlank(std::string_view value) {
			return value.find_first_not_of(" \t\r\n") == std::string_view::npos;
		}
	};
}
