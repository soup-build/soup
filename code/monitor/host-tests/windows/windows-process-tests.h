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

		// The tests below pin down what is reported today, also where it is wrong. A
		// comment with "Wrong" names the issue that will change the expectation.
		//
		// A directory is reported as the program spelled it.
		// [[Fact]]
		void CreateDirectory_IsReportedAsSpelled() {
			auto templateDirectory = MakeDirectory("make-template");
			for (auto call : CreateDirectoryCalls) {
				auto name = std::format("make-{}", call);
				auto directory = m_context.GetFile(name);
				// Wrong, a directory has a trailing separator: #469
				VerifyCall({call, directory, templateDirectory}, name, {"write: " + directory});
				Assert::IsTrue(m_context.Exists(name), "Verify directory is created");

				name += "-separator";
				directory = m_context.GetFile(name) + "/";
				VerifyCall({call, directory, templateDirectory}, name, {"write: " + directory});
				Assert::IsTrue(m_context.Exists(name), "Verify directory is created");
			}
		}

		// The separators that a Windows program uses are reported as forward slashes.
		// [[Fact]]
		void CreateDirectory_Backslashes_AreReportedAsForwardSlashes() {
			auto directory = m_context.GetFile("make-backslash") + "/";
			auto spelled = directory;
			std::replace(spelled.begin(), spelled.end(), '/', '\\');

			// The last one is doubled, the monitor puts the argument in quotes
			VerifyCall(
				{"CreateDirectoryW", spelled + "\\"}, "make-backslash", {"write: " + directory});
		}

		// The directory was there before, the call did not make it.
		// [[Fact]]
		void CreateDirectory_Existing_IsReportedAsWrite() {
			auto templateDirectory = MakeDirectory("make-existing-template");
			for (auto call : CreateDirectoryCalls) {
				auto name = std::format("make-existing-{}", call);
				auto directory = MakeDirectory(name);
				// Wrong, a call that failed writes nothing: #461
				VerifyFailedCall(
					{call, directory, templateDirectory},
					ERROR_ALREADY_EXISTS,
					name,
					{"write: " + directory});
			}
		}

		// The calls the monitor does not implement fail the operation.
		// [[Fact]]
		void RemoveDirectory_FailsOperation() {
			for (auto call : {"RemoveDirectoryA", "RemoveDirectoryW"}) {
				auto name = std::format("remove-{}", call);
				auto directory = MakeDirectory(name);
				// Wrong, this is a delete of the directory: #466
				VerifyFailsOperation({call, directory}, "OnRemoveDirectory", "Not implemented");
				Assert::IsFalse(m_context.Exists(name), "Verify directory is removed");
			}

			// The operation fails before the transaction is committed, so what the call
			// did cannot be checked here
			for (auto call : {"RemoveDirectoryTransactedA", "RemoveDirectoryTransactedW"}) {
				auto directory = MakeDirectory(std::format("remove-{}", call));
				// Wrong, this is a delete of the directory: #466
				VerifyFailsOperation({call, directory}, "OnRemoveDirectory", "Not implemented");
			}
		}

		// The same for the other calls of the kinds covered here. The operation fails
		// before the program can tell if the call succeeded, so that is not checked.
		// [[Fact]]
		void NotImplementedTransactedCalls_FailOperation() {
			m_context.WriteFile("not-implemented.txt");
			auto file = m_context.GetFile("not-implemented.txt");
			for (auto call : {"SetFileAttributesTransactedA", "SetFileAttributesTransactedW"}) {
				// Wrong, this is a write: #466
				VerifyFailsOperation(
					{call, file}, "OnSetFileAttributesTransacted", "Not implemented");
			}

			for (auto call : {"FindFirstFileTransactedA", "FindFirstFileTransactedW"}) {
				// Wrong, this is a read: #466
				VerifyFailsOperation({call, file}, "OnFindFirstFileTransacted", "Not implemented");
			}
		}

		// Every form of the call is reported, under the name of the file.
		// [[Fact]]
		void DeleteFile_IsReportedAsDelete() {
			for (auto call :
				 {"DeleteFileA", "DeleteFileW", "DeleteFileTransactedA", "DeleteFileTransactedW"}) {
				auto name = std::format("delete-{}", call);
				m_context.WriteFile(name);
				auto file = m_context.GetFile(name);
				VerifyCall({call, file}, name, {"delete: " + file});
				Assert::IsFalse(m_context.Exists(name), "Verify file is deleted");
			}
		}

		// Some forms of the call make another call that is reported as well. The other
		// calls repeat a report in the same way, for a delete it matters most.
		// [[Fact]]
		void DeleteFile_ThroughAnotherCall_IsReportedAgain() {
			auto countDeletes = [&](const std::string &call) {
				auto name = "delete-count-" + call;
				m_context.WriteFile(name);
				auto file = m_context.GetFile(name);
				auto result = RunCall({call, file});
				result.VerifyExitCode(0);
				return std::count(result.Events.begin(), result.Events.end(), "delete: " + file);
			};

			Assert::IsTrue(countDeletes("DeleteFileW") == 1, "Verify DeleteFileW reports once");
			for (auto call : {"DeleteFileA", "DeleteFileTransactedA", "DeleteFileTransactedW"}) {
				// Wrong, a delete is reported once: #469
				Assert::IsTrue(
					countDeletes(call) > 1, std::format("Verify {} reports again", call));
			}
		}

		// A delete that failed is reported like one that succeeded.
		// [[Fact]]
		void DeleteFile_Failed_IsReportedAsDelete() {
			for (auto call :
				 {"DeleteFileA", "DeleteFileW", "DeleteFileTransactedA", "DeleteFileTransactedW"}) {
				auto name = std::format("delete-missing-{}", call);
				auto file = m_context.GetFile(name);
				// Wrong, a call that failed deletes nothing: #461
				VerifyFailedCall({call, file}, ERROR_FILE_NOT_FOUND, name, {"delete: " + file});

				// Wrong for the same reason, a directory is not deleted: #461
				name = std::format("delete-directory-{}", call);
				auto directory = MakeDirectory(name);
				VerifyFailedCall(
					{call, directory}, ERROR_ACCESS_DENIED, name, {"delete: " + directory});
				Assert::IsTrue(m_context.Exists(name), "Verify directory is still there");
			}
		}

		// The old file is an input and the new one an output.
		// [[Fact]]
		void CopyFile_IsReportedAsReadAndWrite() {
			for (auto call : CopyCalls) {
				auto name = std::format("copy-{}", call);
				m_context.WriteFile(name + "-source");
				auto source = m_context.GetFile(name + "-source");
				auto target = m_context.GetFile(name + "-target");
				VerifyCall(
					{call, source, target},
					name,
					{"read: " + source + " exists", "write: " + target});
				Assert::IsTrue(m_context.Exists(name + "-target"), "Verify file is copied");
			}
		}

		// Nothing was copied, but the new name is reported as written.
		// [[Fact]]
		void CopyFile_MissingSource_IsReportedAsWrite() {
			for (auto call : CopyCalls) {
				auto name = std::format("copy-missing-{}", call);
				auto source = m_context.GetFile(name + "-source");
				auto target = m_context.GetFile(name + "-target");
				// Wrong, a call that failed writes nothing: #461
				VerifyFailedCall(
					{call, source, target},
					ERROR_FILE_NOT_FOUND,
					name,
					{"read: " + source + " missing", "write: " + target});
			}
		}

		// The copy fails because the new name is a directory.
		// [[Fact]]
		void CopyFile_FailedOnTarget_ReportsSourceAsMissing() {
			for (auto call : CopyCalls) {
				auto name = std::format("copy-onto-{}", call);
				m_context.WriteFile(name + "-source");
				auto source = m_context.GetFile(name + "-source");
				auto target = MakeDirectory(name + "-target");
				// Wrong, the source is there: #462, and nothing was written: #461
				VerifyFailedCall(
					{call, source, target},
					ERROR_ACCESS_DENIED,
					name,
					{"read: " + source + " missing", "write: " + target});
			}
		}

		// The message of this call cannot be read.
		// [[Fact]]
		void CopyFile2_FailsOperation() {
			m_context.WriteFile("copy2-source");
			auto source = m_context.GetFile("copy2-source");
			auto target = m_context.GetFile("copy2-target");
			// Wrong, this is a read and a write: #464
			VerifyFailsOperation(
				{"CopyFile2", source, target}, "ReadBoolValue", "missing required field");
			Assert::IsTrue(m_context.Exists("copy2-target"), "Verify file is copied");
		}

		// A query is a read, and a missing file is reported as missing.
		// [[Fact]]
		void GetFileAttributes_File_IsReported() {
			m_context.WriteFile("attributes-file.txt");
			auto file = m_context.GetFile("attributes-file.txt");
			auto missing = m_context.GetFile("attributes-missing.txt");
			for (auto call : AttributeCalls) {
				VerifyCall({call, file}, "attributes-file", {"read: " + file + " exists"});
				VerifyFailedCall(
					{call, missing},
					ERROR_FILE_NOT_FOUND,
					"attributes-missing",
					{"read: " + missing + " missing"});
			}
		}

		// One directory is two paths, by how the program spelled it.
		// [[Fact]]
		void GetFileAttributes_Directory_IsReportedAsSpelled() {
			auto directory = MakeDirectory("attributes-directory");
			auto missing = m_context.GetFile("attributes-no-directory") + "/";
			auto calls = std::vector<std::string>(AttributeCalls.begin(), AttributeCalls.end());
			calls.push_back("GetFileAttributesTransactedA");
			calls.push_back("GetFileAttributesTransactedW");
			for (auto &call : calls) {
				// Wrong, a directory has a trailing separator: #469
				VerifyCall(
					{call, directory},
					"attributes-directory",
					{"read: " + directory + " exists"});
				VerifyCall(
					{call, directory + "/"},
					"attributes-directory",
					{"read: " + directory + "/ exists"});
			}

			for (auto call : AttributeCalls) {
				VerifyFailedCall(
					{call, missing},
					ERROR_FILE_NOT_FOUND,
					"attributes-no-directory",
					{"read: " + missing + " missing"});
			}
		}

		// The ordinary call that it makes is reported right, then the call itself is
		// reported with the opposite answer.
		// [[Fact]]
		void GetFileAttributesTransacted_Missing_IsAlsoReportedAsExisting() {
			auto file = m_context.GetFile("attributes-transacted.txt");
			for (auto call : {"GetFileAttributesTransactedA", "GetFileAttributesTransactedW"}) {
				// Wrong, the file is missing: #463
				VerifyFailedCall(
					{call, file},
					ERROR_FILE_NOT_FOUND,
					"attributes-transacted",
					{"read: " + file + " missing", "read: " + file + " exists"});
			}
		}

		// The call fails because the path is a file and not a directory.
		// [[Fact]]
		void GetFileAttributes_FileWithSeparator_IsReportedAsMissing() {
			m_context.WriteFile("attributes-separator.txt");
			auto file = m_context.GetFile("attributes-separator.txt") + "/";
			for (auto call : AttributeCalls) {
				// Wrong, only a path that was not found is missing: #462
				VerifyFailedCall(
					{call, file},
					ERROR_DIRECTORY,
					"attributes-separator",
					{"read: " + file + " missing"});
			}
		}

		// The same spelling in the calls that open, copy and delete a file. All of them
		// fail and leave the file alone.
		// [[Fact]]
		void FileWithSeparator_IsReportedAsSpelled() {
			m_context.WriteFile("separator.txt");
			auto file = m_context.GetFile("separator.txt") + "/";
			auto target = m_context.GetFile("separator-target.txt");
			// Wrong, only a path that was not found is missing: #462
			VerifyFailedCall(
				{"CreateFileW", file, "read"},
				ERROR_DIRECTORY,
				"separator",
				{"read: " + file + " missing"});
			// Wrong for the same reason, and nothing was written: #461
			VerifyFailedCall(
				{"CopyFileW", file, target},
				ERROR_DIRECTORY,
				"separator",
				{"read: " + file + " missing", "write: " + target});
			// Wrong, a call that failed deletes nothing: #461
			VerifyFailedCall(
				{"DeleteFileW", file}, ERROR_DIRECTORY, "separator", {"delete: " + file});
			Assert::IsTrue(m_context.Exists("separator.txt"), "Verify file is still there");
		}

		// The buffer for the answer is too small, which says that the file is there.
		// [[Fact]]
		void GetFileSecurity_SmallBuffer_IsReportedAsMissing() {
			m_context.WriteFile("security.txt");
			auto file = m_context.GetFile("security.txt");
			// Wrong, the file is there: #462
			VerifyFailedCall(
				{"GetFileSecurityA", file},
				ERROR_INSUFFICIENT_BUFFER,
				"security.txt",
				{"read: " + file + " missing"});
		}

		// Opening a file for writing makes it an output, also when it is read as well.
		// [[Fact]]
		void CreateFile_IsReportedAsReadOrWrite() {
			for (auto call : OpenCalls) {
				auto name = std::format("open-{}", call);
				auto file = m_context.GetFile(name);
				VerifyFailedCall(
					{call, file, "read"},
					ERROR_FILE_NOT_FOUND,
					name,
					{"read: " + file + " missing"});
				VerifyCall({call, file, "write,create"}, name, {"write: " + file});
				VerifyCall({call, file, "read"}, name, {"read: " + file + " exists"});
				VerifyCall({call, file, "read,write"}, name, {"write: " + file});
			}
		}

		// The file was not there and was not made.
		// [[Fact]]
		void CreateFile_FailedWrite_IsReportedAsWrite() {
			for (auto call : OpenCalls) {
				auto name = std::format("open-failed-{}", call);
				auto file = m_context.GetFile(name);
				// Wrong, a call that failed writes nothing: #461
				VerifyFailedCall(
					{call, file, "write"}, ERROR_FILE_NOT_FOUND, name, {"write: " + file});
			}
		}

		// Rights that can change a file, but not the one the monitor looks for.
		// [[Fact]]
		void CreateFile_OtherWriteAccess_IsReportedAsRead() {
			for (auto call : OpenCalls) {
				auto isTransacted = std::string_view(call).find("Transacted") != std::string::npos;
				for (auto access : {"write-data", "append-data", "delete", "all"}) {
					// A transaction does not allow the right to execute a file it changes
					if (isTransacted && std::string_view(access) == "all")
						continue;

					auto name = std::format("open-{}-{}", access, call);
					auto file = m_context.GetFile(name);
					// Wrong, this is a write: #468
					VerifyCall(
						{call, file, std::format("{},create", access)},
						name,
						{"read: " + file + " exists"});
					Assert::IsTrue(m_context.Exists(name), "Verify file is created");
				}
			}
		}

		// A directory can only be opened with FILE_FLAG_BACKUP_SEMANTICS.
		// [[Fact]]
		void CreateFile_Directory_IsReportedAsSpelled() {
			for (auto call : OpenCalls) {
				auto name = std::format("open-directory-{}", call);
				auto directory = MakeDirectory(name);
				// Wrong, a directory has a trailing separator: #469
				VerifyCall(
					{call, directory, "read,directory"},
					name,
					{"read: " + directory + " exists"});
				VerifyCall(
					{call, directory + "/", "read,directory"},
					name,
					{"read: " + directory + "/ exists"});

				// Wrong, the directory is there: #462
				VerifyFailedCall(
					{call, directory, "read"},
					ERROR_ACCESS_DENIED,
					name,
					{"read: " + directory + " missing"});
			}
		}

		// A file that is gone when it is closed is not an output.
		// [[Fact]]
		void CreateFile_DeleteOnClose_IsReportedAsDelete() {
			for (auto call :
				 {"CreateFileA", "CreateFileW", "CreateFileTransactedA", "CreateFileTransactedW"}) {
				auto name = std::format("open-transient-{}", call);
				auto file = m_context.GetFile(name);
				VerifyCall(
					{call, file, "write,create,delete-on-close"},
					name,
					{"delete-on-close: " + file, "write: " + file});
				Assert::IsFalse(m_context.Exists(name), "Verify file is deleted");
			}

			auto file = m_context.GetFile("open-transient-2");
			// Wrong, the delete is not reported: #468
			VerifyCall(
				{"CreateFile2", file, "write,create,delete-on-close"},
				"open-transient-2",
				{"write: " + file});
			Assert::IsFalse(m_context.Exists("open-transient-2"), "Verify file is deleted");
		}

		// The file is moved, but its old name is reported as if it were still there.
		// [[Fact]]
		void MoveFile_OldNameIsReportedAsRead() {
			for (auto call : MoveCalls) {
				auto name = std::format("move-{}", call);
				m_context.WriteFile(name + "-old");
				auto oldFile = m_context.GetFile(name + "-old");
				auto newFile = m_context.GetFile(name + "-new");
				// Wrong, the old name is deleted: #465
				VerifyCall(
					{call, oldFile, newFile},
					name,
					{"read: " + oldFile + " exists", "write: " + newFile});
				Assert::IsFalse(m_context.Exists(name + "-old"), "Verify old name is gone");
				Assert::IsTrue(m_context.Exists(name + "-new"), "Verify new name is there");
			}
		}

		// The same for a directory, once without and once with a trailing separator.
		// [[Fact]]
		void MoveFile_Directory_IsReportedAsSpelled() {
			for (auto call : MoveCalls) {
				auto name = std::format("move-directory-{}", call);
				auto first = MakeDirectory(name + "-first");
				auto second = m_context.GetFile(name + "-second");
				auto third = m_context.GetFile(name + "-third");
				// Wrong, the old name is deleted: #465, and a directory has a trailing
				// separator: #469
				VerifyCall(
					{call, first, second},
					name,
					{"read: " + first + " exists", "write: " + second});
				// Wrong, the old name is deleted: #465
				VerifyCall(
					{call, second + "/", third + "/"},
					name,
					{"read: " + second + "/ exists", "write: " + third + "/"});
				Assert::IsTrue(m_context.Exists(name + "-third"), "Verify directory is moved");
			}
		}

		// One move fails because the old name is missing, the other because the new name
		// is taken. Both are reported the same.
		// [[Fact]]
		void MoveFile_Failed_IsReportedAsWrite() {
			for (auto call : MoveCalls) {
				auto name = std::format("move-missing-{}", call);
				auto oldFile = m_context.GetFile(name + "-old");
				auto newFile = m_context.GetFile(name + "-new");
				// Wrong, a call that failed writes nothing: #461
				VerifyFailedCall(
					{call, oldFile, newFile},
					ERROR_FILE_NOT_FOUND,
					name,
					{"read: " + oldFile + " missing", "write: " + newFile});

				name = std::format("move-onto-{}", call);
				m_context.WriteFile(name + "-old");
				m_context.WriteFile(name + "-new");
				oldFile = m_context.GetFile(name + "-old");
				newFile = m_context.GetFile(name + "-new");
				// Wrong, the old name is there: #462, and nothing was written: #461
				VerifyFailedCall(
					{call, oldFile, newFile},
					ERROR_ALREADY_EXISTS,
					name,
					{"read: " + oldFile + " missing", "write: " + newFile});
			}
		}

		// Changing the attributes of a path is a write.
		// [[Fact]]
		void SetFileAttributes_IsReportedAsWrite() {
			m_context.WriteFile("set-file.txt");
			auto file = m_context.GetFile("set-file.txt");
			auto directory = MakeDirectory("set-directory");
			auto missing = m_context.GetFile("set-missing.txt");
			for (auto call : {"SetFileAttributesA", "SetFileAttributesW"}) {
				VerifyCall({call, file}, "set-file", {"write: " + file});
				// Wrong, a directory has a trailing separator: #469
				VerifyCall({call, directory}, "set-directory", {"write: " + directory});
				VerifyCall({call, directory + "/"}, "set-directory", {"write: " + directory + "/"});
				// Wrong, a call that failed writes nothing: #461
				VerifyFailedCall(
					{call, missing}, ERROR_FILE_NOT_FOUND, "set-missing", {"write: " + missing});
			}
		}

		// Neither a listing nor a question about one entry is seen.
		// [[Fact]]
		void FindFirstFile_IsNotReported() {
			auto directory = MakeDirectory("list");
			m_context.WriteFile("list/entry.txt");
			auto missing = m_context.GetFile("list-missing");
			for (auto call :
				 {"FindFirstFileA", "FindFirstFileW", "FindFirstFileExA", "FindFirstFileExW"}) {
				// Wrong, the directory is listed: #467
				VerifyCall({call, directory + "/*"}, "list", {});
				// Wrong, this is a read of the entry: #467
				VerifyCall({call, directory + "/entry.txt"}, "list", {});
				// Wrong, the directory is missing: #467
				VerifyFailedCall({call, missing + "/*"}, ERROR_PATH_NOT_FOUND, "list", {});
			}
		}

		// The open of the directory is seen, that its entries were read is not.
		// [[Fact]]
		void ListDirectoryByHandle_IsReportedAsRead() {
			auto directory = MakeDirectory("list-handle");
			// Wrong, the directory is listed: #467
			// Wrong, a directory has a trailing separator: #469
			VerifyCall(
				{"GetFileInformationByHandleEx", directory},
				"list-handle",
				{"read: " + directory + " exists"});
		}

	private:
		static constexpr auto CreateDirectoryCalls = std::to_array<const char *>(
			{"CreateDirectoryA",
			 "CreateDirectoryW",
			 "CreateDirectoryExA",
			 "CreateDirectoryExW",
			 "CreateDirectoryTransactedA",
			 "CreateDirectoryTransactedW"});
		static constexpr auto CopyCalls = std::to_array<const char *>(
			{"CopyFileA",
			 "CopyFileW",
			 "CopyFileExA",
			 "CopyFileExW",
			 "CopyFileTransactedA",
			 "CopyFileTransactedW"});
		static constexpr auto AttributeCalls = std::to_array<const char *>(
			{"GetFileAttributesA",
			 "GetFileAttributesW",
			 "GetFileAttributesExA",
			 "GetFileAttributesExW"});
		static constexpr auto OpenCalls = std::to_array<const char *>(
			{"CreateFileA",
			 "CreateFileW",
			 "CreateFile2",
			 "CreateFileTransactedA",
			 "CreateFileTransactedW"});
		static constexpr auto MoveCalls = std::to_array<const char *>(
			{"MoveFileA",
			 "MoveFileW",
			 "MoveFileExA",
			 "MoveFileExW",
			 "MoveFileWithProgressA",
			 "MoveFileWithProgressW",
			 "MoveFileTransactedA",
			 "MoveFileTransactedW"});

		std::string MakeDirectory(const std::string &name) const {
			std::filesystem::create_directory(m_context.GetRoot() / name);
			return m_context.GetFile(name);
		}

		RunResult RunCall(std::vector<std::string> arguments) const {
			arguments.insert(arguments.begin(), "windows-call");
			return m_context.Run(std::move(arguments));
		}

		/// <summary>
		/// Make one call that succeeds. The expected events are all that is reported
		/// for paths with the name in them.
		/// </summary>
		void VerifyCall(
			std::vector<std::string> arguments,
			std::string_view name,
			std::vector<std::string> expected) const {
			auto call = arguments.front();
			auto result = RunCall(std::move(arguments));
			result.Verify(result.ExitCode == 0, std::format("Verify {} succeeds", call));
			VerifyEvents(result, call, name, std::move(expected));
		}

		/// <summary>
		/// Make one call that fails with the error
		/// </summary>
		void VerifyFailedCall(
			std::vector<std::string> arguments,
			DWORD error,
			std::string_view name,
			std::vector<std::string> expected) const {
			auto call = arguments.front();
			auto result = RunCall(std::move(arguments));
			result.Verify(
				result.ExitCode == 1 && result.StandardOutput == std::to_string(error),
				std::format("Verify {} fails with error {}", call, error));
			VerifyEvents(result, call, name, std::move(expected));
		}

		/// <summary>
		/// Make one call that the monitor cannot handle. Only the start and the end of
		/// the error are checked: an A call can fail in the W call it makes.
		/// </summary>
		void VerifyFailsOperation(
			std::vector<std::string> arguments,
			std::string_view start,
			std::string_view end) const {
			auto call = arguments.front();
			auto outcome = std::string("The run ended without an error");
			try {
				RunCall(std::move(arguments));
			} catch (const std::runtime_error &error) {
				outcome = error.what();
			}

			Assert::IsTrue(
				outcome.starts_with(start) && outcome.ends_with(end),
				std::format("Verify {} fails with <{}...{}>: {}", call, start, end, outcome));
		}

		// How often an event is reported is not checked: some calls reach others inside
		// Windows, which depends on its version
		static void VerifyEvents(
			const RunResult &result,
			std::string_view call,
			std::string_view name,
			std::vector<std::string> expected) {
			auto actual = std::vector<std::string>();
			std::copy_if(
				result.Events.begin(),
				result.Events.end(),
				std::back_inserter(actual),
				[&](const std::string &event) { return event.find(name) != std::string::npos; });
			std::sort(actual.begin(), actual.end());
			actual.erase(std::unique(actual.begin(), actual.end()), actual.end());
			std::sort(expected.begin(), expected.end());
			result.Verify(
				actual == expected,
				std::format("Verify {} reports <{}>", call, Join(expected)));
		}

		static std::string Join(const std::vector<std::string> &values) {
			auto result = std::string();
			for (auto &value : values)
				result += (result.empty() ? "" : ", ") + value;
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
		state += RunMonitorTest(className, "CreateDirectory_IsReportedAsSpelled", [&]() {
			testClass->CreateDirectory_IsReportedAsSpelled();
		});
		state += RunMonitorTest(
			className, "CreateDirectory_Backslashes_AreReportedAsForwardSlashes", [&]() {
				testClass->CreateDirectory_Backslashes_AreReportedAsForwardSlashes();
			});
		state += RunMonitorTest(className, "CreateDirectory_Existing_IsReportedAsWrite", [&]() {
			testClass->CreateDirectory_Existing_IsReportedAsWrite();
		});
		state += RunMonitorTest(className, "RemoveDirectory_FailsOperation", [&]() {
			testClass->RemoveDirectory_FailsOperation();
		});
		state += RunMonitorTest(className, "NotImplementedTransactedCalls_FailOperation", [&]() {
			testClass->NotImplementedTransactedCalls_FailOperation();
		});
		state += RunMonitorTest(className, "DeleteFile_IsReportedAsDelete", [&]() {
			testClass->DeleteFile_IsReportedAsDelete();
		});
		state += RunMonitorTest(className, "DeleteFile_ThroughAnotherCall_IsReportedAgain", [&]() {
			testClass->DeleteFile_ThroughAnotherCall_IsReportedAgain();
		});
		state += RunMonitorTest(className, "DeleteFile_Failed_IsReportedAsDelete", [&]() {
			testClass->DeleteFile_Failed_IsReportedAsDelete();
		});
		state += RunMonitorTest(className, "CopyFile_IsReportedAsReadAndWrite", [&]() {
			testClass->CopyFile_IsReportedAsReadAndWrite();
		});
		state += RunMonitorTest(className, "CopyFile_MissingSource_IsReportedAsWrite", [&]() {
			testClass->CopyFile_MissingSource_IsReportedAsWrite();
		});
		state += RunMonitorTest(className, "CopyFile_FailedOnTarget_ReportsSourceAsMissing", [&]() {
			testClass->CopyFile_FailedOnTarget_ReportsSourceAsMissing();
		});
		state += RunMonitorTest(className, "CopyFile2_FailsOperation", [&]() {
			testClass->CopyFile2_FailsOperation();
		});
		state += RunMonitorTest(className, "GetFileAttributes_File_IsReported", [&]() {
			testClass->GetFileAttributes_File_IsReported();
		});
		state += RunMonitorTest(
			className, "GetFileAttributes_Directory_IsReportedAsSpelled", [&]() {
				testClass->GetFileAttributes_Directory_IsReportedAsSpelled();
			});
		state += RunMonitorTest(
			className, "GetFileAttributesTransacted_Missing_IsAlsoReportedAsExisting", [&]() {
				testClass->GetFileAttributesTransacted_Missing_IsAlsoReportedAsExisting();
			});
		state += RunMonitorTest(
			className, "GetFileAttributes_FileWithSeparator_IsReportedAsMissing", [&]() {
				testClass->GetFileAttributes_FileWithSeparator_IsReportedAsMissing();
			});
		state += RunMonitorTest(className, "FileWithSeparator_IsReportedAsSpelled", [&]() {
			testClass->FileWithSeparator_IsReportedAsSpelled();
		});
		state += RunMonitorTest(
			className, "GetFileSecurity_SmallBuffer_IsReportedAsMissing", [&]() {
				testClass->GetFileSecurity_SmallBuffer_IsReportedAsMissing();
			});
		state += RunMonitorTest(className, "CreateFile_IsReportedAsReadOrWrite", [&]() {
			testClass->CreateFile_IsReportedAsReadOrWrite();
		});
		state += RunMonitorTest(className, "CreateFile_FailedWrite_IsReportedAsWrite", [&]() {
			testClass->CreateFile_FailedWrite_IsReportedAsWrite();
		});
		state += RunMonitorTest(className, "CreateFile_OtherWriteAccess_IsReportedAsRead", [&]() {
			testClass->CreateFile_OtherWriteAccess_IsReportedAsRead();
		});
		state += RunMonitorTest(className, "CreateFile_Directory_IsReportedAsSpelled", [&]() {
			testClass->CreateFile_Directory_IsReportedAsSpelled();
		});
		state += RunMonitorTest(className, "CreateFile_DeleteOnClose_IsReportedAsDelete", [&]() {
			testClass->CreateFile_DeleteOnClose_IsReportedAsDelete();
		});
		state += RunMonitorTest(className, "MoveFile_OldNameIsReportedAsRead", [&]() {
			testClass->MoveFile_OldNameIsReportedAsRead();
		});
		state += RunMonitorTest(className, "MoveFile_Directory_IsReportedAsSpelled", [&]() {
			testClass->MoveFile_Directory_IsReportedAsSpelled();
		});
		state += RunMonitorTest(className, "MoveFile_Failed_IsReportedAsWrite", [&]() {
			testClass->MoveFile_Failed_IsReportedAsWrite();
		});
		state += RunMonitorTest(className, "SetFileAttributes_IsReportedAsWrite", [&]() {
			testClass->SetFileAttributes_IsReportedAsWrite();
		});
		state += RunMonitorTest(className, "FindFirstFile_IsNotReported", [&]() {
			testClass->FindFirstFile_IsNotReported();
		});
		state += RunMonitorTest(className, "ListDirectoryByHandle_IsReportedAsRead", [&]() {
			testClass->ListDirectoryByHandle_IsReportedAsRead();
		});
		return state;
	}
}
