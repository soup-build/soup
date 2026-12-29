// <copyright file="linux-process-tests.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "../test-context.h"

namespace Monitor::Tests {
	/// <summary>
	/// Cases that only exist on Linux.
	/// </summary>
	class LinuxProcessTests {
	public:
		LinuxProcessTests(const TestContext &context) : m_context(context) {
		}

		// A system call given an unreadable pointer fails with EFAULT. The monitor
		// must skip it, not fail the operation because it cannot read the path either.
		// Linux only: on Windows a bad pointer crashes the program before any call
		// the monitor sees.
		// [[Fact]]
		void BadPointers_AreNotAnError() {
			auto result = m_context.Run({"bad-pointers"});

			Assert::AreEqual(std::string(), result.StandardError, "Verify stderr");
			result.VerifyExitCode(0);
		}

		// access() is how a tool checks a path without opening it.
		// Linux only: Windows has no separate call for it.
		// [[Fact]]
		void Access_IsReported() {
			m_context.WriteFile("access-existing.txt");
			auto existing = m_context.GetFile("access-existing.txt");
			auto missing = m_context.GetFile("access-missing.txt");

			auto existingResult = m_context.Run({"access", existing});
			auto missingResult = m_context.Run({"access", missing});

			existingResult.VerifyExitCode(0);
			existingResult.VerifyEvent(std::format("read: {} exists", existing));
			missingResult.VerifyExitCode(1);
			missingResult.VerifyEvent(std::format("read: {} missing", missing));
		}

		// readlink on a regular file fails with EINVAL, which still tells the
		// program the path exists.
		// Linux only: there is no readlink on Windows.
		// [[Fact]]
		void ReadLink_IsReported() {
			m_context.WriteFile("readlink-existing.txt");
			auto existing = m_context.GetFile("readlink-existing.txt");
			auto missing = m_context.GetFile("readlink-missing.txt");

			auto existingResult = m_context.Run({"readlink", existing});
			auto missingResult = m_context.Run({"readlink", missing});

			existingResult.VerifyExitCode(1);
			existingResult.VerifyEvent(std::format("read: {} exists", existing));
			missingResult.VerifyExitCode(1);
			missingResult.VerifyEvent(std::format("read: {} missing", missing));
		}

		// A link that can be read is recorded under its own name.
		// [[Fact]]
		void ReadLink_SymbolicLink_IsReported() {
			m_context.WriteFile("readlink-target.txt");
			std::filesystem::create_symlink(
				m_context.GetRoot() / "readlink-target.txt", m_context.GetRoot() / "readlink-link");
			auto link = m_context.GetFile("readlink-link");

			auto result = m_context.Run({"readlink", link});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {} exists", link));
		}

		// A missing path is neither a file nor a directory and is reported as it was
		// asked for, the directory created under that name has a trailing separator
		// [[Fact]]
		void Exists_ThenCreateDirectory_MissingKeepsTheNameAskedFor() {
			auto directory = m_context.GetFile("exists-create-directory");

			auto result = m_context.Run({"exists-create-directory", directory});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {} missing", directory));
			result.VerifyEvent(std::format("write: {}/", directory));
		}

		// A directory is reported with a trailing separator. Asking about it does not
		// depend on what is in it, so it is not reported as enumerated.
		// Linux only: the Windows monitor does not tell a directory from a file here.
		// [[Fact]]
		void Exists_Directory_IsReportedAsDirectory() {
			std::filesystem::create_directory(m_context.GetRoot() / "exists-directory");
			auto directory = m_context.GetFile("exists-directory");

			auto result = m_context.Run({"exists", directory});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {}/ exists", directory));
			result.Verify(
				!result.HasEvent(std::format("enumerate: {}/", directory)),
				"Verify the directory is not reported as enumerated");
		}

		// A file the operation wrote is an output, asking about it afterwards must
		// not make it an input as well.
		// Linux only: the Windows monitor reports the query as a read.
		// [[Fact]]
		void Exists_OwnOutput_IsNotAnInput() {
			auto file = m_context.GetFile("exists-own-output.txt");

			auto result = m_context.Run({"write-exists", file});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("write: {}", file));
			result.VerifyNoEventContaining(std::format("read: {}", file));
		}

		// A second name the operation gave a file is its output too.
		// Linux only: uses link.
		// [[Fact]]
		void Exists_OwnHardLink_IsNotAnInput() {
			m_context.WriteFile("exists-link-source.txt");
			auto source = m_context.GetFile("exists-link-source.txt");
			auto link = m_context.GetFile("exists-link-name.txt");

			auto result = m_context.Run({"link-exists", source, link});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("write: {}", link));
			result.VerifyNoEventContaining(std::format("read: {}", link));
			result.VerifyEvent(std::format("read: {} exists", source));
		}

		// The same for a symbolic link the operation made.
		// [[Fact]]
		void Exists_OwnSymbolicLink_IsNotAnInput() {
			m_context.WriteFile("exists-symlink-target.txt");
			auto target = m_context.GetFile("exists-symlink-target.txt");
			auto link = m_context.GetFile("exists-symlink-name");

			auto result = m_context.Run({"symlink-exists", target, link});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("write: {}", link));
			result.VerifyNoEventContaining(std::format("read: {}", link));
		}

		// A file that was there before the operation wrote it is an output, what the
		// operation was told about the old file is dropped again.
		// [[Fact]]
		void Exists_ThenWrite_IsAnOutput() {
			m_context.WriteFile("exists-then-write.txt");
			auto file = m_context.GetFile("exists-then-write.txt");

			auto result = m_context.Run({"exists-write", file});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {} exists", file));
			result.VerifyEvent(std::format("delete: {}", file));
			result.VerifyEvent(std::format("write: {}", file));
		}

		// What a call that succeeded asked about is an input. When it cannot be told
		// the operation fails, a silent gap would be a build that is not run again.
		// [[Fact]]
		void Exists_UnreadablePath_FailsOperation() {
			m_context.WriteFile("exists-unreadable.txt");
			auto file = m_context.GetFile("exists-unreadable.txt");

			auto outcome = std::string("The run ended without an error");
			try {
				m_context.Run({"non-dumpable-exists", file});
			} catch (const std::runtime_error &error) {
				outcome = error.what();
			}

			Assert::AreEqual(
				std::string("Failed to read the path of a system call that succeeded"),
				outcome,
				"Verify the operation failed");
			Platform::VerifyNothingAttached();
		}

		// Every call that asks about a path is decoded on its own, and the C library
		// only uses some of them.
		// [[Fact]]
		void SystemCall_File_IsReported() {
			m_context.WriteFile("syscall-file.txt");
			auto file = m_context.GetFile("syscall-file.txt");

			for (auto call : {"stat", "lstat", "newfstatat", "statx", "faccessat", "faccessat2"}) {
				auto result = m_context.Run({"syscall", call, file});

				result.VerifyExitCode(0);
				result.VerifyEvent(std::format("read: {} exists", file));
			}
		}

		// stat reads the kind of path from its result, access has to look it up.
		// [[Fact]]
		void SystemCall_Directory_IsReportedAsDirectory() {
			std::filesystem::create_directory(m_context.GetRoot() / "syscall-directory");
			auto directory = m_context.GetFile("syscall-directory");

			for (auto call : {"stat", "statx", "faccessat", "faccessat2"}) {
				auto result = m_context.Run({"syscall", call, directory});

				result.VerifyExitCode(0);
				result.VerifyEvent(std::format("read: {}/ exists", directory));
			}

			auto result = m_context.Run({"access", directory});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {}/ exists", directory));
		}

		// An opened file is reported without a trailing separator
		// [[Theory]]
		// [[InlineData("open")]]
		// [[InlineData("openat")]]
		// [[InlineData("openat2")]]
		void Open_File_IsReportedAsFile(std::string call) {
			m_context.WriteFile("open-file.txt");
			auto file = m_context.GetFile("open-file.txt");

			auto result = m_context.Run({"syscall", call, file});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {} exists", file));
			result.Verify(
				!result.HasEvent(std::format("enumerate: {}/", file)) &&
					!result.HasEvent(std::format("read: {}/ exists", file)),
				"Verify the file is not reported as a directory");
		}

		// An opened directory is reported with a trailing separator however the
		// program spelled it. Opening it only says that it is there.
		// [[Theory]]
		// [[InlineData("open", "")]]
		// [[InlineData("open", "/")]]
		// [[InlineData("openat", "")]]
		// [[InlineData("openat", "/")]]
		// [[InlineData("openat2", "")]]
		// [[InlineData("openat2", "/")]]
		void Open_Directory_IsReportedAsDirectory(std::string call, std::string separator) {
			std::filesystem::create_directory(m_context.GetRoot() / "open-directory");
			auto directory = m_context.GetFile("open-directory");

			auto result = m_context.Run({"syscall", call, directory + separator});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {}/ exists", directory));
			result.Verify(
				!result.HasEvent(std::format("read: {} exists", directory)),
				"Verify the directory is not reported as a file");
			result.Verify(
				!result.HasEvent(std::format("enumerate: {}/", directory)),
				"Verify the directory is not reported as enumerated");
		}

		// Reading the entries of a directory is what makes them an input
		// [[Theory]]
		// [[InlineData("getdents")]]
		// [[InlineData("getdents64")]]
		void Enumerate_Directory_IsReportedAsEnumerated(std::string call) {
			std::filesystem::create_directory(m_context.GetRoot() / "list-directory");
			auto directory = m_context.GetFile("list-directory");

			auto result = m_context.Run({"syscall", call, directory});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {}/ exists", directory));
			result.VerifyEvent(std::format("enumerate: {}/", directory));
		}

		// [[Theory]]
		// [[InlineData("open")]]
		// [[InlineData("openat")]]
		// [[InlineData("openat2")]]
		void Open_MissingPath_IsReportedMissing(std::string call) {
			auto file = m_context.GetFile("open-missing.txt");

			auto result = m_context.Run({"syscall", call, file});

			result.VerifyExitCode(1);
			result.VerifyEvent(std::format("read: {} missing", file));
		}

		// A path under a file cannot exist
		// [[Fact]]
		void Open_PathUnderFile_IsReportedMissing() {
			m_context.WriteFile("open-under-file.txt");
			auto file = m_context.GetFile("open-under-file.txt") + "/child.txt";

			auto result = m_context.Run({"syscall", "openat", file});

			result.VerifyExitCode(1);
			result.VerifyEvent(std::format("read: {} missing", file));
		}

		// An open for writing that fails writes nothing and a missing file is not an
		// input of it
		// [[Fact]]
		void Open_MissingPathForWrite_IsNotReported() {
			auto file = m_context.GetFile("open-missing-write.txt");

			auto result = m_context.Run({"syscall", "openat-write", file});

			result.VerifyExitCode(1);
			result.VerifyNoEventContaining(file);
		}

		// An open that fails on a path that is there tells the operation that it is
		// there. A directory cannot be opened for writing.
		// [[Fact]]
		void Open_FailsOnDirectory_IsReportedAsExisting() {
			std::filesystem::create_directory(m_context.GetRoot() / "open-fails-directory");
			auto directory = m_context.GetFile("open-fails-directory");

			auto result = m_context.Run({"syscall", "openat-read-write", directory});

			result.VerifyExitCode(1);
			result.VerifyEvent(std::format("read: {}/ exists", directory));
			result.VerifyNoEventContaining("write: ");
			result.Verify(
				!result.HasEvent(std::format("read: {} missing", directory)),
				"Verify the directory is not reported as missing");
		}

		// A file cannot be opened as a directory
		// [[Fact]]
		void Open_FailsOnFileAsDirectory_IsReportedAsExisting() {
			m_context.WriteFile("open-fails-file.txt");
			auto file = m_context.GetFile("open-fails-file.txt");

			auto result = m_context.Run({"syscall", "openat-directory", file});

			result.VerifyExitCode(1);
			result.VerifyEvent(std::format("read: {} exists", file));
			result.Verify(
				!result.HasEvent(std::format("read: {} missing", file)),
				"Verify the file is not reported as missing");
		}

		// A file that is there cannot be created
		// [[Fact]]
		void Open_FailsToCreateExistingFile_IsReportedAsExisting() {
			m_context.WriteFile("open-fails-create.txt");
			auto file = m_context.GetFile("open-fails-create.txt");

			auto result = m_context.Run({"syscall", "openat-create-exclusive", file});

			result.VerifyExitCode(1);
			result.VerifyEvent(std::format("read: {} exists", file));
			result.VerifyNoEventContaining("write: ");
		}

		// A link that leads nowhere is missing, as it is when it is asked about
		// [[Fact]]
		void Open_FailsOnLinkLoop_IsReportedMissing() {
			auto link = m_context.GetFile("open-link-loop");
			std::filesystem::create_symlink(link, link);

			auto result = m_context.Run({"syscall", "openat", link});

			result.VerifyExitCode(1);
			result.VerifyEvent(std::format("read: {} missing", link));
		}

		// A file without a name is opened by the path of its directory. The directory
		// is there and is not written.
		// [[Fact]]
		void Open_UnnamedFile_DirectoryIsNotWritten() {
			std::filesystem::create_directory(m_context.GetRoot() / "open-unnamed");
			auto directory = m_context.GetFile("open-unnamed");

			auto result = m_context.Run({"syscall", "openat-unnamed", directory});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {}/ exists", directory));
			result.VerifyNoEventContaining("write: ");
		}

		// The name a file without a name is given later is an output
		// [[Fact]]
		void Open_UnnamedFile_ThenLinked_IsAnOutput() {
			std::filesystem::create_directory(m_context.GetRoot() / "open-unnamed-link");
			auto directory = m_context.GetFile("open-unnamed-link");
			auto file = directory + "/named.txt";

			auto result = m_context.Run({"syscall", "openat-unnamed-link", directory, file});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("write: {}", file));
		}

		// An enumeration is reported by the path the directory was opened by, the same path
		// as the open, and not by where a link on the way leads
		// [[Fact]]
		void Enumerate_DirectoryThroughLink_IsReportedByThePathOpened() {
			std::filesystem::create_directory(m_context.GetRoot() / "list-link-target");
			std::filesystem::create_directory_symlink(
				m_context.GetRoot() / "list-link-target", m_context.GetRoot() / "list-link");
			auto target = m_context.GetFile("list-link-target");
			auto link = m_context.GetFile("list-link");

			auto result = m_context.Run({"syscall", "getdents64", link});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {}/ exists", link));
			result.VerifyEvent(std::format("enumerate: {}/", link));
			result.Verify(
				!result.HasEvent(std::format("enumerate: {}/", target)),
				"Verify the directory is not enumerated by a second path");
		}

		// A file has no entries, the call fails and nothing is enumerated
		// [[Fact]]
		void Enumerate_File_IsNotReported() {
			m_context.WriteFile("list-file.txt");
			auto file = m_context.GetFile("list-file.txt");

			auto result = m_context.Run({"syscall", "getdents64-any", file});

			result.VerifyExitCode(1);
			result.VerifyEvent(std::format("read: {} exists", file));
			result.Verify(
				!result.HasEvent(std::format("enumerate: {}", file)) &&
					!result.HasEvent(std::format("enumerate: {}/", file)),
				"Verify the file is not reported as enumerated");
		}

		// A directory the operation made is its output, opening it afterwards does
		// not make it an input
		// [[Fact]]
		void Open_OwnDirectory_IsNotReportedAsRead() {
			auto directory = m_context.GetFile("open-own-directory");

			auto result = m_context.Run({"syscall", "mkdir-open", directory});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("write: {}/", directory));
			result.Verify(
				!result.HasEvent(std::format("read: {}/ exists", directory)),
				"Verify the directory is not reported as read");
		}

		// A directory the operation made and then enumerated is reported as both, what is
		// an input is left to the access tracker
		// [[Fact]]
		void Enumerate_OwnDirectory_IsReportedAsWrittenAndEnumerated() {
			auto directory = m_context.GetFile("list-own-directory");

			auto result = m_context.Run({"syscall", "mkdir-getdents64", directory});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("write: {}/", directory));
			result.VerifyEvent(std::format("enumerate: {}/", directory));
		}

		// A link to a directory is a directory wherever it is reported, and is removed
		// as the file it is
		// [[Fact]]
		void SymbolicLink_ToDirectory_IsReportedAsDirectory() {
			std::filesystem::create_directory(m_context.GetRoot() / "link-target-directory");
			auto directory = m_context.GetFile("link-target-directory");
			auto link = m_context.GetFile("link-to-directory");

			auto createResult = m_context.Run({"syscall", "symlinkat", directory, link});
			auto openResult = m_context.Run({"syscall", "openat", link});
			auto statResult = m_context.Run({"syscall", "stat", link});
			auto deleteResult = m_context.Run({"syscall", "unlink", link});

			createResult.VerifyExitCode(0);
			createResult.VerifyEvent(std::format("write: {}/", link));
			createResult.Verify(
				!createResult.HasEvent(std::format("write: {}", link)),
				"Verify the link is not reported as a file");
			openResult.VerifyExitCode(0);
			openResult.VerifyEvent(std::format("read: {}/ exists", link));
			statResult.VerifyExitCode(0);
			statResult.VerifyEvent(std::format("read: {}/ exists", link));
			deleteResult.VerifyExitCode(0);
			deleteResult.VerifyEvent(std::format("delete: {}", link));
		}

		// After an exchange both names are still there, each with what the other had
		// [[Fact]]
		void Rename_Exchange_BothNamesAreWritten() {
			m_context.WriteFile("exchange-first");
			std::filesystem::create_directory(m_context.GetRoot() / "exchange-second");
			auto first = m_context.GetFile("exchange-first");
			auto second = m_context.GetFile("exchange-second");

			auto result = m_context.Run({"syscall", "renameat2-exchange", first, second});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("write: {}/", first));
			result.VerifyEvent(std::format("write: {}", second));
			result.VerifyNoEventContaining("delete: ");
		}

		// [[Theory]]
		// [[InlineData("rename")]]
		// [[InlineData("renameat")]]
		// [[InlineData("renameat2")]]
		void Rename_File_IsReportedAsFile(std::string call) {
			m_context.WriteFile("rename-file-old.txt");
			auto oldFile = m_context.GetFile("rename-file-old.txt");
			auto newFile = m_context.GetFile("rename-file-new.txt");

			auto result = m_context.Run({"syscall", call, oldFile, newFile});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("delete: {}", oldFile));
			result.VerifyEvent(std::format("write: {}", newFile));
		}

		// [[Theory]]
		// [[InlineData("rename")]]
		// [[InlineData("renameat")]]
		// [[InlineData("renameat2")]]
		void Rename_Directory_IsReportedAsDirectory(std::string call) {
			auto oldName = std::format("{}-directory-old", call);
			auto newName = std::format("{}-directory-new", call);
			std::filesystem::create_directory(m_context.GetRoot() / oldName);
			auto oldDirectory = m_context.GetFile(oldName);
			auto newDirectory = m_context.GetFile(newName);

			auto result = m_context.Run({"syscall", call, oldDirectory, newDirectory});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("delete: {}/", oldDirectory));
			result.VerifyEvent(std::format("write: {}/", newDirectory));
			result.Verify(
				!result.HasEvent(std::format("write: {}", newDirectory)),
				"Verify the directory is not reported as a file");
		}

		// A delete is reported once, in the form of what the call removes
		// [[Theory]]
		// [[InlineData("unlink")]]
		// [[InlineData("unlinkat")]]
		void Delete_File_IsReportedAsFile(std::string call) {
			m_context.WriteFile("delete-file.txt");
			auto file = m_context.GetFile("delete-file.txt");

			auto result = m_context.Run({"syscall", call, file});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("delete: {}", file));
			result.Verify(
				!result.HasEvent(std::format("delete: {}/", file)),
				"Verify the file is not reported as a directory");
		}

		// [[Theory]]
		// [[InlineData("rmdir")]]
		// [[InlineData("unlinkat-directory")]]
		void Delete_Directory_IsReportedAsDirectory(std::string call) {
			std::filesystem::create_directory(m_context.GetRoot() / "delete-directory");
			auto directory = m_context.GetFile("delete-directory");

			auto result = m_context.Run({"syscall", call, directory});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("delete: {}/", directory));
			result.Verify(
				!result.HasEvent(std::format("delete: {}", directory)),
				"Verify the directory is not reported as a file");
		}

		// Changing the content or the write time of a file by its path changes what
		// the build compares, with no open to show for it.
		// [[Theory]]
		// [[InlineData("truncate")]]
		// [[InlineData("utime")]]
		// [[InlineData("utimes")]]
		// [[InlineData("utimensat")]]
		// [[InlineData("futimesat")]]
		void Change_File_IsReportedAsWrite(std::string call) {
			m_context.WriteFile("change-file.txt");
			auto file = m_context.GetFile("change-file.txt");

			auto result = m_context.Run({"syscall", call, file});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("write: {}", file));
			result.Verify(
				!result.HasEvent(std::format("write: {}/", file)),
				"Verify the file is not reported as a directory");
		}

		// [[Theory]]
		// [[InlineData("truncate")]]
		// [[InlineData("utime")]]
		// [[InlineData("utimes")]]
		// [[InlineData("utimensat")]]
		// [[InlineData("futimesat")]]
		void Change_MissingFile_IsNotReported(std::string call) {
			auto file = m_context.GetFile("change-missing.txt");

			auto result = m_context.Run({"syscall", call, file});

			result.VerifyExitCode(1);
			result.VerifyNoEventContaining(file);
		}

		// The write time of a directory is set by its path as well
		// [[Fact]]
		void Change_Directory_IsReportedAsDirectory() {
			std::filesystem::create_directory(m_context.GetRoot() / "change-directory");
			auto directory = m_context.GetFile("change-directory");

			auto result = m_context.Run({"syscall", "utimensat", directory});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("write: {}/", directory));
			result.Verify(
				!result.HasEvent(std::format("write: {}", directory)),
				"Verify the directory is not reported as a file");
		}

		// Without a path utimensat sets the times of an open file, as futimens does.
		// Calls on a file descriptor are not traced, so the file stays an input only.
		// [[Fact]]
		void Change_OpenFile_IsNotReported() {
			m_context.WriteFile("change-open-file.txt");
			auto file = m_context.GetFile("change-open-file.txt");

			auto result = m_context.Run({"syscall", "utimensat-descriptor", file});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {} exists", file));
			result.VerifyNoEventContaining("write: ");
		}

		// A pipe or a socket with a name is a file the operation made, with no open
		// to show for it.
		// [[Theory]]
		// [[InlineData("mknod")]]
		// [[InlineData("mknodat")]]
		// [[InlineData("bind")]]
		void Create_Node_IsReportedAsWrite(std::string call) {
			auto name = std::format("create-{}", call);
			auto file = m_context.GetFile(name);

			auto result = m_context.Run({"syscall", call, file});

			result.VerifyExitCode(0);
			result.Verify(m_context.Exists(name), "Verify the file is created");
			result.VerifyEvent(std::format("write: {}", file));
		}

		// [[Theory]]
		// [[InlineData("mknod")]]
		// [[InlineData("mknodat")]]
		// [[InlineData("bind")]]
		void Create_ExistingFile_IsNotReported(std::string call) {
			m_context.WriteFile("create-existing.txt");
			auto file = m_context.GetFile("create-existing.txt");

			auto result = m_context.Run({"syscall", call, file});

			result.VerifyExitCode(1);
			result.VerifyNoEventContaining(file);
		}

		// Only a unix socket with a path makes a file
		// [[Theory]]
		// [[InlineData("bind-abstract")]]
		// [[InlineData("bind-internet")]]
		void Create_SocketWithoutFile_IsNotReported(std::string call) {
			auto name = std::format("create-{}", call);
			auto file = m_context.GetFile(name);

			auto result = m_context.Run({"syscall", call, file});

			result.VerifyExitCode(0);
			result.Verify(!m_context.Exists(name), "Verify no file is created");
			result.VerifyNoEventContaining("write: ");
		}

		// The .NET runtime makes its diagnostic socket and debugger pipes this way and
		// removes them again. The delete has to follow a write of the same path, or
		// the build sees the operation delete a file it did not make.
		// [[Theory]]
		// [[InlineData("mknod-unlink")]]
		// [[InlineData("bind-unlink")]]
		void Create_ThenDelete_IsWrittenThenDeleted(std::string call) {
			auto name = std::format("create-{}", call);
			auto file = m_context.GetFile(name);

			auto result = m_context.Run({"syscall", call, file});

			result.VerifyExitCode(0);
			result.Verify(!m_context.Exists(name), "Verify the file is deleted");
			auto write = std::find(
				result.Events.begin(), result.Events.end(), std::format("write: {}", file));
			auto remove = std::find(write, result.Events.end(), std::format("delete: {}", file));
			result.Verify(remove != result.Events.end(), "Verify a write and then a delete");
		}

		// [[Fact]]
		void SystemCall_LinkCalls_AreReported() {
			m_context.WriteFile("syscall-link-source.txt");
			auto source = m_context.GetFile("syscall-link-source.txt");
			auto hardLink = m_context.GetFile("syscall-hard-link.txt");
			auto symbolicLink = m_context.GetFile("syscall-symbolic-link");

			auto linkResult = m_context.Run({"syscall", "linkat", source, hardLink});
			auto symlinkResult = m_context.Run({"syscall", "symlinkat", source, symbolicLink});
			auto readResult = m_context.Run({"syscall", "readlinkat", symbolicLink});

			linkResult.VerifyExitCode(0);
			linkResult.VerifyEvent(std::format("write: {}", hardLink));
			linkResult.VerifyEvent(std::format("read: {} exists", source));
			symlinkResult.VerifyExitCode(0);
			symlinkResult.VerifyEvent(std::format("write: {}", symbolicLink));
			readResult.VerifyExitCode(0);
			readResult.VerifyEvent(std::format("read: {} exists", symbolicLink));
		}

		// After exec from a secondary thread the old main thread reports its exit
		// before the new program takes over its id. The process must still count as
		// running, so it is ended and reported like any other left behind.
		// Linux only: Windows has no exec that replaces a running program.
		// [[Fact]]
		void LeftBehind_ExecFromThread_IsEndedAndReported() {
			auto result = m_context.Run({"leave-behind-thread-exec"});

			result.VerifyExitCode(0);
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
			TestContext::VerifyNotRunning(processIds);
			result.VerifyLogContaining("1 process(es) of the operation had not exited");
			Platform::VerifyNothingAttached();
		}

	private:
		const TestContext &m_context;
	};

	TestState RunLinuxProcessTests(const TestContext &context) {
		auto className = "LinuxProcessTests";
		auto testClass = std::make_shared<LinuxProcessTests>(context);
		TestState state = {0, 0};
		state += RunMonitorTest(className, "BadPointers_AreNotAnError", [&]() {
			testClass->BadPointers_AreNotAnError();
		});
		state += RunMonitorTest(
			className, "Access_IsReported", [&]() { testClass->Access_IsReported(); });
		state += RunMonitorTest(
			className, "ReadLink_IsReported", [&]() { testClass->ReadLink_IsReported(); });
		state += RunMonitorTest(className, "ReadLink_SymbolicLink_IsReported", [&]() {
			testClass->ReadLink_SymbolicLink_IsReported();
		});
		state += RunMonitorTest(
			className, "Exists_ThenCreateDirectory_MissingKeepsTheNameAskedFor", [&]() {
				testClass->Exists_ThenCreateDirectory_MissingKeepsTheNameAskedFor();
			});
		state += RunMonitorTest(className, "Exists_Directory_IsReportedAsDirectory", [&]() {
			testClass->Exists_Directory_IsReportedAsDirectory();
		});
		state += RunMonitorTest(className, "Exists_OwnOutput_IsNotAnInput", [&]() {
			testClass->Exists_OwnOutput_IsNotAnInput();
		});
		state += RunMonitorTest(className, "Exists_OwnHardLink_IsNotAnInput", [&]() {
			testClass->Exists_OwnHardLink_IsNotAnInput();
		});
		state += RunMonitorTest(className, "Exists_OwnSymbolicLink_IsNotAnInput", [&]() {
			testClass->Exists_OwnSymbolicLink_IsNotAnInput();
		});
		state += RunMonitorTest(className, "Exists_ThenWrite_IsAnOutput", [&]() {
			testClass->Exists_ThenWrite_IsAnOutput();
		});
		state += RunMonitorTest(className, "Exists_UnreadablePath_FailsOperation", [&]() {
			testClass->Exists_UnreadablePath_FailsOperation();
		});
		state += RunMonitorTest(className, "SystemCall_File_IsReported", [&]() {
			testClass->SystemCall_File_IsReported();
		});
		state += RunMonitorTest(className, "SystemCall_Directory_IsReportedAsDirectory", [&]() {
			testClass->SystemCall_Directory_IsReportedAsDirectory();
		});
		state += RunMonitorTest(className, "Open_File_IsReportedAsFile(\"open\")", [&]() {
			testClass->Open_File_IsReportedAsFile("open");
		});
		state += RunMonitorTest(className, "Open_File_IsReportedAsFile(\"openat\")", [&]() {
			testClass->Open_File_IsReportedAsFile("openat");
		});
		state += RunMonitorTest(className, "Open_File_IsReportedAsFile(\"openat2\")", [&]() {
			testClass->Open_File_IsReportedAsFile("openat2");
		});
		state += RunMonitorTest(
			className, "Open_Directory_IsReportedAsDirectory(\"open\", \"\")", [&]() {
				testClass->Open_Directory_IsReportedAsDirectory("open", "");
			});
		state += RunMonitorTest(
			className, "Open_Directory_IsReportedAsDirectory(\"open\", \"/\")", [&]() {
				testClass->Open_Directory_IsReportedAsDirectory("open", "/");
			});
		state += RunMonitorTest(
			className, "Open_Directory_IsReportedAsDirectory(\"openat\", \"\")", [&]() {
				testClass->Open_Directory_IsReportedAsDirectory("openat", "");
			});
		state += RunMonitorTest(
			className, "Open_Directory_IsReportedAsDirectory(\"openat\", \"/\")", [&]() {
				testClass->Open_Directory_IsReportedAsDirectory("openat", "/");
			});
		state += RunMonitorTest(
			className, "Open_Directory_IsReportedAsDirectory(\"openat2\", \"\")", [&]() {
				testClass->Open_Directory_IsReportedAsDirectory("openat2", "");
			});
		state += RunMonitorTest(
			className, "Open_Directory_IsReportedAsDirectory(\"openat2\", \"/\")", [&]() {
				testClass->Open_Directory_IsReportedAsDirectory("openat2", "/");
			});
		state += RunMonitorTest(className, "Open_MissingPath_IsReportedMissing(\"open\")", [&]() {
			testClass->Open_MissingPath_IsReportedMissing("open");
		});
		state += RunMonitorTest(className, "Open_MissingPath_IsReportedMissing(\"openat\")", [&]() {
			testClass->Open_MissingPath_IsReportedMissing("openat");
		});
		state +=
			RunMonitorTest(className, "Open_MissingPath_IsReportedMissing(\"openat2\")", [&]() {
				testClass->Open_MissingPath_IsReportedMissing("openat2");
			});
		state += RunMonitorTest(className, "Open_PathUnderFile_IsReportedMissing", [&]() {
			testClass->Open_PathUnderFile_IsReportedMissing();
		});
		state += RunMonitorTest(className, "Open_MissingPathForWrite_IsNotReported", [&]() {
			testClass->Open_MissingPathForWrite_IsNotReported();
		});
		state += RunMonitorTest(className, "Open_FailsOnDirectory_IsReportedAsExisting", [&]() {
			testClass->Open_FailsOnDirectory_IsReportedAsExisting();
		});
		state +=
			RunMonitorTest(className, "Open_FailsOnFileAsDirectory_IsReportedAsExisting", [&]() {
				testClass->Open_FailsOnFileAsDirectory_IsReportedAsExisting();
			});
		state +=
			RunMonitorTest(className, "Open_FailsToCreateExistingFile_IsReportedAsExisting", [&]() {
				testClass->Open_FailsToCreateExistingFile_IsReportedAsExisting();
			});
		state += RunMonitorTest(className, "Open_FailsOnLinkLoop_IsReportedMissing", [&]() {
			testClass->Open_FailsOnLinkLoop_IsReportedMissing();
		});
		state += RunMonitorTest(className, "Open_UnnamedFile_DirectoryIsNotWritten", [&]() {
			testClass->Open_UnnamedFile_DirectoryIsNotWritten();
		});
		state += RunMonitorTest(className, "Open_UnnamedFile_ThenLinked_IsAnOutput", [&]() {
			testClass->Open_UnnamedFile_ThenLinked_IsAnOutput();
		});
		state += RunMonitorTest(className, "Open_OwnDirectory_IsNotReportedAsRead", [&]() {
			testClass->Open_OwnDirectory_IsNotReportedAsRead();
		});
		state += RunMonitorTest(
			className, "Enumerate_Directory_IsReportedAsEnumerated(\"getdents\")", [&]() {
				testClass->Enumerate_Directory_IsReportedAsEnumerated("getdents");
			});
		state += RunMonitorTest(
			className, "Enumerate_Directory_IsReportedAsEnumerated(\"getdents64\")", [&]() {
				testClass->Enumerate_Directory_IsReportedAsEnumerated("getdents64");
			});
		state += RunMonitorTest(
			className, "Enumerate_DirectoryThroughLink_IsReportedByThePathOpened", [&]() {
				testClass->Enumerate_DirectoryThroughLink_IsReportedByThePathOpened();
			});
		state += RunMonitorTest(className, "Enumerate_File_IsNotReported", [&]() {
			testClass->Enumerate_File_IsNotReported();
		});
		state += RunMonitorTest(
			className, "Enumerate_OwnDirectory_IsReportedAsWrittenAndEnumerated", [&]() {
				testClass->Enumerate_OwnDirectory_IsReportedAsWrittenAndEnumerated();
			});
		state += RunMonitorTest(className, "SymbolicLink_ToDirectory_IsReportedAsDirectory", [&]() {
			testClass->SymbolicLink_ToDirectory_IsReportedAsDirectory();
		});
		state += RunMonitorTest(className, "Rename_Exchange_BothNamesAreWritten", [&]() {
			testClass->Rename_Exchange_BothNamesAreWritten();
		});
		state += RunMonitorTest(className, "Rename_File_IsReportedAsFile(\"rename\")", [&]() {
			testClass->Rename_File_IsReportedAsFile("rename");
		});
		state += RunMonitorTest(className, "Rename_File_IsReportedAsFile(\"renameat\")", [&]() {
			testClass->Rename_File_IsReportedAsFile("renameat");
		});
		state += RunMonitorTest(className, "Rename_File_IsReportedAsFile(\"renameat2\")", [&]() {
			testClass->Rename_File_IsReportedAsFile("renameat2");
		});
		state +=
			RunMonitorTest(className, "Rename_Directory_IsReportedAsDirectory(\"rename\")", [&]() {
				testClass->Rename_Directory_IsReportedAsDirectory("rename");
			});
		state += RunMonitorTest(
			className, "Rename_Directory_IsReportedAsDirectory(\"renameat\")", [&]() {
				testClass->Rename_Directory_IsReportedAsDirectory("renameat");
			});
		state += RunMonitorTest(
			className, "Rename_Directory_IsReportedAsDirectory(\"renameat2\")", [&]() {
				testClass->Rename_Directory_IsReportedAsDirectory("renameat2");
			});
		state += RunMonitorTest(className, "Delete_File_IsReportedAsFile(\"unlink\")", [&]() {
			testClass->Delete_File_IsReportedAsFile("unlink");
		});
		state += RunMonitorTest(className, "Delete_File_IsReportedAsFile(\"unlinkat\")", [&]() {
			testClass->Delete_File_IsReportedAsFile("unlinkat");
		});
		state +=
			RunMonitorTest(className, "Delete_Directory_IsReportedAsDirectory(\"rmdir\")", [&]() {
				testClass->Delete_Directory_IsReportedAsDirectory("rmdir");
			});
		state += RunMonitorTest(
			className, "Delete_Directory_IsReportedAsDirectory(\"unlinkat-directory\")", [&]() {
				testClass->Delete_Directory_IsReportedAsDirectory("unlinkat-directory");
			});
		state += RunMonitorTest(className, "Change_File_IsReportedAsWrite(\"truncate\")", [&]() {
			testClass->Change_File_IsReportedAsWrite("truncate");
		});
		state += RunMonitorTest(className, "Change_File_IsReportedAsWrite(\"utime\")", [&]() {
			testClass->Change_File_IsReportedAsWrite("utime");
		});
		state += RunMonitorTest(className, "Change_File_IsReportedAsWrite(\"utimes\")", [&]() {
			testClass->Change_File_IsReportedAsWrite("utimes");
		});
		state += RunMonitorTest(className, "Change_File_IsReportedAsWrite(\"utimensat\")", [&]() {
			testClass->Change_File_IsReportedAsWrite("utimensat");
		});
		state += RunMonitorTest(className, "Change_File_IsReportedAsWrite(\"futimesat\")", [&]() {
			testClass->Change_File_IsReportedAsWrite("futimesat");
		});
		state += RunMonitorTest(className, "Change_MissingFile_IsNotReported(\"truncate\")", [&]() {
			testClass->Change_MissingFile_IsNotReported("truncate");
		});
		state += RunMonitorTest(className, "Change_MissingFile_IsNotReported(\"utime\")", [&]() {
			testClass->Change_MissingFile_IsNotReported("utime");
		});
		state += RunMonitorTest(className, "Change_MissingFile_IsNotReported(\"utimes\")", [&]() {
			testClass->Change_MissingFile_IsNotReported("utimes");
		});
		state +=
			RunMonitorTest(className, "Change_MissingFile_IsNotReported(\"utimensat\")", [&]() {
				testClass->Change_MissingFile_IsNotReported("utimensat");
			});
		state +=
			RunMonitorTest(className, "Change_MissingFile_IsNotReported(\"futimesat\")", [&]() {
				testClass->Change_MissingFile_IsNotReported("futimesat");
			});
		state += RunMonitorTest(className, "Change_Directory_IsReportedAsDirectory", [&]() {
			testClass->Change_Directory_IsReportedAsDirectory();
		});
		state += RunMonitorTest(className, "Change_OpenFile_IsNotReported", [&]() {
			testClass->Change_OpenFile_IsNotReported();
		});
		state += RunMonitorTest(className, "Create_Node_IsReportedAsWrite(\"mknod\")", [&]() {
			testClass->Create_Node_IsReportedAsWrite("mknod");
		});
		state += RunMonitorTest(className, "Create_Node_IsReportedAsWrite(\"mknodat\")", [&]() {
			testClass->Create_Node_IsReportedAsWrite("mknodat");
		});
		state += RunMonitorTest(className, "Create_Node_IsReportedAsWrite(\"bind\")", [&]() {
			testClass->Create_Node_IsReportedAsWrite("bind");
		});
		state += RunMonitorTest(className, "Create_ExistingFile_IsNotReported(\"mknod\")", [&]() {
			testClass->Create_ExistingFile_IsNotReported("mknod");
		});
		state += RunMonitorTest(className, "Create_ExistingFile_IsNotReported(\"mknodat\")", [&]() {
			testClass->Create_ExistingFile_IsNotReported("mknodat");
		});
		state += RunMonitorTest(className, "Create_ExistingFile_IsNotReported(\"bind\")", [&]() {
			testClass->Create_ExistingFile_IsNotReported("bind");
		});
		state += RunMonitorTest(
			className, "Create_SocketWithoutFile_IsNotReported(\"bind-abstract\")", [&]() {
				testClass->Create_SocketWithoutFile_IsNotReported("bind-abstract");
			});
		state += RunMonitorTest(
			className, "Create_SocketWithoutFile_IsNotReported(\"bind-internet\")", [&]() {
				testClass->Create_SocketWithoutFile_IsNotReported("bind-internet");
			});
		state += RunMonitorTest(
			className, "Create_ThenDelete_IsWrittenThenDeleted(\"mknod-unlink\")", [&]() {
				testClass->Create_ThenDelete_IsWrittenThenDeleted("mknod-unlink");
			});
		state += RunMonitorTest(
			className, "Create_ThenDelete_IsWrittenThenDeleted(\"bind-unlink\")", [&]() {
				testClass->Create_ThenDelete_IsWrittenThenDeleted("bind-unlink");
			});
		state += RunMonitorTest(className, "SystemCall_LinkCalls_AreReported", [&]() {
			testClass->SystemCall_LinkCalls_AreReported();
		});
		state += RunMonitorTest(className, "LeftBehind_ExecFromThread_IsEndedAndReported", [&]() {
			testClass->LeftBehind_ExecFromThread_IsEndedAndReported();
		});
		return state;
	}
}
