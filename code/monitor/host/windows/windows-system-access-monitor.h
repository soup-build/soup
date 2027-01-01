#pragma once
#include "isystem-access-monitor.h"
#include "iwindows-system-monitor.h"

namespace Monitor::Windows {
	/// The monitor wrapper that maps Windows Detour events to the shared events
	export class WindowsSystemAccessMonitor : public IWindowsSystemMonitor {
	private:
		std::shared_ptr<ISystemAccessMonitor> _monitor;

	public:
		WindowsSystemAccessMonitor(std::shared_ptr<ISystemAccessMonitor> monitor)
			: _monitor(std::move(monitor)) {
		}

		void OnInitialize() override final {
			Log::Diag("WindowsSystemAccessMonitor::OnInitialize");
		}

		void OnShutdown(bool hadError) override final {
			Log::Diag("WindowsSystemAccessMonitor::OnShutdown {}", hadError);
		}

		void OnError(std::string_view message) override final {
			Log::Error("WindowsSystemAccessMonitor::Error - {}", message);
		}

		// FileApi
		void OnAreFileApisANSI(bool /*result*/) override final {
		}

		void OnCompareFileTime(int32_t /*result*/) override final {
		}

		void OnCreateDirectoryA(
			std::string_view pathName, bool result, uint32_t error, bool wasBlocked) override final {
			TouchCreateDirectory(pathName, result, error, wasBlocked);
		}

		void OnCreateDirectoryW(
			std::wstring_view pathName, bool result, uint32_t error, bool wasBlocked) override final {
			TouchCreateDirectory(pathName, result, error, wasBlocked);
		}

		void OnCreateFile2(
			std::wstring_view fileName,
			uint32_t desiredAccess,
			uint32_t /*sharedMode*/,
			uint32_t /*creationDisposition*/,
			uint64_t result,
			uint32_t error,
			uint32_t attributes,
			bool wasBlocked) override final {
			TouchOpen(fileName, desiredAccess, result, error, attributes, wasBlocked);
		}

		void OnCreateFileA(
			std::string_view fileName,
			uint32_t desiredAccess,
			uint32_t /*sharedMode*/,
			uint32_t /*creationDisposition*/,
			uint32_t flagsAndAttributes,
			uint64_t result,
			uint32_t error,
			uint32_t attributes,
			bool wasBlocked) override final {
			// If the file will be deleted it is a transient file
			bool isDeleteOnClose = (flagsAndAttributes & FILE_FLAG_DELETE_ON_CLOSE) != 0;
			if (isDeleteOnClose && IsOpened(result) && !wasBlocked) {
				TouchFileDeleteOnClose(fileName, ToPathKind(attributes));
			}

			TouchOpen(fileName, desiredAccess, result, error, attributes, wasBlocked);
		}

		void OnCreateFileW(
			std::wstring_view fileName,
			uint32_t desiredAccess,
			uint32_t /*sharedMode*/,
			uint32_t /*creationDisposition*/,
			uint32_t flagsAndAttributes,
			uint64_t result,
			uint32_t error,
			uint32_t attributes,
			bool wasBlocked) override final {
			// If the file will be deleted it is a transient file
			bool isDeleteOnClose = (flagsAndAttributes & FILE_FLAG_DELETE_ON_CLOSE) != 0;
			if (isDeleteOnClose && IsOpened(result) && !wasBlocked) {
				TouchFileDeleteOnClose(fileName, ToPathKind(attributes));
			}

			TouchOpen(fileName, desiredAccess, result, error, attributes, wasBlocked);
		}

		void OnDefineDosDeviceW(
			uint32_t /*flags*/,
			std::wstring_view /*deviceName*/,
			std::wstring_view /*targetPath*/,
			bool /*result*/) override final {
		}

		// Only a file or a link to one can be deleted, the kind is that of the link itself
		void OnDeleteFileA(std::string_view fileName, bool result, bool wasBlocked) override final {
			if (result || wasBlocked) {
				auto kind = result ? PathKind::File : PathKind::Unknown;
				TouchFileDelete(fileName, kind, wasBlocked);
			}
		}

		void OnDeleteFileW(
			std::wstring_view fileName, bool result, bool wasBlocked) override final {
			if (result || wasBlocked) {
				auto kind = result ? PathKind::File : PathKind::Unknown;
				TouchFileDelete(fileName, kind, wasBlocked);
			}
		}

		void OnDeleteVolumeMountPointW(
			std::wstring_view /*volumeMountPoint*/, bool /*result*/) override final {
		}

		void OnFileTimeToLocalFileTime(bool /*result*/) override final {
		}

		void OnFindClose(bool /*result*/) override final {
		}

		void OnFindCloseChangeNotification(bool /*result*/) override final {
		}

		void OnFindFirstChangeNotificationA(
			std::string_view /*pathName*/,
			bool /*watchSubtree*/,
			uint32_t /*notifyFilter*/) override final {
			// TODO: Track search /*path*/s
		}

		void OnFindFirstChangeNotificationW(
			std::wstring_view /*pathName*/,
			bool /*watchSubtree*/,
			uint32_t /*notifyFilter*/) override final {
			// TODO: Track search /*path*/s
		}

		void OnFindFirstFileA(std::string_view /*fileName*/) override final {
			// TODO: Track search /*path*/s
		}

		void OnFindFirstFileW(std::wstring_view /*fileName*/) override final {
			// TODO: Track search /*path*/s
		}

		void OnFindFirstFileExA(std::string_view /*fileName*/) override final {
			// TODO: Track search /*path*/s
		}

		void OnFindFirstFileExW(std::wstring_view /*fileName*/) override final {
			// TODO: Track search /*path*/s
		}

		void OnFindFirstFileNameW(
			std::wstring_view /*fileName*/, uint32_t /*flags*/) override final {
			// TODO: Track search /*path*/s
		}

		void OnFindFirstStreamW(std::wstring_view /*fileName*/) override final {
			// TODO: Track search /*path*/s
		}

		void OnFindFirstVolumeW(std::wstring_view /*fileName*/) override final {
		}

		void OnFindNextChangeNotification(bool /*result*/) override final {
		}

		void OnFindNextFileA(bool /*result*/) override final {
		}

		void OnFindNextFileW(bool /*result*/) override final {
		}

		void OnFindNextFileNameW(bool /*result*/) override final {
		}

		void OnFindNextStreamW(bool /*result*/) override final {
		}

		void OnFindNextVolumeW(bool /*result*/) override final {
		}

		void OnFindVolumeClose(bool /*result*/) override final {
		}

		void OnFlushFileBuffers(bool /*result*/) override final {
		}

		void OnGetCompressedFileSizeA(
			std::string_view /*fileName*/, uint32_t /*result*/) override final {
			throw std::runtime_error("OnGetCompressedFileSizeA Not implemented");
		}

		void OnGetCompressedFileSizeW(
			std::wstring_view /*fileName*/, uint32_t /*result*/) override final {
			throw std::runtime_error("OnGetCompressedFileSizeW Not implemented");
		}

		void OnGetDiskFreeSpaceA(
			std::string_view /*rootPathName*/, bool /*result*/) override final {
		}

		void OnGetDiskFreeSpaceW(
			std::wstring_view /*rootPathName*/, bool /*result*/) override final {
		}

		void OnGetDiskFreeSpaceExA(
			std::string_view /*directoryName*/, bool /*result*/) override final {
		}

		void OnGetDiskFreeSpaceExW(
			std::wstring_view /*directoryName*/, bool /*result*/) override final {
		}

		void OnGetDriveTypeA(
			std::string_view /*rootPathName*/, uint32_t /*result*/) override final {
		}

		void OnGetDriveTypeW(
			std::wstring_view /*rootPathName*/, uint32_t /*result*/) override final {
		}

		void OnGetFileAttributesA(
			std::string_view fileName, uint32_t result, bool wasBlocked) override final {
			auto exists = result != INVALID_FILE_ATTRIBUTES;
			TouchFileRead(fileName, ToPathKind(result), exists, wasBlocked);
		}

		void OnGetFileAttributesW(
			std::wstring_view fileName, uint32_t result, bool wasBlocked) override final {
			auto exists = result != INVALID_FILE_ATTRIBUTES;
			TouchFileRead(fileName, ToPathKind(result), exists, wasBlocked);
		}

		void OnGetFileAttributesExA(
			std::string_view fileName,
			bool result,
			uint32_t attributes,
			bool wasBlocked) override final {
			TouchFileRead(fileName, ToPathKind(attributes), result, wasBlocked);
		}

		void OnGetFileAttributesExW(
			std::wstring_view fileName,
			bool result,
			uint32_t attributes,
			bool wasBlocked) override final {
			TouchFileRead(fileName, ToPathKind(attributes), result, wasBlocked);
		}

		void OnGetFileInformationByHandle(bool /*result*/) override final {
		}

		void OnGetFileSize(uint32_t /*result*/) override final {
		}

		void OnGetFileSizeEx(uint32_t /*result*/) override final {
		}

		void OnGetFileTime(bool /*result*/) override final {
		}

		void OnGetFileType(uint32_t /*result*/) override final {
		}

		void OnGetFinalPathNameByHandleA(uint32_t /*result*/) override final {
		}

		void OnGetFinalPathNameByHandleW(uint32_t /*result*/) override final {
		}

		void OnGetFullPathNameA(std::string_view /*fileName*/, uint32_t /*result*/) override final {
		}

		void OnGetFullPathNameW(
			std::wstring_view /*fileName*/,
			std::wstring_view /*buffer*/,
			uint32_t /*result*/) override final {
		}

		void OnGetLogicalDrives(uint32_t /*result*/) override final {
		}

		void OnGetLogicalDriveStringsW(
			std::wstring_view /*buffer*/, uint32_t /*result*/) override final {
		}

		void OnGetLongPathNameA(
			std::string_view /*shortPath*/,
			std::string_view /*longPath*/,
			uint32_t /*result*/) override final {
		}

		void OnGetLongPathNameW(
			std::wstring_view /*shortPath*/,
			std::wstring_view /*longPath*/,
			uint32_t /*result*/) override final {
		}

		void OnGetShortPathNameW(
			std::wstring_view /*longPath*/,
			std::wstring_view /*shortPath*/,
			uint32_t /*result*/) override final {
		}

		void OnGetTempFileNameA(
			std::string_view /*pathName*/,
			std::string_view /*prefixString*/,
			uint32_t /*unique*/,
			std::string_view /*tempFileName*/,
			uint32_t /*result*/) override final {
		}

		void OnGetTempFileNameW(
			std::wstring_view /*pathName*/,
			std::wstring_view /*prefixString*/,
			uint32_t /*unique*/,
			std::wstring_view /*tempFileName*/,
			uint32_t /*result*/) override final {
		}

		void OnGetTempPathA(std::string_view /*buffer*/, uint32_t /*result*/) override final {
		}

		void OnGetTempPathW(std::wstring_view /*buffer*/, uint32_t /*result*/) override final {
		}

		void OnGetVolumeInformationA(bool /*result*/) override final {
		}

		void OnGetVolumeInformationW(bool /*result*/) override final {
		}

		void OnGetVolumeInformationByHandleW(bool /*result*/) override final {
		}

		void OnGetVolumeNameForVolumeMountPointW(bool /*result*/) override final {
		}

		void OnGetVolumePathNamesForVolumeNameW(bool /*result*/) override final {
		}

		void OnGetVolumePathNameW(std::wstring_view /*fileName*/, bool /*result*/) override final {
		}

		void OnLocalFileTimeToFileTime(bool /*result*/) override final {
		}

		void OnLockFile(bool /*result*/) override final {
		}

		void OnLockFileEx(bool /*result*/) override final {
		}

		void OnQueryDosDeviceW(
			std::wstring_view /*deviceName*/, uint32_t /*result*/) override final {
		}

		void OnReadFile(bool /*result*/) override final {
		}

		void OnReadFileEx(bool /*result*/) override final {
		}

		void OnReadFileScatter(bool /*result*/) override final {
		}

		void OnRemoveDirectoryA(
			std::string_view /*pathName*/, bool /*result*/, bool /*wasBlocked*/) override final {
			throw std::runtime_error("OnRemoveDirectoryA Not implemented");
		}

		void OnRemoveDirectoryW(
			std::wstring_view /*pathName*/, bool /*result*/, bool /*wasBlocked*/) override final {
			throw std::runtime_error("OnRemoveDirectoryW Not implemented");
		}

		void OnSetEndOfFile(bool /*result*/) override final {
		}

		void OnSetFileApisToANSI() override final {
		}

		void OnSetFileApisToOEM() override final {
		}

		void OnSetFileAttributesA(
			std::string_view fileName, bool /*result*/, bool wasBlocked) override final {
			TouchFileWrite(fileName, PathKind::Unknown, wasBlocked);
		}

		void OnSetFileAttributesW(
			std::wstring_view fileName, bool /*result*/, bool wasBlocked) override final {
			TouchFileWrite(fileName, PathKind::Unknown, wasBlocked);
		}

		void OnSetFileInformationByHandle(bool /*result*/) override final {
		}

		void OnSetFileIoOverlappedRange(bool /*result*/) override final {
		}

		void OnSetFilePointer(uint32_t /*result*/) override final {
		}

		void OnSetFilePointerEx(bool /*result*/) override final {
		}

		void OnSetFileTime(bool /*result*/) override final {
		}

		void OnSetFileValidData(bool /*result*/) override final {
		}

		void OnUnlockFile(bool /*result*/) override final {
		}

		void OnUnlockFileEx(bool /*result*/) override final {
		}

		void OnWriteFile(bool /*result*/) override final {
		}

		void OnWriteFileEx(bool /*result*/) override final {
		}

		void OnWriteFileGather(bool /*result*/) override final {
		}

		// LibLoaderApi
		void OnLoadLibraryA(std::string_view /*libFileName*/) override final {
		}

		void OnLoadLibraryW(std::wstring_view /*libFileName*/) override final {
		}

		void OnLoadLibraryExA(std::string_view /*libFileName*/) override final {
		}

		void OnLoadLibraryExW(std::wstring_view /*libFileName*/) override final {
		}

		// ProcessEnv
		void OnSearchPathA(
			std::string_view path,
			std::string_view fileName,
			std::string_view /*extension*/,
			uint32_t /*result*/) override final {
			SearchPath(path, fileName);
		}

		void OnSearchPathW(
			std::wstring_view path,
			std::wstring_view fileName,
			std::wstring_view /*extension*/,
			uint32_t /*result*/) override final {
			SearchPath(path, fileName);
		}

		// ProcessThreadsApi
		void OnCreateProcessA(
			bool wasDetoured, std::string_view applicationName, bool /*result*/) override final {
			OnCreateProcess(wasDetoured, applicationName);
		}

		void OnCreateProcessW(
			bool wasDetoured, std::wstring_view applicationName, bool /*result*/) override final {
			OnCreateProcess(wasDetoured, applicationName);
		}

		void OnCreateProcessAsUserA(
			std::string_view applicationName, bool /*result*/) override final {
			OnCreateProcess(false, applicationName);
		}

		void OnCreateProcessAsUserW(
			std::wstring_view applicationName, bool /*result*/) override final {
			OnCreateProcess(false, applicationName);
		}

		void OnExitProcess(uint32_t exitCode) override final {
			Log::Diag("WindowsSystemAccessMonitor::OnExitProcess - {}", exitCode);
		}

		// UndocumentedApi
		void OnPrivCopyFileExA(
			std::string_view existingFileName,
			std::string_view newFileName,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchCopyFile(
				existingFileName, newFileName, PathKind::Unknown, result, error, wasBlocked);
		}

		void OnPrivCopyFileExW(
			std::wstring_view existingFileName,
			std::wstring_view newFileName,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchCopyFile(
				existingFileName, newFileName, PathKind::Unknown, result, error, wasBlocked);
		}

		// WinBase

		// Fails for a directory. Links are followed, the kind is what they lead to.
		void OnCopyFileA(
			std::string_view existingFileName,
			std::string_view newFileName,
			bool /*failIfExists*/,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchCopyFile(existingFileName, newFileName, PathKind::File, result, error, wasBlocked);
		}

		void OnCopyFileW(
			std::wstring_view existingFileName,
			std::wstring_view newFileName,
			bool /*failIfExists*/,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchCopyFile(existingFileName, newFileName, PathKind::File, result, error, wasBlocked);
		}

		void OnCopyFile2(
			std::wstring_view existingFileName,
			std::wstring_view newFileName,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchCopyFile(
				existingFileName, newFileName, PathKind::Unknown, result, error, wasBlocked);
		}

		// The flags can make this copy a directory, so success does not prove a file. The
		// same is true for the transacted form and PrivCopyFileEx.
		void OnCopyFileExA(
			std::string_view existingFileName,
			std::string_view newFileName,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchCopyFile(
				existingFileName, newFileName, PathKind::Unknown, result, error, wasBlocked);
		}

		void OnCopyFileExW(
			std::wstring_view existingFileName,
			std::wstring_view newFileName,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchCopyFile(
				existingFileName, newFileName, PathKind::Unknown, result, error, wasBlocked);
		}

		void OnCopyFileTransactedA(
			std::string_view existingFileName,
			std::string_view newFileName,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchCopyFile(
				existingFileName, newFileName, PathKind::Unknown, result, error, wasBlocked);
		}

		void OnCopyFileTransactedW(
			std::wstring_view existingFileName,
			std::wstring_view newFileName,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchCopyFile(
				existingFileName, newFileName, PathKind::Unknown, result, error, wasBlocked);
		}

		void OnCreateDirectoryExA(
			std::string_view /*templateDirectory*/,
			std::string_view newDirectory,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchCreateDirectory(newDirectory, result, error, wasBlocked);
		}

		void OnCreateDirectoryExW(
			std::wstring_view /*templateDirectory*/,
			std::wstring_view newDirectory,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchCreateDirectory(newDirectory, result, error, wasBlocked);
		}

		void OnCreateDirectoryTransactedA(
			std::string_view /*templateDirectory*/,
			std::string_view newDirectory,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchCreateDirectory(newDirectory, result, error, wasBlocked);
		}

		void OnCreateDirectoryTransactedW(
			std::wstring_view /*templateDirectory*/,
			std::wstring_view newDirectory,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchCreateDirectory(newDirectory, result, error, wasBlocked);
		}

		void OnCreateFileTransactedA(
			std::string_view fileName,
			uint32_t desiredAccess,
			uint32_t /*shareMode*/,
			uint64_t result,
			uint32_t error,
			uint32_t attributes,
			bool wasBlocked) override final {
			TouchOpen(fileName, desiredAccess, result, error, attributes, wasBlocked);
		}

		void OnCreateFileTransactedW(
			std::wstring_view fileName,
			uint32_t desiredAccess,
			uint32_t /*shareMode*/,
			uint64_t result,
			uint32_t error,
			uint32_t attributes,
			bool wasBlocked) override final {
			TouchOpen(fileName, desiredAccess, result, error, attributes, wasBlocked);
		}

		void OnCreateHardLinkA(
			std::string_view /*fileName*/,
			std::string_view /*existingFileName*/,
			bool /*result*/) override final {
			throw std::runtime_error("OnCreateHardLinkA Not implemented");
		}

		void OnCreateHardLinkW(
			std::wstring_view /*fileName*/,
			std::wstring_view /*existingFileName*/,
			bool /*result*/) override final {
			throw std::runtime_error("OnCreateHardLinkW Not implemented");
		}

		void OnCreateHardLinkTransactedA(
			std::string_view /*fileName*/,
			std::string_view /*existingFileName*/,
			bool /*result*/) override final {
			throw std::runtime_error("OnCreateHardLinkTransactedA Not implemented");
		}

		void OnCreateHardLinkTransactedW(
			std::wstring_view /*fileName*/,
			std::wstring_view /*existingFileName*/,
			bool /*result*/) override final {
			throw std::runtime_error("OnCreateHardLinkTransactedW Not implemented");
		}

		void OnCreateProcessWithLogonW(
			std::wstring_view applicationName, bool /*result*/) override final {
			OnCreateProcess(false, applicationName);
		}

		void OnCreateProcessWithTokenW(
			std::wstring_view applicationName, bool /*result*/) override final {
			OnCreateProcess(false, applicationName);
		}

		void OnCreateSymbolicLinkA(
			std::string_view /*symlinkFileName*/,
			std::string_view /*targetFileName*/,
			uint32_t /*flags*/,
			bool /*result*/) override final {
			throw std::runtime_error("OnCreateSymbolicLinkA Not implemented");
		}

		void OnCreateSymbolicLinkW(
			std::wstring_view /*symlinkFileName*/,
			std::wstring_view /*targetFileName*/,
			uint32_t /*flags*/,
			bool /*result*/) override final {
			throw std::runtime_error("OnCreateSymbolicLinkW Not implemented");
		}

		void OnCreateSymbolicLinkTransactedA(
			std::string_view /*symlinkFileName*/,
			std::string_view /*targetFileName*/,
			uint32_t /*flags*/,
			bool /*result*/) override final {
			throw std::runtime_error("OnCreateSymbolicLinkTransactedA Not implemented");
		}

		void OnCreateSymbolicLinkTransactedW(
			std::wstring_view /*symlinkFileName*/,
			std::wstring_view /*targetFileName*/,
			uint32_t /*flags*/,
			bool /*result*/) override final {
			throw std::runtime_error("OnCreateSymbolicLinkTransactedW Not implemented");
		}

		void OnDecryptFileA(std::string_view /*fileName*/, bool /*result*/) override final {
			throw std::runtime_error("OnDecryptFileA Not implemented");
		}

		void OnDecryptFileW(std::wstring_view /*fileName*/, bool /*result*/) override final {
			throw std::runtime_error("OnDecryptFileW Not implemented");
		}

		void OnDeleteFileTransactedA(
			std::string_view fileName, bool result, bool wasBlocked) override final {
			if (result || wasBlocked) {
				auto kind = result ? PathKind::File : PathKind::Unknown;
				TouchFileDelete(fileName, kind, wasBlocked);
			}
		}

		void OnDeleteFileTransactedW(
			std::wstring_view fileName, bool result, bool wasBlocked) override final {
			if (result || wasBlocked) {
				auto kind = result ? PathKind::File : PathKind::Unknown;
				TouchFileDelete(fileName, kind, wasBlocked);
			}
		}

		void OnEncryptFileA(std::string_view /*fileName*/, bool /*result*/) override final {
			throw std::runtime_error("OnEncryptFileA Not implemented");
		}

		void OnEncryptFileW(std::wstring_view /*fileName*/, bool /*result*/) override final {
			throw std::runtime_error("OnEncryptFileW Not implemented");
		}

		void OnFileEncryptionStatusA(
			std::string_view /*fileName*/, bool /*result*/) override final {
			throw std::runtime_error("OnFileEncryptionStatusA Not implemented");
		}

		void OnFileEncryptionStatusW(
			std::wstring_view /*fileName*/, bool /*result*/) override final {
			throw std::runtime_error("OnFileEncryptionStatusW Not implemented");
		}

		void OnFindFirstFileNameTransactedW(
			std::wstring_view /*fileName*/, bool /*result*/) override final {
			throw std::runtime_error("OnFindFirstFileNameTransactedW Not implemented");
		}

		void OnFindFirstFileTransactedA(std::string_view /*fileName*/) override final {
			throw std::runtime_error("OnFindFirstFileTransactedA Not implemented");
		}

		void OnFindFirstFileTransactedW(std::wstring_view /*fileName*/) override final {
			throw std::runtime_error("OnFindFirstFileTransactedW Not implemented");
		}

		void OnFindFirstStreamTransactedW(std::wstring_view /*fileName*/) override final {
			throw std::runtime_error("OnFindFirstStreamTransactedW Not implemented");
		}

		void OnGetBinaryTypeA(
			std::string_view /*applicationName*/, bool /*result*/) override final {
		}

		void OnGetBinaryTypeW(
			std::wstring_view /*applicationName*/, bool /*result*/) override final {
		}

		void OnGetCompressedFileSizeTransactedA(
			std::string_view /*fileName*/, uint32_t /*result*/) override final {
			throw std::runtime_error("OnGetCompressedFileSizeTransactedA Not implemented");
		}

		void OnGetCompressedFileSizeTransactedW(
			std::wstring_view /*fileName*/, uint32_t /*result*/) override final {
			throw std::runtime_error("OnGetCompressedFileSizeTransactedW Not implemented");
		}

		void OnGetDllDirectoryA(uint32_t /*result*/) override final {
		}

		void OnGetDllDirectoryW(uint32_t /*result*/) override final {
		}

		void OnGetEnvironmentVariableA(
			std::string_view /*name*/, uint32_t /*result*/) override final {
		}

		void OnGetEnvironmentVariableW(
			std::wstring_view /*name*/, uint32_t /*result*/) override final {
		}

		void OnGetFileAttributesTransactedA(
			std::string_view fileName,
			uint32_t result,
			uint32_t attributes,
			bool wasBlocked) override final {
			auto exists = result != INVALID_FILE_ATTRIBUTES;
			TouchFileRead(fileName, ToPathKind(attributes), exists, wasBlocked);
		}

		void OnGetFileAttributesTransactedW(
			std::wstring_view fileName,
			uint32_t result,
			uint32_t attributes,
			bool wasBlocked) override final {
			auto exists = result != INVALID_FILE_ATTRIBUTES;
			TouchFileRead(fileName, ToPathKind(attributes), exists, wasBlocked);
		}

		void OnGetFileBandwidthReservation(bool /*result*/) override final {
		}

		void OnGetFileInformationByHandleEx(bool /*result*/) override final {
		}

		void OnGetFileSecurityA(
			std::string_view fileName, bool result, bool wasBlocked) override final {
			TouchFileRead(fileName, PathKind::Unknown, result, wasBlocked);
		}

		void OnGetFullPathNameTransactedA(
			std::string_view /*fileName*/, uint32_t /*result*/) override final {
			throw std::runtime_error("OnGetFullPathNameTransactedA Not implemented");
		}

		void OnGetFullPathNameTransactedW(
			std::wstring_view /*fileName*/, uint32_t /*result*/) override final {
			throw std::runtime_error("OnGetFullPathNameTransactedW Not implemented");
		}

		void OnGetLongPathNameTransactedA(
			std::string_view /*shortPath*/,
			std::string_view /*longPath*/,
			uint32_t /*result*/) override final {
		}

		void OnGetLongPathNameTransactedW(
			std::wstring_view /*shortPath*/,
			std::wstring_view /*longPath*/,
			uint32_t /*result*/) override final {
		}

		void OnGetQueuedCompletionStatus(bool /*result*/) override final {
		}

		void OnGetQueuedCompletionStatusEx(bool /*result*/) override final {
		}

		void OnGetShortPathNameA(
			std::string_view /*longPath*/,
			std::string_view /*shortPath*/,
			uint32_t /*result*/) override final {
		}

		void OnLoadModule(std::string_view /*moduleName*/, uint32_t /*result*/) override final {
		}

		void OnLoadPackagedLibrary(std::string_view /*libFileName*/) override final {
		}

		void OnMoveFileA(
			std::string_view existingFileName,
			std::string_view newFileName,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchMoveFile(existingFileName, newFileName, result, error, wasBlocked);
		}

		void OnMoveFileW(
			std::wstring_view existingFileName,
			std::wstring_view newFileName,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchMoveFile(existingFileName, newFileName, result, error, wasBlocked);
		}

		void OnMoveFileExA(
			std::string_view existingFileName,
			std::string_view newFileName,
			uint32_t /*flags*/,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchMoveFile(existingFileName, newFileName, result, error, wasBlocked);
		}

		void OnMoveFileExW(
			std::wstring_view existingFileName,
			std::wstring_view newFileName,
			uint32_t /*flags*/,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchMoveFile(existingFileName, newFileName, result, error, wasBlocked);
		}

		void OnMoveFileTransactedA(
			std::string_view existingFileName,
			std::string_view newFileName,
			uint32_t /*flags*/,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchMoveFile(existingFileName, newFileName, result, error, wasBlocked);
		}

		void OnMoveFileTransactedW(
			std::wstring_view existingFileName,
			std::wstring_view newFileName,
			uint32_t /*flags*/,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchMoveFile(existingFileName, newFileName, result, error, wasBlocked);
		}

		void OnMoveFileWithProgressA(
			std::string_view existingFileName,
			std::string_view newFileName,
			uint32_t /*flags*/,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchMoveFile(existingFileName, newFileName, result, error, wasBlocked);
		}

		void OnMoveFileWithProgressW(
			std::wstring_view existingFileName,
			std::wstring_view newFileName,
			uint32_t /*flags*/,
			bool result,
			uint32_t error,
			bool wasBlocked) override final {
			TouchMoveFile(existingFileName, newFileName, result, error, wasBlocked);
		}

		void OnOpenEncryptedFileRawA(
			std::string_view /*fileName*/, uint32_t /*flags*/, uint32_t /*result*/) override final {
			throw std::runtime_error("OnOpenEncryptedFileRawA Not implemented");
		}

		void OnOpenEncryptedFileRawW(
			std::wstring_view /*fileName*/,
			uint32_t /*flags*/,
			uint32_t /*result*/) override final {
			throw std::runtime_error("OnOpenEncryptedFileRawW Not implemented");
		}

		void OnOpenFile(std::string_view /*fileName*/, bool /*wasBlocked*/) override final {
			throw std::runtime_error("OnOpenFile Not implemented");
		}

		void OnOpenFileById() override final {
			throw std::runtime_error("OnOpenFileById Not implemented");
		}

		void OnReadEncryptedFileRaw(uint32_t /*result*/) override final {
		}

		void OnRemoveDirectoryTransactedA(
			std::string_view /*pathName*/, bool /*result*/, bool /*wasBlocked*/) override final {
			throw std::runtime_error("OnRemoveDirectoryTransactedA Not implemented");
		}

		void OnRemoveDirectoryTransactedW(
			std::wstring_view /*pathName*/, bool /*result*/, bool /*wasBlocked*/) override final {
			throw std::runtime_error("OnRemoveDirectoryTransactedW Not implemented");
		}

		void OnReOpenFile() override final {
			throw std::runtime_error("OnReOpenFile Not implemented");
		}

		void OnReplaceFileA(
			std::string_view /*replacedFileName*/,
			std::string_view /*replacementFileName*/,
			std::string_view /*backupFileName*/,
			uint32_t /*replaceFlags*/,
			bool /*result*/) override final {
			throw std::runtime_error("OnReplaceFileA Not implemented");
		}

		void OnReplaceFileW(
			std::wstring_view /*replacedFileName*/,
			std::wstring_view /*replacementFileName*/,
			std::wstring_view /*backupFileName*/,
			uint32_t /*replaceFlags*/,
			bool /*result*/) override final {
			throw std::runtime_error("OnReplaceFileW Not implemented");
		}

		void OnSetCurrentDirectoryA(std::string_view /*pathName*/, bool /*result*/) override final {
			// Will need to update /*path*/s for files when changed
			throw std::runtime_error("OnSetCurrentDirectoryA Not implemented");
		}

		void OnSetCurrentDirectoryW(
			std::wstring_view /*pathName*/, bool /*result*/) override final {
			// Will need to update /*path*/s for files when changed
			throw std::runtime_error("OnSetCurrentDirectoryW Not implemented");
		}

		void OnSetDllDirectoryA(std::string_view /*pathName*/, bool /*result*/) override final {
			throw std::runtime_error("OnSetDllDirectoryA Not implemented");
		}

		void OnSetDllDirectoryW(std::wstring_view /*pathName*/, bool /*result*/) override final {
			throw std::runtime_error("OnSetDllDirectoryW Not implemented");
		}

		void OnSetFileAttributesTransactedA(
			std::string_view /*pathName*/,
			uint32_t /*fileAttributes*/,
			bool /*result*/,
			bool /*wasBlocked*/) override final {
			throw std::runtime_error("OnSetFileAttributesTransactedA Not implemented");
		}

		void OnSetFileAttributesTransactedW(
			std::wstring_view /*pathName*/,
			uint32_t /*fileAttributes*/,
			bool /*result*/,
			bool /*wasBlocked*/) override final {
			throw std::runtime_error("OnSetFileAttributesTransactedW Not implemented");
		}

		void OnSetFileBandwidthReservation(bool /*result*/) override final {
			throw std::runtime_error("OnSetFileBandwidthReservation Not implemented");
		}

		void OnSetFileCompletionNotificationModes(bool /*result*/) override final {
		}

		void OnSetFileSecurityA(std::string_view /*fileName*/, bool /*result*/) override final {
			throw std::runtime_error("OnSetFileSecurityA Not implemented");
		}

		void OnSetFileShortNameA(std::string_view /*shortName*/, bool /*result*/) override final {
			throw std::runtime_error("OnSetFileShortNameA Not implemented");
		}

		void OnSetFileShortNameW(std::wstring_view /*shortName*/, bool /*result*/) override final {
			throw std::runtime_error("OnSetFileShortNameW Not implemented");
		}

		void OnSetSearchPathMode(uint32_t /*flags*/, bool /*result*/) override final {
		}

		void OnWriteEncryptedFileRaw(uint32_t /*result*/) override final {
		}

	private:
		void OnCreateProcess(bool wasDetoured, std::wstring_view applicationName) {
			OnCreateProcess(wasDetoured, StringConverter::ToUTF8(applicationName));
		}

		void OnCreateProcess(bool wasDetoured, std::string_view applicationName) {
			_monitor->OnCreateProcess(applicationName, wasDetoured);
		}

		// The kind of what a call found, unknown when it found nothing. An open follows a
		// link unless FILE_FLAG_OPEN_REPARSE_POINT is set, so this is what the link leads
		// to. A question about attributes does not follow, so this is the link itself.
		static PathKind ToPathKind(uint32_t attributes) {
			auto result = PathKind::Unknown;
			if (attributes != INVALID_FILE_ATTRIBUTES) {
				bool isDirectory = (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
				result = isDirectory ? PathKind::Directory : PathKind::File;
			}

			return result;
		}

		// The path that is reported for a call. A directory is reported with a trailing
		// separator, most programs name it without one.
		static Path ToPath(std::string_view fileName, PathKind &kind) {
			// Windows answers for a device as if it were a file, or a directory it made
			if (IsDeviceName(fileName))
				kind = PathKind::Unknown;

			auto path = Path::ParseWindows(fileName);
			if (kind == PathKind::Directory && path.HasFileName())
				path = Path::ParseWindows(std::format("{}/", fileName));

			return path;
		}

		// A device such as NUL can be named in any directory, and with an extension on
		// older versions of Windows. A file with such a name only loses its kind.
		static bool IsDeviceName(std::string_view fileName) {
			auto name = std::string(fileName.substr(fileName.find_last_of("/\\") + 1));
			name = name.substr(0, name.find_first_of(".: "));
			for (auto &value : name) {
				if (value >= 'a' && value <= 'z')
					value -= 'a' - 'A';
			}

			// The number of a port can also be a superscript, which is two bytes
			bool isPort = (name.starts_with("COM") || name.starts_with("LPT")) &&
				(name.size() == 4 || name.size() == 5);
			return isPort || name == "NUL" || name == "CON" || name == "PRN" || name == "AUX" ||
				name == "CONIN$" || name == "CONOUT$";
		}

		void TouchFileRead(
			std::wstring_view fileName, PathKind kind, bool exists, bool wasBlocked) {
			TouchFileRead(StringConverter::ToUTF8(fileName), kind, exists, wasBlocked);
		}

		void TouchFileRead(std::string_view fileName, PathKind kind, bool exists, bool wasBlocked) {
			Log::Diag("WindowsSystemAccessMonitor::TouchFileRead - {} (exists={}, wasBlocked={})", fileName, exists, wasBlocked);

			// Verify not a special file
			if (!IsSpecialFile(fileName)) {
				auto path = ToPath(fileName, kind);
				_monitor->TouchPathRead(std::move(path), kind, exists, wasBlocked);
			}
		}

		void TouchFileWrite(std::wstring_view fileName, PathKind kind, bool wasBlocked) {
			TouchFileWrite(StringConverter::ToUTF8(fileName), kind, wasBlocked);
		}

		void TouchFileWrite(std::string_view fileName, PathKind kind, bool wasBlocked) {
			Log::Diag("WindowsSystemAccessMonitor::TouchFileWrite - {} (wasBlocked={})", fileName, wasBlocked);

			// Verify not a special file
			if (!IsSpecialFile(fileName)) {
				auto path = ToPath(fileName, kind);
				_monitor->TouchPathWrite(std::move(path), kind, wasBlocked);
			}
		}

		static bool IsOpened(uint64_t handle) {
			return handle != (uint64_t)INVALID_HANDLE_VALUE;
		}

		// Nothing is at the path, or can be. Any other error is about something that is there.
		static bool IsNotFound(uint32_t error) {
			return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ||
				   error == ERROR_INVALID_NAME || error == ERROR_BAD_PATHNAME ||
				   error == ERROR_FILENAME_EXCED_RANGE || error == ERROR_INVALID_DRIVE ||
				   error == ERROR_BAD_NETPATH || error == ERROR_BAD_NET_NAME;
		}

		// An open that failed wrote nothing, but it did find out whether the path is there
		template <typename T>
		void TouchOpen(
			T fileName,
			uint32_t desiredAccess,
			uint64_t result,
			uint32_t error,
			uint32_t attributes,
			bool wasBlocked) {
			auto kind = ToPathKind(attributes);
			bool isWrite = (desiredAccess & GENERIC_WRITE) != 0;
			if (isWrite && (IsOpened(result) || wasBlocked)) {
				TouchFileWrite(fileName, kind, wasBlocked);
			} else {
				bool exists = IsOpened(result) || !IsNotFound(error);
				TouchFileRead(fileName, kind, exists, wasBlocked);
			}
		}

		// The kind is that of both names when the copy worked
		template <typename T>
		void TouchCopyFile(
			T existingFileName,
			T newFileName,
			PathKind kind,
			bool result,
			uint32_t error,
			bool wasBlocked) {
			if (result || wasBlocked) {
				auto copiedKind = result ? kind : PathKind::Unknown;
				TouchFileRead(existingFileName, copiedKind, result, wasBlocked);
				TouchFileWrite(newFileName, copiedKind, wasBlocked);
			} else {
				TouchFailedTransfer(existingFileName, newFileName, error);
			}
		}

		// A copy or a move that failed. There is one error for both names. When it can be about
		// either of them they are reported as there, which at worst runs the operation again. A
		// missing read is not an input, so that would lose one.
		template <typename T>
		void TouchFailedTransfer(T existingFileName, T newFileName, uint32_t error) {
			bool exists = error != ERROR_FILE_NOT_FOUND;
			TouchFileRead(existingFileName, PathKind::Unknown, exists, false);

			// One that did not start wrote nothing, with any other error a part may have been
			// written. A move to another volume is a copy, and does not start when the program
			// did not allow that. Then nothing is known about the target.
			if (IsTransferRefused(error))
				TouchFileRead(newFileName, PathKind::Unknown, true, false);
			else if (!IsNotFound(error) && error != ERROR_NOT_SAME_DEVICE)
				TouchFileWrite(newFileName, PathKind::Unknown, false);
		}

		static bool IsTransferRefused(uint32_t error) {
			return error == ERROR_ACCESS_DENIED || error == ERROR_SHARING_VIOLATION ||
				   error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS;
		}

		// Making a directory with its parents asks for each parent, most are already there. A
		// call that failed wrote nothing, but it did find out whether the path is there.
		template <typename T>
		void TouchCreateDirectory(T pathName, bool result, uint32_t error, bool wasBlocked) {
			if (result || wasBlocked) {
				auto kind = result ? PathKind::Directory : PathKind::Unknown;
				TouchFileWrite(pathName, kind, wasBlocked);
			} else {
				// A file with the name fails with the same error
				bool exists = error == ERROR_ALREADY_EXISTS;
				TouchFileRead(pathName, PathKind::Unknown, exists, wasBlocked);
			}
		}

		// A move that worked is a rename, which takes what is below a directory along
		template <typename T>
		void TouchMoveFile(
			T existingFileName, T newFileName, bool result, uint32_t error, bool wasBlocked) {
			if (result) {
				TouchFileRename(existingFileName, newFileName, wasBlocked);
			} else if (wasBlocked) {
				TouchFileRead(existingFileName, PathKind::Unknown, false, wasBlocked);
				TouchFileWrite(newFileName, PathKind::Unknown, wasBlocked);
			} else {
				TouchFailedTransfer(existingFileName, newFileName, error);
			}
		}

		void TouchFileRename(
			std::wstring_view oldFileName, std::wstring_view newFileName, bool wasBlocked) {
			TouchFileRename(
				StringConverter::ToUTF8(oldFileName),
				StringConverter::ToUTF8(newFileName),
				wasBlocked);
		}

		void TouchFileRename(
			std::string_view oldFileName, std::string_view newFileName, bool wasBlocked) {
			Log::Diag(
				"WindowsSystemAccessMonitor::TouchFileRename - {} {} (wasBlocked={})",
				oldFileName,
				newFileName,
				wasBlocked);

			if (IsSpecialFile(oldFileName) || IsSpecialFile(newFileName)) {
				// Only the name that is not a special file is reported
				TouchFileRead(oldFileName, PathKind::Unknown, true, wasBlocked);
				TouchFileWrite(newFileName, PathKind::Unknown, wasBlocked);
			} else {
				auto oldKind = PathKind::Unknown;
				auto oldPath = ToPath(oldFileName, oldKind);
				auto newKind = PathKind::Unknown;
				auto newPath = ToPath(newFileName, newKind);
				_monitor->TouchPathRename(std::move(oldPath), std::move(newPath), wasBlocked);
			}
		}

		void TouchFileDelete(std::wstring_view fileName, PathKind kind, bool wasBlocked) {
			TouchFileDelete(StringConverter::ToUTF8(fileName), kind, wasBlocked);
		}

		void TouchFileDelete(std::string_view fileName, PathKind kind, bool wasBlocked) {
			Log::Diag("WindowsSystemAccessMonitor::TouchFileDelete - {} (wasBlocked={})", fileName, wasBlocked);
			auto path = ToPath(fileName, kind);
			_monitor->TouchPathDelete(std::move(path), kind, wasBlocked);
		}

		void TouchFileDeleteOnClose(std::wstring_view fileName, PathKind kind) {
			TouchFileDeleteOnClose(StringConverter::ToUTF8(fileName), kind);
		}

		void TouchFileDeleteOnClose(std::string_view fileName, PathKind kind) {
			auto path = ToPath(fileName, kind);
			_monitor->TouchPathDeleteOnClose(std::move(path), kind);
		}

		bool IsSpecialFile(std::string_view fileName) {
			// Check if the file name is a pipe, NT drive or the standard input/output streams
			return fileName.starts_with("\\\\.\\") ||
				fileName.starts_with("\\\\?\\PhysicalDrive") ||
				fileName == "CONIN$" ||
				fileName == "CONOUT$";
		}

		void SearchPath(std::wstring_view path, std::wstring_view filename) {
			auto pathString = StringConverter::ToUTF8(path);
			auto filenameString = StringConverter::ToUTF8(filename);
			SearchPath(pathString, filenameString);
		}

		void SearchPath(std::string_view path, std::string_view filename) {
			_monitor->SearchPath(path, filename);
		}
	};
}
