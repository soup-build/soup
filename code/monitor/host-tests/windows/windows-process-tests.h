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
		// [[Fact]]
		void CreateDirectory_IsReportedAsDirectory() {
			auto templateDirectory = MakeDirectory("make-template");
			for (auto call :
				 {"CreateDirectoryA",
				  "CreateDirectoryW",
				  "CreateDirectoryExA",
				  "CreateDirectoryExW",
				  "CreateDirectoryTransactedA",
				  "CreateDirectoryTransactedW"}) {
				auto directory = m_context.GetFile(std::format("make-{}", call));
				auto result = RunCall(0, {call, directory, templateDirectory});
				VerifyDirectory(result, std::format("write: {}/", directory), directory);
			}
		}

		// The call fails the same for a file and a directory that is already there.
		// [[Fact]]
		void CreateDirectory_Failed_IsReportedAsUnknown() {
			m_context.WriteFile("make-on-file");
			for (auto path : {m_context.GetFile("make-on-file"), MakeDirectory("make-again")}) {
				auto result = RunCall(1, {"CreateDirectoryW", path});
				VerifyUnknown(result, "write: " + path, path);
			}
		}

		// Only a file can be deleted by these calls.
		// [[Fact]]
		void DeleteFile_IsReportedAsFile() {
			for (auto call :
				 {"DeleteFileA", "DeleteFileW", "DeleteFileTransactedA", "DeleteFileTransactedW"}) {
				auto name = std::format("delete-{}", call);
				m_context.WriteFile(name);
				auto file = m_context.GetFile(name);
				VerifyFile(RunCall(0, {call, file}), "delete: " + file, file);
			}
		}

		// The calls that prove a file refuse a directory, also through a link.
		// [[Fact]]
		void FileCalls_Directory_FailAndAreNotReportedAsFile() {
			auto directory = MakeDirectory("not-a-file");
			auto link = MakeJunction("not-a-file-link", "not-a-file");
			auto target = m_context.GetFile("not-a-file-copy");
			for (auto path : {directory, link}) {
				RunCall(1, {"DeleteFileW", path}).VerifyNoEventContaining("file: " + path);
				auto result = RunCall(1, {"CopyFileW", path, target});
				result.VerifyNoEventContaining("file: ");
				Assert::IsTrue(std::filesystem::exists(path), "Verify path is still there");
			}
		}

		// A copy proves both the old and the new name.
		// [[Fact]]
		void CopyFile_IsReportedAsFiles() {
			for (auto call : {"CopyFileA", "CopyFileW"}) {
				auto name = std::format("copy-{}", call);
				m_context.WriteFile(name);
				auto source = m_context.GetFile(name);
				auto target = m_context.GetFile(name + "-target");
				auto result = RunCall(0, {call, source, target});
				VerifyFile(result, std::format("read: {} exists", source), source);
				VerifyFile(result, "write: " + target, target);
			}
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
		// [[Fact]]
		void GetFileAttributes_IsReportedAsWhatItFound() {
			m_context.WriteFile("attributes.txt");
			auto file = m_context.GetFile("attributes.txt");
			auto directory = MakeDirectory("attributes");
			auto link = MakeJunction("attributes-link", "attributes");
			auto missing = m_context.GetFile("attributes-missing");
			for (auto call :
				 {"GetFileAttributesA",
				  "GetFileAttributesW",
				  "GetFileAttributesExA",
				  "GetFileAttributesExW",
				  "GetFileAttributesTransactedA",
				  "GetFileAttributesTransactedW"}) {
				VerifyFile(RunCall(0, {call, file}), std::format("read: {} exists", file), file);
				for (auto path : {directory, link}) {
					// The same path is reported however the program spelled it
					for (auto spelled : {path, path + "/"}) {
						auto result = RunCall(0, {call, spelled});
						VerifyDirectory(result, std::format("read: {}/ exists", path), path);
					}
				}

				auto result = RunCall(1, {call, missing});
				VerifyUnknown(result, std::format("read: {} missing", missing), missing);
			}
		}

		// The object that was opened is asked, whatever the flags of the open.
		// [[Fact]]
		void CreateFile_IsReportedAsWhatWasOpened() {
			auto directory = MakeDirectory("open");
			for (auto call : OpenCalls) {
				auto file = m_context.GetFile(std::format("open-{}", call));
				VerifyFile(RunCall(0, {call, file, "write,create"}), "write: " + file, file);

				m_context.WriteFile(std::format("open-{}", call));
				for (auto options : {"read", "read,backup"}) {
					auto result = RunCall(0, {call, file, options});
					VerifyFile(result, std::format("read: {} exists", file), file);
				}

				auto result = RunCall(0, {call, directory, "read,backup"});
				VerifyDirectory(result, std::format("read: {}/ exists", directory), directory);
			}
		}

		// A directory cannot be opened without the flag, which says nothing about the path.
		// [[Fact]]
		void CreateFile_Failed_IsReportedAsUnknown() {
			auto directory = MakeDirectory("open-failed");
			auto missing = m_context.GetFile("open-missing");
			for (auto call : OpenCalls) {
				for (auto path : {directory, missing}) {
					auto result = RunCall(1, {call, path, "read"});
					result.VerifyNoEventContaining("file: " + path);
					result.VerifyNoEventContaining(path + "/");
				}
			}
		}

		// An open follows a link unless it asks for the link itself. A junction is a
		// directory either way.
		// [[Fact]]
		void CreateFile_Junction_IsReportedAsDirectory() {
			MakeDirectory("open-target");
			auto link = MakeJunction("open-link", "open-target");
			for (auto options : {"read,backup", "read,backup,link"}) {
				auto result = RunCall(0, {"CreateFileW", link, options});
				VerifyDirectory(result, std::format("read: {}/ exists", link), link);
			}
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
		void CallsOnEitherKind_AreReportedAsUnknown() {
			m_context.WriteFile("either-file");
			auto file = m_context.GetFile("either-file");
			for (auto path : {file, MakeDirectory("either-directory")}) {
				auto result = RunCall(0, {"SetFileAttributesW", path});
				VerifyUnknown(result, "write: " + path, path);

				auto target = path + "-moved";
				result = RunCall(0, {"MoveFileExW", path, target});
				VerifyUnknown(result, std::format("read: {} exists", path), path);
				VerifyUnknown(result, "write: " + target, target);
			}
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

	private:
		static constexpr auto OpenCalls = std::to_array<const char *>(
			{"CreateFileA",
			 "CreateFileW",
			 "CreateFile2",
			 "CreateFileTransactedA",
			 "CreateFileTransactedW"});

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
		state += RunMonitorTest(className, "CreateDirectory_IsReportedAsDirectory", [&]() {
			testClass->CreateDirectory_IsReportedAsDirectory();
		});
		state += RunMonitorTest(className, "CreateDirectory_Failed_IsReportedAsUnknown", [&]() {
			testClass->CreateDirectory_Failed_IsReportedAsUnknown();
		});
		state += RunMonitorTest(className, "DeleteFile_IsReportedAsFile", [&]() {
			testClass->DeleteFile_IsReportedAsFile();
		});
		state += RunMonitorTest(
			className, "FileCalls_Directory_FailAndAreNotReportedAsFile", [&]() {
				testClass->FileCalls_Directory_FailAndAreNotReportedAsFile();
			});
		state += RunMonitorTest(className, "CopyFile_IsReportedAsFiles", [&]() {
			testClass->CopyFile_IsReportedAsFiles();
		});
		state += RunMonitorTest(className, "CopyFileEx_IsReportedAsUnknown", [&]() {
			testClass->CopyFileEx_IsReportedAsUnknown();
		});
		state += RunMonitorTest(className, "GetFileAttributes_IsReportedAsWhatItFound", [&]() {
			testClass->GetFileAttributes_IsReportedAsWhatItFound();
		});
		state += RunMonitorTest(className, "CreateFile_IsReportedAsWhatWasOpened", [&]() {
			testClass->CreateFile_IsReportedAsWhatWasOpened();
		});
		state += RunMonitorTest(className, "CreateFile_Failed_IsReportedAsUnknown", [&]() {
			testClass->CreateFile_Failed_IsReportedAsUnknown();
		});
		state += RunMonitorTest(className, "CreateFile_Junction_IsReportedAsDirectory", [&]() {
			testClass->CreateFile_Junction_IsReportedAsDirectory();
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
		state += RunMonitorTest(className, "CallsOnEitherKind_AreReportedAsUnknown", [&]() {
			testClass->CallsOnEitherKind_AreReportedAsUnknown();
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
		return state;
	}
}
