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

	/// The attributes that GetFileAttributesEx gave the program. The standard level is
	/// the only one that can succeed.
	DWORD GetReturnedAttributes(BOOL result, const void *fileInformation) {
		return result
			? static_cast<const WIN32_FILE_ATTRIBUTE_DATA *>(fileInformation)->dwFileAttributes
			: INVALID_FILE_ATTRIBUTES;
	}
}
