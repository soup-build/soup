// <copyright file="operation-results-manager-tests.cpp" company="Soup">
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
#include <vector>

export module Soup.Core.Tests:OperationResultsManagerTests;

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
	export class OperationResultsManagerTests {
	public:
		// [[Fact]]
		void TryLoadFromFile_MissingFile() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			auto filePath = Path("./TestFiles/NoFile/.soup/OperationResults.bor");
			auto fileSystemState = std::make_shared<FileSystemState>();
			auto actual = OperationResults();
			auto result = OperationResultsManager::TryLoadState(filePath, actual, *fileSystemState);

			Assert::IsFalse(result, "Verify result is false.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"TryOpenReadBinary: ./TestFiles/NoFile/.soup/OperationResults.bor",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"INFO: Operation results file does not exist",
				}),
				testListener->GetMessages(),
				"Verify messages match expected.");
		}

		// [[Fact]]
		void TryLoadFromFile_GarbageFile() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);
			fileSystem->CreateMockFile(
				Path("./TestFiles/GarbageOperationResults/.soup/OperationResults.bor"),
				std::make_shared<MockFile>(std::stringstream("garbage")));

			auto filePath = Path("./TestFiles/GarbageOperationResults/.soup/OperationResults.bor");
			auto fileSystemState = std::make_shared<FileSystemState>();
			auto actual = OperationResults();
			auto result = OperationResultsManager::TryLoadState(filePath, actual, *fileSystemState);

			Assert::IsFalse(result, "Verify result is false.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"TryOpenReadBinary: "
					"./TestFiles/GarbageOperationResults/.soup/OperationResults.bor",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"ERRO: Invalid operation results file header",
				}),
				testListener->GetMessages(),
				"Verify messages match expected.");
		}

		// [[Fact]]
		void TryLoadFromFile_SimpleFile() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			auto binaryFileContent = std::vector<uint8_t>({
				'B',  'O',	'R',  '\0', 0x04, 0x00, 0x00, 0x00, 'F',  'I',	'S',  '\0', 0x00, 0x00,
				0x00, 0x00, 'R',  'T',	'S',  '\0', 0x01, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00,
				0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
			});
			fileSystem->CreateMockFile(
				Path("./TestFiles/SimpleOperationResults/.soup/OperationResults.bor"),
				std::make_shared<MockFile>(std::stringstream(
					std::string((char *)binaryFileContent.data(), binaryFileContent.size()))));

			auto filePath = Path("./TestFiles/SimpleOperationResults/.soup/OperationResults.bor");
			auto fileSystemState = std::make_shared<FileSystemState>();
			auto actual = OperationResults();
			auto result = OperationResultsManager::TryLoadState(filePath, actual, *fileSystemState);

			Assert::IsTrue(result, "Verify result is true.");

			// Verify operation Results matches expected
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{5,
					 OperationResult(
						 false,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {},
						 {})},
				}),
				actual.GetResults(),
				"Verify results match expected.");

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"TryOpenReadBinary: "
					"./TestFiles/SimpleOperationResults/.soup/OperationResults.bor",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify messages match expected.");
		}

		// [[Fact]]
		void SaveState() {
			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			auto fileSystemState = std::make_shared<FileSystemState>();
			auto filePath = Path("./TestFiles/.soup/OperationResults.bor");
			auto operationResults = OperationResults(
				{
					{5,
					 OperationResult(
						 false,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::time_point<std::chrono::system_clock>()),
						 {},
						 {},
						 {},
						 {})},
				});
			OperationResultsManager::SaveState(filePath, operationResults, *fileSystemState);

			// Verify expected file system requests
			Assert::AreEqual(
				std::vector<std::string>({
					"OpenWriteBinary: ./TestFiles/.soup/OperationResults.bor",
				}),
				fileSystem->GetRequests(),
				"Verify file system requests match expected.");

			// Verify the file content
			auto binaryFileContent = std::vector<uint8_t>({
				'B',  'O',	'R',  '\0', 0x04, 0x00, 0x00, 0x00, 'F',  'I',	'S',  '\0', 0x00, 0x00,
				0x00, 0x00, 'R',  'T',	'S',  '\0', 0x01, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00,
				0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
			});
			auto mockFile = fileSystem->GetMockFile(Path("./TestFiles/.soup/OperationResults.bor"));
			Assert::AreEqual(
				std::string((char *)binaryFileContent.data(), binaryFileContent.size()),
				mockFile->Content.str(),
				"Verify file content match expected.");
		}

		// [[Fact]]
		void TryLoadFromFile_PreviousVersion() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			// A valid file from before the enumerated directories were added
			auto binaryFileContent = std::vector<uint8_t>({
				'B',  'O',	'R',  '\0', 0x03, 0x00, 0x00, 0x00, 'F',  'I',	'S',  '\0', 0x00,
				0x00, 0x00, 0x00, 'R',	'T',  'S',	'\0', 0x01, 0x00, 0x00, 0x00, 0x05, 0x00,
				0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
			});
			fileSystem->CreateMockFile(
				Path("./TestFiles/PreviousOperationResults/.soup/OperationResults.bor"),
				std::make_shared<MockFile>(std::stringstream(
					std::string((char *)binaryFileContent.data(), binaryFileContent.size()))));

			auto filePath = Path("./TestFiles/PreviousOperationResults/.soup/OperationResults.bor");
			auto fileSystemState = std::make_shared<FileSystemState>();
			auto actual = OperationResults();
			auto result = OperationResultsManager::TryLoadState(filePath, actual, *fileSystemState);

			// The previous results are discarded
			Assert::IsFalse(result, "Verify result is false.");
			Assert::AreEqual(
				std::map<OperationId, OperationResult>({}),
				actual.GetResults(),
				"Verify results match expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"ERRO: Operation results file version does not match expected",
				}),
				testListener->GetMessages(),
				"Verify messages match expected.");
		}

		// [[Fact]]
		void SaveState_ObservedEnumeratedDirectory_RoundTrip() {
			// Register the test file system
			auto fileSystem = std::make_shared<MockFileSystem>();
			auto scopedFileSystem = ScopedFileSystemRegister(fileSystem);

			auto fileSystemState = FileSystemState(
				3,
				{
					{1, Path("C:/Input")},
					{2, Path("C:/Output")},
					{3, Path("C:/Listed/")},
				});
			auto filePath = Path("./TestFiles/.soup/OperationResults.bor");
			auto operationResults = OperationResults(
				{
					{5,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(March / 5 / 2020) + 12h + 35min + 34s + 1ms),
						 {
							 1,
						 },
						 {
							 3,
						 },
						 {
							 2,
						 },
						 std::nullopt)},
				});
			OperationResultsManager::SaveState(filePath, operationResults, fileSystemState);

			// Verify the file content, the enumerated directory must be in the set of files
			auto binaryFileContent = std::vector<uint8_t>({
				'B',  'O',	'R',  '\0', 0x04, 0x00, 0x00, 0x00, 'F',  'I',	'S',  '\0', 0x03, 0x00,
				0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 'C',  ':',	'/',  'I',
				'n',  'p',	'u',  't',	0x02, 0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 'C',  ':',
				'/',  'O',	'u',  't',	'p',  'u',	't',  0x03, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x00,
				0x00, 'C',	':',  '/',	'L',  'i',	's',  't',	'e',  'd',	'/',  'R',	'T',  'S',
				'\0', 0x01, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x10,
				0x16, 0x62, 0xbb, 0x0b, 0x41, 0x38, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
				0x00, 0x01, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x02,
				0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
			});
			auto mockFile = fileSystem->GetMockFile(Path("./TestFiles/.soup/OperationResults.bor"));
			auto fileContent = mockFile->Content.str();
			Assert::AreEqual(
				std::string((char *)binaryFileContent.data(), binaryFileContent.size()),
				fileContent,
				"Verify file content match expected.");

			// Verify the content can be read back into a different file system state
			auto loadFileSystemState = FileSystemState(
				20,
				{
					{11, Path("C:/Listed/")},
				});
			auto content = std::stringstream(fileContent);
			auto actual = OperationResultsReader::Deserialize(content, loadFileSystemState);

			Assert::AreEqual(
				std::map<OperationId, OperationResult>({
					{5,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(March / 5 / 2020) + 12h + 35min + 34s + 1ms),
						 {
							 21,
						 },
						 {
							 11,
						 },
						 {
							 22,
						 },
						 std::nullopt)},
				}),
				actual.GetResults(),
				"Verify results match expected.");
		}
	};
}
