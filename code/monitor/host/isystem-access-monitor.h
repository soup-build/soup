#pragma once

namespace Monitor {
	/// <summary>
	/// What is known about the path of an access
	/// </summary>
	export enum class PathKind {
		Unknown,
		File,
		Directory,
	};

	export class ISystemAccessMonitor {
	public:
		virtual void OnCreateProcess(std::string_view applicationName, bool wasDetoured) = 0;
		virtual void TouchPathRead(Path path, PathKind kind, bool exists, bool wasBlocked) = 0;
		virtual void TouchDirectoryEnumerate(Path directoryPath, bool wasBlocked) = 0;
		virtual void TouchPathWrite(Path path, PathKind kind, bool wasBlocked) = 0;
		virtual void TouchPathDelete(Path path, PathKind kind, bool wasBlocked) = 0;

		// A rename does not say what the path is, a directory takes what is below it along
		virtual void TouchPathRename(Path oldPath, Path newPath, bool wasBlocked) = 0;
		virtual void TouchPathDeleteOnClose(Path path, PathKind kind) = 0;
		virtual void SearchPath(std::string_view path, std::string_view filename) = 0;
	};
}
