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
	state += Soup::Test::RunTest(className, "TouchPathRead_Exists_IsInput", [&testClass]() {
		testClass->TouchPathRead_Exists_IsInput();
	});
	state += Soup::Test::RunTest(className, "TouchPathRead_Blocked_IsNotRecorded", [&testClass]() {
		testClass->TouchPathRead_Blocked_IsNotRecorded();
	});
	state += Soup::Test::RunTest(
		className, "TouchPathRead_DirectoryWithoutSeparator_Throws", [&testClass]() {
			testClass->TouchPathRead_DirectoryWithoutSeparator_Throws();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathRead_ExistsDirectory_IsInputWithSeparator", [&testClass]() {
			testClass->TouchPathRead_ExistsDirectory_IsInputWithSeparator();
		});
	state += Soup::Test::RunTest(className, "TouchPathRead_Root_KeepsSeparator", [&testClass]() {
		testClass->TouchPathRead_Root_KeepsSeparator();
	});
	state += Soup::Test::RunTest(className, "TouchPathWrite_File_IsOutput", [&testClass]() {
		testClass->TouchPathWrite_File_IsOutput();
	});
	state += Soup::Test::RunTest(
		className, "TouchPathWrite_Directory_IsOutputWithSeparator", [&testClass]() {
			testClass->TouchPathWrite_Directory_IsOutputWithSeparator();
		});
	state += Soup::Test::RunTest(className, "TouchPathWrite_Blocked_IsNotRecorded", [&testClass]() {
		testClass->TouchPathWrite_Blocked_IsNotRecorded();
	});
	state += Soup::Test::RunTest(
		className, "TouchPathWrite_ReadThenWritten_IsInputAndOutput", [&testClass]() {
			testClass->TouchPathWrite_ReadThenWritten_IsInputAndOutput();
		});
	state += Soup::Test::RunTest(className, "TouchPathDelete_Written_IsTransient", [&testClass]() {
		testClass->TouchPathDelete_Written_IsTransient();
	});
	state += Soup::Test::RunTest(className, "TouchPathDelete_NotWritten_IsDeleted", [&testClass]() {
		testClass->TouchPathDelete_NotWritten_IsDeleted();
	});
	state += Soup::Test::RunTest(className, "TouchPathDelete_Blocked_IsNotDeleted", [&testClass]() {
		testClass->TouchPathDelete_Blocked_IsNotDeleted();
	});
	state += Soup::Test::RunTest(className, "TouchPathDelete_ThenWritten_IsOutput", [&testClass]() {
		testClass->TouchPathDelete_ThenWritten_IsOutput();
	});
	state += Soup::Test::RunTest(className, "TouchPathDelete_Output_IsRemoved", [&testClass]() {
		testClass->TouchPathDelete_Output_IsRemoved();
	});
	state += Soup::Test::RunTest(className, "TouchPathDelete_Input_IsRemoved", [&testClass]() {
		testClass->TouchPathDelete_Input_IsRemoved();
	});
	state +=
		Soup::Test::RunTest(className, "TouchPathDelete_Blocked_IsNotRecorded", [&testClass]() {
			testClass->TouchPathDelete_Blocked_IsNotRecorded();
		});
	state += Soup::Test::RunTest(className, "TouchPathDelete_OtherFile_IsKept", [&testClass]() {
		testClass->TouchPathDelete_OtherFile_IsKept();
	});
	state += Soup::Test::RunTest(
		className, "TouchPathDeleteOnClose_BeforeVerifyResult_IsKept", [&testClass]() {
			testClass->TouchPathDeleteOnClose_BeforeVerifyResult_IsKept();
		});
	state += Soup::Test::RunTest(
		className, "VerifyResult_DeleteOnCloseOutput_IsRemoved", [&testClass]() {
			testClass->VerifyResult_DeleteOnCloseOutput_IsRemoved();
		});
	state +=
		Soup::Test::RunTest(className, "VerifyResult_DeleteOnCloseInput_IsRemoved", [&testClass]() {
			testClass->VerifyResult_DeleteOnCloseInput_IsRemoved();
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
		className, "TouchPathRead_ExistsDirectory_IsNotEnumeratedDirectory", [&testClass]() {
			testClass->TouchPathRead_ExistsDirectory_IsNotEnumeratedDirectory();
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
		className, "TouchPathDelete_EnumeratedDirectory_IsRemoved", [&testClass]() {
			testClass->TouchPathDelete_EnumeratedDirectory_IsRemoved();
		});
	state += Soup::Test::RunTest(
		className, "VerifyResult_DeleteOnCloseEnumeratedDirectory_IsRemoved", [&testClass]() {
			testClass->VerifyResult_DeleteOnCloseEnumeratedDirectory_IsRemoved();
		});
	state += Soup::Test::RunTest(className, "TouchPathRead_Missing_IsNotInput", [&testClass]() {
		testClass->TouchPathRead_Missing_IsNotInput();
	});
	state += Soup::Test::RunTest(
		className, "TouchPathWrite_DeletedThenWritten_IsOutput", [&testClass]() {
			testClass->TouchPathWrite_DeletedThenWritten_IsOutput();
		});
	state +=
		Soup::Test::RunTest(className, "TouchPathRead_DeletedThenRead_IsInput", [&testClass]() {
			testClass->TouchPathRead_DeletedThenRead_IsInput();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathDelete_InputAndOutput_IsRemovedFromBoth", [&testClass]() {
			testClass->TouchPathDelete_InputAndOutput_IsRemovedFromBoth();
		});
	state += Soup::Test::RunTest(className, "TouchPathDelete_BlockedInput_IsKept", [&testClass]() {
		testClass->TouchPathDelete_BlockedInput_IsKept();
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
		className, "TouchPathRead_WithAndWithoutSeparator_IsOnePath", [&testClass]() {
			testClass->TouchPathRead_WithAndWithoutSeparator_IsOnePath();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathRead_SeparatorWithoutKind_IsDirectory", [&testClass]() {
			testClass->TouchPathRead_SeparatorWithoutKind_IsDirectory();
		});
	state += Soup::Test::RunTest(className, "TouchPathWrite_File_IsKnownAsFile", [&testClass]() {
		testClass->TouchPathWrite_File_IsKnownAsFile();
	});
	state += Soup::Test::RunTest(
		className, "TouchPathWrite_ThenAsDirectory_IsOneDirectory", [&testClass]() {
			testClass->TouchPathWrite_ThenAsDirectory_IsOneDirectory();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathDelete_DirectoryByItsOtherForm_IsRemoved", [&testClass]() {
			testClass->TouchPathDelete_DirectoryByItsOtherForm_IsRemoved();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathWrite_DirectoryDeletedThenFile_IsFile", [&testClass]() {
			testClass->TouchPathWrite_DirectoryDeletedThenFile_IsFile();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathRename_WrittenFile_IsTransientAndOutput", [&testClass]() {
			testClass->TouchPathRename_WrittenFile_IsTransientAndOutput();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathRename_NotWrittenFile_IsDeletedAndOutput", [&testClass]() {
			testClass->TouchPathRename_NotWrittenFile_IsDeletedAndOutput();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathRename_Directory_OutputBelowIsMoved", [&testClass]() {
			testClass->TouchPathRename_Directory_OutputBelowIsMoved();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathRename_Directory_InputBelowIsMoved", [&testClass]() {
			testClass->TouchPathRename_Directory_InputBelowIsMoved();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathRename_Directory_SiblingWithSamePrefixIsKept", [&testClass]() {
			testClass->TouchPathRename_Directory_SiblingWithSamePrefixIsKept();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathRename_Directory_WithSeparatorIsMoved", [&testClass]() {
			testClass->TouchPathRename_Directory_WithSeparatorIsMoved();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathRename_ThenDeleteBelow_IsTransient", [&testClass]() {
			testClass->TouchPathRename_ThenDeleteBelow_IsTransient();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathRename_WorkDirectoryRemoved_LeavesNothing", [&testClass]() {
			testClass->TouchPathRename_WorkDirectoryRemoved_LeavesNothing();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathRename_Directory_DeletedBelowIsKept", [&testClass]() {
			testClass->TouchPathRename_Directory_DeletedBelowIsKept();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathRename_OverDeletedDirectory_IsOutput", [&testClass]() {
			testClass->TouchPathRename_OverDeletedDirectory_IsOutput();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathRename_Directory_DeleteOnCloseBelowIsMoved", [&testClass]() {
			testClass->TouchPathRename_Directory_DeleteOnCloseBelowIsMoved();
		});
	state += Soup::Test::RunTest(
		className, "TouchPathRename_Directory_EnumeratedDirectoryBelowIsMoved", [&testClass]() {
			testClass->TouchPathRename_Directory_EnumeratedDirectoryBelowIsMoved();
		});
	state +=
		Soup::Test::RunTest(className, "TouchPathRename_Blocked_IsNotRecorded", [&testClass]() {
			testClass->TouchPathRename_Blocked_IsNotRecorded();
		});

	return state;
}