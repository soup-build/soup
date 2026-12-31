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
		}

		// A call that made a directory proves that it is one.
		// [[Theory]]
		// [[MemberData(CreateDirectoryCalls)]]
		void CreateDirectory_IsReportedAsDirectory(const std::string &call) {
			auto templateDirectory = MakeDirectory("make-template");
			auto directory = m_context.GetFile(std::format("make-{}", call));
			auto result = RunCall(0, {call, directory, templateDirectory});
			VerifyDirectory(result, std::format("write: {}/", directory), directory);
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
			VerifyFile(RunCall(0, {call, file}), "delete: " + file, file);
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

			auto directory = MakeDirectory("copy-ex-directory");
			auto directoryTarget = m_context.GetFile("copy-ex-directory-target");
			result = m_context.Run(
				{"windows-call", "CopyFileExW-directory", directory, directoryTarget});
			result.VerifyNoEventContaining("file: ");
		}

		// The answer to the question says what the path is.
		// [[Theory]]
		// [[MemberData(GetFileAttributesCalls)]]
		void GetFileAttributes_File_IsReportedAsFile(const std::string &call) {
			m_context.WriteFile("attributes.txt");
			auto file = m_context.GetFile("attributes.txt");
			VerifyFile(RunCall(0, {call, file}), std::format("read: {} exists", file), file);
		}

		// [[Theory]]
		// [[MemberData(GetFileAttributesCalls)]]
		void GetFileAttributes_Directory_IsReportedAsDirectory(const std::string &call) {
			auto directory = MakeDirectory("attributes");
			auto result = RunCall(0, {call, directory});
			VerifyDirectory(result, std::format("read: {}/ exists", directory), directory);
		}

		// The same path is reported however the program spelled it.
		// [[Theory]]
		// [[MemberData(GetFileAttributesCalls)]]
		void GetFileAttributes_DirectoryWithSeparator_IsReportedAsDirectory(
			const std::string &call) {
			auto directory = MakeDirectory("attributes");
			auto result = RunCall(0, {call, directory + "/"});
			VerifyDirectory(result, std::format("read: {}/ exists", directory), directory);
		}

		// [[Theory]]
		// [[MemberData(GetFileAttributesCalls)]]
		void GetFileAttributes_Junction_IsReportedAsDirectory(const std::string &call) {
			MakeDirectory("attributes");
			auto link = MakeJunction(std::format("attributes-link-{}", call), "attributes");
			auto result = RunCall(0, {call, link});
			VerifyDirectory(result, std::format("read: {}/ exists", link), link);
		}

		// [[Theory]]
		// [[MemberData(GetFileAttributesCalls)]]
		void GetFileAttributes_JunctionWithSeparator_IsReportedAsDirectory(
			const std::string &call) {
			MakeDirectory("attributes");
			auto link = MakeJunction(std::format("attributes-spelled-{}", call), "attributes");
			auto result = RunCall(0, {call, link + "/"});
			VerifyDirectory(result, std::format("read: {}/ exists", link), link);
		}

		// [[Theory]]
		// [[MemberData(GetFileAttributesCalls)]]
		void GetFileAttributes_Missing_IsReportedAsUnknown(const std::string &call) {
			auto missing = m_context.GetFile("attributes-missing");
			auto result = RunCall(1, {call, missing});
			VerifyUnknown(result, std::format("read: {} missing", missing), missing);
		}

		// The object that was opened is asked, whatever the flags of the open.
		// [[Theory]]
		// [[MemberData(OpenCalls)]]
		void CreateFile_NewFile_IsReportedAsFile(const std::string &call) {
			auto file = m_context.GetFile(std::format("open-new-{}", call));
			VerifyFile(RunCall(0, {call, file, "write,create"}), "write: " + file, file);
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
		}

		// A directory cannot be opened without the flag, which says nothing about the path.
		// [[Theory]]
		// [[MemberData(OpenCalls)]]
		void CreateFile_DirectoryWithoutBackup_IsReportedAsUnknown(const std::string &call) {
			VerifyOpenFails(call, MakeDirectory("open-failed"));
		}

		// [[Theory]]
		// [[MemberData(OpenCalls)]]
		void CreateFile_Missing_IsReportedAsUnknown(const std::string &call) {
			VerifyOpenFails(call, m_context.GetFile("open-missing"));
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
		}

		// The delete that happens on close is of what was opened.
		// [[Fact]]
		void CreateFile_DeleteOnClose_IsReportedAsWhatWasOpened() {
			auto file = m_context.GetFile("transient.txt");
			auto result = RunCall(0, {"CreateFileW", file, "write,create,delete-on-close"});
			VerifyFile(result, "delete: " + file, file);

			auto directory = MakeDirectory("transient");
			result = RunCall(0, {"CreateFileW", directory, "read,delete,backup,delete-on-close"});
			VerifyDirectory(result, std::format("delete: {}/", directory), directory);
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
		}

		// The calls succeed for a device in any directory, without a file being there.
		// [[Fact]]
		void Device_IsReportedAsUnknown() {
			m_context.WriteFile("device-source.txt");
			auto source = m_context.GetFile("device-source.txt");
			auto device = m_context.GetFile("NUL");
			auto read = std::format("read: {} exists", device);
			VerifyUnknown(RunCall(0, {"CreateFileW", device, "read"}), read, device);
			VerifyUnknown(RunCall(0, {"GetFileAttributesW", device}), read, device);
			VerifyUnknown(
				RunCall(0, {"CopyFileW", source, device}), "write: " + device, device);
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

			// The handle of a call that failed is the same in both
			auto read = RunOtherArchitecture(1, "read", missing);
			read.VerifyEvent("read: " + missing + " missing");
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
			for (int i = 0; i < 3; i++)
				run();
			auto after = GetHandleCount();

			// Not exact, Windows opens some for itself. One pipe of each run would be six.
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
		}

		void VerifyFileCallsFail(const std::string &path) const {
			RunCall(1, {"DeleteFileW", path}).VerifyNoEventContaining("file: " + path);
			auto target = m_context.GetFile("not-a-file-copy");
			auto result = RunCall(1, {"CopyFileW", path, target});
			result.VerifyNoEventContaining("file: ");
			Assert::IsTrue(std::filesystem::exists(path), "Verify path is still there");
		}

		void VerifyOpenFile(const std::string &call, const std::string &options) const {
			m_context.WriteFile("open-existing.txt");
			auto file = m_context.GetFile("open-existing.txt");
			auto result = RunCall(0, {call, file, options});
			VerifyFile(result, std::format("read: {} exists", file), file);
		}

		void VerifyOpenFails(const std::string &call, const std::string &path) const {
			auto result = RunCall(1, {call, path, "read"});
			result.VerifyNoEventContaining("file: " + path);
			result.VerifyNoEventContaining(path + "/");
		}

		void VerifyCallsOnEitherKind(const std::string &path) const {
			auto result = RunCall(0, {"SetFileAttributesW", path});
			VerifyUnknown(result, "write: " + path, path);

			auto target = path + "-moved";
			result = RunCall(0, {"MoveFileExW", path, target});
			VerifyUnknown(result, std::format("read: {} exists", path), path);
			VerifyUnknown(result, "write: " + target, target);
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
			return m_context.Run(
				GetNotMonitored(),
				m_context.GetFile(""),
				{std::format("/c \"exit {}\"", exitCode)},
				false,
				partialMonitor);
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
			className, "GetFileAttributes_Missing_IsReportedAsUnknown", WindowsProcessTests::GetFileAttributesCalls, [&](const std::string &call) {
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
			className, "CreateFile_DirectoryWithoutBackup_IsReportedAsUnknown", WindowsProcessTests::OpenCalls, [&](const std::string &call) {
				testClass->CreateFile_DirectoryWithoutBackup_IsReportedAsUnknown(call);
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
		state += RunMonitorTest(className, "Connections_AreClosed", [&]() {
			testClass->Connections_AreClosed();
		});
		return state;
	}
}
