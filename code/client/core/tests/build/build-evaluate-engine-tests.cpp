// <copyright file="build-evaluate-engine-tests.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

export module Soup.Core.Tests:BuildEvaluateEngineTests;

import Monitor.Host;
import Opal;
import Soup.Core;
import Soup.Test.Assert;
import :ExitCodeMonitorProcessManager;
import :LockedTraceListener;

using namespace Opal;
using namespace Opal::System;
using namespace Soup::Test;
using namespace std::chrono;
using namespace std::chrono_literals;

namespace Soup::Core::UnitTests {
	export class BuildEvaluateEngineTests {
		static const long GENERIC_WRITE = 0x40000000L;

	private:
		static bool Contains(const std::vector<std::string> &values, std::string_view value) {
			return std::find(values.begin(), values.end(), value) != values.end();
		}

	public:
		// [[Fact]]
		void Initialize() {
			auto fileSystemState = FileSystemState();
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
		}

		// [[Fact]]
		void Evaluate_NoOperations() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState();

			// Register the test process manager
			auto processManager = std::make_shared<MockProcessManager>();
			auto scopedProcessManager = ScopedProcessManagerRegister(processManager);

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph();
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsFalse(ranOperations, "Verify no operations ran");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>(),
				operationResults.GetResults(),
				"Verify operation results match expected.");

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

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				processManager->GetRequests(),
				"Verify process manager requests match expected.");
		}

		// [[Fact]]
		void Execute_OneOperation_FirstRun() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/InputFile.in")},
					{2, Path("C:/TestWorkingDirectory/OutputFile.out")},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileRead(Path("./InputFile2.in"), true, false);
					monitor.TouchFileWrite(Path("./OutputFile2.out"), false);
				});

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"), Path("./Command.exe"), {"Arguments"}),
						{
							1,
						},
						{
							2,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {
							 4,
						 },
						 {},
						 {
							 5,
						 },
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"INFO: Operation has no successful previous invocation",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// [[Fact]]
		void Execute_OneOperation_ObservedInputAndOutput_CircularReference_RemoveInput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(1, std::unordered_map<FileId, Path>({}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					// Read and write the same file
					monitor.TouchFileRead(Path("./File.txt"), true, false);
					monitor.TouchFileWrite(Path("./File.txt"), false);
				});

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"), Path("./Command.exe"), {"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {
							 2,
						 },
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"INFO: Operation has no successful previous invocation",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"WARN: File \"C:/TestWorkingDirectory/File.txt\" observed as both input and "
					"output for operation \"TestCommand: 1\"",
					"WARN: Removing from input list for now. Will be treated as error in the "
					"future.",
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// [[Fact]]
		void Execute_OneOperation_ObservedInput_CircularReference_RemoveInput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				1,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/File.txt")},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					// Read and write the same file
					monitor.TouchFileRead(Path("./File.txt"), true, false);
					monitor.TouchFileWrite(Path("./File.txt"), false);
				});

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"), Path("./Command.exe"), {"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {
							 1,
						 },
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"INFO: Operation has no successful previous invocation",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"WARN: File \"C:/TestWorkingDirectory/File.txt\" observed as both input and "
					"output for operation \"TestCommand: 1\"",
					"WARN: Removing from input list for now. Will be treated as error in the "
					"future.",
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// [[Fact]]
		void Evaluate_OneOperation_Incremental_MissingFileInfo() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			auto executableInputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 9min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/InputFile.in")},
					{2, Path("C:/TestWorkingDirectory/OutputFile.out")},
					{3, Path("C:/TestWorkingDirectory/Command.exe")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{3, executableInputTime},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"), Path("./Command.exe"), {"Arguments"}),
						{
							1,
						},
						{
							2,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults(
				{
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(May / 22 / 2015) + 9h + 10min),
						 {
							 1,
						 },
						 {},
						 {
							 2,
						 },
						 std::nullopt)},
				});
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"DIAG: Previous successful result 2015-05-22 09:10:00.000000",
					"INFO: File Missing [C:/TestWorkingDirectory/InputFile.in]",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"TryGetLastWriteTime: C:/TestWorkingDirectory/InputFile.in",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// [[Fact]]
		void Evaluate_OneOperation_Incremental_MissingTargetFile() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Setup the input file only
			auto inputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);
			auto executableInputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 9min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/InputFile.in")},
					{2, Path("C:/TestWorkingDirectory/OutputFile.out")},
					{3, Path("C:/TestWorkingDirectory/Command.exe")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, inputTime},
					{2, std::nullopt},
					{3, executableInputTime},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			// Create the build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"), Path("./Command.exe"), {"Arguments"}),
						{
							1,
						},
						{
							2,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults(
				{
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(May / 22 / 2015) + 9h + 10min),
						 {
							 1,
						 },
						 {},
						 {
							 2,
						 },
						 std::nullopt)},
				});
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"DIAG: Previous successful result 2015-05-22 09:10:00.000000",
					"INFO: File altered after last evaluate [C:/TestWorkingDirectory/InputFile.in]",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// [[Fact]]
		void Evaluate_OneOperation_Incremental_OutOfDate() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Setup the input/output files to be out of date
			auto outputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 10min);
			auto inputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);
			auto executableInputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 9min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/InputFile.in")},
					{2, Path("C:/TestWorkingDirectory/OutputFile.out")},
					{3, Path("C:/TestWorkingDirectory/Command.exe")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, inputTime},
					{2, outputTime},
					{3, executableInputTime},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"), Path("./Command.exe"), {"Arguments"}),
						{
							1,
						},
						{
							2,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults(
				{
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(May / 22 / 2015) + 9h + 10min),
						 {
							 1,
						 },
						 {},
						 {
							 2,
						 },
						 std::nullopt)},
				});
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"DIAG: Previous successful result 2015-05-22 09:10:00.000000",
					"INFO: File altered after last evaluate [C:/TestWorkingDirectory/InputFile.in]",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// [[Fact]]
		void Evaluate_OneOperation_Incremental_Executable_OutOfDate() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Setup the input/output files to be out of date
			auto outputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 10min);
			auto inputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 9min);
			auto executableInputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/InputFile.in")},
					{2, Path("C:/TestWorkingDirectory/OutputFile.out")},
					{3, Path("C:/TestWorkingDirectory/Command.exe")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, inputTime},
					{2, outputTime},
					{3, executableInputTime},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"), Path("./Command.exe"), {"Arguments"}),
						{
							1,
						},
						{
							2,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults(
				{
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(May / 22 / 2015) + 9h + 0min),
						 {
							 1,
						 },
						 {},
						 {
							 2,
						 },
						 std::nullopt)},
				});
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"DIAG: Previous successful result 2015-05-22 09:00:00.000000",
					"INFO: File altered after last evaluate [C:/TestWorkingDirectory/Command.exe]",
					"DIAG: Executable out of date",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// [[Fact]]
		void Evaluate_OneOperation_Incremental_UpToDate() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Setup the input/output files to be up to date
			auto outputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto inputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);
			auto executableInputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 10min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/InputFile.in")},
					{2, Path("C:/TestWorkingDirectory/OutputFile.out")},
					{3, Path("C:/TestWorkingDirectory/Command.exe")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, inputTime},
					{2, outputTime},
					{3, executableInputTime},
				}));

			// Register the test process manager
			auto processManager = std::make_shared<MockProcessManager>();
			auto scopedProcessManager = ScopedProcessManagerRegister(processManager);

			// Create the initial build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"), Path("./Command.exe"), {"Arguments"}),
						{
							1,
						},
						{
							2,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults(
				{
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(May / 22 / 2015) + 9h + 15min),
						 {
							 1,
						 },
						 {},
						 {
							 2,
						 },
						 std::nullopt)},
				});
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsFalse(ranOperations, "Verify did not run operations");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(May / 22 / 2015) + 9h + 15min),
						 {
							 1,
						 },
						 {},
						 {
							 2,
						 },
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"DIAG: Previous successful result 2015-05-22 09:15:00.000000",
					"INFO: Up to date",
					"INFO: TestCommand: 1",
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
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
		void Execute_TwoOperations_DuplicateOutputFile_Fails() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/OutputFile.out")},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileWrite(Path("./OutputFile.out"), false);
				});

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{2},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"File \"C:/TestWorkingDirectory/OutputFile.out\" observed as output for operation "
				"\"TestCommand: 1\" was already written by operation \"TestCommand: 2\"",
				exception.what(),
				"Verify Exception message");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>(),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"INFO: Operation has no successful previous invocation",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command1.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: Worker thread error 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// [[Fact]]
		void Execute_TwoOperations_UndeclaredOutputWithDeclaredInput_Fails() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/File.txt")},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileWrite(Path("./File.txt"), false);
				});

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{
							1,
						},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"File \"C:/TestWorkingDirectory/File.txt\" observed as output from operation "
				"\"TestCommand: 1\" creates new dependency to existing declared inputs",
				exception.what(),
				"Verify Exception message");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>(),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"INFO: Operation has no successful previous invocation",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command1.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: Worker thread error 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// [[Fact]]
		void Execute_TwoOperations_UndeclaredInputWithDeclaredOutput_Fails() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/File.txt")},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileRead(Path("./File.txt"), true, false);
				});

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"File \"C:/TestWorkingDirectory/File.txt\" observed as input for operation "
				"\"TestCommand: 1\" was written to by operation \"TestCommand: 2\" and must be "
				"declared as input",
				exception.what(),
				"Verify Exception message");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>(),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"INFO: Operation has no successful previous invocation",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command1.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: Worker thread error 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// [[Fact]]
		void Execute_TwoOperations_UndeclaredDirectoryInputWithDeclaredOutput_Succeeds() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Directory/")},
					{2, Path("C:/TestWorkingDirectory/Directory/Output.txt")},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileRead(Path("./Directory/"), true, false);
				});

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{
							2,
						},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			// The operation places its output in the directory, which orders it after
			// the operation that made the directory
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);
			Assert::IsTrue(ranOperations, "Verify ran operations");

			// Verify the directory is kept as an observed input
			Assert::AreEqual(
				std::vector<FileId>({
					1,
				}),
				operationResults.GetResults().at(1).ObservedInput,
				"Verify observed input matches expected.");
		}

		// [[Fact]]
		void Execute_TwoOperations_UndeclaredDirectoryInputWithDeclaredInputUnderIt_Succeeds() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Directory/")},
					{2, Path("C:/TestWorkingDirectory/Directory/Output.txt")},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileRead(Path("./Directory/"), true, false);
				});

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{
							2,
						},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			// The operation declares a file in the directory as input
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);
			Assert::IsTrue(ranOperations, "Verify ran operations");

			// Verify the directory is kept as an observed input
			Assert::AreEqual(
				std::vector<FileId>({
					1,
				}),
				operationResults.GetResults().at(1).ObservedInput,
				"Verify observed input matches expected.");
		}

		// [[Fact]]
		void Execute_TwoOperations_UndeclaredDirectoryInputWithoutFileUnderIt_Fails() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Directory/")},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileRead(Path("./Directory/"), true, false);
				});

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"File \"C:/TestWorkingDirectory/Directory/\" observed as input for operation "
				"\"TestCommand: 1\" was written to by operation \"TestCommand: 2\" and must be "
				"declared as input",
				exception.what(),
				"Verify Exception message");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>(),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"INFO: Operation has no successful previous invocation",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command1.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: Worker thread error 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// [[Fact]]
		void Evaluate_OneOperation_ForceRebuild_Fails_NextBuildRuns() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Setup the input/output files to be up to date
			auto outputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto inputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);
			auto executableInputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 10min);
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 15min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/InputFile.in")},
					{2, Path("C:/TestWorkingDirectory/OutputFile.out")},
					{3, Path("C:/TestWorkingDirectory/Command.exe")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, inputTime},
					{2, outputTime},
					{3, executableInputTime},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<ExitCodeMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"), Path("./Command.exe"), {"Arguments"}),
						{
							1,
						},
						{
							2,
						},
						{},
						{},
						{},
						1),
				});

			// The operation succeeded before and nothing changed since
			auto operationResults = OperationResults(
				{
					{1,
					 OperationResult(
						 true,
						 evaluateTime,
						 {
							 1,
						 },
						 {},
						 {
							 2,
						 },
						 std::nullopt)},
				});
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			// A forced build runs it again and this time it fails
			monitorProcessManager->ExitCodes.emplace("./Command.exe", 1);
			auto forceBuild = BuildEvaluateEngine(1, true, false, false, fileSystemState);
			Assert::Throws<BuildFailedException>([&]() {
				forceBuild.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
			});

			Assert::IsTrue(
				Contains(testListener->GetMessages(), "HIGH: Up to date: Force Build"),
				"Verify the operation was up to date and forced.");
			Assert::IsTrue(
				Contains(
					testListener->GetMessages(), "ERRO: Operation exited with non-success code: 1"),
				"Verify the operation failed.");

			Assert::AreEqual(
				std::map<OperationId, OperationResult>(),
				operationResults.GetResults(),
				"Verify the failed operation lost its result.");

			// That is what the build runner writes when it saves the partial state
			auto files = std::set<FileId>({1, 2});
			auto content = std::stringstream();
			OperationResultsWriter::Serialize(operationResults, files, fileSystemState, content);
			auto savedResults = OperationResultsReader::Deserialize(content, fileSystemState);
			Assert::AreEqual(
				operationResults, savedResults, "Verify the saved results match expected.");

			// The next plain build must run the operation, not report it up to date
			monitorProcessManager->ExitCodes.clear();
			auto plainBuild = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto ranOperations = plainBuild.Evaluate(
				operationGraph,
				savedResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");
			Assert::IsTrue(
				Contains(
					testListener->GetMessages(),
					"INFO: Operation has no successful previous invocation"),
				"Verify the operation is not up to date.");
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: ./Command.exe",
					"CreateMonitorProcess: ./Command.exe",
				}),
				monitorProcessManager->GetRequests(),
				"Verify the operation was run by both builds.");
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {},
						 std::nullopt)},
				}),
				savedResults.GetResults(),
				"Verify operation results match expected.");
		}

		// [[Fact]]
		void Evaluate_TwoOperations_TwoThreads_OneFails_OnlyFailedResultDropped() {
			// Register a test listener that several threads can write to
			auto testListener = std::make_shared<LockedTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			auto executableInputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 10min);
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 15min);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Fail.exe")},
					{2, Path("C:/TestWorkingDirectory/Pass.exe")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, executableInputTime},
					{2, executableInputTime},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<ExitCodeMonitorProcessManager>();
			monitorProcessManager->ExitCodes.emplace("./Fail.exe", 1);

			// The failing process keeps running until the other operation was started.
			// A worker that started an operation always stores its result before the
			// evaluate returns, so both operations run in every ordering of the threads.
			monitorProcessManager->ExitsAfterCreated.emplace("./Fail.exe", "./Pass.exe");
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			// Two operations that do not depend on each other, both succeeded before
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(Path("C:/TestWorkingDirectory/"), Path("./Fail.exe"), {}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(Path("C:/TestWorkingDirectory/"), Path("./Pass.exe"), {}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults(
				{
					{1, OperationResult(true, evaluateTime, {}, {}, {}, std::nullopt)},
					{2, OperationResult(true, evaluateTime, {}, {}, {}, std::nullopt)},
				});
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			// Force both to run on two worker threads
			auto uut = BuildEvaluateEngine(2, true, false, false, fileSystemState);
			Assert::Throws<BuildFailedException>([&]() {
				uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
			});

			Assert::IsFalse(
				monitorProcessManager->WaitTimedOut(),
				"Verify the failing operation waited for the other operation.");
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: ./Fail.exe",
					"CreateMonitorProcess: ./Pass.exe",
				}),
				monitorProcessManager->GetRequests(),
				"Verify both operations were run.");

			Assert::IsFalse(
				operationResults.GetResults().contains(1),
				"Verify the failed operation lost its result.");

			// The other operation was run as well and has the result of this run, the
			// failure next to it did not drop or reset it
			auto currentTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::time_point<std::chrono::system_clock>());
			Assert::IsFalse(
				currentTime == evaluateTime, "Verify the previous evaluate time is not the current time.");
			Assert::IsTrue(
				OperationResult(true, currentTime, {}, {}, {}, std::nullopt) ==
					operationResults.GetResults().at(2),
				"Verify the other operation has its new successful result.");
		}

		// [[Fact]]
		void Evaluate_OneOperation_ObservedStateInvalid_PreviousResultDropped() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			auto executableInputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 10min);
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 15min);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/File.txt")},
					{2, Path("C:/TestWorkingDirectory/Command1.exe")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, executableInputTime},
					{2, executableInputTime},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			// The process exits with success, it reads a file that another operation
			// writes without declaring it as input
			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileRead(Path("./File.txt"), true, false);
				});

			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{},
						1),
				});

			// The first operation succeeded before and nothing changed since
			auto operationResults = OperationResults(
				{
					{1, OperationResult(true, evaluateTime, {}, {}, {}, std::nullopt)},
				});
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			// A forced build runs it again
			auto uut = BuildEvaluateEngine(1, true, false, false, fileSystemState);
			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"File \"C:/TestWorkingDirectory/File.txt\" observed as input for operation "
				"\"TestCommand: 1\" was written to by operation \"TestCommand: 2\" and must be "
				"declared as input",
				exception.what(),
				"Verify Exception message");
			Assert::IsTrue(
				Contains(testListener->GetMessages(), "HIGH: Up to date: Force Build"),
				"Verify the operation was up to date and forced.");
			Assert::IsTrue(
				Contains(
					testListener->GetMessages(), "DIAG: Operation success: 1970-01-01 00:00:00.000000"),
				"Verify the process itself was successful.");

			Assert::AreEqual(
				std::map<OperationId, OperationResult>(),
				operationResults.GetResults(),
				"Verify the rejected operation lost its result.");
		}

		// [[Fact]]
		void Evaluate_TwoOperations_OneThread_OperationGraphUnchanged() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState();

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<ExitCodeMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			// Two operations that one worker thread runs one after the other
			auto createOperationGraph = []() {
				return OperationGraph(
					{
						1,
					},
					{
						OperationInfo(
							1,
							"TestCommand: 1",
							CommandInfo(
								Path("C:/TestWorkingDirectory/"), Path("./Command1.exe"), {"One"}),
							{},
							{},
							{},
							{},
							{
								2,
							},
							1),
						OperationInfo(
							2,
							"TestCommand: 2",
							CommandInfo(
								Path("C:/TestWorkingDirectory/"), Path("./Command2.exe"), {"Two"}),
							{},
							{},
							{},
							{},
							{},
							1),
					});
			};
			auto operationGraph = createOperationGraph();
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: ./Command1.exe",
					"CreateMonitorProcess: ./Command2.exe",
				}),
				monitorProcessManager->GetRequests(),
				"Verify both operations were run.");

			// Moving on to the next operation must not write its info over the
			// operation that was evaluated before it
			Assert::AreEqual<std::string_view>(
				"TestCommand: 1",
				operationGraph.GetOperationInfo(1).Title,
				"Verify the first operation is still the first operation.");
			Assert::IsTrue(
				createOperationGraph() == operationGraph,
				"Verify the operation graph is unchanged.");
		}
		// [[Fact]]
		void Execute_OneOperation_ObservedListedDirectory() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/InputFile.in")},
					{2, Path("C:/TestWorkingDirectory/OutputFile.out")},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileRead(Path("./InputFile.in"), true, false);
					monitor.TouchDirectoryList(Path("./Directory/"), false);
					monitor.TouchFileWrite(Path("./OutputFile.out"), false);
				});

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"), Path("./Command.exe"), {"Arguments"}),
						{
							1,
						},
						{
							2,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {4, 1},
						 {4},
						 {2},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"INFO: Operation has no successful previous invocation",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// The first operation lists a directory the second one writes into, and nothing
		// makes it wait for the second
		// [[Fact]]
		void Execute_TwoOperations_ListedDirectoryWithDeclaredOutputOfUnorderedOperation_Fails() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/File.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out/"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"Directory \"C:/TestWorkingDirectory/Out/\" listed by operation \"TestCommand: 1\" "
				"has entry \"C:/TestWorkingDirectory/Out/File.txt\" changed by operation "
				"\"TestCommand: 2\", \"TestCommand: 1\" must run after "
				"\"TestCommand: 2\"",
				exception.what(),
				"Verify Exception message");
			Assert::AreEqual<size_t>(
				0, operationResults.GetResults().size(), "Verify the failed result is not kept");
		}

		// The operation that lists the directory runs after the one that writes into it
		// [[Fact]]
		void Execute_TwoOperations_ListedDirectoryWithDeclaredOutputOfDependency_Succeeds() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/File.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 2 [C:/TestWorkingDirectory/] ./Command2.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileWrite(Path("./Out/File.txt"), false);
				});
			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out/"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{
							1,
						},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");
			Assert::AreEqual<size_t>(
				2, operationResults.GetResults().size(), "Verify both operations have a result");
		}

		// The second operation adds an entry it did not declare to a directory the first
		// one has already listed
		// [[Fact]]
		void Execute_TwoOperations_UndeclaredOutputInListedDirectoryOfUnorderedOperation_Fails() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Other.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out/"), false);
				});
			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 2 [C:/TestWorkingDirectory/] ./Command2.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileWrite(Path("./Out/New.txt"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"Directory \"C:/TestWorkingDirectory/Out/\" listed by operation \"TestCommand: 1\" "
				"has entry \"C:/TestWorkingDirectory/Out/New.txt\" changed by operation "
				"\"TestCommand: 2\", \"TestCommand: 1\" must run after "
				"\"TestCommand: 2\"",
				exception.what(),
				"Verify Exception message");
			Assert::AreEqual<size_t>(
				1, operationResults.GetResults().size(), "Verify the failed result is not kept");
		}

		// A file further down is not an entry of the listed directory
		// [[Fact]]
		void Execute_TwoOperations_ListedDirectoryWithOutputFurtherDown_Succeeds() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/Sub/File.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out/"), false);
				});
			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 2 [C:/TestWorkingDirectory/] ./Command2.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileWrite(Path("./Out/Sub/File.txt"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");
			Assert::AreEqual<size_t>(
				2, operationResults.GetResults().size(), "Verify both operations have a result");
		}

		// An operation can write into a directory it lists itself
		// [[Fact]]
		void Execute_OneOperation_ListedDirectoryWithOwnOutput_Succeeds() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/File.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out/"), false);
					monitor.TouchFileWrite(Path("./Out/File.txt"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");
			Assert::AreEqual<size_t>(
				1, operationResults.GetResults().size(), "Verify the operation has a result");
		}

		// The first operation adds an entry it did not declare and the second one, which
		// does not wait for it, lists the directory
		// [[Fact]]
		void Execute_TwoOperations_UndeclaredOutputThenListedByUnorderedOperation_Fails() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Other.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileWrite(Path("./Out/New.txt"), false);
				});
			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 2 [C:/TestWorkingDirectory/] ./Command2.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out/"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"Directory \"C:/TestWorkingDirectory/Out/\" listed by operation \"TestCommand: 2\" "
				"has entry \"C:/TestWorkingDirectory/Out/New.txt\" changed by operation "
				"\"TestCommand: 1\", \"TestCommand: 2\" must run after "
				"\"TestCommand: 1\"",
				exception.what(),
				"Verify Exception message");
			Assert::AreEqual<size_t>(
				1, operationResults.GetResults().size(), "Verify the failed result is not kept");
		}

		// A file that is made and removed again is no output, but the directory the first
		// operation listed was changed
		// [[Fact]]
		void Execute_TwoOperations_EntryRemovedFromListedDirectoryByUnorderedOperation_Fails() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Other.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out/"), false);
				});
			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 2 [C:/TestWorkingDirectory/] ./Command2.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileWrite(Path("./Out/Temp.txt"), false);
					monitor.TouchFileDelete(Path("./Out/Temp.txt"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"Directory \"C:/TestWorkingDirectory/Out/\" listed by operation \"TestCommand: 1\" "
				"has entry \"C:/TestWorkingDirectory/Out/Temp.txt\" changed by operation "
				"\"TestCommand: 2\", \"TestCommand: 1\" must run after "
				"\"TestCommand: 2\"",
				exception.what(),
				"Verify Exception message");
			Assert::AreEqual<size_t>(
				1, operationResults.GetResults().size(), "Verify the failed result is not kept");
		}

		// The operation that writes into the directory runs after the one that lists it,
		// which is the wrong way around
		// [[Fact]]
		void Execute_TwoOperations_ListedDirectoryWithDeclaredOutputOfDependent_Fails() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/File.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out/"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{
							2,
						},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"Directory \"C:/TestWorkingDirectory/Out/\" listed by operation \"TestCommand: 1\" "
				"has entry \"C:/TestWorkingDirectory/Out/File.txt\" changed by operation "
				"\"TestCommand: 2\", \"TestCommand: 2\" runs after \"TestCommand: 1\" and "
				"must not change a directory it listed",
				exception.what(),
				"Verify Exception message");
			Assert::AreEqual<size_t>(
				0, operationResults.GetResults().size(), "Verify the failed result is not kept");
		}

		// The order holds through an operation in between
		// [[Fact]]
		void
		Execute_ThreeOperations_ListedDirectoryWithDeclaredOutputOfIndirectDependency_Succeeds() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/File.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 3 [C:/TestWorkingDirectory/] ./Command3.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileWrite(Path("./Out/File.txt"), false);
				});
			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out/"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					3,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{
							1,
						},
						1),
					OperationInfo(
						3,
						"TestCommand: 3",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command3.exe"),
							{"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{
							2,
						},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");
			Assert::AreEqual<size_t>(
				3, operationResults.GetResults().size(), "Verify every operation has a result");
		}

		// A file next to the directory whose name starts the same is not an entry of it
		// [[Fact]]
		void Execute_TwoOperations_ListedDirectoryWithOutputNextToIt_Succeeds() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Outer.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out/"), false);
				});
			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 2 [C:/TestWorkingDirectory/] ./Command2.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileWrite(Path("./Outer.txt"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");
			Assert::AreEqual<size_t>(
				2, operationResults.GetResults().size(), "Verify both operations have a result");
		}

		// The operation that listed the directory is not run again, so what it listed in
		// the earlier build still counts
		// [[Fact]]
		void Evaluate_TwoOperations_UndeclaredOutputInDirectoryListedByUpToDateOperation_Fails() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// The second operation ran in an earlier build and listed the directory
			auto executableTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 10min);
			auto directoryTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 14min);
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 15min);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockFile(
				Path("C:/TestWorkingDirectory/Out/"), std::make_shared<MockFile>(directoryTime));
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Command2.exe")},
					{2, Path("C:/TestWorkingDirectory/Out/")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, executableTime},
					{2, directoryTime},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileWrite(Path("./Out/New.txt"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults(
				{
					{2, OperationResult(true, evaluateTime, {}, {2}, {}, std::nullopt)},
				});
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"Directory \"C:/TestWorkingDirectory/Out/\" listed by operation \"TestCommand: 2\" "
				"has entry \"C:/TestWorkingDirectory/Out/New.txt\" changed by operation "
				"\"TestCommand: 1\", \"TestCommand: 2\" must run after "
				"\"TestCommand: 1\"",
				exception.what(),
				"Verify Exception message");
			// Both stay, the next build finds the same fault again
			Assert::AreEqual<size_t>(
				2, operationResults.GetResults().size(), "Verify both results are kept");
		}

		// The operation that listed the directory in an earlier build is run again and
		// does not list it any more, the old result must not fail the build
		// [[Fact]]
		void Evaluate_TwoOperations_UndeclaredOutputInDirectoryNoLongerListed_Succeeds() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// The second operation ran in an earlier build and listed the directory
			auto executableTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 10min);
			auto directoryTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 14min);
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 15min);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockFile(
				Path("C:/TestWorkingDirectory/Out/"), std::make_shared<MockFile>(directoryTime));
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Command2.exe")},
					{2, Path("C:/TestWorkingDirectory/Out/")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, std::nullopt},
					{2, directoryTime},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileWrite(Path("./Out/New.txt"), false);
				});
			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 2 [C:/TestWorkingDirectory/] ./Command2.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults(
				{
					{2, OperationResult(true, evaluateTime, {}, {2}, {}, std::nullopt)},
				});
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");
			Assert::AreEqual<size_t>(
				2, operationResults.GetResults().size(), "Verify both operations have a result");
		}

		// The operation that lists the directory runs after the one that made and removed
		// a file there
		// [[Fact]]
		void Execute_TwoOperations_EntryRemovedFromListedDirectoryByDependency_Succeeds() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Other.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 2 [C:/TestWorkingDirectory/] ./Command2.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileWrite(Path("./Out/Temp.txt"), false);
					monitor.TouchFileDelete(Path("./Out/Temp.txt"), false);
				});
			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out/"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{
							1,
						},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");
			Assert::AreEqual<size_t>(
				2, operationResults.GetResults().size(), "Verify both operations have a result");
		}

		// A directory another operation makes is an entry of the directory above it
		// [[Fact]]
		void
		Execute_TwoOperations_ListedDirectoryWithDeclaredDirectoryOfUnorderedOperation_Fails() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/Sub/")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out/"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{
							1,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"Directory \"C:/TestWorkingDirectory/Out/\" listed by operation \"TestCommand: 1\" "
				"has entry \"C:/TestWorkingDirectory/Out/Sub/\" changed by operation "
				"\"TestCommand: 2\", \"TestCommand: 1\" must run after "
				"\"TestCommand: 2\"",
				exception.what(),
				"Verify Exception message");
			Assert::AreEqual<size_t>(
				0, operationResults.GetResults().size(), "Verify the failed result is not kept");
		}

		// The entries of a listed directory are found by their parent, which the monitor
		// has to report in directory form
		// [[Fact]]
		void Execute_OneOperation_ListedDirectoryWithoutSeparator_Fails() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Other.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"Listed directory \"C:/TestWorkingDirectory/Out\" was not reported as a directory",
				exception.what(),
				"Verify Exception message");
		}

		// The operation that wrote into the directory is not run again, what it wrote in
		// the earlier build still counts. The lister is done first and is found by the writer.
		// [[Fact]]
		void Evaluate_TwoOperations_ListedDirectoryWithOutputOfUpToDateOperation_Fails() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// The second operation ran in an earlier build and wrote into the directory
			auto executableTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 10min);
			auto directoryTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 14min);
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 15min);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockFile(
				Path("C:/TestWorkingDirectory/Out/Old.txt"),
				std::make_shared<MockFile>(directoryTime));
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Command2.exe")},
					{2, Path("C:/TestWorkingDirectory/Out/Old.txt")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, executableTime},
					{2, directoryTime},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out/"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults(
				{
					{2, OperationResult(true, evaluateTime, {}, {}, {2}, std::nullopt)},
				});
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"Directory \"C:/TestWorkingDirectory/Out/\" listed by operation \"TestCommand: 1\" "
				"has entry \"C:/TestWorkingDirectory/Out/Old.txt\" changed by operation "
				"\"TestCommand: 2\", \"TestCommand: 1\" must run after "
				"\"TestCommand: 2\"",
				exception.what(),
				"Verify Exception message");
			Assert::AreEqual<size_t>(
				2, operationResults.GetResults().size(), "Verify the failed result is not kept");
		}

		// A file that was there before the build is gone for whichever operation lists the
		// directory afterwards
		// [[Fact]]
		void Execute_TwoOperations_EntryDeletedFromListedDirectoryByUnorderedOperation_Fails() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Other.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchDirectoryList(Path("./Out/"), false);
				});
			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 2 [C:/TestWorkingDirectory/] ./Command2.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileDelete(Path("./Out/Old.txt"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
					2,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command2.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto ranOperations = uut.Evaluate(
					operationGraph,
					operationResults,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					std::nullopt);
				(void)ranOperations;
			});

			Assert::AreEqual<std::string_view>(
				"Directory \"C:/TestWorkingDirectory/Out/\" listed by operation \"TestCommand: 1\" "
				"has entry \"C:/TestWorkingDirectory/Out/Old.txt\" changed by operation "
				"\"TestCommand: 2\", \"TestCommand: 1\" must run after "
				"\"TestCommand: 2\"",
				exception.what(),
				"Verify Exception message");
			Assert::AreEqual<size_t>(
				1, operationResults.GetResults().size(), "Verify the failed result is not kept");
		}

		// Deleting what was there before the operation ran is warned about
		// [[Fact]]
		void Execute_OneOperation_DeletedFileNotWritten_Warns() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Other.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileDelete(Path("./Out/Old.txt"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");
			Assert::AreEqual<size_t>(
				1, operationResults.GetResults().size(), "Verify both operations have a result");

			auto messages = testListener->GetMessages();
			auto warning = std::string(
				"WARN: File \"./Out/Old.txt\" deleted by operation \"TestCommand: 1\" was not "
				"written by it");
			Assert::IsTrue(
				std::find(messages.begin(), messages.end(), warning) != messages.end(),
				"Verify the warning is logged");
		}

		// A tool that deletes its output of an earlier run to write it again is not warned
		// about
		// [[Fact]]
		void Execute_OneOperation_DeletedFileWrittenAgain_DoesNotWarn() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Other.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileDelete(Path("./Out/Old.txt"), false);
					monitor.TouchFileWrite(Path("./Out/Old.txt"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");
			Assert::AreEqual<size_t>(
				1, operationResults.GetResults().size(), "Verify both operations have a result");

			for (auto &message : testListener->GetMessages()) {
				Assert::IsFalse(message.starts_with("WARN: File"), "Verify no warning is logged");
			}
		}

		// A file the operation wrote and deleted is its own to delete
		// [[Fact]]
		void Execute_OneOperation_TransientFile_DoesNotWarn() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Other.txt")},
				}));

			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command1.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileWrite(Path("./Out/Temp.txt"), false);
					monitor.TouchFileDelete(Path("./Out/Temp.txt"), false);
				});

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./Command1.exe"),
							{"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();

			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");
			Assert::AreEqual<size_t>(
				1, operationResults.GetResults().size(), "Verify both operations have a result");

			for (auto &message : testListener->GetMessages()) {
				Assert::IsFalse(message.starts_with("WARN: File"), "Verify no warning is logged");
			}
		}

		// [[Fact]]
		void Evaluate_OneOperation_Incremental_ListedDirectory_NotAltered_UpToDate() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Setup the input/output files to be up to date
			auto outputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 12min);
			auto inputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);
			auto executableInputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 10min);

			// No entry was added or removed since the operation ran
			auto directoryTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 14min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockFile(
				Path("C:/TestWorkingDirectory/Directory/"),
				std::make_shared<MockFile>(directoryTime));
			auto fileSystemState = FileSystemState(
				4,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/InputFile.in")},
					{2, Path("C:/TestWorkingDirectory/OutputFile.out")},
					{3, Path("C:/TestWorkingDirectory/Command.exe")},
					{4, Path("C:/TestWorkingDirectory/Directory/")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, inputTime},
					{2, outputTime},
					{3, executableInputTime},
				}));

			// Register the test process manager
			auto processManager = std::make_shared<MockProcessManager>();
			auto scopedProcessManager = ScopedProcessManagerRegister(processManager);

			// Create the initial build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"), Path("./Command.exe"), {"Arguments"}),
						{
							1,
						},
						{
							2,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults(
				{
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(May / 22 / 2015) + 9h + 15min),
						 {
							 1,
							 4,
						 },
						 {
							 4,
						 },
						 {
							 2,
						 },
						 std::nullopt)},
				});
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsFalse(ranOperations, "Verify did not run operations");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(May / 22 / 2015) + 9h + 15min),
						 {
							 1,
							 4,
						 },
						 {
							 4,
						 },
						 {
							 2,
						 },
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"DIAG: Previous successful result 2015-05-22 09:15:00.000000",
					"INFO: Up to date",
					"INFO: TestCommand: 1",
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"TryGetLastWriteTime: C:/TestWorkingDirectory/Directory/",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void Evaluate_OneOperation_Incremental_ListedDirectory_Altered_OutOfDate() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Setup the input/output files to be up to date
			auto outputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 8min);
			auto inputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 7min);

			// An entry was added or removed after the operation ran
			auto directoryTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);
			auto executableInputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 9min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockFile(
				Path("C:/TestWorkingDirectory/Directory/"),
				std::make_shared<MockFile>(directoryTime));
			auto fileSystemState = FileSystemState(
				4,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/InputFile.in")},
					{2, Path("C:/TestWorkingDirectory/OutputFile.out")},
					{3, Path("C:/TestWorkingDirectory/Command.exe")},
					{4, Path("C:/TestWorkingDirectory/Directory/")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, inputTime},
					{2, outputTime},
					{3, executableInputTime},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"), Path("./Command.exe"), {"Arguments"}),
						{
							1,
						},
						{
							2,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults(
				{
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(May / 22 / 2015) + 9h + 10min),
						 {
							 1,
							 4,
						 },
						 {
							 4,
						 },
						 {
							 2,
						 },
						 std::nullopt)},
				});
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"DIAG: Previous successful result 2015-05-22 09:10:00.000000",
					"INFO: Directory altered after last evaluate "
					"[C:/TestWorkingDirectory/Directory/]",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"TryGetLastWriteTime: C:/TestWorkingDirectory/Directory/",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}

		// [[Fact]]
		void Evaluate_OneOperation_Incremental_ListedDirectory_Missing_OutOfDate() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Setup the input/output files to be up to date
			auto outputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 8min);
			auto inputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 7min);

			// The directory the operation listed is gone
			auto executableInputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 9min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState(
				4,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/InputFile.in")},
					{2, Path("C:/TestWorkingDirectory/OutputFile.out")},
					{3, Path("C:/TestWorkingDirectory/Command.exe")},
					{4, Path("C:/TestWorkingDirectory/Directory/")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, inputTime},
					{2, outputTime},
					{3, executableInputTime},
					{4, std::nullopt},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// Evaluate the build
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"TestCommand: 1",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"), Path("./Command.exe"), {"Arguments"}),
						{
							1,
						},
						{
							2,
						},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults(
				{
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(May / 22 / 2015) + 9h + 10min),
						 {
							 1,
							 4,
						 },
						 {
							 4,
						 },
						 {
							 2,
						 },
						 std::nullopt)},
				});
			auto temporaryDirectory = Path();
			auto globalAllowedReadAccess = std::vector<Path>();
			auto globalAllowedWriteAccess = std::vector<Path>();
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			// Verify expected system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"GetCurrentTime",
				}),
				system->GetRequests(),
				"Verify system requests match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"DIAG: Previous successful result 2015-05-22 09:10:00.000000",
					"INFO: File Missing [C:/TestWorkingDirectory/Directory/]",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected process requests
			Assert::AreEqual(
				std::vector<std::string>({
					"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 1",
					"WaitForExit: 1",
					"GetStandardOutput: 1",
					"GetStandardError: 1",
					"GetExitCode: 1",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
		}
	};
}
