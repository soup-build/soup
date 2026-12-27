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
	state += Soup::Test::RunTest(
		className, "TouchFileRead_DirectoryAndFileWithSameStart_AreNotMixed", [&testClass]() {
			testClass->TouchFileRead_DirectoryAndFileWithSameStart_AreNotMixed();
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
		className, "TouchFileDelete_OutputDirectoryInBothForms_IsRemoved", [&testClass]() {
			testClass->TouchFileDelete_OutputDirectoryInBothForms_IsRemoved();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileWrite_DeletedInBothFormsThenWritten_IsOutputFile", [&testClass]() {
			testClass->TouchFileWrite_DeletedInBothFormsThenWritten_IsOutputFile();
		});
	state += Soup::Test::RunTest(
		className,
		"TouchFileRead_ExistsWithAndWithoutSeparator_IsInputInBothForms",
		[&testClass]() {
			testClass->TouchFileRead_ExistsWithAndWithoutSeparator_IsInputInBothForms();
		});
	state += Soup::Test::RunTest(
		className,
		"TouchFileRead_ExistsWithoutAndWithSeparator_IsInputInBothForms",
		[&testClass]() {
			testClass->TouchFileRead_ExistsWithoutAndWithSeparator_IsInputInBothForms();
		});
	state += Soup::Test::RunTest(className, "TouchFileRead_ExistsTwice_IsOneInput", [&testClass]() {
		testClass->TouchFileRead_ExistsTwice_IsOneInput();
	});
	state += Soup::Test::RunTest(
		className, "TouchFileWrite_WithAndWithoutSeparator_IsOutputInBothForms", [&testClass]() {
			testClass->TouchFileWrite_WithAndWithoutSeparator_IsOutputInBothForms();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileWrite_WithoutAndWithSeparator_IsOutputInBothForms", [&testClass]() {
			testClass->TouchFileWrite_WithoutAndWithSeparator_IsOutputInBothForms();
		});
	state += Soup::Test::RunTest(
		className,
		"TouchFileWrite_ReadWithoutThenWrittenWithSeparator_KeepsBothForms",
		[&testClass]() {
			testClass->TouchFileWrite_ReadWithoutThenWrittenWithSeparator_KeepsBothForms();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileDelete_InputDirectoryInBothForms_IsRemoved", [&testClass]() {
			testClass->TouchFileDelete_InputDirectoryInBothForms_IsRemoved();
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
	state += Soup::Test::RunTest(className, "TouchFileRead_Missing_IsInputMissing", [&testClass]() {
		testClass->TouchFileRead_Missing_IsInputMissing();
	});
	state += Soup::Test::RunTest(
		className, "TouchFileRead_MissingDirectory_IsInputMissingWithSeparator", [&testClass]() {
			testClass->TouchFileRead_MissingDirectory_IsInputMissingWithSeparator();
		});
	state +=
		Soup::Test::RunTest(className, "TouchFileRead_MissingThenExists_IsInput", [&testClass]() {
			testClass->TouchFileRead_MissingThenExists_IsInput();
		});
	state +=
		Soup::Test::RunTest(className, "TouchFileRead_ExistsThenMissing_IsInput", [&testClass]() {
			testClass->TouchFileRead_ExistsThenMissing_IsInput();
		});
	state +=
		Soup::Test::RunTest(className, "TouchFileRead_MissingThenWritten_IsOutput", [&testClass]() {
			testClass->TouchFileRead_MissingThenWritten_IsOutput();
		});
	state +=
		Soup::Test::RunTest(className, "TouchFileRead_WrittenThenMissing_IsOutput", [&testClass]() {
			testClass->TouchFileRead_WrittenThenMissing_IsOutput();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileRead_WrittenDeletedThenMissing_IsInputMissing", [&testClass]() {
			testClass->TouchFileRead_WrittenDeletedThenMissing_IsInputMissing();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileRead_MissingThenWrittenAsDirectory_IsOutput", [&testClass]() {
			testClass->TouchFileRead_MissingThenWrittenAsDirectory_IsOutput();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileRead_WrittenAsDirectoryThenMissing_IsOutput", [&testClass]() {
			testClass->TouchFileRead_WrittenAsDirectoryThenMissing_IsOutput();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileRead_ExistsAsDirectoryThenMissing_IsInput", [&testClass]() {
			testClass->TouchFileRead_ExistsAsDirectoryThenMissing_IsInput();
		});
	state += Soup::Test::RunTest(
		className, "TouchFileRead_MissingThenExistsAsDirectory_IsInput", [&testClass]() {
			testClass->TouchFileRead_MissingThenExistsAsDirectory_IsInput();
		});
	state += Soup::Test::RunTest(
		className,
		"TouchFileRead_WrittenDeletedInBothFormsThenMissing_IsInputMissingFile",
		[&testClass]() {
			testClass->TouchFileRead_WrittenDeletedInBothFormsThenMissing_IsInputMissingFile();
		});
	state += Soup::Test::RunTest(
		className,
		"TouchFileWrite_MissingAsDirectoryThenWrittenAsFile_IsOutputFile",
		[&testClass]() {
			testClass->TouchFileWrite_MissingAsDirectoryThenWrittenAsFile_IsOutputFile();
		});

	return state;
}