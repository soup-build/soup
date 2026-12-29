// <copyright file="operation-results-writer-tests.cpp" company="Soup">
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

export module Soup.Core.Tests:OperationResultsWriterTests;

import Monitor.Host;
import Opal;
import Soup.Core;
import Soup.Test.Assert;

using namespace Opal;
using namespace Opal::System;
using namespace Soup::Test;
using namespace std::chrono;

namespace Soup::Core::UnitTests {
	export class OperationResultsWriterTests {
	public:
		// [[Fact]]
		void Serialize_Empty() {
			auto fileSystemState = FileSystemState();
			auto files = std::set<FileId>();
			auto operationResults = OperationResults();
			auto content = std::stringstream();

			OperationResultsWriter::Serialize(operationResults, files, fileSystemState, content);

			auto binaryFileContent = std::vector<uint8_t>({
				'B',  'O',	'R',  '\0', 0x04, 0x00, 0x00, 0x00, 'F',  'I',	'S',  '\0',
				0x00, 0x00, 0x00, 0x00, 'R',  'T',	'S',  '\0', 0x00, 0x00, 0x00, 0x00,
			});
			Assert::AreEqual(
				std::string((char *)binaryFileContent.data(), binaryFileContent.size()),
				content.str(),
				"Verify file content match expected.");
		}

		// [[Fact]]
		void Serialize_SingleSimple() {
			auto fileSystemState = FileSystemState();
			auto files = std::set<FileId>();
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
						 std::nullopt)},
				});
			auto content = std::stringstream();

			OperationResultsWriter::Serialize(operationResults, files, fileSystemState, content);

			auto binaryFileContent = std::vector<uint8_t>({
				'B',  'O',	'R',  '\0', 0x04, 0x00, 0x00, 0x00, 'F',  'I',	'S',  '\0', 0x00, 0x00,
				0x00, 0x00, 'R',  'T',	'S',  '\0', 0x01, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00,
				0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
			});

			Assert::AreEqual(
				std::string((char *)binaryFileContent.data(), binaryFileContent.size()),
				content.str(),
				"Verify file content match expected.");
		}

		// [[Fact]]
		void Serialize_SingleComplex() {
			auto fileSystemState = FileSystemState();
			auto files = std::set<FileId>();
			auto operationResults = OperationResults(
				{
					{5,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(March / 5 / 2020) + 12h + 35min + 34s + 1ms),
						 {
							 1,
							 3,
						 },
						 {},
						 {
							 2,
							 4,
						 },
						 ValueTable(
							 {
								 {"Prop1", Value(true)},
							 }))},
				});
			auto content = std::stringstream();

			OperationResultsWriter::Serialize(operationResults, files, fileSystemState, content);

			auto binaryFileContent = std::vector<uint8_t>({
				'B',  'O',	'R',  '\0', 0x04, 0x00, 0x00, 0x00, 'F',  'I',	'S',  '\0', 0x00, 0x00,
				0x00, 0x00, 'R',  'T',	'S',  '\0', 0x01, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00,
				0x01, 0x00, 0x00, 0x00, 0x10, 0x16, 0x62, 0xbb, 0x0b, 0x41, 0x38, 0x00, 0x02, 0x00,
				0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x02, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x01, 0x00,
				0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 'P',  'r',	'o',  'p',
				'1',  0x06, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
			});
			Assert::AreEqual(
				std::string((char *)binaryFileContent.data(), binaryFileContent.size()),
				content.str(),
				"Verify file content match expected.");
		}

		// [[Fact]]
		void Serialize_Multiple() {
			auto fileSystemState = FileSystemState();
			auto files = std::set<FileId>();
			auto operationResults = OperationResults(
				{
					{5,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(March / 5 / 2020) + 12h + 35min + 34s + 1ms),
						 {
							 1,
							 3,
						 },
						 {},
						 {
							 2,
							 4,
						 },
						 std::nullopt)},
					{6,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(March / 5 / 2020) + 12h + 36min + 55s),
						 {
							 5,
							 7,
						 },
						 {},
						 {
							 6,
							 8,
						 },
						 std::nullopt)},
				});
			auto content = std::stringstream();

			OperationResultsWriter::Serialize(operationResults, files, fileSystemState, content);

			auto binaryFileContent = std::vector<uint8_t>({
				'B',  'O',	'R',  '\0', 0x04, 0x00, 0x00, 0x00, 'F',  'I',	'S',  '\0', 0x00, 0x00,
				0x00, 0x00, 'R',  'T',	'S',  '\0', 0x02, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00,
				0x01, 0x00, 0x00, 0x00, 0x10, 0x16, 0x62, 0xbb, 0x0b, 0x41, 0x38, 0x00, 0x02, 0x00,
				0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x02, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x80, 0x8d, 0xa9, 0xeb,
				0x0b, 0x41, 0x38, 0x00, 0x02, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x07, 0x00,
				0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00,
				0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
			});

			Assert::AreEqual(
				std::string((char *)binaryFileContent.data(), binaryFileContent.size()),
				content.str(),
				"Verify file content match expected.");
		}

		// [[Fact]]
		void Serialize_SingleEnumeratedDirectory() {
			auto fileSystemState = FileSystemState();
			auto files = std::set<FileId>();
			auto operationResults = OperationResults(
				{
					{5,
					 OperationResult(
						 true,
						 std::chrono::clock_cast<std::chrono::file_clock>(
							 std::chrono::sys_days(March / 5 / 2020) + 12h + 35min + 34s + 1ms),
						 {
							 1,
							 3,
						 },
						 {
							 5,
							 6,
						 },
						 {
							 2,
							 4,
						 },
						 std::nullopt)},
				});
			auto content = std::stringstream();

			OperationResultsWriter::Serialize(operationResults, files, fileSystemState, content);

			auto binaryFileContent = std::vector<uint8_t>({
				'B',  'O',	'R',  '\0', 0x04, 0x00, 0x00, 0x00, 'F',  'I',	'S',  '\0', 0x00, 0x00,
				0x00, 0x00, 'R',  'T',	'S',  '\0', 0x01, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00,
				0x01, 0x00, 0x00, 0x00, 0x10, 0x16, 0x62, 0xbb, 0x0b, 0x41, 0x38, 0x00, 0x02, 0x00,
				0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
				0x05, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02, 0x00,
				0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
			});
			Assert::AreEqual(
				std::string((char *)binaryFileContent.data(), binaryFileContent.size()),
				content.str(),
				"Verify file content match expected.");
		}
	};
}
