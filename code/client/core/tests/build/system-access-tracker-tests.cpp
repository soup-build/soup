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

		// Only the exact path is a directory, not every path that starts with it
		// [[Fact]]
		void TouchFileRead_DirectoryAndFileWithSameStart_AreNotMixed() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/Directory/"), true, false);
			uut.TouchFileRead(Path("C:/Root/Directory.in"), true, false);
			uut.TouchFileRead(Path("C:/Root/Directory/File.in"), false, false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({
					"C:/Root/Directory.in",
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

		// The monitor reports a delete with and without the separator
		// [[Fact]]
		void TouchFileDelete_OutputDirectoryInBothForms_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileWrite(Path("C:/Root/Directory/"), false);
			uut.TouchFileDelete(Path("C:/Root/Directory"), false);
			uut.TouchFileDelete(Path("C:/Root/Directory/"), false);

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

		// A delete is reported in both forms for a file too, the file written after it is still a
		// file
		// [[Fact]]
		void TouchFileWrite_DeletedInBothFormsThenWritten_IsOutputFile() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileDelete(Path("C:/Root/File.out"), false);
			uut.TouchFileDelete(Path("C:/Root/File.out/"), false);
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

		// With the separator only the existence of a directory matters and without it its content,
		// the engine is given both
		// [[Fact]]
		void TouchFileRead_ExistsWithAndWithoutSeparator_IsInputInBothForms() {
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

		// The order of the two forms does not matter
		// [[Fact]]
		void TouchFileRead_ExistsWithoutAndWithSeparator_IsInputInBothForms() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/Directory"), true, false);
			uut.TouchFileRead(Path("C:/Root/Directory/"), true, false);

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

		// The same form twice is one input
		// [[Fact]]
		void TouchFileRead_ExistsTwice_IsOneInput() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/Directory/"), true, false);
			uut.TouchFileRead(Path("C:/Root/Directory/"), true, false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/Directory/"}),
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

		// A path written in both forms is an output in both, the engine checks each against what is
		// declared
		// [[Fact]]
		void TouchFileWrite_WithAndWithoutSeparator_IsOutputInBothForms() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileWrite(Path("C:/Root/Directory/"), false);
			uut.TouchFileWrite(Path("C:/Root/Directory"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/Directory", "C:/Root/Directory/"}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// The order of the two forms does not matter
		// [[Fact]]
		void TouchFileWrite_WithoutAndWithSeparator_IsOutputInBothForms() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileWrite(Path("C:/Root/Directory"), false);
			uut.TouchFileWrite(Path("C:/Root/Directory/"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({}), uut.GetInput(), "Verify input matches expected.");
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/Directory", "C:/Root/Directory/"}),
				uut.GetOutput(),
				"Verify output matches expected.");

			// Verify expected logs
			Assert::AreEqual(
				std::vector<std::string>({}),
				testListener->GetMessages(),
				"Verify log messages match expected.");
		}

		// A read in one form and a write in the other are both kept in the form they came in
		// [[Fact]]
		void TouchFileWrite_ReadWithoutThenWrittenWithSeparator_KeepsBothForms() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/Directory"), true, false);
			uut.TouchFileWrite(Path("C:/Root/Directory/"), false);

			// Verify the results
			Assert::AreEqual(
				std::set<std::string>({"C:/Root/Directory"}),
				uut.GetInput(),
				"Verify input matches expected.");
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

		// What rm -rf reports, the directory is seen in both forms and so is the delete
		// [[Fact]]
		void TouchFileDelete_InputDirectoryInBothForms_IsRemoved() {
			// Register the test listener
			auto testListener = std::make_shared<TestTraceListener>();
			auto scopedTraceListener = ScopedTraceListenerRegister(testListener);

			auto uut = SystemAccessTracker();
			uut.TouchFileRead(Path("C:/Root/Directory/"), true, false);
			uut.TouchFileRead(Path("C:/Root/Directory"), true, false);
			uut.TouchFileDelete(Path("C:/Root/Directory"), false);
			uut.TouchFileDelete(Path("C:/Root/Directory/"), false);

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

		// Either form of the delete removes the directory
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

		// Either form of the delete removes the file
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