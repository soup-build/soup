module;

#include <iostream>
#include <memory>

export module Soup.Core.Tests:RunSystemAccessTrackerTests;

import :SystemAccessTrackerTests;
import Soup.Test.Assert;

export TestState RunSystemAccessTrackerTests() {
	auto className = "SystemAccessTrackerTests";
	auto testClass = std::make_shared<Soup::Core::UnitTests::SystemAccessTrackerTests>();
	TestState state = {0, 0};
	state += Soup::Test::RunTest(className, "Initialize_NoAccess_IsEmpty", [&testClass]() {
		testClass->Initialize_NoAccess_IsEmpty();
	});
	state += Soup::Test::RunTest(className, "TouchFileRead_Exists_IsInput", [&testClass]() {
		testClass->TouchFileRead_Exists_IsInput();
	});
	state += Soup::Test::RunTest(className, "TouchFileRead_Blocked_IsNotRecorded", [&testClass]() {
		testClass->TouchFileRead_Blocked_IsNotRecorded();
	});
	state += Soup::Test::RunTest(
		className, "TouchFileRead_ExistsDirectory_IsInputWithSeparator", [&testClass]() {
			testClass->TouchFileRead_ExistsDirectory_IsInputWithSeparator();
		});
	state += Soup::Test::RunTest(className, "TouchFileRead_Root_KeepsSeparator", [&testClass]() {
		testClass->TouchFileRead_Root_KeepsSeparator();
	});
	state += Soup::Test::RunTest(className, "TouchFileWrite_File_IsOutput", [&testClass]() {
		testClass->TouchFileWrite_File_IsOutput();
	});
	state += Soup::Test::RunTest(
		className, "TouchFileWrite_Directory_IsOutputWithSeparator", [&testClass]() {
			testClass->TouchFileWrite_Directory_IsOutputWithSeparator();
		});
	state += Soup::Test::RunTest(className, "TouchFileWrite_Blocked_IsNotRecorded", [&testClass]() {
		testClass->TouchFileWrite_Blocked_IsNotRecorded();
	});
	state += Soup::Test::RunTest(
		className, "TouchFileWrite_ReadThenWritten_IsInputAndOutput", [&testClass]() {
			testClass->TouchFileWrite_ReadThenWritten_IsInputAndOutput();
		});
	state += Soup::Test::RunTest(className, "TouchFileDelete_Written_IsTransient", [&testClass]() {
		testClass->TouchFileDelete_Written_IsTransient();
	});
	state += Soup::Test::RunTest(className, "TouchFileDelete_NotWritten_IsDeleted", [&testClass]() {
		testClass->TouchFileDelete_NotWritten_IsDeleted();
	});
	state += Soup::Test::RunTest(className, "TouchFileDelete_Blocked_IsNotDeleted", [&testClass]() {
		testClass->TouchFileDelete_Blocked_IsNotDeleted();
	});
	state += Soup::Test::RunTest(className, "TouchFileDelete_ThenWritten_IsOutput", [&testClass]() {
		testClass->TouchFileDelete_ThenWritten_IsOutput();
	});
	state += Soup::Test::RunTest(className, "TouchFileDelete_Output_IsRemoved", [&testClass]() {
		testClass->TouchFileDelete_Output_IsRemoved();
	});
	state += Soup::Test::RunTest(className, "TouchFileDelete_Input_IsRemoved", [&testClass]() {
		testClass->TouchFileDelete_Input_IsRemoved();
	});
	state +=
		Soup::Test::RunTest(className, "TouchFileDelete_Blocked_IsNotRecorded", [&testClass]() {
			testClass->TouchFileDelete_Blocked_IsNotRecorded();
		});
	state += Soup::Test::RunTest(className, "TouchFileDelete_OtherFile_IsKept", [&testClass]() {
		testClass->TouchFileDelete_OtherFile_IsKept();
	});
	state += Soup::Test::RunTest(
		className, "TouchFileDelete_OutputDirectoryWithoutSeparator_IsRemoved", [&testClass]() {
			testClass->TouchFileDelete_OutputDirectoryWithoutSeparator_IsRemoved();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileDelete_OutputFileWithSeparator_IsRemoved", [&testClass]() {
			testClass->TouchFileDelete_OutputFileWithSeparator_IsRemoved();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileDeleteOnClose_BeforeVerifyResult_IsKept", [&testClass]() {
			testClass->TouchFileDeleteOnClose_BeforeVerifyResult_IsKept();
		});
	state += Soup::Test::RunTest(
		className, "VerifyResult_DeleteOnCloseOutput_IsRemoved", [&testClass]() {
			testClass->VerifyResult_DeleteOnCloseOutput_IsRemoved();
		});
	state +=
		Soup::Test::RunTest(className, "VerifyResult_DeleteOnCloseInput_IsRemoved", [&testClass]() {
			testClass->VerifyResult_DeleteOnCloseInput_IsRemoved();
		});
	state += Soup::Test::RunTest(
		className, "VerifyResult_DeleteOnCloseDirectory_IsRemoved", [&testClass]() {
			testClass->VerifyResult_DeleteOnCloseDirectory_IsRemoved();
		});
	state += Soup::Test::RunTest(className, "VerifyResult_NoDeleteOnClose_IsKept", [&testClass]() {
		testClass->VerifyResult_NoDeleteOnClose_IsKept();
	});
	state += Soup::Test::RunTest(className, "OnCreateProcess_IsNotAnAccess", [&testClass]() {
		testClass->OnCreateProcess_IsNotAnAccess();
	});
	state += Soup::Test::RunTest(
		className, "SearchPath_IsWarning", [&testClass]() { testClass->SearchPath_IsWarning(); });

	state += Soup::Test::RunTest(
		className, "TouchDirectoryEnumerate_IsInputAndEnumeratedDirectory", [&testClass]() {
			testClass->TouchDirectoryEnumerate_IsInputAndEnumeratedDirectory();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileRead_ExistsDirectory_IsNotEnumeratedDirectory", [&testClass]() {
			testClass->TouchFileRead_ExistsDirectory_IsNotEnumeratedDirectory();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileDelete_EnumeratedDirectoryAsFile_IsRemoved", [&testClass]() {
			testClass->TouchFileDelete_EnumeratedDirectoryAsFile_IsRemoved();
		});
	state += Soup::Test::RunTest(
		className, "VerifyResult_DeleteOnCloseEnumeratedDirectory_IsRemoved", [&testClass]() {
			testClass->VerifyResult_DeleteOnCloseEnumeratedDirectory_IsRemoved();
		});
	state += Soup::Test::RunTest(className, "TouchFileRead_Missing_IsNotInput", [&testClass]() {
		testClass->TouchFileRead_Missing_IsNotInput();
	});
	state += Soup::Test::RunTest(
		className, "TouchFileRead_WithAndWithoutSeparator_AreDifferentPaths", [&testClass]() {
			testClass->TouchFileRead_WithAndWithoutSeparator_AreDifferentPaths();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileWrite_DeletedThenWritten_IsOutput", [&testClass]() {
			testClass->TouchFileWrite_DeletedThenWritten_IsOutput();
		});
	state +=
		Soup::Test::RunTest(className, "TouchFileRead_DeletedThenRead_IsInput", [&testClass]() {
			testClass->TouchFileRead_DeletedThenRead_IsInput();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileDelete_InputAndOutput_IsRemovedFromBoth", [&testClass]() {
			testClass->TouchFileDelete_InputAndOutput_IsRemovedFromBoth();
		});
	state += Soup::Test::RunTest(className, "TouchFileDelete_BlockedInput_IsKept", [&testClass]() {
		testClass->TouchFileDelete_BlockedInput_IsKept();
	});
	state += Soup::Test::RunTest(
		className, "VerifyResult_DeleteOnCloseThenWritten_IsRemoved", [&testClass]() {
			testClass->VerifyResult_DeleteOnCloseThenWritten_IsRemoved();
		});
	state += Soup::Test::RunTest(
		className, "TouchDirectoryEnumerate_OwnOutput_IsNotInput", [&testClass]() {
			testClass->TouchDirectoryEnumerate_OwnOutput_IsNotInput();
		});
	state += Soup::Test::RunTest(
		className, "TouchDirectoryEnumerate_AlsoRead_IsOneInput", [&testClass]() {
			testClass->TouchDirectoryEnumerate_AlsoRead_IsOneInput();
		});
	state += Soup::Test::RunTest(
		className, "TouchDirectoryEnumerate_Blocked_IsNotRecorded", [&testClass]() {
			testClass->TouchDirectoryEnumerate_Blocked_IsNotRecorded();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileDelete_EnumeratedDirectory_IsRemoved", [&testClass]() {
			testClass->TouchFileDelete_EnumeratedDirectory_IsRemoved();
		});

	return state;
}