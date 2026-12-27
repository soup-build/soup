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
					{1, OperationResult(true, evaluateTime, {}, {}, std::nullopt)},
					{2, OperationResult(true, evaluateTime, {}, {}, std::nullopt)},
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
				OperationResult(true, currentTime, {}, {}, std::nullopt) ==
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
					{1, OperationResult(true, evaluateTime, {}, {}, std::nullopt)},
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
		void Execute_LeftBehind_Approved() {
			VerifyLeftBehind(
				{
					.Approved =
						{
							ApprovedProcess("helper.exe", "Reports usage"),
							ApprovedProcess("unused.exe", "Not started this time"),
						},
					.LeftBehind =
						{
							{100, "helper.exe"},
							{101, "helper.exe"},
						},
				},
				true,
				{
					"WARN: Operation \"TestCommand: 1\" left an approved process running that was "
					"ended: helper.exe (100), helper.exe (101). Reason: Reports usage",
				});
		}

		// [[Fact]]
		void Execute_LeftBehind_NotApproved() {
			// Only the whole name is a match
			VerifyLeftBehind(
				{
					.Approved = {ApprovedProcess("helper", "Reports usage")},
					.LeftBehind = {{100, "helper.exe"}},
				},
				false,
				{
					"ERRO: Operation \"TestCommand: 1\" left a process running that is not "
					"approved and was ended: helper.exe (100)",
					LeftBehindHelp,
				});
		}

		// [[Fact]]
		void Execute_LeftBehind_DifferentCase() {
#if defined(_WIN32)
			auto isSuccess = true;
			auto expected = std::vector<std::string>({
				"WARN: Operation \"TestCommand: 1\" left an approved process running that was "
				"ended: HELPER.EXE (100). Reason: Reports usage",
			});
#else
			auto isSuccess = false;
			auto expected = std::vector<std::string>({
				"ERRO: Operation \"TestCommand: 1\" left a process running that is not approved "
				"and was ended: HELPER.EXE (100)",
				LeftBehindHelp,
			});
#endif
			VerifyLeftBehind(
				{
					.Approved = {ApprovedProcess("helper.exe", "Reports usage")},
					.LeftBehind = {{100, "HELPER.EXE"}},
				},
				isSuccess,
				expected);
		}

		// [[Fact]]
		void Execute_LeftBehind_Mixed() {
			VerifyLeftBehind(
				{
					.Approved =
						{
							ApprovedProcess("helper.exe", "Reports usage"),
							ApprovedProcess("writer.exe", "Writes symbols"),
						},
					.LeftBehind =
						{
							{100, "other.exe"},
							{101, "writer.exe"},
							{102, std::nullopt},
							{103, "helper.exe"},
						},
				},
				false,
				{
					"WARN: Operation \"TestCommand: 1\" left an approved process running that was "
					"ended: helper.exe (103). Reason: Reports usage",
					"WARN: Operation \"TestCommand: 1\" left an approved process running that was "
					"ended: writer.exe (101). Reason: Writes symbols",
					"ERRO: Operation \"TestCommand: 1\" left a process running that is not "
					"approved and was ended: other.exe (100), <unidentified> (102)",
					"ERRO: Run the tool without the process. If a build extension creates the "
					"operation it can approve the process by name. An <unidentified> process "
					"cannot be approved. Until then build with -warnLeftBehind to only get a "
					"warning.",
				});
		}

		// [[Fact]]
		void Execute_LeftBehind_Unidentified() {
			// Not even an approval of the text that stands for it is a match
			VerifyLeftBehind(
				{
					.Approved = {ApprovedProcess("<unidentified>", "Reports usage")},
					.LeftBehind = {{100, std::nullopt}},
				},
				false,
				{
					"ERRO: Operation \"TestCommand: 1\" left a process running that is not "
					"approved and was ended: <unidentified> (100)",
					"ERRO: Run the tool without the process. An <unidentified> process cannot be "
					"approved. Until then build with -warnLeftBehind to only get a warning.",
				});
		}

		// [[Fact]]
		void Execute_LeftBehind_WarnOnly() {
			VerifyLeftBehind(
				{
					.Approved = {ApprovedProcess("helper.exe", "Reports usage")},
					.LeftBehind =
						{
							{100, "helper.exe"},
							{101, "other.exe"},
							{102, std::nullopt},
						},
					.WarnLeftBehind = true,
				},
				true,
				{
					"WARN: Operation \"TestCommand: 1\" left an approved process running that was "
					"ended: helper.exe (100). Reason: Reports usage",
					"WARN: Operation \"TestCommand: 1\" left a process running that is not "
					"approved and was ended: other.exe (101), <unidentified> (102)",
				});
		}

		// [[Fact]]
		void Execute_LeftBehind_Mixed_NonZeroExitCode() {
			// Neither failure hides the other
			VerifyLeftBehind(
				{
					.Approved = {ApprovedProcess("helper.exe", "Reports usage")},
					.LeftBehind =
						{
							{100, "helper.exe"},
							{101, "other.exe"},
						},
					.ExitCode = 4,
				},
				false,
				{
					"WARN: Operation \"TestCommand: 1\" left an approved process running that was "
					"ended: helper.exe (100). Reason: Reports usage",
					"ERRO: Operation \"TestCommand: 1\" left a process running that is not "
					"approved and was ended: other.exe (101)",
					LeftBehindHelp,
					"ERRO: Operation exited with non-success code: 4",
				});
		}

		// [[Fact]]
		void Execute_LeftBehind_Approved_NonZeroExitCode() {
			VerifyLeftBehind(
				{
					.Approved = {ApprovedProcess("helper.exe", "Reports usage")},
					.LeftBehind = {{100, "helper.exe"}},
					.ExitCode = 4,
				},
				false,
				{
					"WARN: Operation \"TestCommand: 1\" left an approved process running that was "
					"ended: helper.exe (100). Reason: Reports usage",
					"ERRO: Operation exited with non-success code: 4",
				});
		}

		// [[Fact]]
		void Execute_LeftBehind_NotApproved_UndeclaredInput() {
			// The check of the file access still runs and fails with its own error
			VerifyLeftBehind(
				{
					.LeftBehind = {{100, "other.exe"}},
					.ReadsUndeclaredInput = true,
				},
				false,
				{
					"ERRO: Operation \"TestCommand: 1\" left a process running that is not "
					"approved and was ended: other.exe (100)",
					LeftBehindHelp,
					"File \"C:/TestWorkingDirectory/File.txt\" observed as input for operation "
					"\"TestCommand: 1\" was written to by operation \"TestCommand: 2\" and must be "
					"declared as input",
				});
		}

		// [[Fact]]
		void Evaluate_LeftBehind_WarnOnly_ThenStrict_RunsAgain() {
			auto build = LeftBehindBuild(
				{
					.Approved = {ApprovedProcess("helper.exe", "Reports usage")},
					.LeftBehind =
						{
							{100, "helper.exe"},
							{101, "other.exe"},
						},
					.WarnLeftBehind = true,
				});
			auto results = OperationResults();
			VerifyBuild(build, results, true, true, "Verify the first build runs");
			VerifyBuild(build, results, false, true, "Verify up to date with the flag");

			build.WarnLeftBehind = false;
			VerifyBuild(build, results, true, false, "Verify it runs again and fails without it");
			VerifyBuild(build, results, true, false, "Verify it keeps failing");

			build.LeftBehind = {};
			VerifyBuild(build, results, true, true, "Verify it succeeds with nothing left");
			VerifyBuild(build, results, false, true, "Verify up to date");
		}

		// [[Fact]]
		void Evaluate_LeftBehind_WarnOnly_ThenStrict_NothingUnapproved_UpToDate() {
			auto build = LeftBehindBuild(
				{
					.Approved = {ApprovedProcess("helper.exe", "Reports usage")},
					.LeftBehind = {{100, "helper.exe"}},
					.WarnLeftBehind = true,
				});
			auto results = OperationResults();
			VerifyBuild(build, results, true, true, "Verify the first build runs");

			build.WarnLeftBehind = false;
			VerifyBuild(build, results, false, true, "Verify the result counts in a strict build");
		}

		// [[Fact]]
		void Evaluate_LeftBehind_Unidentified_WarnOnly_ThenStrict_RunsAgain() {
			auto build = LeftBehindBuild(
				{
					.LeftBehind = {{100, std::nullopt}},
					.WarnLeftBehind = true,
				});
			auto results = OperationResults();
			VerifyBuild(build, results, true, true, "Verify the first build runs");

			build.WarnLeftBehind = false;
			VerifyBuild(build, results, true, false, "Verify it runs again and fails");
		}

		// [[Fact]]
		void Evaluate_LeftBehind_ApprovalRemoved_RunsAgain() {
			auto build = LeftBehindBuild(
				{
					.Approved = {ApprovedProcess("helper.exe", "Reports usage")},
					.LeftBehind = {{100, "helper.exe"}},
				});
			auto results = OperationResults();
			VerifyBuild(build, results, true, true, "Verify the first build runs");
			VerifyBuild(build, results, false, true, "Verify up to date with the approval");

			auto approved = std::move(build.Approved);
			build.Approved = {};
			VerifyBuild(build, results, true, false, "Verify it runs again and fails");

			build.Approved = std::move(approved);
			VerifyBuild(build, results, true, true, "Verify the failed run left no result");
		}

		// [[Fact]]
		void Evaluate_LeftBehind_NotMonitored_ThenStrict_RunsAgain() {
			auto build = LeftBehindBuild(
				{
					.LeftBehind = {{100, "other.exe"}},
					.DisableMonitor = true,
				});
			auto results = OperationResults();
			VerifyBuild(build, results, true, true, "Verify nothing is known without the monitor");
			VerifyBuild(build, results, false, true, "Verify up to date without the monitor");

			build.DisableMonitor = false;
			VerifyBuild(build, results, true, false, "Verify it runs again and fails");
		}

		// [[Fact]]
		void Evaluate_LeftBehind_NotMonitored_ThenWarnOnly_RunsAgain() {
			// The flag only accepts what was left behind. The files the operation used are not
			// known either, a changed source would go unnoticed.
			auto build = LeftBehindBuild(
				{
					.LeftBehind = {{100, "other.exe"}},
					.DisableMonitor = true,
				});
			auto results = OperationResults();
			VerifyBuild(build, results, true, true, "Verify the first build runs");

			build.DisableMonitor = false;
			build.WarnLeftBehind = true;
			VerifyBuild(build, results, true, true, "Verify it runs again with the monitor");
			VerifyBuild(build, results, false, true, "Verify up to date");
		}

		// [[Fact]]
		void Evaluate_LeftBehind_WriteFile_UpToDate() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					OperationInfo(
						1,
						"WriteFile",
						CommandInfo(
							Path("C:/TestWorkingDirectory/"),
							Path("./writefile.exe"),
							{"./File.txt", "Content"}),
						{},
						{},
						{},
						{},
						{},
						1),
				});
			auto operationResults = OperationResults();

			// Each build starts with the file as old as the result
			auto evaluate = [&]() {
				auto fileTime = std::chrono::clock_cast<std::chrono::file_clock>(
					std::chrono::time_point<std::chrono::system_clock>());
				auto fileSystemState = FileSystemState(
					1,
					std::unordered_map<FileId, Path>({
						{1, Path("C:/TestWorkingDirectory/File.txt")},
					}),
					{},
					std::unordered_map<
						FileId,
						std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
						{1, fileTime},
					}));
				auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
				uut.Evaluate(operationGraph, operationResults, Path(), {}, {}, std::nullopt);
			};

			evaluate();
			Assert::AreEqual<size_t>(
				1, fileSystem->GetRequests().size(), "Verify the first build writes the file");

			// Soup writes the file itself, so there is no process that is not known
			evaluate();
			Assert::AreEqual<size_t>(
				1, fileSystem->GetRequests().size(), "Verify the second build does not");
		}

	private:
		static constexpr const char *LeftBehindHelp =
			"ERRO: Run the tool without the process. If a build extension creates the operation it "
			"can approve the process by name. Until then build with -warnLeftBehind to only get a "
			"warning.";

		/// <summary>
		/// A build with one operation and what that leaves running
		/// </summary>
		struct LeftBehindBuild {
			std::vector<ApprovedProcess> Approved = {};
			std::vector<Monitor::LeftBehindProcess> LeftBehind = {};
			int ExitCode = 0;
			bool WarnLeftBehind = false;
			bool DisableMonitor = false;
			bool ReadsUndeclaredInput = false;
		};

		struct LeftBehindBuildResult {
			bool DidRun;
			bool IsSuccess;

			// The warnings and errors, and the message of an exception that has one
			std::vector<std::string> Messages;
		};

		static LeftBehindBuildResult RunBuild(
			const LeftBehindBuild &build, OperationResults &operationResults) {
			// Register the test services
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto processManager = std::make_shared<MockProcessManager>();
			auto scopedProcessManager = ScopedProcessManagerRegister(processManager);
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			// No file is newer than a result, so only the processes can make it out of date
			auto inputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::time_point<std::chrono::system_clock>());
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Command.exe")},
					{2, Path("C:/TestWorkingDirectory/File.txt")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, inputTime},
					{2, inputTime},
				}));

			auto command = std::string(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]");
			monitorProcessManager->RegisterLeftBehindProcesses(command, build.LeftBehind);
			monitorProcessManager->RegisterExitCode(command, build.ExitCode);
			if (build.ReadsUndeclaredInput) {
				monitorProcessManager->RegisterExecuteCallback(
					command, [](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileRead(Path("./File.txt"), true, false);
					});
			}

			// The second operation is never run, it only declares the file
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
						1,
						build.Approved),
					OperationInfo(
						2,
						"TestCommand: 2",
						CommandInfo(Path("C:/TestWorkingDirectory/"), Path("./Other.exe"), {}),
						{},
						{
							2,
						},
						{},
						{},
						{},
						1),
				});

			auto uut = BuildEvaluateEngine(
				1, false, build.DisableMonitor, false, fileSystemState, build.WarnLeftBehind);
			auto result = LeftBehindBuildResult({false, true, {}});
			auto exceptionMessage = std::string();
			try {
				uut.Evaluate(operationGraph, operationResults, Path(), {}, {}, std::nullopt);
			} catch (const BuildFailedException &) {
				result.IsSuccess = false;
			} catch (const std::runtime_error &exception) {
				result.IsSuccess = false;
				exceptionMessage = exception.what();
			}

			result.DidRun = !monitorProcessManager->GetRequests().empty() ||
							!processManager->GetRequests().empty();
			for (auto &message : testListener->GetMessages()) {
				if (message.starts_with("WARN:") || message.starts_with("ERRO:"))
					result.Messages.push_back(message);
			}

			if (!exceptionMessage.empty())
				result.Messages.push_back(exceptionMessage);

			// Only a build that succeeds can leave a result for the next one
			OperationResult *operationResult;
			Assert::AreEqual(
				result.IsSuccess,
				operationResults.TryFindResult(1, operationResult) &&
					operationResult->WasSuccessfulRun,
				"Verify the result of the operation");

			return result;
		}

		static void VerifyLeftBehind(
			const LeftBehindBuild &build,
			bool isSuccess,
			const std::vector<std::string> &expectedMessages) {
			auto operationResults = OperationResults();
			auto result = RunBuild(build, operationResults);
			Assert::AreEqual(isSuccess, result.IsSuccess, "Verify the result of the build");
			Assert::AreEqual(expectedMessages, result.Messages, "Verify messages match expected.");
		}

		static void VerifyBuild(
			const LeftBehindBuild &build,
			OperationResults &operationResults,
			bool didRun,
			bool isSuccess,
			const char *message) {
			auto result = RunBuild(build, operationResults);
			Assert::AreEqual(didRun, result.DidRun, message);
			Assert::AreEqual(isSuccess, result.IsSuccess, message);
		}
	};
}
