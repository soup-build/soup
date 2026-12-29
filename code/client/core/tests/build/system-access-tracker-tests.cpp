// <copyright file="system-access-tracker-tests.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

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
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A file the operation read is checked for changes
		// [[Fact]]
		void TouchFileRead_Exists_IsInput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/File.in"), true, false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({
					"C:/Root/File.in",
				}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A blocked read never reached the file, so it says nothing about it
		// [[Fact]]
		void TouchFileRead_Blocked_IsNotRecorded() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/File.in"), true, true);
			uut.TouchFileRead(Path("C:/Root/Missing.in"), false, true);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"WARN: FileReadBlocked: C:/Root/File.in",
					"WARN: FileReadBlocked: C:/Root/Missing.in",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// The separator is how the engine knows to check a directory for existence only
		// [[Fact]]
		void TouchFileRead_ExistsDirectory_IsInputWithSeparator() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/Directory/"), true, false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({
					"C:/Root/Directory/",
				}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A root is only a path with its separator
		// [[Fact]]
		void TouchFileRead_Root_KeepsSeparator() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/"), true, false);
			uut.TouchFileRead(Path("/"), true, false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({
					"/",
					"C:/",
				}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A file the operation wrote is its output
		// [[Fact]]
		void TouchFileWrite_File_IsOutput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileWrite(Path("C:/Root/File.out"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({
					"C:/Root/File.out",
				}),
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
		void TouchFileWrite_Directory_IsOutputWithSeparator() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileWrite(Path("C:/Root/Directory/"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({
					"C:/Root/Directory/",
				}),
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
		void TouchFileWrite_Blocked_IsNotRecorded() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileWrite(Path("C:/Root/File.out"), true);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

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
		void TouchFileWrite_ReadThenWritten_IsInputAndOutput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/File.txt"), true, false);
			uut.TouchFileWrite(Path("C:/Root/File.txt"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({
					"C:/Root/File.txt",
				}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({
					"C:/Root/File.txt",
				}),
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
		void TouchFileDelete_Written_IsTransient() {
			auto uut = SystemAccessTracker();
			uut.TouchFileWrite(Path("C:/Root/File.tmp"), false);
			uut.TouchFileDelete(Path("C:/Root/File.tmp"), false);

			Assert::AreEqual(
				std::set<std::string>({}), uut.GetDeleted(), "Verify deleted matches expected.");
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/File.tmp"}),
				uut.GetTransient(),
				"Verify transient matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");
		}

		// What the operation deleted without writing it was there before it ran
		// [[Fact]]
		void TouchFileDelete_NotWritten_IsDeleted() {
			auto uut = SystemAccessTracker();
			uut.TouchFileDelete(Path("C:/Root/File.tmp"), false);

			Assert::AreEqual(
				std::set<std::string>({"C:/Root/File.tmp"}),
				uut.GetDeleted(),
				"Verify deleted matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}),
				uut.GetTransient(),
				"Verify transient matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");
		}

		// A delete that was blocked changed nothing
		// [[Fact]]
		void TouchFileDelete_Blocked_IsNotDeleted() {
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileDelete(Path("C:/Root/File.tmp"), true);

			Assert::AreEqual(
				std::set<std::string>({}), uut.GetDeleted(), "Verify deleted matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}),
				uut.GetTransient(),
				"Verify transient matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");
		}

		// Deleting a file to write it again is how a tool replaces its output
		// [[Fact]]
		void TouchFileDelete_ThenWritten_IsOutput() {
			auto uut = SystemAccessTracker();
			uut.TouchFileDelete(Path("C:/Root/File.tmp"), false);
			uut.TouchFileWrite(Path("C:/Root/File.tmp"), false);

			Assert::AreEqual(
				std::set<std::string>({}), uut.GetDeleted(), "Verify deleted matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}),
				uut.GetTransient(),
				"Verify transient matches expected.");
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/File.tmp"}),
				uut.GetOutput(),
				"Verify output matches expected.");
		}

		// A file that was written and deleted is temporary and not an output
		// [[Fact]]
		void TouchFileDelete_Output_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileWrite(Path("C:/Root/File.tmp"), false);
			uut.TouchFileDelete(Path("C:/Root/File.tmp"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A file the operation deleted cannot be checked for changes
		// [[Fact]]
		void TouchFileDelete_Input_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/File.in"), true, false);
			uut.TouchFileDelete(Path("C:/Root/File.in"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A blocked delete left the file where it was
		// [[Fact]]
		void TouchFileDelete_Blocked_IsNotRecorded() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileWrite(Path("C:/Root/File.out"), false);
			uut.TouchFileDelete(Path("C:/Root/File.out"), true);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({
					"C:/Root/File.out",
				}),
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
		void TouchFileDelete_OtherFile_IsKept() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/File.in"), true, false);
			uut.TouchFileWrite(Path("C:/Root/File.out"), false);
			uut.TouchFileDelete(Path("C:/Root/Other.tmp"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({
					"C:/Root/File.in",
				}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({
					"C:/Root/File.out",
				}),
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
				std::set<std::string>({"C:/Root/Directory/"}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/Directory/"}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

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
			uut.TouchFileWrite(Path("C:/Root/Directory/"), false);
			uut.TouchDirectoryEnumerate(Path("C:/Root/Directory/"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/Directory/"}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/Directory/"}),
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
		void TouchFileRead_ExistsDirectory_IsNotEnumeratedDirectory() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/Directory/"), true, false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/Directory/"}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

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
			uut.TouchFileRead(Path("C:/Root/Directory/"), true, false);
			uut.TouchDirectoryEnumerate(Path("C:/Root/Directory/"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/Directory/"}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/Directory/"}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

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
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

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
		void TouchFileDelete_EnumeratedDirectory_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchDirectoryEnumerate(Path("C:/Root/Directory/"), false);
			uut.TouchFileDelete(Path("C:/Root/Directory/"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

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
			uut.TouchFileDeleteOnClose(Path("C:/Root/Directory/"));
			uut.VerifyResult();

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A file that was looked for and not found is not an input
		// [[Fact]]
		void TouchFileRead_Missing_IsNotInput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/File.in"), false, false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// The same name with and without a trailing separator is two paths
		// [[Fact]]
		void TouchFileRead_WithAndWithoutSeparator_AreDifferentPaths() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/Directory/"), true, false);
			uut.TouchFileRead(Path("C:/Root/Directory"), true, false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/Directory", "C:/Root/Directory/"}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A file written again after it was deleted is an output
		// [[Fact]]
		void TouchFileWrite_DeletedThenWritten_IsOutput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileWrite(Path("C:/Root/File.out"), false);
			uut.TouchFileDelete(Path("C:/Root/File.out"), false);
			uut.TouchFileWrite(Path("C:/Root/File.out"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/File.out"}),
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
		void TouchFileRead_DeletedThenRead_IsInput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/File.in"), true, false);
			uut.TouchFileDelete(Path("C:/Root/File.in"), false);
			uut.TouchFileRead(Path("C:/Root/File.in"), true, false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/File.in"}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A deleted file that was read and written is neither
		// [[Fact]]
		void TouchFileDelete_InputAndOutput_IsRemovedFromBoth() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/File.out"), true, false);
			uut.TouchFileWrite(Path("C:/Root/File.out"), false);
			uut.TouchFileDelete(Path("C:/Root/File.out"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A blocked delete left the input where it was
		// [[Fact]]
		void TouchFileDelete_BlockedInput_IsKept() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/File.in"), true, false);
			uut.TouchFileDelete(Path("C:/Root/File.in"), true);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/File.in"}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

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
			uut.TouchFileDeleteOnClose(Path("C:/Root/File.out"));
			uut.TouchFileWrite(Path("C:/Root/File.out"), false);
			uut.VerifyResult();

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A link to a directory is opened as a directory and deleted as a file
		// [[Fact]]
		void TouchFileDelete_EnumeratedDirectoryAsFile_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchDirectoryEnumerate(Path("C:/Root/Directory/"), false);
			uut.TouchFileDelete(Path("C:/Root/Directory"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}),
				uut.GetEnumeratedDirectory(),
				"Verify enumerated directory matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A link to a directory is reported as a directory and deleted as a file
		// [[Fact]]
		void TouchFileDelete_OutputDirectoryWithoutSeparator_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileWrite(Path("C:/Root/Directory/"), false);
			uut.TouchFileDelete(Path("C:/Root/Directory"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// Windows deletes a path as the program spelled it
		// [[Fact]]
		void TouchFileDelete_OutputFileWithSeparator_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileWrite(Path("C:/Root/File.tmp"), false);
			uut.TouchFileDelete(Path("C:/Root/File.tmp/"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// Delete on close is the same path with or without the separator
		// [[Fact]]
		void VerifyResult_DeleteOnCloseDirectory_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileWrite(Path("C:/Root/Directory/"), false);
			uut.TouchFileDeleteOnClose(Path("C:/Root/Directory"));
			uut.VerifyResult();

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// The file is there until the process ends
		// [[Fact]]
		void TouchFileDeleteOnClose_BeforeVerifyResult_IsKept() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileWrite(Path("C:/Root/File.tmp"), false);
			uut.TouchFileDeleteOnClose(Path("C:/Root/File.tmp"));

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({
					"C:/Root/File.tmp",
				}),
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
			uut.TouchFileWrite(Path("C:/Root/File.tmp"), false);
			uut.TouchFileDeleteOnClose(Path("C:/Root/File.tmp"));
			uut.VerifyResult();

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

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
			uut.TouchFileRead(Path("C:/Root/File.tmp"), true, false);
			uut.TouchFileDeleteOnClose(Path("C:/Root/File.tmp"));
			uut.VerifyResult();

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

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
			uut.TouchFileRead(Path("C:/Root/File.in"), true, false);
			uut.TouchFileRead(Path("C:/Root/Missing.in"), false, false);
			uut.TouchFileWrite(Path("C:/Root/File.out"), false);
			uut.VerifyResult();

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({
					"C:/Root/File.in",
				}),
				uut.GetInput(),
				"Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({
					"C:/Root/File.out",
				}),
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
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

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
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetOutput(), "Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({
					"WARN: Search Path encountered: C:/Root/ - Tool.exe",
				}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}
	};
}