// <copyright file="build-observed-state-checker-tests.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <format>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

export module Soup.Core.Tests:BuildObservedStateCheckerTests;

import Opal;
import Soup.Core;
import Soup.Test.Assert;

using namespace Opal;
using namespace Opal::System;
using namespace Soup::Test;

namespace Soup::Core::UnitTests {
	export class BuildObservedStateCheckerTests {
	private:
		static OperationInfo CreateOperation(
			OperationId id, std::vector<FileId> declaredOutput, std::vector<OperationId> children) {
			return OperationInfo(
				id,
				std::format("TestCommand: {}", id),
				CommandInfo(
					Path("C:/TestWorkingDirectory/"),
					Path(std::format("./Command{}.exe", id)),
					{"Arguments"}),
				{},
				std::move(declaredOutput),
				{},
				{},
				std::move(children),
				1);
		}

	public:
		// Which of the two runs first decides whether the file is in the listing
		// [[Fact]]
		void VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputOfUnorderedOperation_Fails() {
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/File.txt")},
					{2, Path("C:/TestWorkingDirectory/Out/")},
				}));
			auto operationGraph = OperationGraph(
				{1, 2},
				{
					CreateOperation(1, {}, {}),
					CreateOperation(2, {1}, {}),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto allowedReadAccess = std::vector<Path>();
			auto allowedWriteAccess = std::vector<Path>();
			auto evaluateState = BuildEvaluateGraphState(
				operationGraph,
				operationResults,
				fileSystemState,
				temporaryDirectory,
				allowedReadAccess,
				allowedWriteAccess,
				std::nullopt);
			auto operationResult = OperationResult();
			operationResult.ObservedEnumeratedDirectory = {2};
			auto deleted = std::vector<std::string>({});

			auto uut = BuildObservedStateChecker(fileSystemState);

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				uut.VerifyObservedState(
					evaluateState, operationGraph.GetOperationInfo(1), operationResult, deleted);
			});

			Assert::AreEqual<std::string_view>(
				"Directory \"C:/TestWorkingDirectory/Out/\" enumerated by operation \"TestCommand: 1\" "
				"has entry \"C:/TestWorkingDirectory/Out/File.txt\" changed by operation "
				"\"TestCommand: 2\", "
				"\"TestCommand: 1\" must run after \"TestCommand: 2\"",
				exception.what(),
				"Verify Exception message");
		}

		// The operation that lists runs after the one that writes the file
		// [[Fact]]
		void VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputOfDependency_Succeeds() {
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/File.txt")},
					{2, Path("C:/TestWorkingDirectory/Out/")},
				}));
			auto operationGraph = OperationGraph(
				{2},
				{
					CreateOperation(1, {}, {}),
					CreateOperation(2, {1}, {1}),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto allowedReadAccess = std::vector<Path>();
			auto allowedWriteAccess = std::vector<Path>();
			auto evaluateState = BuildEvaluateGraphState(
				operationGraph,
				operationResults,
				fileSystemState,
				temporaryDirectory,
				allowedReadAccess,
				allowedWriteAccess,
				std::nullopt);
			auto operationResult = OperationResult();
			operationResult.ObservedEnumeratedDirectory = {2};
			auto deleted = std::vector<std::string>({});

			auto uut = BuildObservedStateChecker(fileSystemState);

			uut.VerifyObservedState(
				evaluateState, operationGraph.GetOperationInfo(1), operationResult, deleted);
		}

		// The order holds through an operation in between
		// [[Fact]]
		void VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputOfIndirectDependency_Succeeds() {
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/File.txt")},
					{2, Path("C:/TestWorkingDirectory/Out/")},
				}));
			auto operationGraph = OperationGraph(
				{2},
				{
					CreateOperation(1, {}, {}),
					CreateOperation(2, {1}, {3}),
					CreateOperation(3, {}, {1}),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto allowedReadAccess = std::vector<Path>();
			auto allowedWriteAccess = std::vector<Path>();
			auto evaluateState = BuildEvaluateGraphState(
				operationGraph,
				operationResults,
				fileSystemState,
				temporaryDirectory,
				allowedReadAccess,
				allowedWriteAccess,
				std::nullopt);
			auto operationResult = OperationResult();
			operationResult.ObservedEnumeratedDirectory = {2};
			auto deleted = std::vector<std::string>({});

			auto uut = BuildObservedStateChecker(fileSystemState);

			uut.VerifyObservedState(
				evaluateState, operationGraph.GetOperationInfo(1), operationResult, deleted);
		}

		// No order fixes an operation that changes a directory an operation it runs after
		// listed
		// [[Fact]]
		void VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputOfDependent_Fails() {
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/File.txt")},
					{2, Path("C:/TestWorkingDirectory/Out/")},
				}));
			auto operationGraph = OperationGraph(
				{1},
				{
					CreateOperation(1, {}, {2}),
					CreateOperation(2, {1}, {}),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto allowedReadAccess = std::vector<Path>();
			auto allowedWriteAccess = std::vector<Path>();
			auto evaluateState = BuildEvaluateGraphState(
				operationGraph,
				operationResults,
				fileSystemState,
				temporaryDirectory,
				allowedReadAccess,
				allowedWriteAccess,
				std::nullopt);
			auto operationResult = OperationResult();
			operationResult.ObservedEnumeratedDirectory = {2};
			auto deleted = std::vector<std::string>({});

			auto uut = BuildObservedStateChecker(fileSystemState);

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				uut.VerifyObservedState(
					evaluateState, operationGraph.GetOperationInfo(1), operationResult, deleted);
			});

			Assert::AreEqual<std::string_view>(
				"Directory \"C:/TestWorkingDirectory/Out/\" enumerated by operation \"TestCommand: 1\" "
				"has entry \"C:/TestWorkingDirectory/Out/File.txt\" changed by operation "
				"\"TestCommand: 2\", "
				"\"TestCommand: 2\" runs after \"TestCommand: 1\" and must not change a "
				"directory it enumerated",
				exception.what(),
				"Verify Exception message");
		}

		// An operation may list a directory it writes to itself
		// [[Fact]]
		void VerifyObservedState_EnumeratedDirectoryWithOwnDeclaredOutput_Succeeds() {
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/File.txt")},
					{2, Path("C:/TestWorkingDirectory/Out/")},
				}));
			auto operationGraph = OperationGraph(
				{1},
				{
					CreateOperation(1, {1}, {}),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto allowedReadAccess = std::vector<Path>();
			auto allowedWriteAccess = std::vector<Path>();
			auto evaluateState = BuildEvaluateGraphState(
				operationGraph,
				operationResults,
				fileSystemState,
				temporaryDirectory,
				allowedReadAccess,
				allowedWriteAccess,
				std::nullopt);
			auto operationResult = OperationResult();
			operationResult.ObservedEnumeratedDirectory = {2};
			auto deleted = std::vector<std::string>({});

			auto uut = BuildObservedStateChecker(fileSystemState);

			uut.VerifyObservedState(
				evaluateState, operationGraph.GetOperationInfo(1), operationResult, deleted);
		}

		// A directory another operation makes is an entry of the directory above it
		// [[Fact]]
		void VerifyObservedState_EnumeratedDirectoryWithDeclaredDirectoryOfUnorderedOperation_Fails() {
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/Sub/")},
					{2, Path("C:/TestWorkingDirectory/Out/")},
				}));
			auto operationGraph = OperationGraph(
				{1, 2},
				{
					CreateOperation(1, {}, {}),
					CreateOperation(2, {1}, {}),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto allowedReadAccess = std::vector<Path>();
			auto allowedWriteAccess = std::vector<Path>();
			auto evaluateState = BuildEvaluateGraphState(
				operationGraph,
				operationResults,
				fileSystemState,
				temporaryDirectory,
				allowedReadAccess,
				allowedWriteAccess,
				std::nullopt);
			auto operationResult = OperationResult();
			operationResult.ObservedEnumeratedDirectory = {2};
			auto deleted = std::vector<std::string>({});

			auto uut = BuildObservedStateChecker(fileSystemState);

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				uut.VerifyObservedState(
					evaluateState, operationGraph.GetOperationInfo(1), operationResult, deleted);
			});

			Assert::AreEqual<std::string_view>(
				"Directory \"C:/TestWorkingDirectory/Out/\" enumerated by operation \"TestCommand: 1\" "
				"has entry \"C:/TestWorkingDirectory/Out/Sub/\" changed by operation "
				"\"TestCommand: 2\", "
				"\"TestCommand: 1\" must run after \"TestCommand: 2\"",
				exception.what(),
				"Verify Exception message");
		}

		// Only the entries of the enumerated directory itself are in an enumeration
		// [[Fact]]
		void VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputFurtherDown_Succeeds() {
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/Sub/File.txt")},
					{2, Path("C:/TestWorkingDirectory/Out/")},
				}));
			auto operationGraph = OperationGraph(
				{1, 2},
				{
					CreateOperation(1, {}, {}),
					CreateOperation(2, {1}, {}),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto allowedReadAccess = std::vector<Path>();
			auto allowedWriteAccess = std::vector<Path>();
			auto evaluateState = BuildEvaluateGraphState(
				operationGraph,
				operationResults,
				fileSystemState,
				temporaryDirectory,
				allowedReadAccess,
				allowedWriteAccess,
				std::nullopt);
			auto operationResult = OperationResult();
			operationResult.ObservedEnumeratedDirectory = {2};
			auto deleted = std::vector<std::string>({});

			auto uut = BuildObservedStateChecker(fileSystemState);

			uut.VerifyObservedState(
				evaluateState, operationGraph.GetOperationInfo(1), operationResult, deleted);
		}

		// A file beside the directory is not in it
		// [[Fact]]
		void VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputNextToIt_Succeeds() {
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out.txt")},
					{2, Path("C:/TestWorkingDirectory/Out/")},
				}));
			auto operationGraph = OperationGraph(
				{1, 2},
				{
					CreateOperation(1, {}, {}),
					CreateOperation(2, {1}, {}),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto allowedReadAccess = std::vector<Path>();
			auto allowedWriteAccess = std::vector<Path>();
			auto evaluateState = BuildEvaluateGraphState(
				operationGraph,
				operationResults,
				fileSystemState,
				temporaryDirectory,
				allowedReadAccess,
				allowedWriteAccess,
				std::nullopt);
			auto operationResult = OperationResult();
			operationResult.ObservedEnumeratedDirectory = {2};
			auto deleted = std::vector<std::string>({});

			auto uut = BuildObservedStateChecker(fileSystemState);

			uut.VerifyObservedState(
				evaluateState, operationGraph.GetOperationInfo(1), operationResult, deleted);
		}

		// The entries are found by their parent, so the monitor has to report an enumerated
		// directory in directory form
		// [[Fact]]
		void VerifyObservedState_EnumeratedDirectoryWithoutSeparator_ChecksItsEntries() {
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/File.txt")},
					{2, Path("C:/TestWorkingDirectory/Out")},
				}));
			auto operationGraph = OperationGraph(
				{1, 2},
				{
					CreateOperation(1, {}, {}),
					CreateOperation(2, {1}, {}),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto allowedReadAccess = std::vector<Path>();
			auto allowedWriteAccess = std::vector<Path>();
			auto evaluateState = BuildEvaluateGraphState(
				operationGraph,
				operationResults,
				fileSystemState,
				temporaryDirectory,
				allowedReadAccess,
				allowedWriteAccess,
				std::nullopt);
			auto operationResult = OperationResult();
			operationResult.ObservedEnumeratedDirectory = {2};
			auto deleted = std::vector<std::string>({});

			auto uut = BuildObservedStateChecker(fileSystemState);

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				uut.VerifyObservedState(
					evaluateState, operationGraph.GetOperationInfo(1), operationResult, deleted);
			});

			Assert::AreEqual<std::string_view>(
				"Directory \"C:/TestWorkingDirectory/Out\" enumerated by operation \"TestCommand: "
				"1\" "
				"has entry \"C:/TestWorkingDirectory/Out/File.txt\" changed by operation "
				"\"TestCommand: 2\", "
				"\"TestCommand: 1\" must run after \"TestCommand: 2\"",
				exception.what(),
				"Verify Exception message");
		}

		// Deleting what was there before the operation ran is warned about
		// [[Fact]]
		void VerifyObservedState_DeletedFile_Warns() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);
			auto fileSystemState = FileSystemState(
				3,
				std::unordered_map<FileId, Path>({
					{1, Path("C:/TestWorkingDirectory/Out/File.txt")},
					{2, Path("C:/TestWorkingDirectory/Out/")},
				}));
			auto operationGraph = OperationGraph(
				{1},
				{
					CreateOperation(1, {}, {}),
				});
			auto operationResults = OperationResults();
			auto temporaryDirectory = Path();
			auto allowedReadAccess = std::vector<Path>();
			auto allowedWriteAccess = std::vector<Path>();
			auto evaluateState = BuildEvaluateGraphState(
				operationGraph,
				operationResults,
				fileSystemState,
				temporaryDirectory,
				allowedReadAccess,
				allowedWriteAccess,
				std::nullopt);
			auto operationResult = OperationResult();
			operationResult.ObservedEnumeratedDirectory = {};
			auto deleted = std::vector<std::string>({"C:/TestWorkingDirectory/Out/Old.txt"});

			auto uut = BuildObservedStateChecker(fileSystemState);

			uut.VerifyObservedState(
				evaluateState, operationGraph.GetOperationInfo(1), operationResult, deleted);

			Assert::AreEqual(
				std::vector<std::string>({
					"WARN: File \"C:/TestWorkingDirectory/Out/Old.txt\" deleted by operation "
					"\"TestCommand: 1\" was not written by it",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}
	};
}
