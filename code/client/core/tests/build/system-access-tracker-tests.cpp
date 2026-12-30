// <copyright file="system-access-tracker-tests.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

export module Soup.Core.Tests:SystemAccessTrackerTests;

import Monitor.Host;
import Opal;
import Soup.Core;
import Soup.Test.Assert;

using namespace Opal;
using namespace Soup::Test;

namespace Soup::Core::UnitTests {
	export class SystemAccessTrackerTests {
	public:
		// An operation that touched nothing has nothing to check on the next build
		// [[Fact]]
		void Initialize_NoAccess_IsEmpty() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A file the operation read is checked for changes
		// [[Fact]]
		void TouchPathRead_Exists_IsInput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/Root/File.in"), Monitor::PathKind::Unknown, true, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.in", Monitor::PathKind::Unknown}}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A blocked read never reached the file, so it says nothing about it
		// [[Fact]]
		void TouchPathRead_Blocked_IsNotRecorded() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/Root/File.in"), Monitor::PathKind::Unknown, true, true);
			uut.TouchPathRead(Path("C:/Root/Missing.in"), Monitor::PathKind::Unknown, false, true);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"WARN: FileReadBlocked: C:/Root/File.in",
					"WARN: FileReadBlocked: C:/Root/Missing.in",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// [[Fact]]
		void TouchPathRead_DirectoryWithoutSeparator_Throws() {
			auto uut = SystemAccessTracker();

			auto exception = Assert::Throws<std::runtime_error>([&uut]() {
				uut.TouchPathRead(
					Path("C:/Root/Directory"), Monitor::PathKind::Directory, true, false);
			});

			Assert::AreEqual(
				"A directory was reported without a trailing separator: C:/Root/Directory",
				exception.what(),
				"Verify the message matches expected.");
		}

		// The separator is how the engine knows to check a directory for existence only
		// [[Fact]]
		void TouchPathRead_ExistsDirectory_IsInputWithSeparator() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(
				Path("C:/Root/Directory/"), Monitor::PathKind::Directory, true, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Directory/", Monitor::PathKind::Directory}}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A root is only a path with its separator
		// [[Fact]]
		void TouchPathRead_Root_KeepsSeparator() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/"), Monitor::PathKind::Unknown, true, false);
			uut.TouchPathRead(Path("/"), Monitor::PathKind::Unknown, true, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"/", Monitor::PathKind::Directory}, {"C:/", Monitor::PathKind::Directory}}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A file the operation wrote is its output
		// [[Fact]]
		void TouchPathWrite_File_IsOutput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathWrite(Path("C:/Root/File.out"), Monitor::PathKind::Unknown, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.out", Monitor::PathKind::Unknown}}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A directory the operation made is reported as a directory
		// [[Fact]]
		void TouchPathWrite_Directory_IsOutputWithSeparator() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathWrite(Path("C:/Root/Directory/"), Monitor::PathKind::Directory, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Directory/", Monitor::PathKind::Directory}}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A blocked write made nothing
		// [[Fact]]
		void TouchPathWrite_Blocked_IsNotRecorded() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathWrite(Path("C:/Root/File.out"), Monitor::PathKind::Unknown, true);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"INFO: FileWriteBlocked: C:/Root/File.out",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// The engine decides what a file that is both read and written means, so it
		// needs to see both
		// [[Fact]]
		void TouchPathWrite_ReadThenWritten_IsInputAndOutput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/Root/File.txt"), Monitor::PathKind::Unknown, true, false);
			uut.TouchPathWrite(Path("C:/Root/File.txt"), Monitor::PathKind::Unknown, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.txt", Monitor::PathKind::Unknown}}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.txt", Monitor::PathKind::Unknown}}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// What the operation wrote and deleted was never there for anything else
		// [[Fact]]
		void TouchPathDelete_Written_IsTransient() {
			auto uut = SystemAccessTracker();
			uut.TouchPathWrite(Path("C:/Root/File.tmp"), Monitor::PathKind::Unknown, false);
			uut.TouchPathDelete(Path("C:/Root/File.tmp"), Monitor::PathKind::Unknown, false);

			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetDeleted(),
				"Verify deleted matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.tmp", Monitor::PathKind::Unknown}}),
				uut.GetTransient(),
				"Verify transient matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");
		}

		// What the operation deleted without writing it was there before it ran
		// [[Fact]]
		void TouchPathDelete_NotWritten_IsDeleted() {
			auto uut = SystemAccessTracker();
			uut.TouchPathDelete(Path("C:/Root/File.tmp"), Monitor::PathKind::Unknown, false);

			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.tmp", Monitor::PathKind::Unknown}}),
				uut.GetDeleted(),
				"Verify deleted matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetTransient(),
				"Verify transient matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");
		}

		// A delete that was blocked changed nothing
		// [[Fact]]
		void TouchPathDelete_Blocked_IsNotDeleted() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathDelete(Path("C:/Root/File.tmp"), Monitor::PathKind::Unknown, true);

			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetDeleted(),
				"Verify deleted matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetTransient(),
				"Verify transient matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");
		}

		// Deleting a file to write it again is how a tool replaces its output
		// [[Fact]]
		void TouchPathDelete_ThenWritten_IsOutput() {
			auto uut = SystemAccessTracker();
			uut.TouchPathDelete(Path("C:/Root/File.tmp"), Monitor::PathKind::Unknown, false);
			uut.TouchPathWrite(Path("C:/Root/File.tmp"), Monitor::PathKind::Unknown, false);

			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetDeleted(),
				"Verify deleted matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetTransient(),
				"Verify transient matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.tmp", Monitor::PathKind::Unknown}}),
				uut.GetOutput(),
				"Verify output matches expected.");
		}

		// A file that was written and deleted is temporary and not an output
		// [[Fact]]
		void TouchPathDelete_Output_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathWrite(Path("C:/Root/File.tmp"), Monitor::PathKind::Unknown, false);
			uut.TouchPathDelete(Path("C:/Root/File.tmp"), Monitor::PathKind::Unknown, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A file the operation deleted cannot be checked for changes
		// [[Fact]]
		void TouchPathDelete_Input_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/Root/File.in"), Monitor::PathKind::Unknown, true, false);
			uut.TouchPathDelete(Path("C:/Root/File.in"), Monitor::PathKind::Unknown, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A blocked delete left the file where it was
		// [[Fact]]
		void TouchPathDelete_Blocked_IsNotRecorded() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathWrite(Path("C:/Root/File.out"), Monitor::PathKind::Unknown, false);
			uut.TouchPathDelete(Path("C:/Root/File.out"), Monitor::PathKind::Unknown, true);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.out", Monitor::PathKind::Unknown}}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"INFO: FileDeleteBlocked: C:/Root/File.out",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// Only the deleted path is removed
		// [[Fact]]
		void TouchPathDelete_OtherFile_IsKept() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/Root/File.in"), Monitor::PathKind::Unknown, true, false);
			uut.TouchPathWrite(Path("C:/Root/File.out"), Monitor::PathKind::Unknown, false);
			uut.TouchPathDelete(Path("C:/Root/Other.tmp"), Monitor::PathKind::Unknown, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.in", Monitor::PathKind::Unknown}}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.out", Monitor::PathKind::Unknown}}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// An enumerated directory is checked for existence as an input and for a change of its
		// entries
		// [[Fact]]
		void TouchDirectoryEnumerate_IsInputAndEnumeratedDirectory() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchDirectoryEnumerate(Path("C:/Root/Directory/"), false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Directory/", Monitor::PathKind::Directory}}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Directory/", Monitor::PathKind::Directory}}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A directory the operation made and then enumerated is its output and not an input, its
		// entries are still checked
		// [[Fact]]
		void TouchDirectoryEnumerate_OwnOutput_IsNotInput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathWrite(Path("C:/Root/Directory/"), Monitor::PathKind::Directory, false);
			uut.TouchDirectoryEnumerate(Path("C:/Root/Directory/"), false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Directory/", Monitor::PathKind::Directory}}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Directory/", Monitor::PathKind::Directory}}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// Asking about a directory does not depend on its entries
		// [[Fact]]
		void TouchPathRead_ExistsDirectory_IsNotEnumeratedDirectory() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(
				Path("C:/Root/Directory/"), Monitor::PathKind::Directory, true, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Directory/", Monitor::PathKind::Directory}}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A directory that is asked about and enumerated is one input
		// [[Fact]]
		void TouchDirectoryEnumerate_AlsoRead_IsOneInput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(
				Path("C:/Root/Directory/"), Monitor::PathKind::Directory, true, false);
			uut.TouchDirectoryEnumerate(Path("C:/Root/Directory/"), false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Directory/", Monitor::PathKind::Directory}}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Directory/", Monitor::PathKind::Directory}}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// [[Fact]]
		void TouchDirectoryEnumerate_Blocked_IsNotRecorded() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchDirectoryEnumerate(Path("C:/Root/Directory/"), true);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"WARN: DirectoryEnumerateBlocked: C:/Root/Directory/",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A directory that was removed again has no entries to check
		// [[Fact]]
		void TouchPathDelete_EnumeratedDirectory_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchDirectoryEnumerate(Path("C:/Root/Directory/"), false);
			uut.TouchPathDelete(Path("C:/Root/Directory/"), Monitor::PathKind::Directory, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// [[Fact]]
		void VerifyResult_DeleteOnCloseEnumeratedDirectory_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchDirectoryEnumerate(Path("C:/Root/Directory/"), false);
			uut.TouchPathDeleteOnClose(Path("C:/Root/Directory/"), Monitor::PathKind::Directory);
			uut.VerifyResult();

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A file that was looked for and not found is not an input
		// [[Fact]]
		void TouchPathRead_Missing_IsNotInput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/Root/File.in"), Monitor::PathKind::Unknown, false, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A file written again after it was deleted is an output
		// [[Fact]]
		void TouchPathWrite_DeletedThenWritten_IsOutput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathWrite(Path("C:/Root/File.out"), Monitor::PathKind::Unknown, false);
			uut.TouchPathDelete(Path("C:/Root/File.out"), Monitor::PathKind::Unknown, false);
			uut.TouchPathWrite(Path("C:/Root/File.out"), Monitor::PathKind::Unknown, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.out", Monitor::PathKind::Unknown}}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A file read again after it was deleted is an input
		// [[Fact]]
		void TouchPathRead_DeletedThenRead_IsInput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/Root/File.in"), Monitor::PathKind::Unknown, true, false);
			uut.TouchPathDelete(Path("C:/Root/File.in"), Monitor::PathKind::Unknown, false);
			uut.TouchPathRead(Path("C:/Root/File.in"), Monitor::PathKind::Unknown, true, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.in", Monitor::PathKind::Unknown}}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A deleted file that was read and written is neither
		// [[Fact]]
		void TouchPathDelete_InputAndOutput_IsRemovedFromBoth() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/Root/File.out"), Monitor::PathKind::Unknown, true, false);
			uut.TouchPathWrite(Path("C:/Root/File.out"), Monitor::PathKind::Unknown, false);
			uut.TouchPathDelete(Path("C:/Root/File.out"), Monitor::PathKind::Unknown, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A blocked delete left the input where it was
		// [[Fact]]
		void TouchPathDelete_BlockedInput_IsKept() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/Root/File.in"), Monitor::PathKind::Unknown, true, false);
			uut.TouchPathDelete(Path("C:/Root/File.in"), Monitor::PathKind::Unknown, true);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.in", Monitor::PathKind::Unknown}}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"INFO: FileDeleteBlocked: C:/Root/File.in",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// The file is gone when the process ends, also when it was written after it was marked
		// [[Fact]]
		void VerifyResult_DeleteOnCloseThenWritten_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathDeleteOnClose(Path("C:/Root/File.out"), Monitor::PathKind::Unknown);
			uut.TouchPathWrite(Path("C:/Root/File.out"), Monitor::PathKind::Unknown, false);
			uut.VerifyResult();

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// The file is there until the process ends
		// [[Fact]]
		void TouchPathDeleteOnClose_BeforeVerifyResult_IsKept() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathWrite(Path("C:/Root/File.tmp"), Monitor::PathKind::Unknown, false);
			uut.TouchPathDeleteOnClose(Path("C:/Root/File.tmp"), Monitor::PathKind::Unknown);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.tmp", Monitor::PathKind::Unknown}}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A file that deletes itself when it is closed is gone when the operation ends
		// [[Fact]]
		void VerifyResult_DeleteOnCloseOutput_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathWrite(Path("C:/Root/File.tmp"), Monitor::PathKind::Unknown, false);
			uut.TouchPathDeleteOnClose(Path("C:/Root/File.tmp"), Monitor::PathKind::Unknown);
			uut.VerifyResult();

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A file that deletes itself when it is closed cannot be checked for changes
		// [[Fact]]
		void VerifyResult_DeleteOnCloseInput_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/Root/File.tmp"), Monitor::PathKind::Unknown, true, false);
			uut.TouchPathDeleteOnClose(Path("C:/Root/File.tmp"), Monitor::PathKind::Unknown);
			uut.VerifyResult();

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// Ending the operation does not change what it was seen doing
		// [[Fact]]
		void VerifyResult_NoDeleteOnClose_IsKept() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/Root/File.in"), Monitor::PathKind::Unknown, true, false);
			uut.TouchPathRead(Path("C:/Root/Missing.in"), Monitor::PathKind::Unknown, false, false);
			uut.TouchPathWrite(Path("C:/Root/File.out"), Monitor::PathKind::Unknown, false);
			uut.VerifyResult();

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.in", Monitor::PathKind::Unknown}}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/File.out", Monitor::PathKind::Unknown}}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// Starting a process is logged, the files it uses are reported on their own
		// [[Fact]]
		void OnCreateProcess_IsNotAnAccess() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.OnCreateProcess("C:/Root/Tool.exe", true);
			uut.OnCreateProcess("C:/Root/Other.exe", false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"DIAG: SystemAccessTracker::OnCreateDetouredProcess - C:/Root/Tool.exe",
					"DIAG: SystemAccessTracker::OnCreateProcess - C:/Root/Other.exe",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A search of the path cannot be attributed to a file, so it is made visible
		// [[Fact]]
		void SearchPath_IsWarning() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.SearchPath("C:/Root/", "Tool.exe");

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"WARN: Search Path encountered: C:/Root/ - Tool.exe",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// The same name with and without a trailing separator is one path, kept as a directory
		// [[Fact]]
		void TouchPathRead_WithAndWithoutSeparator_IsOnePath() {
			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/Root/Name/"), Monitor::PathKind::Directory, true, false);
			uut.TouchPathRead(Path("C:/Root/Name"), Monitor::PathKind::Unknown, true, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Name/", Monitor::PathKind::Directory}}),
				uut.GetInput(),
				"Verify input matches expected.");
		}

		// Only a directory has a trailing separator
		// [[Fact]]
		void TouchPathRead_SeparatorWithoutKind_IsDirectory() {
			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/Root/Name/"), Monitor::PathKind::Unknown, true, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Name/", Monitor::PathKind::Directory}}),
				uut.GetInput(),
				"Verify input matches expected.");
		}

		// What an access knows about a path is kept, also when a later one does not know
		// [[Fact]]
		void TouchPathWrite_File_IsKnownAsFile() {
			auto uut = SystemAccessTracker();
			uut.TouchPathWrite(Path("C:/Root/Name"), Monitor::PathKind::File, false);
			uut.TouchPathWrite(Path("C:/Root/Name"), Monitor::PathKind::Unknown, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Name", Monitor::PathKind::File}}),
				uut.GetOutput(),
				"Verify output matches expected.");
		}

		// A path that is later reported as a directory is one output, kept as a directory
		// [[Fact]]
		void TouchPathWrite_ThenAsDirectory_IsOneDirectory() {
			auto uut = SystemAccessTracker();
			uut.TouchPathWrite(Path("C:/Root/Name"), Monitor::PathKind::Unknown, false);
			uut.TouchPathWrite(Path("C:/Root/Name/"), Monitor::PathKind::Directory, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Name/", Monitor::PathKind::Directory}}),
				uut.GetOutput(),
				"Verify output matches expected.");
		}

		// A delete without the separator removes what was read with it
		// [[Fact]]
		void TouchPathDelete_DirectoryByItsOtherForm_IsRemoved() {
			auto uut = SystemAccessTracker();
			uut.TouchPathRead(Path("C:/Root/Name/"), Monitor::PathKind::Directory, true, false);
			uut.TouchPathDelete(Path("C:/Root/Name"), Monitor::PathKind::Unknown, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>({}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Name", Monitor::PathKind::Unknown}}),
				uut.GetDeleted(),
				"Verify deleted matches expected.");
		}

		// A name that was a directory and is deleted is no longer known as one
		// [[Fact]]
		void TouchPathWrite_DirectoryDeletedThenFile_IsFile() {
			auto uut = SystemAccessTracker();
			uut.TouchPathWrite(Path("C:/Root/Name/"), Monitor::PathKind::Directory, false);
			uut.TouchPathDelete(Path("C:/Root/Name/"), Monitor::PathKind::Directory, false);
			uut.TouchPathWrite(Path("C:/Root/Name"), Monitor::PathKind::File, false);

			// Verify the results
			Assert::AreEqual(
				std::map<std::string, Monitor::PathKind>(
					{{"C:/Root/Name", Monitor::PathKind::File}}),
				uut.GetOutput(),
				"Verify output matches expected.");
		}
	};
}