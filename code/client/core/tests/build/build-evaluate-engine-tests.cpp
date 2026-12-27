// <copyright file="build-evaluate-engine-tests.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <chrono>
#include <format>
#include <map>
#include <memory>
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

using namespace Opal;
using namespace Opal::System;
using namespace Soup::Test;
using namespace std::chrono;
using namespace std::chrono_literals;

namespace Soup::Core::UnitTests {
	export class BuildEvaluateEngineTests {
		static const long GENERIC_WRITE = 0x40000000L;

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
		void Execute_LeftBehind_Approved() {
			VerifyLeftBehindWarnings(
				{
					ApprovedProcess("helper.exe", "Reports usage"),
					ApprovedProcess("unused.exe", "Not started this time"),
				},
				{
					{100, "helper.exe"},
					{101, "helper.exe"},
				},
				{
					"WARN: Operation \"TestCommand: 1\" left an approved process running that was "
					"ended: helper.exe (100), helper.exe (101). Reason: Reports usage",
				});
		}

		// [[Fact]]
		void Execute_LeftBehind_NotApproved() {
			// Only the whole name is a match
			VerifyLeftBehindWarnings(
				{
					ApprovedProcess("helper", "Reports usage"),
				},
				{
					{100, "helper.exe"},
				},
				{
					"WARN: Operation \"TestCommand: 1\" left a process running that is not "
					"approved "
					"and was ended: helper.exe (100)",
				});
		}

		// [[Fact]]
		void Execute_LeftBehind_DifferentCase() {
#if defined(_WIN32)
			auto expected = std::vector<std::string>({
				"WARN: Operation \"TestCommand: 1\" left an approved process running that was "
				"ended: HELPER.EXE (100). Reason: Reports usage",
			});
#else
			auto expected = std::vector<std::string>({
				"WARN: Operation \"TestCommand: 1\" left a process running that is not approved "
				"and was ended: HELPER.EXE (100)",
			});
#endif
			VerifyLeftBehindWarnings(
				{
					ApprovedProcess("helper.exe", "Reports usage"),
				},
				{
					{100, "HELPER.EXE"},
				},
				expected);
		}

		// [[Fact]]
		void Execute_LeftBehind_Mixed() {
			VerifyLeftBehindWarnings(
				{
					ApprovedProcess("helper.exe", "Reports usage"),
					ApprovedProcess("writer.exe", "Writes symbols"),
				},
				{
					{100, "other.exe"},
					{101, "writer.exe"},
					{102, std::nullopt},
					{103, "helper.exe"},
				},
				{
					"WARN: Operation \"TestCommand: 1\" left an approved process running that was "
					"ended: helper.exe (103). Reason: Reports usage",
					"WARN: Operation \"TestCommand: 1\" left an approved process running that was "
					"ended: writer.exe (101). Reason: Writes symbols",
					"WARN: Operation \"TestCommand: 1\" left a process running that is not "
					"approved "
					"and was ended: other.exe (100), <unidentified> (102)",
				});
		}

		// [[Fact]]
		void Execute_LeftBehind_Unidentified() {
			// Not even an approval of the text that stands for it is a match
			VerifyLeftBehindWarnings(
				{
					ApprovedProcess("<unidentified>", "Reports usage"),
				},
				{
					{100, std::nullopt},
				},
				{
					"WARN: Operation \"TestCommand: 1\" left a process running that is not "
					"approved "
					"and was ended: <unidentified> (100)",
				});
		}

		// [[Fact]]
		void Execute_LeftBehind_OperationFails() {
			// The processes are reported before the operation fails for its exit code
			VerifyLeftBehindWarnings(
				{
					ApprovedProcess("helper.exe", "Reports usage"),
				},
				{
					{100, "helper.exe"},
					{101, "other.exe"},
				},
				{
					"WARN: Operation \"TestCommand: 1\" left an approved process running that was "
					"ended: helper.exe (100). Reason: Reports usage",
					"WARN: Operation \"TestCommand: 1\" left a process running that is not "
					"approved "
					"and was ended: other.exe (101)",
					"ERRO: Operation exited with non-success code: 4",
				},
				4);
		}

	private:
		/// <summary>
		/// Run one operation that leaves the processes behind. It logs only the expected
		/// warnings and errors, and succeeds unless it has another exit code than zero.
		/// </summary>
		void VerifyLeftBehindWarnings(
			std::vector<ApprovedProcess> approvedProcesses,
			std::vector<Monitor::LeftBehindProcess> leftBehindProcesses,
			const std::vector<std::string> &expectedWarnings,
			int exitCode = 0) {
			// Register the test services
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto fileSystemState = FileSystemState();
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			auto command = std::string(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]");
			monitorProcessManager->RegisterLeftBehindProcesses(
				command, std::move(leftBehindProcesses));
			monitorProcessManager->RegisterExitCode(command, exitCode);

			// Evaluate the build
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
							Path("C:/TestWorkingDirectory/"), Path("./Command.exe"), {"Arguments"}),
						{},
						{},
						{},
						{},
						{},
						1,
						std::move(approvedProcesses)),
				});
			auto operationResults = OperationResults();
			auto isFailed = false;
			try {
				uut.Evaluate(operationGraph, operationResults, Path(), {}, {}, std::nullopt);
			} catch (const BuildFailedException &) {
				isFailed = true;
			}

			Assert::AreEqual(exitCode != 0, isFailed, "Verify the build failed for its exit code");

			OperationResult *operationResult;
			auto isSuccessful = operationResults.TryFindResult(1, operationResult) &&
								operationResult->WasSuccessfulRun;
			Assert::AreEqual(exitCode == 0, isSuccessful, "Verify the result of the operation");

			auto warnings = std::vector<std::string>();
			for (auto &message : testListener->GetMessages()) {
				if (message.starts_with("WARN:") || message.starts_with("ERRO:"))
					warnings.push_back(message);
			}

			Assert::AreEqual(expectedWarnings, warnings, "Verify warnings match expected.");
		}
	};
}
