#pragma once
#include "functions/cache/file-api.h"
#include "functions/cache/win-base.h"

namespace Monitor::Windows {
	/// The attributes of what a call opened, or INVALID_FILE_ATTRIBUTES when it is not
	/// known to be a file or a directory. Only this process can ask, the host has no handle.
	DWORD GetOpenedAttributes(HANDLE handle) {
		DWORD attributes = INVALID_FILE_ATTRIBUTES;

		// The program can read the error of its open, also of one that succeeded
		auto error = GetLastError();

		// Pipes and devices are opened by the same calls and may answer the query
		if (handle != INVALID_HANDLE_VALUE &&
			Functions::Cache::FileApi::GetFileType(handle) == FILE_TYPE_DISK) {
			FILE_BASIC_INFO information;
			if (Functions::Cache::WinBase::GetFileInformationByHandleEx(
					handle, FileBasicInfo, &information, sizeof(information))) {
				attributes = information.FileAttributes;
			}
		}

		SetLastError(error);
		return attributes;
	}

	/// The attributes of what is at the path of a call that failed, or
	/// INVALID_FILE_ATTRIBUTES when nothing is. Most errors do not say whether the path is
	/// there, so it is asked. Keeps the last error, which the program can read.
	template <typename TChar> DWORD GetFailedAttributes(const TChar *path, DWORD callError) {
		DWORD attributes = INVALID_FILE_ATTRIBUTES;

		// Asking about a pipe would connect to it
		bool isPipe = callError == ERROR_PIPE_BUSY ||
					  (path != nullptr && path[0] == '\\' && path[1] == '\\' && path[2] == '.');
		bool isMissing = callError == ERROR_FILE_NOT_FOUND || callError == ERROR_PATH_NOT_FOUND;
		if (path != nullptr && !isPipe && !isMissing) {
			auto error = GetLastError();
			if constexpr (std::is_same_v<TChar, wchar_t>)
				attributes = Functions::Cache::FileApi::GetFileAttributesW(path);
			else
				attributes = Functions::Cache::FileApi::GetFileAttributesA(path);
			SetLastError(error);
		}

		return attributes;
	}

	/// The attributes of what an open found, also when it could not open it
	template <typename TChar> DWORD GetFoundAttributes(const TChar *path, HANDLE handle) {
		return handle == INVALID_HANDLE_VALUE ? GetFailedAttributes(path, GetLastError())
											  : GetOpenedAttributes(handle);
	}

	/// What the host needs to know about a copy that failed
	struct CopyFailure {
		DWORD Error = ERROR_SUCCESS;
		DWORD ExistingAttributes = INVALID_FILE_ATTRIBUTES;
		DWORD NewAttributes = INVALID_FILE_ATTRIBUTES;

		template <typename TChar>
		CopyFailure(const TChar *existingFileName, const TChar *newFileName, DWORD error)
			: Error(error) {
			if (error != ERROR_SUCCESS) {
				// Either of the names can be the one that is missing
				ExistingAttributes = GetFailedAttributes(existingFileName, ERROR_SUCCESS);
				NewAttributes = GetFailedAttributes(newFileName, ERROR_SUCCESS);
			}
		}

		void Append(MessageSender &message) const {
			message.AppendValue(Error);
			message.AppendValue(ExistingAttributes);
			message.AppendValue(NewAttributes);
		}
	};

	/// The attributes that GetFileAttributesEx gave the program. The standard level is
	/// the only one that can succeed.
	DWORD GetReturnedAttributes(BOOL result, const void *fileInformation) {
		return result
			? static_cast<const WIN32_FILE_ATTRIBUTE_DATA *>(fileInformation)->dwFileAttributes
			: INVALID_FILE_ATTRIBUTES;
	}
}
