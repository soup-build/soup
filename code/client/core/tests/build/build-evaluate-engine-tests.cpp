// <copyright file="build-evaluate-engine-tests.cpp" company="Soup">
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
		void Evaluate_OneOperation_Incremental_DeclaredInput_OutOfDate() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Setup the observed input/output files to be up to date
			auto outputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 8min);
			auto inputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 7min);

			// The declared input that was not observed has been altered
			auto declaredInputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);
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
					{4, Path("C:/TestWorkingDirectory/DeclaredFile.in")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, inputTime},
					{2, outputTime},
					{3, executableInputTime},
					{4, declaredInputTime},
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
						4,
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
					"INFO: Declared input altered after last evaluate "
					"[C:/TestWorkingDirectory/DeclaredFile.in]",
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
		void Evaluate_OneOperation_Incremental_DeclaredInput_MissingAndDirectory_UpToDate() {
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
				6,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/InputFile.in")},
					{2, Path("C:/TestWorkingDirectory/OutputFile.out")},
					{3, Path("C:/TestWorkingDirectory/Command.exe")},
					{4, Path("C:/TestWorkingDirectory/OptionalFile.in")},
					{5, Path("C:/TestWorkingDirectory/DeclaredDirectory/")},
					{6, Path("C:/TestWorkingDirectory/DeclaredFile.in")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, inputTime},
					{2, outputTime},
					{3, executableInputTime},
					{6, inputTime},
				}));

			// The optional declared input does not exist, the declared directory is
			// not checked and the declared file that was not observed is older than
			// the last evaluate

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
						4,
							5,
							6,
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
				std::vector<std::string>({
					"TryGetLastWriteTime: C:/TestWorkingDirectory/OptionalFile.in",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");
		}

		// [[Fact]]
		void Evaluate_OneOperation_DeclaredInputIsOwnOutput_SecondEvaluate_UpToDate() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// The file the operation updates in place is written at the time the
			// operation is evaluated
			auto evaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::time_point<std::chrono::system_clock>());

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockFile(
				Path("C:/TestWorkingDirectory/State.txt"), std::make_shared<MockFile>(evaluateTime));
			auto fileSystemState = FileSystemState(
				2,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Command.exe")},
					{2, Path("C:/TestWorkingDirectory/State.txt")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, evaluateTime},
				}));

			// Register the test process manager
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			monitorProcessManager->RegisterExecuteCallback(
				"CreateMonitorProcess: 1 [C:/TestWorkingDirectory/] ./Command.exe Arguments "
				"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
				[](Monitor::ISystemAccessMonitor &monitor) {
					monitor.TouchFileWrite(Path("./State.txt"), false);
				});

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// The same file is a declared input and a declared output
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
							2,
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

			// The first evaluate runs the operation
			auto ranOperations = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsTrue(ranOperations, "Verify ran operations");

			// The write by the operation itself is not newer than its evaluate
			// time, the second evaluate does not run it again
			auto ranOperationsAgain = uut.Evaluate(
				operationGraph,
				operationResults,
				temporaryDirectory,
				globalAllowedReadAccess,
				globalAllowedWriteAccess,
				std::nullopt);

			Assert::IsFalse(ranOperationsAgain, "Verify did not run operations again");

			// Verify operation results
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1,
					 OperationResult(
						 true,
						 evaluateTime,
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
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
					"DIAG: Build evaluation start 1",
					"DIAG: Worker thread start 1",
					"DIAG: Check for previous operation invocation",
					"DIAG: Previous successful result 1970-01-01 00:00:00.000000",
					"INFO: Up to date",
					"INFO: TestCommand: 1",
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// The write time of the output is read once after the operation ran
			Assert::AreEqual(
				std::vector<std::string>({
					"TryGetLastWriteTime: C:/TestWorkingDirectory/State.txt",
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
		void Evaluate_TwoOperations_Incremental_DeclaredOutputNotObserved_SecondOperationRuns() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test system
			auto system = std::make_shared<MockSystem>();
			auto scopedSystem = ScopedSystemRegister(system);

			// Both operations ran at 9:10. The source of the first operation has been
			// altered since and everything else is older.
			auto executableTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 1min);
			auto outputTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 5min);
			auto sourceTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 11min);

			// The first operation writes its declared output when it runs again
			// and the monitor does not see it
			auto writtenTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 20min);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockFile(
				Path("C:/TestWorkingDirectory/Intermediate.out"),
				std::make_shared<MockFile>(writtenTime));

			// The write times were loaded before the build started
			auto fileSystemState = FileSystemState(
				5,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Command1.exe")},
					{2, Path("C:/TestWorkingDirectory/Command2.exe")},
					{3, Path("C:/TestWorkingDirectory/Source.in")},
					{4, Path("C:/TestWorkingDirectory/Intermediate.out")},
					{5, Path("C:/TestWorkingDirectory/Final.out")},
				}),
				{},
				std::unordered_map<
					FileId,
					std::optional<std::chrono::time_point<std::chrono::file_clock>>>({
					{1, executableTime},
					{2, executableTime},
					{3, sourceTime},
					{4, outputTime},
					{5, outputTime},
				}));

			// Register the test process manager, the monitor reports no access
			auto monitorProcessManager = std::make_shared<Monitor::MockMonitorProcessManager>();
			auto scopedMonitorProcessManager =
				Monitor::ScopedMonitorProcessManagerRegister(monitorProcessManager);

			// Setup the input build state
			auto uut = BuildEvaluateEngine(1, false, false, false, fileSystemState);

			// The second operation declares the declared output of the first
			// operation as its input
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
						{
							3,
						},
						{
							4,
						},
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
						{
							4,
						},
						{
							5,
						},
						{},
						{},
						{},
						1),
				});
			auto previousEvaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::sys_days(May / 22 / 2015) + 9h + 10min);
			auto operationResults = OperationResults(
				{
					{1,
					 OperationResult(
						 true,
						 previousEvaluateTime,
						 {
							 3,
						 },
						 {},
						 std::nullopt)},
					{2,
					 OperationResult(
						 true,
						 previousEvaluateTime,
						 {},
						 {
							 5,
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

			// Verify both operations ran
			auto newEvaluateTime = std::chrono::clock_cast<std::chrono::file_clock>(
				std::chrono::time_point<std::chrono::system_clock>());
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{1, OperationResult(true, newEvaluateTime, {}, {}, std::nullopt)},
					{2, OperationResult(true, newEvaluateTime, {}, {}, std::nullopt)},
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
					"INFO: File altered after last evaluate [C:/TestWorkingDirectory/Source.in]",
					"HIGH: TestCommand: 1",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command1.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: Check for previous operation invocation",
					"DIAG: Previous successful result 2015-05-22 09:10:00.000000",
					"INFO: Declared input altered after last evaluate "
					"[C:/TestWorkingDirectory/Intermediate.out]",
					"HIGH: TestCommand: 2",
					"DIAG: Execute: [C:/TestWorkingDirectory/] ./Command2.exe Arguments",
					"DIAG: Allowed Read Access:",
					"DIAG: Allowed Write Access:",
					"DIAG: Operation success: 1970-01-01 00:00:00.000000",
					"DIAG: Worker thread end 1",
					"DIAG: Build evaluation end",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");

			// The write time of the declared output is read again after the first
			// operation ran
			Assert::AreEqual(
				std::vector<std::string>({
					"TryGetLastWriteTime: C:/TestWorkingDirectory/Intermediate.out",
				}),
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
					"CreateMonitorProcess: 2 [C:/TestWorkingDirectory/] ./Command2.exe Arguments "
					"Environment [2] 1 0 AllowedRead [0] AllowedWrite [0]",
					"ProcessStart: 2",
					"WaitForExit: 2",
					"GetStandardOutput: 2",
					"GetStandardError: 2",
					"GetExitCode: 2",
				}),
				monitorProcessManager->GetRequests(),
				"Verify monitor process manager requests match expected.");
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
	};
}
