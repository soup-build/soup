// <copyright file="build-evaluate-engine-tests.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <algorithm>
#include <chrono>
#include <functional>
#include <format>
#include <map>
#include <memory>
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
		void Execute_OneOperation_ObservedInputMissing() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			// A file that was missing when the operation looked for it and was
			// created by something else before the operation finished
			fileSystem->CreateMockFile(
				Path("C:/TestWorkingDirectory/Other.in"),
				std::make_shared<MockFile>(std::stringstream("")));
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
					// Missing and stays missing
					monitor.TouchFileRead(Path("./Missing.in"), false, false);

					// Missing and created by someone else while running
					monitor.TouchFileRead(Path("./Other.in"), false, false);

					// Probe then create by the operation itself
					monitor.TouchFileRead(Path("./Probe.out"), false, false);
					monitor.TouchFileWrite(Path("./Probe.out"), false);
					monitor.TouchFileRead(Path("./Probe.out"), false, false);

					// Probe then create directory by the operation itself
					monitor.TouchFileRead(Path("./Dir"), false, false);
					monitor.TouchFileWrite(Path("./Dir/"), false);

					// Probe, create and delete a transient file
					monitor.TouchFileRead(Path("./Temp.tmp"), false, false);
					monitor.TouchFileWrite(Path("./Temp.tmp"), false);
					monitor.TouchFileDelete(Path("./Temp.tmp"), false);

					// Missing and then found
					monitor.TouchFileRead(Path("./Found.in"), false, false);
					monitor.TouchFileRead(Path("./Found.in"), true, false);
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
							 7,
							 9,
						 },
						 {
							 5,
							 6,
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
					"DIAG: Ignore missing input that now exists [C:/TestWorkingDirectory/Other.in]",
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
					"Exists: C:/TestWorkingDirectory/Missing.in",
					"Exists: C:/TestWorkingDirectory/Other.in",
					"Exists: C:/TestWorkingDirectory/Temp.tmp",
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
		void Evaluate_OneOperation_Incremental_InputMissing_StillMissing_UpToDate() {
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
				4,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/InputFile.in")},
					{2, Path("C:/TestWorkingDirectory/OutputFile.out")},
					{3, Path("C:/TestWorkingDirectory/Command.exe")},
					{4, Path("C:/TestWorkingDirectory/Missing.in")},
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
					"TryGetLastWriteTime: C:/TestWorkingDirectory/Missing.in",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void Evaluate_OneOperation_Incremental_InputMissing_Created_OutOfDate() {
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

			// The file that was missing now exists, even with an old write time
			auto createdTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 6min);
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
					{4, Path("C:/TestWorkingDirectory/Missing.in")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, inputTime},
					{2, outputTime},
					{3, executableInputTime},
					{4, createdTime},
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
					"INFO: File Created [C:/TestWorkingDirectory/Missing.in]",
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
		void Execute_OneOperation_InputMissing_DeleteOnClose_Restored() {
			// A file that is found missing, created and deleted when it is closed is missing again
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto fileSystemState = FileSystemState();
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					CreateTestOperation(1, {}, {}, {}),
				});
			auto operationResults = OperationResults();

			auto messages = RunEvaluate(
				fileSystem,
				fileSystemState,
				operationGraph,
				operationResults,
				{
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileRead(Path("./Temp.tmp"), false, false);
						monitor.TouchFileWrite(Path("./Temp.tmp"), false);
						monitor.TouchFileDeleteOnClose(Path("./Temp.tmp"));
					},
				});

			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {1},
						 {},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			Assert::AreEqual(
				std::vector<std::string>({
					"Exists: C:/TestWorkingDirectory/Temp.tmp",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void Execute_OneOperation_InputMissing_ProbeDirectoryFormThenWrite_NotMissing() {
			// A path that is looked for with a trailing separator and then created without one
			// was created by the operation itself
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto fileSystemState = FileSystemState();
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					CreateTestOperation(1, {}, {}, {}),
				});
			auto operationResults = OperationResults();

			auto messages = RunEvaluate(
				fileSystem,
				fileSystemState,
				operationGraph,
				operationResults,
				{
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileRead(Path("./Probe/"), false, false);
						monitor.TouchFileWrite(Path("./Probe"), false);
					},
				});

			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {1},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void Execute_OneOperation_InputMissing_WriteDeleteProbe_Missing() {
			// A file that the operation created and deleted is missing when it looks for it after
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto fileSystemState = FileSystemState();
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					CreateTestOperation(1, {}, {}, {}),
				});
			auto operationResults = OperationResults();

			auto messages = RunEvaluate(
				fileSystem,
				fileSystemState,
				operationGraph,
				operationResults,
				{
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileWrite(Path("./Temp.tmp"), false);
						monitor.TouchFileDelete(Path("./Temp.tmp"), false);
						monitor.TouchFileRead(Path("./Temp.tmp"), false, false);
					},
				});

			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {1},
						 {},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			Assert::AreEqual(
				std::vector<std::string>({
					"Exists: C:/TestWorkingDirectory/Temp.tmp",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void Execute_OneOperation_InputMissing_FoundThenDeleted_Restored() {
			// A file that is found missing, appears without a write that was seen and is then
			// deleted by the operation is missing again
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto fileSystemState = FileSystemState();
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					CreateTestOperation(1, {}, {}, {}),
				});
			auto operationResults = OperationResults();

			auto messages = RunEvaluate(
				fileSystem,
				fileSystemState,
				operationGraph,
				operationResults,
				{
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileRead(Path("./Found.in"), false, false);
						monitor.TouchFileRead(Path("./Found.in"), true, false);
						monitor.TouchFileDelete(Path("./Found.in"), false);
					},
				});

			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {1},
						 {},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			Assert::AreEqual(
				std::vector<std::string>({
					"Exists: C:/TestWorkingDirectory/Found.in",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void Execute_OneOperation_InputMissing_FoundOtherFormThenProbe_NotMissing() {
			// A path that was seen to exist in one form is not missing in the other form
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto fileSystemState = FileSystemState();
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					CreateTestOperation(1, {}, {}, {}),
				});
			auto operationResults = OperationResults();

			auto messages = RunEvaluate(
				fileSystem,
				fileSystemState,
				operationGraph,
				operationResults,
				{
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileRead(Path("./Dir/"), true, false);
						monitor.TouchFileRead(Path("./Dir"), false, false);
					},
				});

			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {1},
						 {},
						 {},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			Assert::AreEqual(
				std::vector<std::string>({}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void Execute_OneOperation_InputMissing_ExistsWhenFinished_Dropped() {
			// A file that was missing when the operation looked for it and exists when it
			// finishes, with no operation known to have created it, is dropped
			auto fileSystem = std::make_shared<MockFileSystem>();
			fileSystem->CreateMockFile(
				Path("C:/TestWorkingDirectory/Other.in"), std::make_shared<MockFile>(std::stringstream("")));
			auto fileSystemState = FileSystemState();
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					CreateTestOperation(1, {}, {}, {}),
				});
			auto operationResults = OperationResults();

			auto messages = RunEvaluate(
				fileSystem,
				fileSystemState,
				operationGraph,
				operationResults,
				{
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileRead(Path("./Other.in"), false, false);
					},
				});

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

			Assert::IsTrue(
				std::find(messages.begin(), messages.end(), std::string(
						"DIAG: Ignore missing input that now exists [C:/TestWorkingDirectory/Other.in]")) != messages.end(),
				"Verify the expected message was logged.");

			Assert::AreEqual(
				std::vector<std::string>({
					"Exists: C:/TestWorkingDirectory/Other.in",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void Execute_TwoOperations_InputMissing_CreatedByDeclaredOutput_Kept() {
			// The first operation looks for a file that is missing and the second operation,
			// which is not ordered before it, creates the file before the first one finishes
			auto fileSystem = std::make_shared<MockFileSystem>();
			fileSystem->CreateMockFile(
				Path("C:/TestWorkingDirectory/Created.out"), std::make_shared<MockFile>(std::stringstream("")));
			auto fileSystemState = FileSystemState(
				1,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Created.out")},
				}));
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					CreateTestOperation(1, {}, {}, {2}),
					CreateTestOperation(2, {}, {1}, {}),
				});
			auto operationResults = OperationResults();

			auto messages = RunEvaluate(
				fileSystem,
				fileSystemState,
				operationGraph,
				operationResults,
				{
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileRead(Path("./Created.out"), false, false);
					},
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileWrite(Path("./Created.out"), false);
					},
				});

			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {1},
						 {},
						 std::nullopt)},
					{2,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {1},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			Assert::IsTrue(
				std::find(
					messages.begin(),
					messages.end(),
					std::string(
						"WARN: File \"C:/TestWorkingDirectory/Created.out\" was missing when operation "
						"\"TestCommand: 1\" looked for it and was created by operation "
						"\"TestCommand: 2\" while it ran. The operation will run again in the "
						"next build.")) != messages.end(),
				"Verify the expected warning was logged.");

			Assert::AreEqual(
				std::vector<std::string>({
					"Exists: C:/TestWorkingDirectory/Created.out",
					"Exists: C:/TestWorkingDirectory/Created.out/",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void Execute_TwoOperations_InputMissing_CreatedByDeclaredOutput_Directory_Dropped() {
			// Two operations that both make sure the same directory exists do not depend on
			// which one created it. The mock file system looks up a path without a trailing
			// separator as a file.
			auto fileSystem = std::make_shared<MockFileSystem>();
			fileSystem->CreateMockFile(
				Path("C:/TestWorkingDirectory/Dir"), std::make_shared<MockFile>(std::stringstream("")));
			fileSystem->CreateMockDirectory(
				Path("C:/TestWorkingDirectory/Dir/"), std::make_shared<MockDirectory>());
			auto fileSystemState = FileSystemState(
				1,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Dir/")},
				}));
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					CreateTestOperation(1, {}, {}, {2}),
					CreateTestOperation(2, {}, {1}, {}),
				});
			auto operationResults = OperationResults();

			auto messages = RunEvaluate(
				fileSystem,
				fileSystemState,
				operationGraph,
				operationResults,
				{
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileRead(Path("./Dir"), false, false);
					},
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileWrite(Path("./Dir/"), false);
					},
				});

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
					{2,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {1},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			Assert::IsTrue(
				std::none_of(
					messages.begin(),
					messages.end(),
					[](const std::string &message) { return message.starts_with("WARN: "); }),
				"Verify no warning was logged.");

			Assert::AreEqual(
				std::vector<std::string>({
					"Exists: C:/TestWorkingDirectory/Dir",
					"Exists: C:/TestWorkingDirectory/Dir/",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void Execute_TwoOperations_InputMissing_CreatedByObservedOutput_RestoredLater() {
			// The operation that created the file is not known when the first operation
			// finishes, the dependency is restored when the second one records its output
			auto fileSystem = std::make_shared<MockFileSystem>();
			fileSystem->CreateMockFile(
				Path("C:/TestWorkingDirectory/Late.out"), std::make_shared<MockFile>(std::stringstream("")));
			auto fileSystemState = FileSystemState();
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					CreateTestOperation(1, {}, {}, {2}),
					CreateTestOperation(2, {}, {}, {}),
				});
			auto operationResults = OperationResults();

			auto messages = RunEvaluate(
				fileSystem,
				fileSystemState,
				operationGraph,
				operationResults,
				{
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileRead(Path("./Late.out"), false, false);
					},
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileWrite(Path("./Late.out"), false);
					},
				});

			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {1},
						 {},
						 std::nullopt)},
					{2,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {1},
						 std::nullopt)},
				}),
				operationResults.GetResults(),
				"Verify operation results match expected.");

			Assert::IsTrue(
				std::find(
					messages.begin(),
					messages.end(),
					std::string(
						"WARN: File \"C:/TestWorkingDirectory/Late.out\" was missing when operation "
						"\"TestCommand: 1\" looked for it and was created by operation "
						"\"TestCommand: 2\" while it ran. The operation will run again in the "
						"next build.")) != messages.end(),
				"Verify the expected warning was logged.");

			Assert::AreEqual(
				std::vector<std::string>({
					"Exists: C:/TestWorkingDirectory/Late.out",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void Execute_TwoOperations_InputMissing_CreatedByPreviousObservedOutput_Kept() {
			// The second operation wrote the file the last time it ran, which attributes the
			// file to it before it has finished in this build
			auto fileSystem = std::make_shared<MockFileSystem>();
			fileSystem->CreateMockFile(
				Path("C:/TestWorkingDirectory/Created.out"), std::make_shared<MockFile>(std::stringstream("")));
			auto fileSystemState = FileSystemState(
				1,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Created.out")},
				}));
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					CreateTestOperation(1, {}, {}, {2}),
					CreateTestOperation(2, {}, {}, {}),
				});
			auto operationResults = OperationResults(
				{
					{2,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {1},
						 std::nullopt)},
				});

			auto messages = RunEvaluate(
				fileSystem,
				fileSystemState,
				operationGraph,
				operationResults,
				{
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileRead(Path("./Created.out"), false, false);
					},
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileWrite(Path("./Created.out"), false);
					},
				});

			Assert::AreEqual(
				OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {1},
						 {},
						 std::nullopt),
				operationResults.GetResults().at(1),
				"Verify the first operation result matches expected.");

			Assert::IsTrue(
				std::find(
					messages.begin(),
					messages.end(),
					std::string(
						"WARN: File \"C:/TestWorkingDirectory/Created.out\" was missing when operation "
						"\"TestCommand: 1\" looked for it and was created by operation "
						"\"TestCommand: 2\" while it ran. The operation will run again in the "
						"next build.")) != messages.end(),
				"Verify the expected warning was logged.");
		}

		// [[Fact]]
		void Execute_TwoOperations_InputMissing_DeclaredInput_Dropped() {
			// A declared input is ordered after the operation that writes it, a missing entry
			// for it that exists is dropped as before
			auto fileSystem = std::make_shared<MockFileSystem>();
			fileSystem->CreateMockFile(
				Path("C:/TestWorkingDirectory/Created.out"), std::make_shared<MockFile>(std::stringstream("")));
			auto fileSystemState = FileSystemState(
				1,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Created.out")},
				}));
			auto operationGraph = OperationGraph(
				{
					1,
				},
				{
					CreateTestOperation(1, {}, {1}, {2}),
					CreateTestOperation(2, {1}, {}, {}),
				});
			auto operationResults = OperationResults();

			auto messages = RunEvaluate(
				fileSystem,
				fileSystemState,
				operationGraph,
				operationResults,
				{
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileWrite(Path("./Created.out"), false);
					},
					[](Monitor::ISystemAccessMonitor &monitor) {
						monitor.TouchFileRead(Path("./Created.out"), false, false);
					},
				});

			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {1},
						 std::nullopt)},
					{2,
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

			Assert::IsTrue(
				std::none_of(
					messages.begin(),
					messages.end(),
					[](const std::string &message) { return message.starts_with("WARN: "); }),
				"Verify no warning was logged.");

			Assert::AreEqual(
				std::vector<std::string>({
					"Exists: C:/TestWorkingDirectory/Created.out",
				}),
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
	private:
		static OperationInfo CreateTestOperation(
			OperationId id,
			std::vector<FileId> declaredInput,
			std::vector<FileId> declaredOutput,
			std::vector<OperationId> children) {
			return OperationInfo(
				id,
				std::format("TestCommand: {}", id),
				CommandInfo(
					Path("C:/TestWorkingDirectory/"),
					Path(std::format("./Command{}.exe", id)),
					{"Arguments"}),
				std::move(declaredInput),
				std::move(declaredOutput),
				{},
				{},
				std::move(children),
				1);
		}

		/// <summary>
		/// Evaluate a graph of operations made with CreateTestOperation on a single
		/// thread. The monitor callbacks are for the operations in the order they
		/// run. Returns the messages that were logged.
		/// </summary>
		static std::vector<std::string> RunEvaluate(
			std::shared_ptr<MockFileSystem> fileSystem,
			FileSystemState &fileSystemState,
			OperationGraph &operationGraph,
			OperationResults &operationResults,
			std::vector<std::function<void(Monitor::ISystemAccessMonitor &)>> monitorCallbacks) {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			for (auto i = 0u; i < monitorCallbacks.size(); i++) {
				monitorProcessManager->RegisterExecuteCallback(
					std::format(
						"CreateMonitorProcess: {0} [C:/TestWorkingDirectory/] ./Command{0}.exe "
						"Arguments Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
						i + 1),
					std::move(monitorCallbacks[i]));
			}

			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);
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
			Assert::AreEqual(
				monitorCallbacks.size() * 6,
				monitorProcessManager->GetRequests().size(),
				"Verify every operation ran.");

			return testListener->GetMessages();
		}
	};
}
