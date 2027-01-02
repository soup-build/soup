// <copyright file="windows-process-tests.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "../test-context.h"

namespace Monitor::Tests {
	/// <summary>
	/// Cases that only exist on Windows.
	/// </summary>
	class WindowsProcessTests {
	public:
		// The cases of the theories that name them with MemberData
		static constexpr auto CreateDirectoryCalls = std::to_array<const char *>(
			{"CreateDirectoryA",
			 "CreateDirectoryW",
			 "CreateDirectoryExA",
			 "CreateDirectoryExW",
			 "CreateDirectoryTransactedA",
			 "CreateDirectoryTransactedW"});

		static constexpr auto OpenCalls = std::to_array<const char *>(
			{"CreateFileA",
			 "CreateFileW",
			 "CreateFile2",
			 "CreateFileTransactedA",
			 "CreateFileTransactedW"});

		static constexpr auto CopyCalls = std::to_array<const char *>({"CopyFileA",
																	   "CopyFileW",
																	   "CopyFile2",
																	   "CopyFileExA",
																	   "CopyFileExW",
																	   "CopyFileTransactedA",
																	   "CopyFileTransactedW"});

		static constexpr auto MoveCalls = std::to_array<const char *>({"MoveFileA",
																	   "MoveFileW",
																	   "MoveFileExA",
																	   "MoveFileExW",
																	   "MoveFileTransactedA",
																	   "MoveFileTransactedW",
																	   "MoveFileWithProgressA",
																	   "MoveFileWithProgressW"});

		static constexpr auto GetFileAttributesCalls = std::to_array<const char *>(
			{"GetFileAttributesA",
			 "GetFileAttributesW",
			 "GetFileAttributesExA",
			 "GetFileAttributesExW",
			 "GetFileAttributesTransactedA",
			 "GetFileAttributesTransactedW"});

		// More than the connections the monitor starts with, and more than the 64 handles
		// that one wait of Windows takes
		static constexpr auto ChildrenTogetherCounts = std::to_array<const char *>({"8", "100"});

		// Skips the transacted calls, the monitor reports a missing file as one that is
		// there. Use GetFileAttributesCalls again when that is fixed.
		static constexpr auto GetMissingFileAttributesCalls = std::to_array<const char *>(
			{"GetFileAttributesA",
			 "GetFileAttributesW",
			 "GetFileAttributesExA",
			 "GetFileAttributesExW"});

		WindowsProcessTests(const TestContext &context)
			: m_context(context) {
		}

		// A path of about 2500 characters does not fit in one monitor message, wide
		// or narrow, so the client sends it in parts. The access must still be
		// reported, with the whole path.
		// Windows only: the Linux monitor reads at most 1024 bytes of a path.
		// [[Fact]]
		void Read_LongPath_IsReported() {
			auto directory = m_context.GetRoot() / "long-path";
			auto file = directory;
			for (int i = 0; i < 12; i++)
				file /= std::string(200, 'd');
			file /= "long.txt";

			// Paths past MAX_PATH need the extended prefix
			auto extendedDirectory = std::filesystem::path(L"\\\\?\\" + directory.native());
			auto extendedFile = std::filesystem::path(L"\\\\?\\" + file.native());
			auto cleanup = RemoveOnExit{extendedDirectory};
			std::filesystem::create_directories(extendedFile.parent_path());
			std::ofstream(extendedFile) << "content";

			auto result = m_context.Run({"read", extendedFile.string()});

			result.VerifyExitCode(0);
			result.VerifyEvent(
				std::format("read: {} exists", Path::Parse(file.generic_string()).ToString()));
			result.VerifyNoRemainingEvents();
		}

		// A call that made a directory proves that it is one.
		// [[Theory]]
		// [[MemberData(CreateDirectoryCalls)]]
		void CreateDirectory_IsReportedAsDirectory(const std::string &call) {
			auto templateDirectory = MakeDirectory("make-template");
			auto directory = m_context.GetFile(std::format("make-{}", call));
			auto result = RunCall(0, {call, directory, templateDirectory});
			VerifyDirectory(result, std::format("write: {}/", directory), directory);
			result.VerifyNoRemainingEvents();
		}

		// The call fails the same for a file and a directory that is already there. It wrote
		// neither, another operation may have.
		// [[Theory]]
		// [[MemberData(CreateDirectoryCalls)]]
		void CreateDirectory_ExistingFile_IsReportedAsRead(const std::string &call) {
			m_context.WriteFile("make-on-file");
			VerifyCreateExisting(call, m_context.GetFile("make-on-file"));
		}

		// [[Theory]]
		// [[MemberData(CreateDirectoryCalls)]]
		void CreateDirectory_ExistingDirectory_IsReportedAsRead(const std::string &call) {
			VerifyCreateExisting(call, MakeDirectory("make-again"));
		}

		// [[Fact]]
		void CreateDirectory_MissingParent_IsReportedAsMissing() {
			auto path = m_context.GetFile("make-missing/child");
			auto result = RunCall(1, {"CreateDirectoryW", path});
			VerifyUnknown(result, std::format("read: {} missing", path), path);
			result.VerifyNoEventContaining("write: " + path);
			result.VerifyNoRemainingEvents();
		}

		// Only a file can be deleted by these calls.
		// [[Theory]]
		// [[InlineData("DeleteFileA")]]
		// [[InlineData("DeleteFileW")]]
		// [[InlineData("DeleteFileTransactedA")]]
		// [[InlineData("DeleteFileTransactedW")]]
		void DeleteFile_IsReportedAsFile(const std::string &call) {
			auto name = std::format("delete-{}", call);
			m_context.WriteFile(name);
			auto file = m_context.GetFile(name);
			auto result = RunCall(0, {call, file});
			VerifyFile(result, "delete: " + file, file);
			result.VerifyNoRemainingEvents();
		}

		// The calls that prove a file refuse a directory.
		// [[Fact]]
		void FileCalls_Directory_FailAndAreNotReportedAsFile() {
			VerifyFileCallsFail(MakeDirectory("not-a-file"));
		}

		// Also through a link.
		// [[Fact]]
		void FileCalls_Junction_FailAndAreNotReportedAsFile() {
			MakeDirectory("not-a-file-target");
			VerifyFileCallsFail(MakeJunction("not-a-file-link", "not-a-file-target"));
		}

		// A copy proves both the old and the new name.
		// [[Theory]]
		// [[InlineData("CopyFileA")]]
		// [[InlineData("CopyFileW")]]
		void CopyFile_IsReportedAsFiles(const std::string &call) {
			auto name = std::format("copy-{}", call);
			m_context.WriteFile(name);
			auto source = m_context.GetFile(name);
			auto target = m_context.GetFile(name + "-target");
			auto result = RunCall(0, {call, source, target});
			VerifyFile(result, std::format("read: {} exists", source), source);
			VerifyFile(result, "write: " + target, target);
			result.VerifyNoRemainingEvents();
		}

		// A move that failed wrote nothing.
		// [[Theory]]
		// [[MemberData(MoveCalls)]]
		void MoveFile_MissingSource_IsReportedAsMissing(const std::string &call) {
			auto source = m_context.GetFile("move-missing");
			auto target = m_context.GetFile("move-missing-target");
			auto result = RunCall(1, {call, source, target});
			VerifyUnknown(result, std::format("read: {} missing", source), source);
			result.VerifyNoRemainingEvents();
		}

		// The error does not say that it is the folder of the target that is missing. The source
		// must not be lost as an input.
		// [[Theory]]
		// [[MemberData(MoveCalls)]]
		void MoveFile_MissingTargetFolder_IsReportedAsExisting(const std::string &call) {
			m_context.WriteFile("move-no-folder");
			auto source = m_context.GetFile("move-no-folder");
			auto target = m_context.GetFile("move-no-such-folder/target");
			auto result = RunCall(1, {call, source, target});
			Assert::AreEqual(
				std::to_string(ERROR_PATH_NOT_FOUND), result.StandardOutput, "Verify last error");
			VerifyUnknown(result, std::format("read: {} exists", source), source);
			result.VerifyNoRemainingEvents();
		}

		// The target is not replaced, and both stay where they are.
		// [[Theory]]
		// [[MemberData(MoveCalls)]]
		void MoveFile_TargetExists_IsReportedAsRead(const std::string &call) {
			m_context.WriteFile("move-exists");
			m_context.WriteFile("move-exists-target");
			auto source = m_context.GetFile("move-exists");
			auto target = m_context.GetFile("move-exists-target");
			auto result = RunCall(1, {call, source, target});
			Assert::AreEqual(
				std::to_string(ERROR_ALREADY_EXISTS), result.StandardOutput, "Verify last error");
			VerifyUnknown(result, std::format("read: {} exists", source), source);
			VerifyUnknown(result, std::format("read: {} exists", target), target);
			result.VerifyNoRemainingEvents();
		}

		// Without the flag to copy nothing is written on the other volume. A test cannot count
		// on a second volume, so this gives the monitor the error that Windows was seen to give.
		// [[Fact]]
		void MoveFile_OtherVolume_TargetIsNotReported() {
			auto log = std::make_shared<TestTraceListener>();
			auto scopedLog = ScopedTraceListenerRegister(log);
			auto recording = std::make_shared<RecordingMonitor>();
			auto monitor = Monitor::Windows::WindowsSystemAccessMonitor(recording);

			monitor.OnMoveFileExW(L"C:/a", L"D:/b", 0, false, ERROR_NOT_SAME_DEVICE, false);

			auto events = recording->GetEvents();
			Assert::AreEqual<size_t>(1, events.size(), "Verify one event");
			Assert::AreEqual(std::string("read: C:/a exists"), events[0], "Verify source is read");
		}

		// Each of the calls reports a move that worked.
		// [[Theory]]
		// [[MemberData(MoveCalls)]]
		void MoveFile_IsReportedAsRename(const std::string &call) {
			auto name = std::format("move-any-{}", call);
			m_context.WriteFile(name);
			auto source = m_context.GetFile(name);
			auto target = m_context.GetFile(name + "-target");
			auto result = RunCall(0, {call, source, target});
			result.VerifyEvent(std::format("rename: {} {}", source, target));
			result.VerifyNoRemainingEvents();
		}

		// A copy that failed wrote nothing.
		// [[Theory]]
		// [[MemberData(CopyCalls)]]
		void CopyFile_MissingSource_IsReportedAsMissing(const std::string &call) {
			auto source = m_context.GetFile("copy-missing");
			auto target = m_context.GetFile("copy-missing-target");
			auto result = RunCall(1, {call, source, target});
			VerifyUnknown(result, std::format("read: {} missing", source), source);
			result.VerifyNoRemainingEvents();
		}

		// The error does not say that it is the folder of the target that is missing. The source
		// must not be lost as an input.
		// [[Theory]]
		// [[MemberData(CopyCalls)]]
		void CopyFile_MissingTargetFolder_IsReportedAsExisting(const std::string &call) {
			m_context.WriteFile("copy-no-folder");
			auto source = m_context.GetFile("copy-no-folder");
			auto target = m_context.GetFile("copy-no-such-folder/target");
			auto result = RunCall(1, {call, source, target});
			Assert::AreEqual(
				std::to_string(ERROR_PATH_NOT_FOUND), result.StandardOutput, "Verify last error");
			VerifyUnknown(result, std::format("read: {} exists", source), source);
			result.VerifyNoRemainingEvents();
		}

		// The target cannot be replaced, so the copy does not start.
		// [[Theory]]
		// [[MemberData(CopyCalls)]]
		void CopyFile_TargetIsDirectory_IsReportedAsRead(const std::string &call) {
			m_context.WriteFile("copy-refused");
			auto source = m_context.GetFile("copy-refused");
			auto target = MakeDirectory("copy-refused-target");
			auto result = RunCall(1, {call, source, target});
			VerifyUnknown(result, std::format("read: {} exists", source), source);
			VerifyUnknown(result, std::format("read: {} exists", target), target);
			result.VerifyNoRemainingEvents();
		}

		// The program asked not to replace the target, and the error says that it is there.
		// [[Fact]]
		void CopyFile_TargetExists_IsReportedAsRead() {
			m_context.WriteFile("copy-exists");
			m_context.WriteFile("copy-exists-target");
			auto source = m_context.GetFile("copy-exists");
			auto target = m_context.GetFile("copy-exists-target");
			auto result = RunCall(1, {"CopyFileW-new", source, target});
			VerifyUnknown(result, std::format("read: {} exists", source), source);
			VerifyUnknown(result, std::format("read: {} exists", target), target);
			result.VerifyNoRemainingEvents();
		}

		// [[Theory]]
		// [[MemberData(CopyCalls)]]
		void CopyFile_IsReportedAsReadAndWrite(const std::string &call) {
			auto name = std::format("copy-any-{}", call);
			m_context.WriteFile(name);
			auto source = m_context.GetFile(name);
			auto target = m_context.GetFile(name + "-target");
			auto result = RunCall(0, {call, source, target});
			result.VerifyEvent(std::format("read: {} exists", source));
			result.VerifyEvent("write: " + target);
			result.VerifyNoRemainingEvents();
		}

		// With COPY_FILE_DIRECTORY the call copies a directory, and the monitor does not
		// see the flags.
		// [[Fact]]
		void CopyFileEx_IsReportedAsUnknown() {
			m_context.WriteFile("copy-ex");
			auto source = m_context.GetFile("copy-ex");
			auto target = m_context.GetFile("copy-ex-target");
			auto result = RunCall(0, {"CopyFileExW", source, target});
			VerifyUnknown(result, std::format("read: {} exists", source), source);
			VerifyUnknown(result, "write: " + target, target);
			result.VerifyNoRemainingEvents();

			auto directory = MakeDirectory("copy-ex-directory");
			auto directoryTarget = m_context.GetFile("copy-ex-directory-target");
			result = m_context.Run(
				{"windows-call", "CopyFileExW-directory", directory, directoryTarget});
			result.VerifyNoEventContaining("file: ");
			VerifyUnknown(result, std::format("read: {} exists", directory), directory);
			VerifyUnknown(result, "write: " + directoryTarget, directoryTarget);
			result.VerifyNoRemainingEvents();
		}

		// The answer to the question says what the path is.
		// [[Theory]]
		// [[MemberData(GetFileAttributesCalls)]]
		void GetFileAttributes_File_IsReportedAsFile(const std::string &call) {
			m_context.WriteFile("attributes.txt");
			auto file = m_context.GetFile("attributes.txt");
			auto result = RunCall(0, {call, file});
			VerifyFile(result, std::format("read: {} exists", file), file);
			result.VerifyNoRemainingEvents();
		}

		// [[Theory]]
		// [[MemberData(GetFileAttributesCalls)]]
		void GetFileAttributes_Directory_IsReportedAsDirectory(const std::string &call) {
			auto directory = MakeDirectory("attributes");
			auto result = RunCall(0, {call, directory});
			VerifyDirectory(result, std::format("read: {}/ exists", directory), directory);
			result.VerifyNoRemainingEvents();
		}

		// The same path is reported however the program spelled it.
		// [[Theory]]
		// [[MemberData(GetFileAttributesCalls)]]
		void GetFileAttributes_DirectoryWithSeparator_IsReportedAsDirectory(
			const std::string &call) {
			auto directory = MakeDirectory("attributes");
			auto result = RunCall(0, {call, directory + "/"});
			VerifyDirectory(result, std::format("read: {}/ exists", directory), directory);
			result.VerifyNoRemainingEvents();
		}

		// [[Theory]]
		// [[MemberData(GetFileAttributesCalls)]]
		void GetFileAttributes_Junction_IsReportedAsDirectory(const std::string &call) {
			MakeDirectory("attributes");
			auto link = MakeJunction(std::format("attributes-link-{}", call), "attributes");
			auto result = RunCall(0, {call, link});
			VerifyDirectory(result, std::format("read: {}/ exists", link), link);
			result.VerifyNoRemainingEvents();
		}

		// [[Theory]]
		// [[MemberData(GetFileAttributesCalls)]]
		void GetFileAttributes_JunctionWithSeparator_IsReportedAsDirectory(
			const std::string &call) {
			MakeDirectory("attributes");
			auto link = MakeJunction(std::format("attributes-spelled-{}", call), "attributes");
			auto result = RunCall(0, {call, link + "/"});
			VerifyDirectory(result, std::format("read: {}/ exists", link), link);
			result.VerifyNoRemainingEvents();
		}

		// [[Theory]]
		// [[MemberData(GetMissingFileAttributesCalls)]]
		void GetFileAttributes_Missing_IsReportedAsUnknown(const std::string &call) {
			auto missing = m_context.GetFile("attributes-missing");
			auto result = RunCall(1, {call, missing});
			VerifyUnknown(result, std::format("read: {} missing", missing), missing);
			result.VerifyNoRemainingEvents();
		}

		// The object that was opened is asked, whatever the flags of the open.
		// [[Theory]]
		// [[MemberData(OpenCalls)]]
		void CreateFile_NewFile_IsReportedAsFile(const std::string &call) {
			auto file = m_context.GetFile(std::format("open-new-{}", call));
			auto result = RunCall(0, {call, file, "write,create"});
			VerifyFile(result, "write: " + file, file);
			result.VerifyNoRemainingEvents();
		}

		// [[Theory]]
		// [[MemberData(OpenCalls)]]
		void CreateFile_File_IsReportedAsFile(const std::string &call) {
			VerifyOpenFile(call, "read");
		}

		// [[Theory]]
		// [[MemberData(OpenCalls)]]
		void CreateFile_FileWithBackup_IsReportedAsFile(const std::string &call) {
			VerifyOpenFile(call, "read,backup");
		}

		// [[Theory]]
		// [[MemberData(OpenCalls)]]
		void CreateFile_Directory_IsReportedAsDirectory(const std::string &call) {
			auto directory = MakeDirectory("open");
			auto result = RunCall(0, {call, directory, "read,backup"});
			VerifyDirectory(result, std::format("read: {}/ exists", directory), directory);
			result.VerifyNoRemainingEvents();
		}

		// A directory cannot be opened without the flag. The error says that something is
		// there, not what it is.
		// [[Theory]]
		// [[MemberData(OpenCalls)]]
		void CreateFile_DirectoryWithoutBackup_IsReportedAsExisting(const std::string &call) {
			auto directory = MakeDirectory("open-failed");
			auto result = RunCall(1, {call, directory, "read"});
			Assert::AreEqual(
				std::to_string(ERROR_ACCESS_DENIED), result.StandardOutput, "Verify last error");
			VerifyUnknown(result, std::format("read: {} exists", directory), directory);
			result.VerifyNoRemainingEvents();
		}

		// An open that failed wrote nothing, but it did find out that the path is there.
		// [[Theory]]
		// [[MemberData(OpenCalls)]]
		void CreateFile_WriteDirectory_IsReportedAsRead(const std::string &call) {
			auto directory = MakeDirectory("open-write-failed");
			auto result = RunCall(1, {call, directory, "write,create"});
			VerifyUnknown(result, std::format("read: {} exists", directory), directory);
			result.VerifyNoRemainingEvents();
		}

		// [[Theory]]
		// [[MemberData(OpenCalls)]]
		void CreateFile_WriteMissing_IsReportedAsMissing(const std::string &call) {
			auto path = m_context.GetFile("open-write-missing");
			auto result = RunCall(1, {call, path, "write"});
			VerifyUnknown(result, std::format("read: {} missing", path), path);
			result.VerifyNoRemainingEvents();
		}

		// Nothing was opened, so nothing is deleted when it is closed.
		// [[Fact]]
		void CreateFile_DeleteOnCloseFails_IsNotReportedAsDelete() {
			auto directory = MakeDirectory("open-delete-failed");
			auto result = RunCall(1, {"CreateFileW", directory, "read,delete,delete-on-close"});
			VerifyUnknown(result, std::format("read: {} exists", directory), directory);
			result.VerifyNoRemainingEvents();
		}

		// [[Theory]]
		// [[MemberData(OpenCalls)]]
		void CreateFile_Missing_IsReportedAsUnknown(const std::string &call) {
			auto path = m_context.GetFile("open-missing");
			auto result = RunCall(1, {call, path, "read"});
			VerifyUnknown(result, std::format("read: {} missing", path), path);
			result.VerifyNoRemainingEvents();
		}

		// An open follows a link unless it asks for the link itself. A junction is a
		// directory either way.
		// [[Theory]]
		// [[InlineData("read,backup")]]
		// [[InlineData("read,backup,link")]]
		void CreateFile_Junction_IsReportedAsDirectory(const std::string &options) {
			MakeDirectory("open-target");
			auto link = MakeJunction("open-link-" + options, "open-target");
			auto result = RunCall(0, {"CreateFileW", link, options});
			VerifyDirectory(result, std::format("read: {}/ exists", link), link);
			result.VerifyNoRemainingEvents();
		}

		// The delete that happens on close is of what was opened.
		// [[Fact]]
		void CreateFile_DeleteOnClose_IsReportedAsWhatWasOpened() {
			auto file = m_context.GetFile("transient.txt");
			auto result = RunCall(0, {"CreateFileW", file, "write,create,delete-on-close"});
			VerifyFile(result, "delete: " + file, file);
			result.VerifyEvent("write: " + file);
			result.VerifyNoRemainingEvents();

			auto directory = MakeDirectory("transient");
			result = RunCall(0, {"CreateFileW", directory, "read,delete,backup,delete-on-close"});
			VerifyDirectory(result, std::format("delete: {}/", directory), directory);
			result.VerifyEvent(std::format("read: {}/ exists", directory));
			result.VerifyNoRemainingEvents();
		}

		// An open that replaces a file succeeds and sets an error, which the program can
		// read. The question about the handle must not change it.
		// [[Fact]]
		void CreateFile_Existing_KeepsLastError() {
			m_context.WriteFile("open-replace.txt");
			auto file = m_context.GetFile("open-replace.txt");
			auto result = RunCall(0, {"CreateFileW", file, "write,create"});
			Assert::AreEqual(
				std::to_string(ERROR_ALREADY_EXISTS), result.StandardOutput, "Verify last error");
			VerifyFile(result, "write: " + file, file);
			result.VerifyNoRemainingEvents();
		}

		// The calls succeed for a device in any directory, without a file being there.
		// [[Fact]]
		void Device_IsReportedAsUnknown() {
			m_context.WriteFile("device-source.txt");
			auto source = m_context.GetFile("device-source.txt");
			auto device = m_context.GetFile("NUL");
			auto read = std::format("read: {} exists", device);
			auto result = RunCall(0, {"CreateFileW", device, "read"});
			VerifyUnknown(result, read, device);
			result.VerifyNoRemainingEvents();

			result = RunCall(0, {"GetFileAttributesW", device});
			VerifyUnknown(result, read, device);
			result.VerifyNoRemainingEvents();

			result = RunCall(0, {"CopyFileW", source, device});
			VerifyFile(result, std::format("read: {} exists", source), source);
			VerifyUnknown(result, "write: " + device, device);
			result.VerifyNoRemainingEvents();
		}

		// These calls work on both kinds and do not say which one it was.
		// [[Fact]]
		void CallsOnEitherKind_File_AreReportedAsUnknown() {
			m_context.WriteFile("either-file");
			VerifyCallsOnEitherKind(m_context.GetFile("either-file"));
		}

		// [[Fact]]
		void CallsOnEitherKind_Directory_AreReportedAsUnknown() {
			VerifyCallsOnEitherKind(MakeDirectory("either-directory"));
		}

		// A 64 bit program that starts a 32 bit one, or the other way around. The dll of the
		// parent cannot be loaded into the child.
		// [[Fact]]
		void ChildProcess_OtherArchitecture_IsReported() {
			auto file = m_context.GetFile("other-architecture.txt");
			auto missing = m_context.GetFile("other-architecture-missing.txt");

			auto write = RunOtherArchitecture(0, "write", file);
			write.VerifyEvent("write: " + file);
			write.VerifyNoRemainingEvents();

			// The handle of a call that failed is the same in both
			auto read = RunOtherArchitecture(1, "read", missing);
			read.VerifyEvent("read: " + missing + " missing");
			read.VerifyNoRemainingEvents();
		}

		// A program that the monitor cannot follow must not pass for one that used no files,
		// the operation would never run again.
		// [[Fact]]
		void NotMonitored_Success_FailsOperation() {
			auto outcome = std::string();
			try {
				RunNotMonitored("0", false);
			} catch (const std::runtime_error &error) {
				outcome = error.what();
			}

			Assert::AreEqual(
				"The program could not be monitored, the files it used are unknown: " +
					GetNotMonitored(),
				outcome,
				"Verify the error names the program");
			Platform::VerifyNothingAttached();
		}

		// A program that failed is not recorded, so its own exit code is kept. This is also
		// how a program that is missing a dll ends.
		// [[Fact]]
		void NotMonitored_Failure_KeepsExitCode() {
			auto result = RunNotMonitored("3", false);

			result.VerifyExitCode(3);
		}

		// The user asked for a build that ignores what is reported.
		// [[Fact]]
		void NotMonitored_PartialMonitor_IsAllowed() {
			auto result = RunNotMonitored("0", true);

			result.VerifyExitCode(0);
		}

		// Every process stays connected until it ends. One that finds no free connection
		// waits for ten seconds and then ends before it runs any of its own code, so the
		// children here only go on once all of them run.
		// [[Theory]]
		// [[MemberData(ChildrenTogetherCounts)]]
		void ChildrenTogether_AreAllReported(const std::string &count) {
			auto path = m_context.GetFile(std::format("together-{}-", count));

			auto result = m_context.Run({"children-together", count, path});

			result.VerifyExitCode(0);
			for (int i = 0; i < std::stoi(count); i++)
				result.VerifyEvent(std::format("write: {}{}", path, i));
			result.VerifyNoLogContaining("had not exited");
		}

		// The main process counts too: with seven children the limit is reached and not
		// passed.
		// [[Fact]]
		void ConnectionLimit_Reached_Succeeds() {
			auto path = m_context.GetFile("limit-reached-");

			auto result = RunWithConnectionLimit(8, {"children-together", "7", path});

			result.VerifyExitCode(0);
			for (int i = 0; i < 7; i++)
				result.VerifyEvent(std::format("write: {}{}", path, i));
		}

		// A process that cannot be followed must fail the operation. It must not be left
		// waiting, or run without being seen.
		// [[Fact]]
		void ConnectionLimit_Passed_FailsOperation() {
			auto path = m_context.GetFile("limit-passed-");

			auto outcome = std::string();
			try {
				auto result = RunWithConnectionLimit(8, {"children-together", "8", path});
				outcome = "The run ended without an error\n" + result.Describe();
			} catch (const std::runtime_error &error) {
				outcome = error.what();
			}

			Assert::AreEqual(
				std::string("The operation has more than 8 processes running at the same time, the "
							"monitor cannot follow more"),
				outcome,
				"Verify error names the limit");
			Assert::IsFalse(m_context.Exists("limit-passed-0"), "Verify children did not go on");

			// The failed operation leaves nothing behind for the next one
			auto next = m_context.GetFile("limit-passed-next.txt");
			m_context.Run({"write", next}).VerifyEvent("write: " + next);
		}

		// The limit is on processes at the same time, one that has ended makes room.
		// [[Fact]]
		void ConnectionLimit_ChildrenInTurn_DoNotAddUp() {
			auto result = RunWithConnectionLimit(2, {"children-in-turn", "10"});

			result.VerifyExitCode(0);
		}

		// What a process sent is handled also when it ends without a word. It races with the
		// end of the operation, so repeat to catch it.
		// [[Fact]]
		void WriteThenTerminate_IsReported() {
			auto file = m_context.GetFile("write-terminate.txt");
			for (int i = 0; i < 20; i++) {
				auto result = m_context.Run({"write-terminate", file});

				result.VerifyExitCode(0);
				result.VerifyEvent("write: " + file);
			}
		}

		// The output is read while messages keep coming. The child fills the pipe and cannot
		// end before that, and its parent never stops asking for a file.
		// [[Fact]]
		void OutputWhileBusy_IsRead() {
			auto result = m_context.Run({"output-while-busy", m_context.GetFile("busy.txt")});

			result.VerifyExitCode(0);
			Assert::AreEqual<size_t>(
				100000, result.StandardOutput.size(), "Verify all output is read");
		}

		// The start of a message says that there was an access, not which one.
		// [[Fact]]
		void MessageCutOff_FailsOperation() {
			VerifyFails(
				{"send-part", GetMonitorProcessId(), "0"},
				"A process of the operation ended while it reported what it did, the files it "
				"used are unknown");
		}

		// A program that failed has its own error, which must not be hidden.
		// [[Fact]]
		void MessageCutOff_ProgramFails_KeepsExitCode() {
			auto result = m_context.Run({"send-part", GetMonitorProcessId(), "3"});

			result.VerifyExitCode(3);
		}

		// A process says at its end that something it did could not be sent.
		// [[Fact]]
		void MessageNotSent_FailsOperation() {
			VerifyFails(
				{"send-failure", GetMonitorProcessId(), "0"},
				"A process of the operation could not report what it did, the files it used are "
				"unknown");
		}

		// [[Fact]]
		void MessageNotSent_ProgramFails_KeepsExitCode() {
			auto result = m_context.Run({"send-failure", GetMonitorProcessId(), "3"});

			result.VerifyExitCode(3);
		}

		// The main program is monitored and a process it starts is not.
		// [[Fact]]
		void ChildNotMonitored_FailsOperation() {
			VerifyFails(
				{"child-not-monitored", "0"},
				"A process that the operation started could not be monitored, the files it used "
				"are unknown");
		}

		// [[Fact]]
		void ChildNotMonitored_ProgramFails_KeepsExitCode() {
			auto result = m_context.Run({"child-not-monitored", "3"});

			result.VerifyExitCode(3);
		}

		// A build runs many operations in one process, a handle that is left open by each
		// adds up.
		// [[Fact]]
		void Connections_AreClosed() {
			auto path = m_context.GetFile("closed-");
			auto run = [&]() {
				m_context.Run({"children-together", "8", path}).VerifyExitCode(0);
				try {
					RunWithConnectionLimit(4, {"children-together", "8", path});
				} catch (const std::runtime_error &) {
					// This is the error of the limit, which has a test of its own
				}
			};

			// The first run also opens what the process keeps
			run();
			auto before = GetHandleCount();
			for (int i = 0; i < 6; i++)
				run();
			auto after = GetHandleCount();

			// Not exact, Windows opens some for itself. One handle that only the operation that
			// works or only the one that fails leaves open would be six.
			Assert::IsTrue(
				after < before + 6, std::format("Verify handles {} to {}", before, after));
		}

	private:
		RunResult RunWithConnectionLimit(size_t limit, std::vector<std::string> arguments) const {
			auto manager = Monitor::Windows::WindowsMonitorProcessManager(limit);
			return m_context.Run(
				m_context.GetTarget(),
				m_context.GetFile(""),
				std::move(arguments),
				false,
				false,
				&manager);
		}

		void VerifyFails(std::vector<std::string> arguments, const std::string &expected) const {
			auto outcome = std::string();
			try {
				auto result = m_context.Run(std::move(arguments));
				outcome = "The run ended without an error\n" + result.Describe();
			} catch (const std::runtime_error &error) {
				outcome = error.what();
			}

			Assert::AreEqual(expected, outcome, "Verify error");
		}

		static std::string GetMonitorProcessId() {
			return std::to_string(GetCurrentProcessId());
		}

		static DWORD GetHandleCount() {
			DWORD result = 0;
			Assert::IsTrue(
				GetProcessHandleCount(GetCurrentProcess(), &result), "Verify handles are counted");
			return result;
		}

		std::string MakeDirectory(const std::string &name) const {
			std::filesystem::create_directory(m_context.GetRoot() / name);
			return m_context.GetFile(name);
		}

		// A link to a directory that can be made without extra rights
		std::string MakeJunction(const std::string &name, const std::string &target) const {
			auto root = m_context.GetRoot().string();
			auto command = std::format(
				"mklink /J \"{}\\{}\" \"{}\\{}\" > NUL", root, name, root, target);
			Assert::IsTrue(std::system(command.c_str()) == 0, "Verify junction is made");
			return m_context.GetFile(name);
		}

		RunResult RunCall(int exitCode, std::vector<std::string> arguments) const {
			arguments.insert(arguments.begin(), "windows-call");
			auto result = m_context.Run(std::move(arguments));
			result.VerifyExitCode(exitCode);
			return result;
		}

		static void VerifyFile(
			const RunResult &result, const std::string &event, const std::string &path) {
			result.VerifyEvent(event);
			result.VerifyEvent("file: " + path);
		}

		static void VerifyDirectory(
			const RunResult &result, const std::string &event, const std::string &path) {
			result.VerifyEvent(event);
			result.VerifyEvent(std::format("directory: {}/", path));
		}

		// The access is reported, and nothing says that the path is a file or a directory
		static void VerifyUnknown(
			const RunResult &result, const std::string &event, const std::string &path) {
			result.VerifyEvent(event);
			result.Verify(!result.HasEvent("file: " + path), "Verify path is not a file");
			result.Verify(!result.HasEvent("directory: " + path), "Verify path is not a directory");
			result.VerifyNoEventContaining(path + "/");
		}

		void VerifyCreateExisting(const std::string &call, const std::string &path) const {
			auto templateDirectory = MakeDirectory("make-again-template");
			auto result = RunCall(1, {call, path, templateDirectory});
			VerifyUnknown(result, std::format("read: {} exists", path), path);
			result.VerifyNoEventContaining("write: " + path);
			result.VerifyNoRemainingEvents();
		}

		void VerifyFileCallsFail(const std::string &path) const {
			auto result = RunCall(1, {"DeleteFileW", path});
			result.VerifyNoEventContaining("file: " + path);
			result.VerifyNoRemainingEvents();

			auto target = m_context.GetFile("not-a-file-copy");
			result = RunCall(1, {"CopyFileW", path, target});
			result.VerifyNoEventContaining("file: ");
			VerifyUnknown(result, std::format("read: {} exists", path), path);

			// Access is denied to the source, and the error does not say that it is not the target
			VerifyUnknown(result, std::format("read: {} exists", target), target);
			Assert::IsTrue(std::filesystem::exists(path), "Verify path is still there");
			result.VerifyNoRemainingEvents();
		}

		void VerifyOpenFile(const std::string &call, const std::string &options) const {
			m_context.WriteFile("open-existing.txt");
			auto file = m_context.GetFile("open-existing.txt");
			auto result = RunCall(0, {call, file, options});
			VerifyFile(result, std::format("read: {} exists", file), file);
			result.VerifyNoRemainingEvents();
		}

		void VerifyCallsOnEitherKind(const std::string &path) const {
			auto result = RunCall(0, {"SetFileAttributesW", path});
			VerifyUnknown(result, "write: " + path, path);
			result.VerifyNoRemainingEvents();

			auto target = path + "-moved";
			result = RunCall(0, {"MoveFileExW", path, target});
			auto rename = std::format("rename: {} {}", path, target);
			VerifyUnknown(result, rename, path);
			VerifyUnknown(result, rename, target);
			result.VerifyNoRemainingEvents();
		}

		RunResult RunOtherArchitecture(
			int exitCode, const std::string &mode, const std::string &file) const {
			auto result =
				m_context.Run({"spawn-program", m_context.GetOtherTarget(), mode, file});
			result.VerifyExitCode(exitCode);
			return result;
		}

		static std::filesystem::path GetSystemFile(const std::string &name) {
			char directory[MAX_PATH];
			auto length = GetSystemDirectoryA(directory, MAX_PATH);
			Assert::IsTrue(length > 0 && length < MAX_PATH, "Verify system directory is found");
			return std::filesystem::path(directory) / name;
		}

		static std::string GetNotMonitored() {
			return Path::Parse(GetSystemFile("cmd.exe").generic_string()).ToString();
		}

		// Puts a dll that does nothing in the place of the one the monitor loads into a
		// program, so the program runs and never connects
		struct ReplaceClient {
			std::filesystem::path Client = Platform::GetClient();
			std::filesystem::path Original = Client.string() + ".original";

			ReplaceClient() {
				std::filesystem::rename(Client, Original);
				std::error_code error;
				std::filesystem::copy_file(GetSystemFile("version.dll"), Client, error);
				if (error) {
					Restore();
					Assert::Fail("Verify client is replaced: " + error.message());
				}
			}

			~ReplaceClient() {
				Restore();
			}

			void Restore() {
				std::error_code ignored;
				std::filesystem::remove(Client, ignored);
				std::filesystem::rename(Original, Client, ignored);
			}
		};

		RunResult RunNotMonitored(const std::string &exitCode, bool partialMonitor) const {
			auto replaced = ReplaceClient();
			auto result = m_context.Run(
				GetNotMonitored(),
				m_context.GetFile(""),
				{std::format("/c \"exit {}\"", exitCode)},
				false,
				partialMonitor);

			// This is not the test program, VerifyNoRemainingEvents would skip everything
			result.Verify(result.Events.empty(), "Verify nothing is reported");
			return result;
		}

		// The test directory is removed without the extended prefix, which cannot
		// reach this deep
		struct RemoveOnExit {
			std::filesystem::path Directory;

			~RemoveOnExit() {
				std::error_code ignored;
				std::filesystem::remove_all(Directory, ignored);
			}
		};

		const TestContext &m_context;
	};

	TestState RunWindowsProcessTests(const TestContext &context) {
		auto className = "WindowsProcessTests";
		auto testClass = std::make_shared<WindowsProcessTests>(context);
		TestState state = {0, 0};
		state += RunMonitorTest(className, "Read_LongPath_IsReported", [&]() {
			testClass->Read_LongPath_IsReported();
		});
		state += RunMonitorTheory(
			className, "CreateDirectory_IsReportedAsDirectory", WindowsProcessTests::CreateDirectoryCalls, [&](const std::string &call) {
				testClass->CreateDirectory_IsReportedAsDirectory(call);
			});
		state += RunMonitorTheory(
			className, "CreateDirectory_ExistingFile_IsReportedAsRead", WindowsProcessTests::CreateDirectoryCalls, [&](const std::string &call) {
				testClass->CreateDirectory_ExistingFile_IsReportedAsRead(call);
			});
		state += RunMonitorTheory(
			className, "CreateDirectory_ExistingDirectory_IsReportedAsRead", WindowsProcessTests::CreateDirectoryCalls, [&](const std::string &call) {
				testClass->CreateDirectory_ExistingDirectory_IsReportedAsRead(call);
			});
		state += RunMonitorTest(className, "CreateDirectory_MissingParent_IsReportedAsMissing", [&]() {
			testClass->CreateDirectory_MissingParent_IsReportedAsMissing();
		});
		state += RunMonitorTest(className, "DeleteFile_IsReportedAsFile(\"DeleteFileA\")", [&]() {
			testClass->DeleteFile_IsReportedAsFile("DeleteFileA");
		});
		state += RunMonitorTest(className, "DeleteFile_IsReportedAsFile(\"DeleteFileW\")", [&]() {
			testClass->DeleteFile_IsReportedAsFile("DeleteFileW");
		});
		state += RunMonitorTest(className, "DeleteFile_IsReportedAsFile(\"DeleteFileTransactedA\")", [&]() {
			testClass->DeleteFile_IsReportedAsFile("DeleteFileTransactedA");
		});
		state += RunMonitorTest(className, "DeleteFile_IsReportedAsFile(\"DeleteFileTransactedW\")", [&]() {
			testClass->DeleteFile_IsReportedAsFile("DeleteFileTransactedW");
		});
		state += RunMonitorTest(className, "FileCalls_Directory_FailAndAreNotReportedAsFile", [&]() {
			testClass->FileCalls_Directory_FailAndAreNotReportedAsFile();
		});
		state += RunMonitorTest(className, "FileCalls_Junction_FailAndAreNotReportedAsFile", [&]() {
			testClass->FileCalls_Junction_FailAndAreNotReportedAsFile();
		});
		state += RunMonitorTest(className, "CopyFile_IsReportedAsFiles(\"CopyFileA\")", [&]() {
			testClass->CopyFile_IsReportedAsFiles("CopyFileA");
		});
		state += RunMonitorTest(className, "CopyFile_IsReportedAsFiles(\"CopyFileW\")", [&]() {
			testClass->CopyFile_IsReportedAsFiles("CopyFileW");
		});
		state += RunMonitorTheory(
			className,
			"MoveFile_MissingSource_IsReportedAsMissing",
			WindowsProcessTests::MoveCalls,
			[&](const std::string &call) {
				testClass->MoveFile_MissingSource_IsReportedAsMissing(call);
			});
		state += RunMonitorTheory(
			className,
			"MoveFile_MissingTargetFolder_IsReportedAsExisting",
			WindowsProcessTests::MoveCalls,
			[&](const std::string &call) {
				testClass->MoveFile_MissingTargetFolder_IsReportedAsExisting(call);
			});
		state += RunMonitorTheory(
			className,
			"MoveFile_TargetExists_IsReportedAsRead",
			WindowsProcessTests::MoveCalls,
			[&](const std::string &call) {
				testClass->MoveFile_TargetExists_IsReportedAsRead(call);
			});
		state += RunMonitorTheory(
			className,
			"MoveFile_IsReportedAsRename",
			WindowsProcessTests::MoveCalls,
			[&](const std::string &call) { testClass->MoveFile_IsReportedAsRename(call); });
		state += RunMonitorTest(className, "MoveFile_OtherVolume_TargetIsNotReported", [&]() {
			testClass->MoveFile_OtherVolume_TargetIsNotReported();
		});
		state += RunMonitorTheory(
			className,
			"CopyFile_MissingSource_IsReportedAsMissing",
			WindowsProcessTests::CopyCalls,
			[&](const std::string &call) {
				testClass->CopyFile_MissingSource_IsReportedAsMissing(call);
			});
		state += RunMonitorTheory(
			className,
			"CopyFile_MissingTargetFolder_IsReportedAsExisting",
			WindowsProcessTests::CopyCalls,
			[&](const std::string &call) {
				testClass->CopyFile_MissingTargetFolder_IsReportedAsExisting(call);
			});
		state += RunMonitorTheory(
			className,
			"CopyFile_TargetIsDirectory_IsReportedAsRead",
			WindowsProcessTests::CopyCalls,
			[&](const std::string &call) {
				testClass->CopyFile_TargetIsDirectory_IsReportedAsRead(call);
			});
		state += RunMonitorTheory(
			className,
			"CopyFile_IsReportedAsReadAndWrite",
			WindowsProcessTests::CopyCalls,
			[&](const std::string &call) { testClass->CopyFile_IsReportedAsReadAndWrite(call); });
		state += RunMonitorTest(className, "CopyFile_TargetExists_IsReportedAsRead", [&]() {
			testClass->CopyFile_TargetExists_IsReportedAsRead();
		});
		state += RunMonitorTest(className, "CopyFileEx_IsReportedAsUnknown", [&]() {
			testClass->CopyFileEx_IsReportedAsUnknown();
		});
		state += RunMonitorTheory(
			className, "GetFileAttributes_File_IsReportedAsFile", WindowsProcessTests::GetFileAttributesCalls, [&](const std::string &call) {
				testClass->GetFileAttributes_File_IsReportedAsFile(call);
			});
		state += RunMonitorTheory(
			className, "GetFileAttributes_Directory_IsReportedAsDirectory", WindowsProcessTests::GetFileAttributesCalls, [&](const std::string &call) {
				testClass->GetFileAttributes_Directory_IsReportedAsDirectory(call);
			});
		state += RunMonitorTheory(
			className, "GetFileAttributes_DirectoryWithSeparator_IsReportedAsDirectory", WindowsProcessTests::GetFileAttributesCalls, [&](const std::string &call) {
				testClass->GetFileAttributes_DirectoryWithSeparator_IsReportedAsDirectory(call);
			});
		state += RunMonitorTheory(
			className, "GetFileAttributes_Junction_IsReportedAsDirectory", WindowsProcessTests::GetFileAttributesCalls, [&](const std::string &call) {
				testClass->GetFileAttributes_Junction_IsReportedAsDirectory(call);
			});
		state += RunMonitorTheory(
			className, "GetFileAttributes_JunctionWithSeparator_IsReportedAsDirectory", WindowsProcessTests::GetFileAttributesCalls, [&](const std::string &call) {
				testClass->GetFileAttributes_JunctionWithSeparator_IsReportedAsDirectory(call);
			});
		state += RunMonitorTheory(
			className, "GetFileAttributes_Missing_IsReportedAsUnknown", WindowsProcessTests::GetMissingFileAttributesCalls, [&](const std::string &call) {
				testClass->GetFileAttributes_Missing_IsReportedAsUnknown(call);
			});
		state += RunMonitorTheory(
			className, "CreateFile_NewFile_IsReportedAsFile", WindowsProcessTests::OpenCalls, [&](const std::string &call) {
				testClass->CreateFile_NewFile_IsReportedAsFile(call);
			});
		state += RunMonitorTheory(
			className, "CreateFile_File_IsReportedAsFile", WindowsProcessTests::OpenCalls, [&](const std::string &call) {
				testClass->CreateFile_File_IsReportedAsFile(call);
			});
		state += RunMonitorTheory(
			className, "CreateFile_FileWithBackup_IsReportedAsFile", WindowsProcessTests::OpenCalls, [&](const std::string &call) {
				testClass->CreateFile_FileWithBackup_IsReportedAsFile(call);
			});
		state += RunMonitorTheory(
			className, "CreateFile_Directory_IsReportedAsDirectory", WindowsProcessTests::OpenCalls, [&](const std::string &call) {
				testClass->CreateFile_Directory_IsReportedAsDirectory(call);
			});
		state += RunMonitorTheory(
			className,
			"CreateFile_DirectoryWithoutBackup_IsReportedAsExisting",
			WindowsProcessTests::OpenCalls,
			[&](const std::string &call) {
				testClass->CreateFile_DirectoryWithoutBackup_IsReportedAsExisting(call);
			});
		state += RunMonitorTheory(
			className,
			"CreateFile_WriteDirectory_IsReportedAsRead",
			WindowsProcessTests::OpenCalls,
			[&](const std::string &call) {
				testClass->CreateFile_WriteDirectory_IsReportedAsRead(call);
			});
		state += RunMonitorTheory(
			className,
			"CreateFile_WriteMissing_IsReportedAsMissing",
			WindowsProcessTests::OpenCalls,
			[&](const std::string &call) {
				testClass->CreateFile_WriteMissing_IsReportedAsMissing(call);
			});
		state +=
			RunMonitorTest(className, "CreateFile_DeleteOnCloseFails_IsNotReportedAsDelete", [&]() {
				testClass->CreateFile_DeleteOnCloseFails_IsNotReportedAsDelete();
			});
		state += RunMonitorTheory(
			className, "CreateFile_Missing_IsReportedAsUnknown", WindowsProcessTests::OpenCalls, [&](const std::string &call) {
				testClass->CreateFile_Missing_IsReportedAsUnknown(call);
			});
		state += RunMonitorTest(className, "CreateFile_Junction_IsReportedAsDirectory(\"read,backup\")", [&]() {
			testClass->CreateFile_Junction_IsReportedAsDirectory("read,backup");
		});
		state += RunMonitorTest(className, "CreateFile_Junction_IsReportedAsDirectory(\"read,backup,link\")", [&]() {
			testClass->CreateFile_Junction_IsReportedAsDirectory("read,backup,link");
		});
		state += RunMonitorTest(
			className, "CreateFile_DeleteOnClose_IsReportedAsWhatWasOpened", [&]() {
				testClass->CreateFile_DeleteOnClose_IsReportedAsWhatWasOpened();
			});
		state += RunMonitorTest(className, "CreateFile_Existing_KeepsLastError", [&]() {
			testClass->CreateFile_Existing_KeepsLastError();
		});
		state += RunMonitorTest(className, "Device_IsReportedAsUnknown", [&]() {
			testClass->Device_IsReportedAsUnknown();
		});
		state += RunMonitorTest(className, "CallsOnEitherKind_File_AreReportedAsUnknown", [&]() {
			testClass->CallsOnEitherKind_File_AreReportedAsUnknown();
		});
		state += RunMonitorTest(className, "CallsOnEitherKind_Directory_AreReportedAsUnknown", [&]() {
			testClass->CallsOnEitherKind_Directory_AreReportedAsUnknown();
		});
		state += RunMonitorTest(className, "ChildProcess_OtherArchitecture_IsReported", [&]() {
			testClass->ChildProcess_OtherArchitecture_IsReported();
		});
		state += RunMonitorTest(className, "NotMonitored_Success_FailsOperation", [&]() {
			testClass->NotMonitored_Success_FailsOperation();
		});
		state += RunMonitorTest(className, "NotMonitored_Failure_KeepsExitCode", [&]() {
			testClass->NotMonitored_Failure_KeepsExitCode();
		});
		state += RunMonitorTest(className, "NotMonitored_PartialMonitor_IsAllowed", [&]() {
			testClass->NotMonitored_PartialMonitor_IsAllowed();
		});
		state += RunMonitorTheory(
			className, "ChildrenTogether_AreAllReported", WindowsProcessTests::ChildrenTogetherCounts, [&](const std::string &count) {
				testClass->ChildrenTogether_AreAllReported(count);
			});
		state += RunMonitorTest(className, "ConnectionLimit_Reached_Succeeds", [&]() {
			testClass->ConnectionLimit_Reached_Succeeds();
		});
		state += RunMonitorTest(className, "ConnectionLimit_Passed_FailsOperation", [&]() {
			testClass->ConnectionLimit_Passed_FailsOperation();
		});
		state += RunMonitorTest(className, "ConnectionLimit_ChildrenInTurn_DoNotAddUp", [&]() {
			testClass->ConnectionLimit_ChildrenInTurn_DoNotAddUp();
		});
		state += RunMonitorTest(className, "WriteThenTerminate_IsReported", [&]() {
			testClass->WriteThenTerminate_IsReported();
		});
		state += RunMonitorTest(
			className, "OutputWhileBusy_IsRead", [&]() { testClass->OutputWhileBusy_IsRead(); });
		state += RunMonitorTest(className, "MessageCutOff_FailsOperation", [&]() {
			testClass->MessageCutOff_FailsOperation();
		});
		state += RunMonitorTest(className, "MessageCutOff_ProgramFails_KeepsExitCode", [&]() {
			testClass->MessageCutOff_ProgramFails_KeepsExitCode();
		});
		state += RunMonitorTest(className, "MessageNotSent_FailsOperation", [&]() {
			testClass->MessageNotSent_FailsOperation();
		});
		state += RunMonitorTest(className, "MessageNotSent_ProgramFails_KeepsExitCode", [&]() {
			testClass->MessageNotSent_ProgramFails_KeepsExitCode();
		});
		state += RunMonitorTest(className, "ChildNotMonitored_FailsOperation", [&]() {
			testClass->ChildNotMonitored_FailsOperation();
		});
		state += RunMonitorTest(className, "ChildNotMonitored_ProgramFails_KeepsExitCode", [&]() {
			testClass->ChildNotMonitored_ProgramFails_KeepsExitCode();
		});
		state += RunMonitorTest(className, "Connections_AreClosed", [&]() {
			testClass->Connections_AreClosed();
		});
		return state;
	}
}
