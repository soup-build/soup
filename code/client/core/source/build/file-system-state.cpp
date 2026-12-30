// <copyright file="file-system-state.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <chrono>
#include <functional>
#include <mutex>
#include <optional>
#include <set>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>

export module Soup.Core:FileSystemState;

import Opal;
import :FormatUtils;

using namespace Opal;

export namespace Soup::Core {
	using FileId = uint32_t;

	struct string_hash {
		using hash_type = std::hash<std::string_view>;
		using is_transparent = void;

		std::size_t operator()(const char *str) const {
			return hash_type{}(str);
		}
		std::size_t operator()(std::string_view str) const {
			return hash_type{}(str);
		}
		std::size_t operator()(std::string const &str) const {
			return hash_type{}(str);
		}
	};

	struct DirectoryState {
		std::set<std::string> Files;
		std::unordered_map<std::string, DirectoryState, string_hash, std::equal_to<>>
			ChildDirectories;
	};

	/// <summary>
	/// The complete set of known files that tracking the active change state
	/// during execution
	/// </summary>
	class FileSystemState {
	private:
		std::optional<std::chrono::time_point<std::chrono::file_clock>> _startTime;

		// The maximum id that has been used for files
		// Used to ensure unique ids are generated across the entire system
		FileId _maxFileId;

		std::unordered_map<FileId, Path> _files;
		std::unordered_map<std::string, FileId> _fileLookup;

		std::unordered_map<std::string, DirectoryState, string_hash, std::equal_to<>>
			_directoryLookup;

		std::unordered_map<FileId, std::optional<std::chrono::time_point<std::chrono::file_clock>>>
			_writeCache;

		// The files whose cached write time was read from a directory
		std::unordered_set<FileId> _directoryCache;

		// Thread safe hammer
		mutable std::shared_mutex _mutex;

	public:
		/// <summary>
		/// Initializes a new instance of the <see cref="FileSystemState"/>
		/// class.
		/// </summary>
		FileSystemState()
			: _startTime(std::nullopt),
			  _maxFileId(0),
			  _files(),
			  _fileLookup(),
			  _directoryLookup(),
			  _writeCache(),
			  _mutex() {
		}
		FileSystemState(std::chrono::time_point<std::chrono::file_clock> startTime)
			: _startTime(startTime),
			  _maxFileId(0),
			  _files(),
			  _fileLookup(),
			  _directoryLookup(),
			  _writeCache(),
			  _mutex() {
		}

		/// <summary>
		/// Initializes a new instance of the <see cref="FileSystemState"/>
		/// class.
		/// </summary>
		FileSystemState(FileId maxFileId, std::unordered_map<FileId, Path> files)
			: FileSystemState(maxFileId, std::move(files), {}, {}) {
		}

		/// <summary>
		/// Initializes a new instance of the <see cref="FileSystemState"/>
		/// class.
		/// </summary>
		FileSystemState(
			FileId maxFileId,
			std::unordered_map<FileId, Path> files,
			std::unordered_map<std::string, DirectoryState, string_hash, std::equal_to<>>
				directoryLookup,
			std::unordered_map<
				FileId,
				std::optional<std::chrono::time_point<std::chrono::file_clock>>> writeCache)
			: _maxFileId(maxFileId),
			  _files(std::move(files)),
			  _fileLookup(),
			  _directoryLookup(std::move(directoryLookup)),
			  _writeCache(std::move(writeCache)),
			  _mutex() {
			// Build up the reverse lookup for new files
			for (const auto &[key, value] : _files) {
				auto insertResult = _fileLookup.emplace(value.ToString(), key);
				if (!insertResult.second)
					throw std::runtime_error("The file was not unique in the provided set.");
			}

			// A write time that is provided has its path to say what it was read from
			for (const auto &[key, value] : _writeCache) {
				if (value.has_value() && !GetFilePathUnsafe(key).HasFileName())
					_directoryCache.insert(key);
			}
		}

		/// <summary>
		/// Get Files
		/// Note: Used to write state at end
		/// </summary>
		const std::unordered_map<FileId, Path> &GetFiles() const {
			return _files;
		}

		/// <summary>
		/// Get the max unique file id
		/// Note: Used to write state at end
		/// </summary>
		FileId GetMaxFileId() const {
			return _maxFileId;
		}

		/// <summary>
		/// Update the write times for the provided set of files
		/// </summary>
		void InvalidateFileWriteTimes(const std::vector<FileId> &files) {
			auto lock = std::unique_lock<std::shared_mutex>(_mutex);
			for (auto file : files) {
				InvalidateFileWriteTime(file);
			}
		}

		/// <summary>
		/// Invalidate the write time of the directories the files are in, which changes
		/// when a file is added or removed
		/// </summary>
		void InvalidateParentDirectoryWriteTimes(const std::vector<FileId> &files) {
			auto lock = std::unique_lock<std::shared_mutex>(_mutex);
			for (auto file : files) {
				// A directory nothing has asked about has no write time to forget
				FileId directory;
				if (TryFindFileIdUnsafe(GetFilePathUnsafe(file).GetParent(), directory))
					InvalidateFileWriteTime(directory);
			}
		}

		/// <summary>
		/// Find the write time for a given file id
		/// </summary>
		std::optional<std::chrono::time_point<std::chrono::file_clock>> GetLastWriteTime(
			FileId file) {
			bool isDirectory;
			return GetLastWriteTime(file, isDirectory);
		}

		/// <summary>
		/// Find the write time for a given file id and whether a directory was found there
		/// </summary>
		std::optional<std::chrono::time_point<std::chrono::file_clock>> GetLastWriteTime(
			FileId file, bool &isDirectory) {
			{
				// Attempt read only check for existing entry
				auto lock = std::shared_lock<std::shared_mutex>(_mutex);
				auto findResult = _writeCache.find(file);
				if (findResult != _writeCache.end()) {
					isDirectory = _directoryCache.contains(file);
					return findResult->second;
				}
			}

			return CheckFileWriteTime(file, isDirectory);
		}

		/// <summary>
		/// Convert a set of file paths to file ids
		/// </summary>
		std::vector<FileId> ToFileIds(
			const std::vector<Path> &files, const Path &workingDirectory) {
			auto result = std::vector<FileId>();
			for (auto &file : files) {
				result.push_back(ToFileId(file, workingDirectory));
			}

			return result;
		}

		/// <summary>
		/// Convert a file path to file id
		/// </summary>
		FileId ToFileId(const Path &file, const Path &workingDirectory) {
			auto &absolutePath = file.HasRoot() ? file : workingDirectory + file;
			return ToFileId(absolutePath);
		}

		FileId ToFileId(const Path &file) {
			auto lock = std::unique_lock<std::shared_mutex>(_mutex);

			if (!file.HasRoot())
				throw std::runtime_error("File paths must be absolute to resolve to an id");

			// Check if the file is already known
			FileId result;
			if (!TryFindFileIdUnsafe(file, result)) {
				// Insert the new file
				result = ++_maxFileId;
				auto insertResult = _files.emplace(result, file);
				if (!insertResult.second)
					throw std::runtime_error(
						"The provided file id already "
						"exists in the file system state");

				auto insertLookupResult = _fileLookup.emplace(file.ToString(), result);
				if (!insertLookupResult.second)
					throw std::runtime_error(
						"The file was not unique even though we just failed to "
						"find it");
			}

			return result;
		}

		/// <summary>
		/// Find an file id
		/// </summary>
		bool TryFindFileId(const Path &file, FileId &fileId) const {
			auto lock = std::shared_lock<std::shared_mutex>(_mutex);

			return TryFindFileIdUnsafe(file, fileId);
		}

		/// <summary>
		/// Find a file path
		/// </summary>
		std::vector<Path> GetFilePaths(const std::vector<FileId> &fileIds) const {
			auto lock = std::shared_lock<std::shared_mutex>(_mutex);

			auto result = std::vector<Path>();
			for (auto &fileId : fileIds) {
				result.push_back(GetFilePathUnsafe(fileId));
			}

			return result;
		}

		/// <summary>
		/// Find a file path
		/// </summary>
		const Path &GetFilePath(FileId fileId) const {
			auto lock = std::shared_lock<std::shared_mutex>(_mutex);

			return GetFilePathUnsafe(fileId);
		}

		/// <summary>
		/// Not thread safe
		/// </summary>
		void PreloadDirectory(const Path &directory, bool trackDirectories) {
#ifdef TRACE_FILE_SYSTEM_STATE
			Log::Diag("PreloadDirectory: {}", directory.ToString());
#endif

			FileId directoryId;
			if (!TryFindFileId(directory, directoryId)) {
				directoryId = ToFileId(directory);

				// Add the requested file as null
				// This will be replaced if the file exists with the find all
				// callback
				auto insertResult = _writeCache.insert_or_assign(directoryId, std::nullopt);

				std::function<void(
					const Path &file, std::chrono::time_point<std::chrono::file_clock>)>
					callback = [&](const Path &file,
								   std::chrono::time_point<std::chrono::file_clock> lastWriteTime) {
						auto &absolutePath = file.HasRoot() ? file : directory + file;

#ifdef TRACE_FILE_SYSTEM_STATE
						Log::Diag("PreloadDirectory: File {}", file.ToString());
#endif

						// Recursively load child directories
						if (!file.IsEmpty() && !absolutePath.HasFileName()) {
							PreloadDirectory(absolutePath, trackDirectories);
						}

						if (trackDirectories) {
							UpdateDirectoryLookup(absolutePath);
						}

						FileId fileId = ToFileId(absolutePath);
						auto insertResult = _writeCache.insert_or_assign(fileId, lastWriteTime);
						if (absolutePath.HasFileName())
							_directoryCache.erase(fileId);
						else
							_directoryCache.insert(fileId);
					};

				// Load the write times for all files in the directory
				// This optimization assumes that most files in a directory are
				// relevant to the build and on windows it is a lot faster to
				// iterate over the files instead of making individual calls
				if (!System::IFileSystem::Current().TryGetDirectoryFilesLastWriteTime(
						directory, callback)) {
					Log::Info("Preload Directory Missing: {}", directory.ToString());
				} else {
					// TLoad up the directory last write time in case it is directly used
					auto findDirectory = _writeCache.find(directoryId);
					if (findDirectory == _writeCache.end() || !findDirectory->second.has_value()) {
						std::chrono::time_point<std::chrono::file_clock> directoryWriteTime;
						if (System::IFileSystem::Current().TryGetLastWriteTime(
								directory, directoryWriteTime)) {
							_writeCache.insert_or_assign(directoryId, directoryWriteTime);
							_directoryCache.insert(directoryId);
						}
					}
				}
			}
		}

		const DirectoryState &GetDirectoryState(const Path &directory) const {
			auto lock = std::shared_lock<std::shared_mutex>(_mutex);

			auto activeDirectory = GetDirectoryState(_directoryLookup, directory.GetRoot());
			const auto directories = directory.DecomposeDirectories();
			for (auto currentDirectory : directories) {
				activeDirectory =
					GetDirectoryState(activeDirectory->ChildDirectories, currentDirectory);
			}

			return *activeDirectory;
		}

	private:
		/// <summary>
		/// The path without a trailing separator, which is how the file system is asked
		/// about a path that can be a file or a directory
		/// </summary>
		static std::string WithoutTrailingSeparator(const Path &file) {
			auto key = file.ToString();
			// A root keeps its separator
			auto isRoot = key == "/" || (key.size() == 3 && key[1] == ':');
			if (key.ends_with('/') && !isRoot)
				key.pop_back();

			return key;
		}

		/// <summary>
		/// Find an file id
		/// </summary>
		bool TryFindFileIdUnsafe(const Path &file, FileId &fileId) const {
			auto findResult = _fileLookup.find(file.ToString());
			if (findResult != _fileLookup.end()) {
				fileId = findResult->second;
				return true;
			} else {
				return false;
			}
		}

		/// <summary>
		/// Find a file path
		/// </summary>
		const Path &GetFilePathUnsafe(FileId fileId) const {
			auto findResult = _files.find(fileId);
			if (findResult != _files.end()) {
				return findResult->second;
			} else {
				throw std::runtime_error("The provided file id does not exist in the files set.");
			}
		}

		const DirectoryState *GetDirectoryState(
			const std::unordered_map<std::string, DirectoryState, string_hash, std::equal_to<>>
				&activeDirectory,
			const std::string_view name) const {
			auto findResult = activeDirectory.find(name);
			if (findResult != activeDirectory.end()) {
				return &findResult->second;
			} else {
				throw std::runtime_error(std::format("Missing directory state {}", name));
			}
		}

		DirectoryState *EnsureDirectoryExists(
			std::unordered_map<std::string, DirectoryState, string_hash, std::equal_to<>>
				&activeDirectory,
			const std::string_view name) {
			auto findResult = activeDirectory.find(name);
			if (findResult != activeDirectory.end()) {
				return &findResult->second;
			} else {
				auto insertResult = activeDirectory.emplace(name, DirectoryState());
				return &insertResult.first->second;
			}
		}

		void UpdateDirectoryLookup(const Path &file) {
			auto activeDirectory = EnsureDirectoryExists(_directoryLookup, file.GetRoot());

			const auto directories = file.DecomposeDirectories();
			for (auto directory : directories) {
				activeDirectory =
					EnsureDirectoryExists(activeDirectory->ChildDirectories, directory);
			}

			if (file.HasFileName()) {
				activeDirectory->Files.insert(std::string(file.GetFileName()));
			}
		}

		/// <summary>
		/// Invalidate the write time for the provided file
		/// </summary>
		void InvalidateFileWriteTime(FileId fileId) {
			_writeCache.erase(fileId);
			_directoryCache.erase(fileId);
		}

		std::string format_time(std::chrono::time_point<std::chrono::file_clock> time) {
			auto sys_time =
				std::chrono::clock_cast<std::chrono::system_clock>(time);
			std::chrono::zoned_time local_time{std::chrono::current_zone(), sys_time};
			return std::format("{:%Y-%m-%d %H:%M:%S}", local_time);
		}

		/// <summary>
		/// Update the write times for the provided file
		/// </summary>
		std::optional<std::chrono::time_point<std::chrono::file_clock>> CheckFileWriteTime(
			FileId fileId, bool &isDirectory) {
			// Acquire exclusive lock to update cache
			auto lock = std::unique_lock<std::shared_mutex>(_mutex);

			auto &filePath = GetFilePathUnsafe(fileId);

			// The file does not exist in the cache
			// Load the actual value and save it for later
			std::optional<std::chrono::time_point<std::chrono::file_clock>> lastWriteTime =
				std::nullopt;
			std::chrono::time_point<std::chrono::file_clock> lastWriteTimeValue;
			// Asked without the separator, as the path may be known as a directory
			// where there is now a file
			isDirectory = false;
			if (System::IFileSystem::Current().TryGetLastWriteTime(
					Path::Parse(WithoutTrailingSeparator(filePath)),
					lastWriteTimeValue,
					isDirectory)) {
				lastWriteTime = lastWriteTimeValue;
			} else {
				isDirectory = false;
			}

			if (lastWriteTime.has_value()) {
				if (_startTime.has_value() && lastWriteTime.value() > _startTime) {
					Log::Warning(
						"File altered after build start [{}] {}",
						format_time(lastWriteTime.value()),
						filePath.ToString());
				}

#ifdef TRACE_FILE_SYSTEM_STATE
				Log::Diag("CheckFileWriteTime: {} {}", filePath.ToString(), format_time(lastWriteTime.value()));
#endif
			}
			else {
#ifdef TRACE_FILE_SYSTEM_STATE
				Log::Diag("CheckFileWriteTime: {} NONE", filePath.ToString());
#endif
			}


			auto insertResult = _writeCache.insert_or_assign(fileId, lastWriteTime);
			if (isDirectory)
				_directoryCache.insert(fileId);
			else
				_directoryCache.erase(fileId);

			return lastWriteTime;
		}
	};
}
