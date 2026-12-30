// <copyright file="build-history-checker.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <algorithm>
#include <chrono>
#include <vector>

export module Soup.Core:BuildHistoryChecker;

import Opal;
import :FileSystemState;

using namespace Opal;

namespace Soup::Core {
	export class BuildHistoryChecker {
	private:
		FileSystemState &_fileSystemState;

	public:
		BuildHistoryChecker(FileSystemState &fileSystemState)
			: _fileSystemState(fileSystemState) {
		}

		/// <summary>
		/// Perform a check if the last evaluate time is outdated with
		/// respect to the input files
		/// </summary>
		bool IsOutdated(
			std::chrono::time_point<std::chrono::file_clock> lastEvaluateTime, FileId inputFile) {
			bool isDirectory = false;
			auto lastWriteTime = _fileSystemState.GetLastWriteTime(inputFile, isDirectory);
			const auto &targetFilePath = _fileSystemState.GetFilePath(inputFile);

			// Perform the final check
			if (!lastWriteTime.has_value()) {
				// The input was missing
				Log::Info("File Missing [{}]", targetFilePath.ToString());
				return true;
			} else if (targetFilePath.HasFileName()) {
				if (isDirectory) {
					// A directory that is moved into place keeps its write time
					Log::Info("Directory found where a file was [{}]", targetFilePath.ToString());
					return true;
				} else if (lastWriteTime.value() > lastEvaluateTime) {
					Log::Info("File altered after last evaluate [{}]", targetFilePath.ToString());
					return true;
				} else {
					return false;
				}
			} else {
				// Only check existence for directories
				return false;
			}
		}

		/// <summary>
		/// Check if an entry was added to or removed from a directory the operation enumerated
		/// </summary>
		bool IsAnyDirectoryAltered(
			std::chrono::time_point<std::chrono::file_clock> lastEvaluateTime,
			const std::vector<FileId> &directories) {
			auto findAltered =
				std::find_if(directories.begin(), directories.end(), [&](FileId directory) {
					auto lastWriteTime = _fileSystemState.GetLastWriteTime(directory);
					return lastWriteTime.has_value() && lastWriteTime.value() > lastEvaluateTime;
				});
			auto isAltered = findAltered != directories.end();
			if (isAltered) {
				Log::Info(
					"Directory altered after last evaluate [{}]",
					_fileSystemState.GetFilePath(*findAltered).ToString());
			}

			return isAltered;
		}

		/// <summary>
		/// Perform a check if the requested inputs are outdated with
		/// respect to the last build time
		/// </summary>
		bool IsOutdated(
			std::chrono::time_point<std::chrono::file_clock> lastEvaluateTime,
			const std::vector<FileId> &inputFiles) {
			for (auto &file : inputFiles) {
				if (IsOutdated(lastEvaluateTime, file)) {
					return true;
				}
			}

			return false;
		}
	};
}
