// <copyright file="windows-actions.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once

// What the test program can do on Windows only, or does in its own way there
namespace Monitor::TestTarget {
	/// <summary>
	/// How to open a file, from words separated by commas. An existing file is
	/// opened unless a word says otherwise.
	/// </summary>
	struct OpenOptions {
		DWORD Access = 0;
		DWORD Disposition = OPEN_EXISTING;
		DWORD Flags = 0;
		bool IsKnown = true;

		explicit OpenOptions(std::string_view words) {
			while (!words.empty()) {
				auto end = words.find(',');
				auto word = words.substr(0, end);
				words = end == std::string_view::npos ? "" : words.substr(end + 1);
				if (word == "read")
					Access |= GENERIC_READ;
				else if (word == "write")
					Access |= GENERIC_WRITE;
				else if (word == "delete")
					Access |= DELETE;
				else if (word == "create")
					Disposition = CREATE_ALWAYS;
				else if (word == "backup")
					Flags |= FILE_FLAG_BACKUP_SEMANTICS;
				else if (word == "link")
					Flags |= FILE_FLAG_OPEN_REPARSE_POINT;
				else if (word == "delete-on-close")
					Flags |= FILE_FLAG_DELETE_ON_CLOSE;
				else
					IsKnown = false;
			}
		}
	};

	/// <summary>
	/// A transaction for the calls that need one. The functions are looked up, so
	/// the program does not depend on the library when it starts.
	/// </summary>
	HANDLE OpenTransaction() {
		using CreateFunction =
			HANDLE(WINAPI *)(LPSECURITY_ATTRIBUTES, LPGUID, DWORD, DWORD, DWORD, DWORD, LPWSTR);
		auto result = INVALID_HANDLE_VALUE;
		auto library = LoadLibraryA("ktmw32.dll");
		if (library != nullptr) {
			auto create = (CreateFunction)GetProcAddress(library, "CreateTransaction");
			if (create != nullptr)
				result = create(nullptr, nullptr, 0, 0, 0, 0, nullptr);
		}

		return result;
	}

	/// <summary>
	/// Make one Windows call directly, the C++ runtime only uses some of them and
	/// picks which. The second argument is another path, or how to open the file.
	/// Prints the error code that the call left, which a successful open sets too.
	/// </summary>
	export int WindowsCall(std::string_view call, const char *path, const char *second) {
		auto widePathValue = std::filesystem::path(path).wstring();
		auto wideSecondValue = std::filesystem::path(second).wstring();
		auto widePath = widePathValue.c_str();
		auto wideSecond = wideSecondValue.c_str();
		const DWORD Share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
		// COPY_FILE_DIRECTORY, which not every version of the SDK has
		const DWORD CopyDirectory = 0x80;

		auto isOpen = call.starts_with("CreateFile");
		auto options = OpenOptions(isOpen ? second : "");
		if (!options.IsKnown)
			return Fail("unknown way to open a file");

		// The transaction is never committed, the monitor reports the call itself
		HANDLE transaction = nullptr;
		if (call.find("Transacted") != std::string_view::npos) {
			transaction = OpenTransaction();
			if (transaction == INVALID_HANDLE_VALUE)
				return Fail("CreateTransaction failed");
		}

		WIN32_FILE_ATTRIBUTE_DATA attributes;
		HANDLE file = INVALID_HANDLE_VALUE;
		auto result = false;
		SetLastError(ERROR_SUCCESS);
		if (call == "CreateDirectoryA")
			result = CreateDirectoryA(path, nullptr);
		else if (call == "CreateDirectoryW")
			result = CreateDirectoryW(widePath, nullptr);
		else if (call == "CreateDirectoryExA")
			result = CreateDirectoryExA(second, path, nullptr);
		else if (call == "CreateDirectoryExW")
			result = CreateDirectoryExW(wideSecond, widePath, nullptr);
		else if (call == "CreateDirectoryTransactedA")
			result = CreateDirectoryTransactedA(nullptr, path, nullptr, transaction);
		else if (call == "CreateDirectoryTransactedW")
			result = CreateDirectoryTransactedW(nullptr, widePath, nullptr, transaction);
		else if (call == "DeleteFileA")
			result = DeleteFileA(path);
		else if (call == "DeleteFileW")
			result = DeleteFileW(widePath);
		else if (call == "DeleteFileTransactedA")
			result = DeleteFileTransactedA(path, transaction);
		else if (call == "DeleteFileTransactedW")
			result = DeleteFileTransactedW(widePath, transaction);
		else if (call == "CopyFileA")
			result = CopyFileA(path, second, FALSE);
		else if (call == "CopyFileW")
			result = CopyFileW(widePath, wideSecond, FALSE);
		else if (call == "CopyFileW-new")
			result = CopyFileW(widePath, wideSecond, TRUE);
		else if (call == "CopyFile2")
			result = SUCCEEDED(CopyFile2(widePath, wideSecond, nullptr));
		else if (call == "CopyFileExA")
			result = CopyFileExA(path, second, nullptr, nullptr, nullptr, 0);
		else if (call == "CopyFileTransactedA")
			result = CopyFileTransactedA(path, second, nullptr, nullptr, nullptr, 0, transaction);
		else if (call == "CopyFileTransactedW")
			result = CopyFileTransactedW(
				widePath, wideSecond, nullptr, nullptr, nullptr, 0, transaction);
		else if (call == "CopyFileExW")
			result = CopyFileExW(widePath, wideSecond, nullptr, nullptr, nullptr, 0);
		else if (call == "CopyFileExW-directory")
			result = CopyFileExW(widePath, wideSecond, nullptr, nullptr, nullptr, CopyDirectory);
		else if (call == "MoveFileA")
			result = MoveFileA(path, second);
		else if (call == "MoveFileW")
			result = MoveFileW(widePath, wideSecond);
		else if (call == "MoveFileExA")
			result = MoveFileExA(path, second, 0);
		else if (call == "MoveFileTransactedA")
			result = MoveFileTransactedA(path, second, nullptr, nullptr, 0, transaction);
		else if (call == "MoveFileTransactedW")
			result = MoveFileTransactedW(widePath, wideSecond, nullptr, nullptr, 0, transaction);
		else if (call == "MoveFileWithProgressA")
			result = MoveFileWithProgressA(path, second, nullptr, nullptr, 0);
		else if (call == "MoveFileWithProgressW")
			result = MoveFileWithProgressW(widePath, wideSecond, nullptr, nullptr, 0);
		else if (call == "MoveFileExW")
			result = MoveFileExW(widePath, wideSecond, 0);
		else if (call == "SetFileAttributesW")
			result = SetFileAttributesW(widePath, FILE_ATTRIBUTE_NORMAL);
		else if (call == "GetFileAttributesA")
			result = GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
		else if (call == "GetFileAttributesW")
			result = GetFileAttributesW(widePath) != INVALID_FILE_ATTRIBUTES;
		else if (call == "GetFileAttributesExA")
			result = GetFileAttributesExA(path, GetFileExInfoStandard, &attributes);
		else if (call == "GetFileAttributesExW")
			result = GetFileAttributesExW(widePath, GetFileExInfoStandard, &attributes);
		else if (call == "GetFileAttributesTransactedA")
			result = GetFileAttributesTransactedA(
				path, GetFileExInfoStandard, &attributes, transaction);
		else if (call == "GetFileAttributesTransactedW")
			result = GetFileAttributesTransactedW(
				widePath, GetFileExInfoStandard, &attributes, transaction);
		else if (call == "CreateFileA")
			file = CreateFileA(
				path, options.Access, Share, nullptr, options.Disposition, options.Flags, nullptr);
		else if (call == "CreateFileW")
			file = CreateFileW(
				widePath,
				options.Access,
				Share,
				nullptr,
				options.Disposition,
				options.Flags,
				nullptr);
		else if (call == "CreateFile2") {
			CREATEFILE2_EXTENDED_PARAMETERS parameters = {};
			parameters.dwSize = sizeof(parameters);
			parameters.dwFileAttributes = FILE_ATTRIBUTE_NORMAL;
			parameters.dwFileFlags = options.Flags;
			file = CreateFile2(widePath, options.Access, Share, options.Disposition, &parameters);
		} else if (call == "CreateFileTransactedA")
			file = CreateFileTransactedA(
				path,
				options.Access,
				Share,
				nullptr,
				options.Disposition,
				options.Flags,
				nullptr,
				transaction,
				nullptr,
				nullptr);
		else if (call == "CreateFileTransactedW")
			file = CreateFileTransactedW(
				widePath,
				options.Access,
				Share,
				nullptr,
				options.Disposition,
				options.Flags,
				nullptr,
				transaction,
				nullptr,
				nullptr);
		else
			return Fail("unknown Windows call");

		auto error = GetLastError();
		if (file != INVALID_HANDLE_VALUE)
			result = CloseHandle(file);

		std::cout << error << std::flush;
		return result ? 0 : 1;
	}

	/// <summary>
	/// Start processes that are still running when this one ends, and print their ids
	/// </summary>
	export int LeaveBehind(int count) {
		// Not the working directory of the operation: a directory cannot be removed
		// while it is the working directory of a process
		char systemDirectory[MAX_PATH];
		if (GetSystemDirectoryA(systemDirectory, MAX_PATH) == 0)
			return Fail("GetSystemDirectory failed");

		for (int i = 0; i < count; i++) {
			auto command = "\"" + GetSelf() + "\" wait-forever";
			STARTUPINFOA startup = {};
			startup.cb = sizeof(startup);
			PROCESS_INFORMATION process = {};

			// No handle is inherited: a process that holds the output pipes is waited for
			if (!CreateProcessA(
					nullptr,
					command.data(),
					nullptr,
					nullptr,
					FALSE,
					DETACHED_PROCESS,
					nullptr,
					systemDirectory,
					&startup,
					&process))
				return Fail("CreateProcess failed");
			std::cout << process.dwProcessId << std::endl;
			CloseHandle(process.hThread);
			CloseHandle(process.hProcess);
		}

		return 0;
	}

	/// <summary>
	/// Children that have ended by themselves when this process ends
	/// </summary>
	export int ChildrenExitEarly() {
		const int Count = 8;
		HANDLE children[Count];
		for (int i = 0; i < Count; i++) {
			auto command = "\"" + GetSelf() + "\" exit 0";
			STARTUPINFOA startup = {};
			startup.cb = sizeof(startup);
			PROCESS_INFORMATION process = {};
			if (!CreateProcessA(
					nullptr,
					command.data(),
					nullptr,
					nullptr,
					FALSE,
					0,
					nullptr,
					nullptr,
					&startup,
					&process))
				return Fail("CreateProcess failed");
			CloseHandle(process.hThread);
			children[i] = process.hProcess;
		}

		auto waitResult = WaitForMultipleObjects(Count, children, TRUE, INFINITE);
		for (auto child : children)
			CloseHandle(child);
		if (waitResult == WAIT_FAILED)
			return Fail("WaitForMultipleObjects failed");
		return 0;
	}

	/// <summary>
	/// Write the file and end without telling the monitor
	/// </summary>
	export int WriteThenTerminate(const char *path) {
		auto result = WriteFile(path);
		TerminateProcess(GetCurrentProcess(), (UINT)result);
		return result;
	}

	/// <summary>
	/// Write this many bytes to the standard output
	/// </summary>
	export int WriteOutput(int size) {
		std::cout << std::string(size, 'x') << std::flush;
		return std::cout.good() ? 0 : Fail("writing the output failed");
	}

	/// <summary>
	/// Ask for a file over and over until a child has written more than fits in the pipe of
	/// the standard output. Fails when the child cannot finish.
	/// </summary>
	export int OutputWhileBusy(const char *path) {
		auto command = std::format("\"{}\" write-output 100000", GetSelf());
		STARTUPINFOA startup = {};
		startup.cb = sizeof(startup);
		PROCESS_INFORMATION process = {};
		if (!CreateProcessA(
				nullptr,
				command.data(),
				nullptr,
				nullptr,
				TRUE,
				0,
				nullptr,
				nullptr,
				&startup,
				&process))
			return Fail("CreateProcess failed");

		const ULONGLONG GiveUpMilliseconds = 10000;
		auto start = GetTickCount64();
		auto isEnded = false;
		while (!isEnded && GetTickCount64() - start < GiveUpMilliseconds) {
			GetFileAttributesA(path);
			isEnded = WaitForSingleObject(process.hProcess, 10) == WAIT_OBJECT_0;
		}

		DWORD exitCode = 0;
		if (!isEnded)
			TerminateProcess(process.hProcess, 1);
		GetExitCodeProcess(process.hProcess, &exitCode);
		CloseHandle(process.hThread);
		CloseHandle(process.hProcess);
		return isEnded ? static_cast<int>(exitCode) : Fail("the output of the child was not read");
	}

	/// <summary>
	/// Connect to the monitor in the process with this id and send it a message that is
	/// only a number. Then end with the exit code.
	/// </summary>
	int SendToMonitor(
		const std::string &monitorProcessId, uint32_t type, uint32_t value, int exitCode) {
		// The name ends with a number that only the monitor knows
		auto prefix = std::format("monitor.{}.", monitorProcessId);
		auto name = std::string();
		WIN32_FIND_DATAA entry;
		auto search = FindFirstFileA("\\\\.\\pipe\\*", &entry);
		auto isFound = search != INVALID_HANDLE_VALUE;
		while (isFound && name.empty()) {
			if (std::string_view(entry.cFileName).starts_with(prefix))
				name = std::format("\\\\.\\pipe\\{}", entry.cFileName);
			isFound = FindNextFileA(search, &entry);
		}
		FindClose(search);
		if (name.empty())
			return Fail("the pipe of the monitor was not found");

		if (!WaitNamedPipeA(name.c_str(), 1000))
			return Fail("WaitNamedPipe failed");
		auto pipe = CreateFileA(name.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
		if (pipe == INVALID_HANDLE_VALUE)
			return Fail("opening the pipe failed");

		// The type, the size of the content and the content
		uint32_t message[] = {type, sizeof(value), value};
		DWORD countWritten = 0;
		auto isWritten = ::WriteFile(pipe, message, sizeof(message), &countWritten, nullptr);
		CloseHandle(pipe);
		return isWritten ? exitCode : Fail("writing to the pipe failed");
	}

	/// <summary>
	/// Send the first part of a message and never the rest, MessageType::Part
	/// </summary>
	export int SendPart(const std::string &monitorProcessId, int exitCode) {
		return SendToMonitor(monitorProcessId, 4, 0, exitCode);
	}

	/// <summary>
	/// Say that a message could not be sent, MessageType::Shutdown
	/// </summary>
	export int SendFailure(const std::string &monitorProcessId, int exitCode) {
		return SendToMonitor(monitorProcessId, 1, 1, exitCode);
	}

	/// <summary>
	/// Start a child with a dll that does nothing in the place of the one of the monitor, so
	/// it runs and never connects. Then end with the exit code.
	/// </summary>
	export int ChildNotMonitored(int exitCode) {
		auto client = GetModuleHandleA("monitor-client.64.dll");
		if (client == nullptr)
			client = GetModuleHandleA("monitor-client.32.dll");
		char clientPath[MAX_PATH];
		char systemDirectory[MAX_PATH];
		if (client == nullptr || GetModuleFileNameA(client, clientPath, MAX_PATH) == 0 ||
			GetSystemDirectoryA(systemDirectory, MAX_PATH) == 0)
			return Fail("the dll of the monitor was not found");

		// A dll that is in use can be renamed
		auto original = std::string(clientPath) + ".original";
		auto replacement = std::string(systemDirectory) + "\\version.dll";
		if (!MoveFileA(clientPath, original.c_str()))
			return Fail("renaming the dll of the monitor failed");
		auto isReplaced = CopyFileA(replacement.c_str(), clientPath, TRUE);
		auto result = isReplaced ? RunSelf("exit", "0") : Fail("replacing the dll failed");
		::DeleteFileA(clientPath);
		if (!MoveFileA(original.c_str(), clientPath))
			result = Fail("restoring the dll of the monitor failed");
		return result == 0 ? exitCode : result;
	}

	/// <summary>
	/// Children that run one after the other
	/// </summary>
	export int ChildrenInTurn(int count) {
		auto result = 0;
		for (int i = 0; i < count && result == 0; i++)
			result = RunSelf("exit", "0");
		return result;
	}

	/// <summary>
	/// Start children that only go on once all of them run their own code, so all of
	/// them are there at the same time. Each then writes a file, the path with its number
	/// added. Fails when a child ends before that.
	/// </summary>
	export int ChildrenTogether(int count, const std::string &path) {
		// Not the working directory of the operation, see LeaveBehind: the monitor ends the
		// children when there are too many
		char systemDirectory[MAX_PATH];
		if (GetSystemDirectoryA(systemDirectory, MAX_PATH) == 0)
			return Fail("GetSystemDirectory failed");

		auto name = std::format("monitor-test-target-{}", GetCurrentProcessId());
		auto ready = CreateSemaphoreA(nullptr, 0, count, (name + "-ready").c_str());
		auto go = CreateEventA(nullptr, TRUE, FALSE, (name + "-go").c_str());
		if (ready == nullptr || go == nullptr)
			return Fail("creating the semaphore or event failed");

		auto children = std::vector<HANDLE>();
		for (int i = 0; i < count; i++) {
			auto command =
				std::format("\"{}\" child-together {} \"{}{}\"", GetSelf(), name, path, i);
			STARTUPINFOA startup = {};
			startup.cb = sizeof(startup);
			PROCESS_INFORMATION process = {};
			if (!CreateProcessA(
					nullptr,
					command.data(),
					nullptr,
					nullptr,
					FALSE,
					0,
					nullptr,
					systemDirectory,
					&startup,
					&process))
				return Fail("CreateProcess failed");
			CloseHandle(process.hThread);
			children.push_back(process.hProcess);
		}

		auto readyCount = 0;
		while (readyCount < count) {
			if (WaitForSingleObject(ready, 100) == WAIT_OBJECT_0) {
				readyCount++;
			} else {
				// A child that is ready waits, so one that has ended never was
				for (auto child : children) {
					if (WaitForSingleObject(child, 0) == WAIT_OBJECT_0) {
						return Fail(
							std::format("a child ended when {} of {} ran", readyCount, count));
					}
				}
			}
		}

		SetEvent(go);

		auto result = 0;
		for (auto child : children) {
			DWORD exitCode = 0;
			WaitForSingleObject(child, INFINITE);
			GetExitCodeProcess(child, &exitCode);
			CloseHandle(child);
			if (exitCode != 0)
				result = Fail(std::format("a child ended with {}", exitCode));
		}

		CloseHandle(ready);
		CloseHandle(go);
		return result;
	}

	/// <summary>
	/// One child of the above, with the name of what its parent made
	/// </summary>
	export int ChildTogether(const std::string &name, const char *path) {
		auto ready = OpenSemaphoreA(SEMAPHORE_MODIFY_STATE, FALSE, (name + "-ready").c_str());
		auto go = OpenEventA(SYNCHRONIZE, FALSE, (name + "-go").c_str());
		if (ready == nullptr || go == nullptr)
			return Fail("opening the semaphore or event failed");

		ReleaseSemaphore(ready, 1, nullptr);
		if (WaitForSingleObject(go, WaitForeverSeconds * 1000) != WAIT_OBJECT_0)
			return Fail("the other children did not start");
		return WriteFile(path);
	}
}
