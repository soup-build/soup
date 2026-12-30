// <copyright file="build-history-checker-tests.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <chrono>
#include <format>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

export module Soup.Core.Tests:BuildHistoryCheckerTests;

import Monitor.Host;
import Opal;
import Soup.Core;
import Soup.Test.Assert;

using namespace Opal;
using namespace Opal::System;
using namespace Soup::Test;
using namespace std::chrono;
using namespace std::chrono_literals;

namespace Soup::Core::UnitTests {
	export class BuildHistoryCheckerTests {
	public:
		// [[Fact]]
		void IsOutdated_ZeroInput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Initialize the file system state
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({}));

			// Setup the input parameters
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto inputFiles = std::vector<FileId>({});

			// Perform the check
			auto uut = BuildHistoryChecker(fileSystemState);
			bool result = uut.IsOutdated(evaluateTime, inputFiles);

			// Verify the results
			Assert::IsFalse(result, "Verify the result is false.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// [[Fact]]
		void IsOutdated_SingleInput_UnknownInputFile() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			// Initialize the file system state
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{2, Path("C:/Root/Input.cpp")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({}));

			// Setup the input parameters
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto inputFiles = std::vector<FileId>({
				2,
			});

			// Perform the check
			auto uut = BuildHistoryChecker(fileSystemState);
			bool result = uut.IsOutdated(evaluateTime, inputFiles);
			Assert::IsTrue(result, "Verify the result is true.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"INFO: File Missing [C:/Root/Input.cpp]",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"TryGetLastWriteTime: C:/Root/Input.cpp",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void IsOutdated_SingleInput_DeletedInputFile() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			// Create the file state
			// Initialize the file system state
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{2, Path("C:/Root/Input.cpp")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{2, std::nullopt},
				}));

			// Setup the input parameters
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto inputFiles = std::vector<FileId>({
				2,
			});

			// Perform the check
			auto uut = BuildHistoryChecker(fileSystemState);
			bool result = uut.IsOutdated(evaluateTime, inputFiles);
			Assert::IsTrue(result, "Verify the result is true.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"INFO: File Missing [C:/Root/Input.cpp]",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void IsOutdated_SingleInput_Outdated() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Create the file state
			auto inputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 13min);

			// Initialize the file system state
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{2, Path("C:/Root/Input.cpp")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{2, inputTime},
				}));

			// Setup the input parameters
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto inputFiles = std::vector<FileId>({
				2,
			});

			// Perform the check
			auto uut = BuildHistoryChecker(fileSystemState);
			bool result = uut.IsOutdated(evaluateTime, inputFiles);

			// Verify the results
			Assert::IsTrue(result, "Verify the result is true.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"INFO: File altered after last evaluate [C:/Root/Input.cpp]",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// [[Fact]]
		void IsOutdated_SingleInput_UpToDate() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Create the file state
			auto inputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);

			// Initialize the file system state
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{2, Path("C:/Root/Input.cpp")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{2, inputTime},
				}));

			// Setup the input parameters
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto inputFiles = std::vector<FileId>({
				2,
			});

			// Perform the check
			auto uut = BuildHistoryChecker(fileSystemState);
			bool result = uut.IsOutdated(evaluateTime, inputFiles);

			// Verify the results
			Assert::IsFalse(result, "Verify the result is false.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// [[Fact]]
		void IsOutdated_MultipleInputs_RelativeAndAbsolute() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Create the file state
			auto inputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);

			// Initialize the file system state
			auto fileSystemState = FileSystemState(
				4,
				std::unordered_map<FileId, Path>({
					{2, Path("C:/Root/Input.cpp")},
					{3, Path("C:/Input.h")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{2, inputTime},
					{3, inputTime},
				}));

			// Setup the input parameters
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto inputFiles = std::vector<FileId>({
				2,
				3,
			});

			// Perform the check
			auto uut = BuildHistoryChecker(fileSystemState);
			bool result = uut.IsOutdated(evaluateTime, inputFiles);

			// Verify the results
			Assert::IsFalse(result, "Verify the result is false.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A file where the path says there is a directory is not found as one, which is out of date
		// [[Fact]]
		void IsOutdated_FileWhereDirectoryWas_Outdated() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto afterTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 13min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockFile(Path("C:/Root/Out"), std::make_shared<MockFile>(afterTime));

			// Initialize the file system state
			auto fileSystemState = FileSystemState(
				5,
				std::unordered_map<FileId, Path>({
					{2, Path("C:/Root/Out/")},
				}));

			// Perform the check
			auto uut = BuildHistoryChecker(fileSystemState);
			bool result = uut.IsOutdated(evaluateTime, 2);

			// Verify the results
			Assert::IsTrue(result, "Verify the result is true.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"INFO: File Missing [C:/Root/Out/]",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"TryGetLastWriteTime: C:/Root/Out/",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// A directory only has to be there, also when its path does not say it is one
		// [[Fact]]
		void IsOutdated_DirectoryKnownAsFile_UpToDate() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto afterTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 13min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockDirectory(
				Path("C:/Root/Out"), std::make_shared<MockDirectory>(afterTime));

			// Initialize the file system state
			auto fileSystemState = FileSystemState(
				5,
				std::unordered_map<FileId, Path>({
					{2, Path("C:/Root/Out")},
				}));

			// Perform the check
			auto uut = BuildHistoryChecker(fileSystemState);
			bool result = uut.IsOutdated(evaluateTime, 2);

			// Verify the results
			Assert::IsFalse(result, "Verify the result is false.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"TryGetLastWriteTime: C:/Root/Out",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void IsAnyDirectoryAltered_ZeroDirectories() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto beforeTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto afterTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 13min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockDirectory(
				Path("C:/Root/First/"), std::make_shared<MockDirectory>(afterTime));

			// Initialize the file system state
			auto fileSystemState = FileSystemState(
				5,
				std::unordered_map<FileId, Path>({
					{2, Path("C:/Root/First/")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
				}));

			// Setup the input parameters
			auto directories = std::vector<FileId>({});

			// Perform the check
			auto uut = BuildHistoryChecker(fileSystemState);
			bool result = uut.IsAnyDirectoryAltered(evaluateTime, directories);

			// Verify the results
			Assert::IsFalse(result, "Verify the result is false.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void IsAnyDirectoryAltered_SingleDirectory_NotAltered() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto beforeTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto afterTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 13min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockDirectory(
				Path("C:/Root/First/"), std::make_shared<MockDirectory>(beforeTime));

			// Initialize the file system state
			auto fileSystemState = FileSystemState(
				5,
				std::unordered_map<FileId, Path>({
					{2, Path("C:/Root/First/")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
				}));

			// Setup the input parameters
			auto directories = std::vector<FileId>({
				2,
			});

			// Perform the check
			auto uut = BuildHistoryChecker(fileSystemState);
			bool result = uut.IsAnyDirectoryAltered(evaluateTime, directories);

			// Verify the results
			Assert::IsFalse(result, "Verify the result is false.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"TryGetLastWriteTime: C:/Root/First/",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// A directory altered at the time of the run was altered by the run
		// [[Fact]]
		void IsAnyDirectoryAltered_SingleDirectory_SameTime() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto beforeTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto afterTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 13min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockDirectory(
				Path("C:/Root/First/"), std::make_shared<MockDirectory>(evaluateTime));

			// Initialize the file system state
			auto fileSystemState = FileSystemState(
				5,
				std::unordered_map<FileId, Path>({
					{2, Path("C:/Root/First/")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
				}));

			// Setup the input parameters
			auto directories = std::vector<FileId>({
				2,
			});

			// Perform the check
			auto uut = BuildHistoryChecker(fileSystemState);
			bool result = uut.IsAnyDirectoryAltered(evaluateTime, directories);

			// Verify the results
			Assert::IsFalse(result, "Verify the result is false.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"TryGetLastWriteTime: C:/Root/First/",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void IsAnyDirectoryAltered_SingleDirectory_Altered() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto beforeTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto afterTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 13min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockDirectory(
				Path("C:/Root/First/"), std::make_shared<MockDirectory>(afterTime));

			// Initialize the file system state
			auto fileSystemState = FileSystemState(
				5,
				std::unordered_map<FileId, Path>({
					{2, Path("C:/Root/First/")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
				}));

			// Setup the input parameters
			auto directories = std::vector<FileId>({
				2,
			});

			// Perform the check
			auto uut = BuildHistoryChecker(fileSystemState);
			bool result = uut.IsAnyDirectoryAltered(evaluateTime, directories);

			// Verify the results
			Assert::IsTrue(result, "Verify the result is true.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"INFO: Directory altered after last evaluate [C:/Root/First/]",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"TryGetLastWriteTime: C:/Root/First/",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void IsAnyDirectoryAltered_MultipleDirectories_OneAltered() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto beforeTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto afterTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 13min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockDirectory(
				Path("C:/Root/First/"), std::make_shared<MockDirectory>(beforeTime));
			fileSystem->CreateMockDirectory(
				Path("C:/Root/Second/"), std::make_shared<MockDirectory>(afterTime));

			// Initialize the file system state
			auto fileSystemState = FileSystemState(
				5,
				std::unordered_map<FileId, Path>({
					{2, Path("C:/Root/First/")},
					{3, Path("C:/Root/Second/")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
				}));

			// Setup the input parameters
			auto directories = std::vector<FileId>({
				2,
				3,
			});

			// Perform the check
			auto uut = BuildHistoryChecker(fileSystemState);
			bool result = uut.IsAnyDirectoryAltered(evaluateTime, directories);

			// Verify the results
			Assert::IsTrue(result, "Verify the result is true.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"INFO: Directory altered after last evaluate [C:/Root/Second/]",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"TryGetLastWriteTime: C:/Root/First/",
					"TryGetLastWriteTime: C:/Root/Second/",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// A directory that is gone is found by the check of the inputs
		// [[Fact]]
		void IsAnyDirectoryAltered_SingleDirectory_Missing() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto beforeTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto afterTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 13min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			// Initialize the file system state
			auto fileSystemState = FileSystemState(
				5,
				std::unordered_map<FileId, Path>({
					{2, Path("C:/Root/First/")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
				}));

			// Setup the input parameters
			auto directories = std::vector<FileId>({
				2,
			});

			// Perform the check
			auto uut = BuildHistoryChecker(fileSystemState);
			bool result = uut.IsAnyDirectoryAltered(evaluateTime, directories);

			// Verify the results
			Assert::IsFalse(result, "Verify the result is false.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"TryGetLastWriteTime: C:/Root/First/",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}
	};
}
