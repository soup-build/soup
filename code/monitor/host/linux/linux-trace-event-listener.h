// <copyright file="linux-trace-event-listener.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "ilinux-system-monitor.h"
#include "tracee-gone-exception.h"

namespace Monitor::Linux {
	struct SysCallStatus {
		long Command;
		long Return;
		long Error;
		std::array<long, 6> Arguments;
	};

	typedef union {
		long val;
		int32_t intData[sizeof(long) / sizeof(int32_t)];
		char data[sizeof(long)];
	} dissected_long_t;

	/// <summary>
	/// The event listener knows how to parse an incoming message and pass it along to the
	/// registered monitor.
	/// </summary>
	class LinuxTraceEventListener {
	private:
		// The most that is read of a string of the traced task, a longer one is cut off
		static constexpr size_t MaxStringSize = PATH_MAX;

		// Input
		std::shared_ptr<ILinuxSystemMonitor> m_monitor;

		// The path a directory was opened by, found by the path the kernel has for it.
		// A listing is reported by the first so that it is the same path as the open,
		// which differs from the second when a link is on the way.
		std::unordered_map<std::string, std::string> m_openedDirectoryPaths;

	public:
		/// <summary>
		/// Initializes a new instance of the <see cref='LinuxTraceEventListener'/> class.
		/// </summary>
		LinuxTraceEventListener(std::shared_ptr<ILinuxSystemMonitor> monitor)
			: m_monitor(std::move(monitor)) {
		}

		void LogError(std::string_view message) {
			m_monitor->OnError(message);
		}

		/// <summary>
		/// A traced task has replaced its image. The executable is an input of the
		/// operation even though it is never opened through a traced system call.
		/// </summary>
		void ProcessExec(pid_t pid) {
			auto link = std::format("/proc/{}/exe", pid);
			char buffer[4096];
			auto length = readlink(link.c_str(), buffer, sizeof(buffer) - 1);
			if (length > 0)
				m_monitor->OnExecve(std::string_view(buffer, length), 0);
		}

		void ProcessSysCall(pid_t pid) {
			auto registers = GetSysCallArgs(pid);
			auto args = registers.Arguments;
			auto result = registers.Return;
			switch (registers.Command) {
				// FileApi
				case SCMP_SYS(creat): {
					// creat(path, mode)
					auto path = std::string();
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, path))
						m_monitor->OnCreat(path, result);
					break;
				}
				case SCMP_SYS(link): {
					// link(oldpath, newpath)
					auto oldpath = std::string();
					auto newpath = std::string();
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, oldpath) &&
						TryReadPath(pid, AT_FDCWD, args[1], registers, newpath))
						m_monitor->OnLink(oldpath, newpath, result);
					break;
				}
				case SCMP_SYS(linkat): {
					// linkat(olddirfd, oldpath, newdirfd, newpath, flags)
					auto olddirfd = (int32_t)args[0];
					auto oldpath = std::string();
					auto newdirfd = (int32_t)args[2];
					auto newpath = std::string();
					auto flags = (int32_t)args[4];
					if (TryReadPath(pid, olddirfd, args[1], registers, oldpath) &&
						TryReadPath(pid, newdirfd, args[3], registers, newpath))
						m_monitor->OnLinkAt(olddirfd, oldpath, newdirfd, newpath, flags, result);
					break;
				}
				case SCMP_SYS(mkdir): {
					// mkdir(path, mode)
					auto path = std::string();
					auto mode = (uint32_t)args[1];
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, path))
						m_monitor->OnMkdir(path, mode, result);
					break;
				}
				case SCMP_SYS(mkdirat): {
					// mkdirat(dirfd, path, mode)
					auto dirfd = (int32_t)args[0];
					auto path = std::string();
					auto mode = (uint32_t)args[2];
					if (TryReadPath(pid, dirfd, args[1], registers, path))
						m_monitor->OnMkdirAt(dirfd, path, mode, result);
					break;
				}
				case SCMP_SYS(open): {
					// open(path, flags, mode)
					auto path = std::string();
					auto oflag = (int32_t)args[1];
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, path)) {
						m_monitor->OnOpen(
							path,
							oflag,
							result,
							registers.Error,
							FindOpenTarget(pid, path, oflag, registers));
					}
					break;
				}
				case SCMP_SYS(openat): {
					// openat(dirfd, path, flags, mode)
					auto dirfd = (int32_t)args[0];
					auto path = std::string();
					auto oflag = (int32_t)args[2];
					if (TryReadPath(pid, dirfd, args[1], registers, path)) {
						m_monitor->OnOpenAt(
							dirfd,
							path,
							oflag,
							result,
							registers.Error,
							FindOpenTarget(pid, path, oflag, registers));
					}
					break;
				}
				case SCMP_SYS(openat2): {
					// openat2(dirfd, path, how, size)
					auto dirfd = (int32_t)args[0];
					auto path = std::string();
					int32_t oflag = 0;
					if (TryReadPath(pid, dirfd, args[1], registers, path) &&
						TryReadOpenHowFlags(pid, args[2], registers, oflag)) {
						m_monitor->OnOpenAt2(
							dirfd,
							path,
							oflag,
							result,
							registers.Error,
							FindOpenTarget(pid, path, oflag, registers));
					}
					break;
				}
				case SCMP_SYS(rename): {
					// rename(oldpath, newpath)
					auto oldpath = std::string();
					auto newpath = std::string();
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, oldpath) &&
						TryReadPath(pid, AT_FDCWD, args[1], registers, newpath)) {
						m_monitor->OnRename(
							oldpath, newpath, result, FindRenamedTarget(pid, newpath, result));
					}
					break;
				}
				case SCMP_SYS(renameat): {
					// renameat(olddirfd, oldpath, newdirfd, newpath)
					auto oldfd = (int32_t)args[0];
					auto oldpath = std::string();
					auto newfd = (int32_t)args[2];
					auto newpath = std::string();
					if (TryReadPath(pid, oldfd, args[1], registers, oldpath) &&
						TryReadPath(pid, newfd, args[3], registers, newpath)) {
						m_monitor->OnRenameAt(
							oldfd,
							oldpath,
							newfd,
							newpath,
							result,
							FindRenamedTarget(pid, newpath, result));
					}
					break;
				}
				case SCMP_SYS(renameat2): {
					// renameat2(olddirfd, oldpath, newdirfd, newpath, flags)
					auto oldfd = (int32_t)args[0];
					auto oldpath = std::string();
					auto newfd = (int32_t)args[2];
					auto newpath = std::string();
					auto flags = (uint32_t)args[4];
					if (TryReadPath(pid, oldfd, args[1], registers, oldpath) &&
						TryReadPath(pid, newfd, args[3], registers, newpath)) {
						// After an exchange the old name is what the new name was
						auto exchangedTarget = (flags & RenameExchange) != 0
												   ? FindRenamedTarget(pid, oldpath, result)
												   : PathQueryTarget::None;
						m_monitor->OnRenameAt2(
							oldfd,
							oldpath,
							newfd,
							newpath,
							flags,
							result,
							FindRenamedTarget(pid, newpath, result),
							exchangedTarget);
					}
					break;
				}
				case SCMP_SYS(rmdir): {
					// rmdir(path)
					auto pathname = std::string();
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, pathname))
						m_monitor->OnRmdir(pathname, result);
					break;
				}
				case SCMP_SYS(getdents):
				case SCMP_SYS(getdents64): {
					// getdents64(fd, dirp, count)
					if (result != -1) {
						auto fd = (int32_t)args[0];
						m_monitor->OnGetDents(FindEnumeratedDirectory(pid, fd), result);
					}
					break;
				}
				case SCMP_SYS(stat):
				case SCMP_SYS(lstat): {
					// stat(path, buf)
					auto path = std::string();
					if (TryReadQueryPath(pid, AT_FDCWD, args[0], registers, path)) {
						bool followSymlinks = registers.Command == SCMP_SYS(stat);
						auto target = PathQueryTarget::File;
						if (result != -1)
							target = ReadStatTarget(pid, path, args[1], false, followSymlinks);
						m_monitor->OnStat(path, followSymlinks, result, registers.Error, target);
					}
					break;
				}
				case SCMP_SYS(newfstatat):
				case SCMP_SYS(statx): {
					// newfstatat(dirfd, path, buf, flags)
					// statx(dirfd, path, flags, mask, buf)
					auto dirfd = (int32_t)args[0];
					auto path = std::string();
					if (TryReadQueryPath(pid, dirfd, args[1], registers, path)) {
						bool isStatx = registers.Command == SCMP_SYS(statx);
						auto flags = (int32_t)(isStatx ? args[2] : args[3]);
						bool followSymlinks = (flags & AT_SYMLINK_NOFOLLOW) == 0;
						auto target = PathQueryTarget::File;
						if (result != -1) {
							target = ReadStatTarget(
								pid, path, isStatx ? args[4] : args[2], isStatx, followSymlinks);
						}
						m_monitor->OnStat(path, followSymlinks, result, registers.Error, target);
					}
					break;
				}
				case SCMP_SYS(access): {
					// access(path, mode)
					auto path = std::string();
					if (TryReadQueryPath(pid, AT_FDCWD, args[0], registers, path)) {
						auto target = PathQueryTarget::File;
						if (result != -1)
							target = FindPathTarget(pid, path, true);
						m_monitor->OnAccess(path, true, result, registers.Error, target);
					}
					break;
				}
				case SCMP_SYS(faccessat):
				case SCMP_SYS(faccessat2): {
					// faccessat(dirfd, path, mode), the system call has no flags
					// faccessat2(dirfd, path, mode, flags)
					auto dirfd = (int32_t)args[0];
					auto path = std::string();
					if (TryReadQueryPath(pid, dirfd, args[1], registers, path)) {
						auto flags =
							registers.Command == SCMP_SYS(faccessat2) ? (int32_t)args[3] : 0;
						bool followSymlinks = (flags & AT_SYMLINK_NOFOLLOW) == 0;
						auto target = PathQueryTarget::File;
						if (result != -1)
							target = FindPathTarget(pid, path, followSymlinks);
						m_monitor->OnAccess(path, followSymlinks, result, registers.Error, target);
					}
					break;
				}
				case SCMP_SYS(readlink):
				case SCMP_SYS(readlinkat): {
					// readlink(path, buf, size)
					// readlinkat(dirfd, path, buf, size)
					bool isAt = registers.Command == SCMP_SYS(readlinkat);
					auto dirfd = isAt ? (int32_t)args[0] : AT_FDCWD;
					auto path = std::string();
					if (TryReadQueryPath(pid, dirfd, isAt ? args[1] : args[0], registers, path)) {
						m_monitor->OnReadLink(
							path, result, registers.Error, FindReadLinkTarget(pid, path, registers));
					}
					break;
				}
				case SCMP_SYS(symlink):
				case SCMP_SYS(symlinkat): {
					// symlink(target, linkpath)
					// symlinkat(target, newdirfd, linkpath)
					bool isAt = registers.Command == SCMP_SYS(symlinkat);
					auto newdirfd = isAt ? (int32_t)args[1] : AT_FDCWD;
					auto linkpath = std::string();
					if (TryReadPath(pid, newdirfd, isAt ? args[2] : args[1], registers, linkpath)) {
						m_monitor->OnSymlink(
							linkpath, result, FindRenamedTarget(pid, linkpath, result));
					}
					break;
				}
				case SCMP_SYS(unlink): {
					// unlink(path)
					auto pathname = std::string();
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, pathname))
						m_monitor->OnUnlink(pathname, result);
					break;
				}
				case SCMP_SYS(unlinkat): {
					// unlinkat(dirfd, path, flags)
					auto dirfd = (int32_t)args[0];
					auto pathname = std::string();
					auto flags = (int32_t)args[2];
					if (TryReadPath(pid, dirfd, args[1], registers, pathname)) {
						if ((flags & AT_REMOVEDIR) != 0)
							m_monitor->OnRmdir(pathname, result);
						else
							m_monitor->OnUnlink(pathname, result);
					}
					break;
				}
				case SCMP_SYS(truncate): {
					// truncate(path, length)
					auto path = std::string();
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, path))
						m_monitor->OnTruncate(path, result);
					break;
				}
				case SCMP_SYS(utime):
				case SCMP_SYS(utimes):
				case SCMP_SYS(utimensat):
				case SCMP_SYS(futimesat): {
					// utime(path, times)
					// utimes(path, times)
					// utimensat(dirfd, path, times, flags)
					// futimesat(dirfd, path, times)
					bool isAt = registers.Command == SCMP_SYS(utimensat) ||
								registers.Command == SCMP_SYS(futimesat);
					auto dirfd = isAt ? (int32_t)args[0] : AT_FDCWD;
					auto path = std::string();

					// Without a path the call is about the file descriptor, as futimens is.
					// Calls on a file descriptor are not traced.
					if (TryReadQueryPath(pid, dirfd, isAt ? args[1] : args[0], registers, path))
						m_monitor->OnUtime(path, result, FindRenamedTarget(pid, path, result));
					break;
				}
				case SCMP_SYS(mknod):
				case SCMP_SYS(mknodat): {
					// mknod(path, mode, dev)
					// mknodat(dirfd, path, mode, dev)
					bool isAt = registers.Command == SCMP_SYS(mknodat);
					auto dirfd = isAt ? (int32_t)args[0] : AT_FDCWD;
					auto path = std::string();
					if (TryReadPath(pid, dirfd, isAt ? args[1] : args[0], registers, path))
						m_monitor->OnMknod(path, result);
					break;
				}
				case SCMP_SYS(bind): {
					// bind(sockfd, addr, addrlen)
					auto path = std::string();
					if (TryReadSocketPath(pid, args[1], (uint32_t)args[2], registers, path))
						m_monitor->OnBind(path, result);
					break;
				}

				// ProcessApi
				case SCMP_SYS(clone): {
					// clone(flags, stack, parent_tid, child_tid, tls)
					m_monitor->OnClone(result);
					break;
				}
				case SCMP_SYS(clone3): {
					// clone3(args, size)
					m_monitor->OnClone3(result);
					break;
				}
				case SCMP_SYS(execve):
				case SCMP_SYS(execveat): {
					// execve(path, argv, envp)
					// execveat(dirfd, path, argv, envp, flags)
					// Only reached when the call failed, a successful exec is recorded
					// from the exec event with the resolved executable
					break;
				}
				case SCMP_SYS(fork): {
					// fork()
					m_monitor->OnFork(result);
					break;
				}
				case SCMP_SYS(vfork): {
					// vfork()
					m_monitor->OnVFork(result);
					break;
				}
				default: {
					throw std::runtime_error(
						std::format("Unknown system call type {0}", registers.Command));
				}
			}
		}

	private:
		// RENAME_EXCHANGE of renameat2
		static constexpr uint32_t RenameExchange = 1 << 1;

		/// <summary>
		/// Read a path argument that is relative to a directory file descriptor or to the
		/// working directory of the traced task.
		/// Returns false when the system call failed and the argument does not point to
		/// readable memory. Whatever the reason of the failure was (a bad pointer gives
		/// EFAULT, but the call may just as well have failed on another argument before
		/// the path was looked at), a failed call with a path that cannot be read is the
		/// business of the traced program and leaves nothing to record. It is only an
		/// error of the build when the call succeeded and what it accessed cannot be told.
		/// </summary>
		bool TryReadPath(
			pid_t pid, int32_t dirfd, long addr, const SysCallStatus &status, std::string &path) {
			auto value = ReadNullTerminatedStringValue(pid, addr);
			if (!value.has_value()) {
				SkipUnreadableArgument(status, "path");
				return false;
			}

			path = ResolveDirectoryRelativePath(pid, dirfd, std::move(value.value()));
			return true;
		}

		/// <summary>
		/// Read the flags of the struct open_how argument of openat2, its first field.
		/// Returns false under the same conditions as TryReadPath.
		/// </summary>
		bool TryReadOpenHowFlags(pid_t pid, long addr, const SysCallStatus &status, int32_t &flags) {
			errno = 0;
			auto how = ptrace(PTRACE_PEEKDATA, pid, addr, 0);
			if (how == -1 && errno != 0) {
				if (errno == ESRCH)
					throw TraceeGoneException();
				if (errno != EFAULT && errno != EIO)
					throw std::runtime_error("Failed to read open_how");

				SkipUnreadableArgument(status, "open_how");
				return false;
			}

			flags = (int32_t)how;
			return true;
		}

		/// <summary>
		/// Read the path of a socket address that names a file, which bind creates.
		/// Returns false for any other address and under the same conditions as
		/// TryReadPath.
		/// </summary>
		bool TryReadSocketPath(
			pid_t pid, long addr, uint32_t length, const SysCallStatus &status, std::string &path) {
			// x86-64: the first word holds sun_family and the start of sun_path
			static_assert(offsetof(struct sockaddr_un, sun_path) == 2);
			const uint32_t PathOffset = 2;
			const int PathShift = 16;

			auto hasPath = false;
			unsigned long word = 0;
			if (length <= PathOffset) {
				// No name, the kernel picks one that is not in the file system
			} else if (!TryReadWord(pid, addr, word)) {
				SkipUnreadableArgument(status, "socket address");
			} else if ((sa_family_t)word == AF_UNIX && ((word >> PathShift) & 0xff) != 0) {
				// A name that starts with a NUL byte is not in the file system either
				auto value = ReadNullTerminatedStringValue(pid, addr + PathOffset);
				if (!value.has_value()) {
					SkipUnreadableArgument(status, "socket address");
				} else {
					// The length ends a path that has no NUL byte
					if (value->size() > length - PathOffset)
						value->resize(length - PathOffset);

					path = ResolveDirectoryRelativePath(pid, AT_FDCWD, std::move(value.value()));
					hasPath = true;
				}
			}

			return hasPath;
		}

		/// <summary>
		/// An argument of a system call does not point to readable memory. Throws when
		/// the call succeeded, a failed call is skipped.
		/// </summary>
		void SkipUnreadableArgument(const SysCallStatus &status, std::string_view argument) {
			if (status.Return != -1) {
				throw std::runtime_error(
					std::format("Failed to read the {} of a system call that succeeded", argument));
			}

			// The kernel reports a bad pointer as EFAULT. With any other error it may have
			// read the argument before the program changed the memory, and a failed
			// access that would have been recorded is lost
			if (status.Error != EFAULT) {
				Log::Diag(
					"Skipped system call {} that failed with error {}: its {} could not be read",
					status.Command,
					status.Error,
					argument);
			}
		}

		/// <summary>
		/// Read the path argument of a call that asks about a path. Returns false when
		/// there is no path or the call failed, and throws when the call succeeded and
		/// what it asked about cannot be told.
		/// </summary>
		bool TryReadQueryPath(
			pid_t pid, int32_t dirfd, long addr, const SysCallStatus &status, std::string &path) {
			auto hasPath = false;

			// NULL or empty means the call is about the file descriptor
			if (addr != 0) {
				auto value = ReadNullTerminatedStringValue(pid, addr);
				if (!value.has_value()) {
					SkipUnreadableArgument(status, "path");
				} else if (!value->empty()) {
					// Still relative when the directory is not known
					if (value->size() < MaxStringSize)
						path = ResolveDirectoryRelativePath(pid, dirfd, std::move(value.value()));

					hasPath = path.starts_with('/');
					if (!hasPath && status.Return != -1) {
						throw std::runtime_error(
							"Failed to resolve the path of a system call that succeeded");
					}
				}
			}

			return hasPath;
		}

		/// <summary>
		/// What a successful stat call was about, from the mode the kernel wrote to
		/// the result buffer of the traced task
		/// </summary>
		PathQueryTarget ReadStatTarget(
			pid_t pid, const std::string &path, long buffer, bool isStatx, bool followSymlinks) {
			// x86-64: one word at offset 24 holds st_mode of struct stat (32 bits at 24)
			// or stx_mode of struct statx (16 bits at 28)
			static_assert(offsetof(struct stat, st_mode) == 24);
			static_assert(sizeof(((struct stat *)nullptr)->st_mode) == 4);
			static_assert(offsetof(struct statx, stx_mode) == 28);
			static_assert(sizeof(((struct statx *)nullptr)->stx_mode) == 2);
			const int ModeWordOffset = 24;
			const int StatxModeShift = 32;

			mode_t mode = 0;
			unsigned long word = 0;
			if (buffer != 0 && TryReadWord(pid, buffer + ModeWordOffset, word)) {
				mode = isStatx ? (mode_t)((word >> StatxModeShift) & 0xffff)
							   : (mode_t)(word & 0xffffffff);
			}

			auto target = PathQueryTarget::File;
			if (S_ISDIR(mode)) {
				target = PathQueryTarget::Directory;
			} else if (S_ISLNK(mode)) {
				target = FindLinkTarget(pid, path);
			} else if ((mode & S_IFMT) == 0) {
				// No type: the buffer was not readable, or statx was not asked for it
				target = FindPathTarget(pid, path, followSymlinks);
			}

			return target;
		}

		/// <summary>
		/// What a readlink call was about
		/// </summary>
		PathQueryTarget FindReadLinkTarget(
			pid_t pid, const std::string &path, const SysCallStatus &registers) {
			auto target = PathQueryTarget::File;
			if (registers.Return != -1) {
				// A symbolic link, what counts for the build is where it leads
				target = FindLinkTarget(pid, path);
			} else if (registers.Error == EINVAL) {
				// Exists and is not a symbolic link
				target = FindPathTarget(pid, path, false);
			}

			return target;
		}

		/// <summary>
		/// The path of the traced task as reached from this process, the task may have
		/// another root directory. A symbolic link with an absolute target is still
		/// followed from the root of this process.
		/// </summary>
		static std::string GetTraceePath(pid_t pid, const std::string &path) {
			return std::format("/proc/{}/root{}", pid, path);
		}

		/// <summary>
		/// What an existing path is when no call result tells, as for access
		/// </summary>
		PathQueryTarget FindPathTarget(pid_t pid, const std::string &path, bool followSymlinks) {
			auto traceePath = GetTraceePath(pid, path);
			auto target = PathQueryTarget::File;
			struct stat status;
			auto isFound = followSymlinks ? stat(traceePath.c_str(), &status) == 0
										  : lstat(traceePath.c_str(), &status) == 0;
			if (isFound) {
				if (S_ISLNK(status.st_mode))
					target = FindLinkTarget(pid, path);
				else if (S_ISDIR(status.st_mode))
					target = PathQueryTarget::Directory;
			}

			return target;
		}

		/// <summary>
		/// The path the kernel has for an open file descriptor of the traced task
		/// </summary>
		bool TryReadDescriptorPath(pid_t pid, int32_t fd, std::string &path) {
			auto descriptorPath = std::format("/proc/{}/fd/{}", pid, fd);
			char buffer[PATH_MAX + 1];
			auto length = readlink(descriptorPath.c_str(), buffer, sizeof(buffer));
			if (length == (ssize_t)sizeof(buffer))
				throw std::runtime_error("The path of a file descriptor is too long to read");

			auto isRead = length > 0;
			if (isRead)
				path = std::string(buffer, length);

			return isRead;
		}

		/// <summary>
		/// The directory behind a file descriptor whose entries were read
		/// </summary>
		std::string FindEnumeratedDirectory(pid_t pid, int32_t fd) {
			auto directory = std::string();
			if (!TryReadDescriptorPath(pid, fd, directory)) {
				// Another thread can end the process while this one is stopped
				errno = 0;
				ptrace(PTRACE_PEEKUSER, pid, 0, 0);
				if (errno == ESRCH)
					throw TraceeGoneException();

				throw std::runtime_error(
					"Failed to find the directory a system call that succeeded enumerated");
			}

			auto findOpened = m_openedDirectoryPaths.find(directory);
			if (findOpened != m_openedDirectoryPaths.end())
				directory = findOpened->second;

			return directory;
		}

		/// <summary>
		/// What an open call opened, or what is in the way of one that failed
		/// </summary>
		PathQueryTarget FindOpenTarget(
			pid_t pid, const std::string &path, int32_t flags, const SysCallStatus &status) {
			auto followSymlinks = (flags & O_NOFOLLOW) == 0;
			auto target = PathQueryTarget::None;
			if (status.Return != -1) {
				// Asked of the file descriptor so that the answer is about the opened
				// file even when the path was replaced since
				auto descriptorPath = std::format("/proc/{}/fd/{}", pid, status.Return);
				struct stat opened;
				if (stat(descriptorPath.c_str(), &opened) == 0) {
					target = S_ISDIR(opened.st_mode) ? PathQueryTarget::Directory
													 : PathQueryTarget::File;

					auto openedPath = std::string();
					if (target == PathQueryTarget::Directory &&
						TryReadDescriptorPath(pid, status.Return, openedPath)) {
						m_openedDirectoryPaths.insert_or_assign(std::move(openedPath), path);
					}
				} else {
					// Another thread can close the file descriptor
					target = FindExistingTarget(pid, path, followSymlinks);
				}

				if (target == PathQueryTarget::None) {
					throw std::runtime_error(
						"Failed to find what a system call that succeeded opened");
				}
			} else if (status.Error != ENOENT) {
				// Nothing for a path that cannot be looked at either
				target = FindExistingTarget(pid, path, followSymlinks);
			}

			return target;
		}

		/// <summary>
		/// What a successful rename, symlink or write time call left at a path. A link
		/// is what it leads to, as it is when it is read.
		/// </summary>
		PathQueryTarget FindRenamedTarget(pid_t pid, const std::string &path, int32_t result) {
			auto target = PathQueryTarget::None;
			if (result != -1) {
				target = FindExistingTarget(pid, path, true);
				if (target == PathQueryTarget::None) {
					throw std::runtime_error(
						"Failed to find what a system call that succeeded left at its path");
				}
			}

			return target;
		}

		/// <summary>
		/// What is at a path, nothing when it cannot be looked at
		/// </summary>
		PathQueryTarget FindExistingTarget(
			pid_t pid, const std::string &path, bool followSymlinks) {
			auto traceePath = GetTraceePath(pid, path);
			auto target = PathQueryTarget::None;
			struct stat found;
			if (lstat(traceePath.c_str(), &found) == 0) {
				if (S_ISLNK(found.st_mode))
					target = followSymlinks ? FindLinkTarget(pid, path) : PathQueryTarget::File;
				else if (S_ISDIR(found.st_mode))
					target = PathQueryTarget::Directory;
				else
					target = PathQueryTarget::File;
			}

			return target;
		}

		/// <summary>
		/// What a symbolic link leads to
		/// </summary>
		PathQueryTarget FindLinkTarget(pid_t pid, const std::string &path) {
			auto traceePath = GetTraceePath(pid, path);
			auto target = PathQueryTarget::File;
			struct stat status;
			if (stat(traceePath.c_str(), &status) == 0) {
				if (S_ISDIR(status.st_mode))
					target = PathQueryTarget::Directory;
			} else if (errno == ENOENT || errno == ENOTDIR || errno == ELOOP) {
				target = PathQueryTarget::DanglingLink;
			}

			return target;
		}

		/// <summary>
		/// Read one word from the memory of the traced task. Returns false when the
		/// address is not readable.
		/// </summary>
		bool TryReadWord(pid_t pid, long addr, unsigned long &value) {
			errno = 0;
			auto word = ptrace(PTRACE_PEEKDATA, pid, addr, 0);
			auto isRead = word != -1 || errno == 0;
			if (isRead)
				value = (unsigned long)word;
			else if (errno == ESRCH)
				throw TraceeGoneException();

			return isRead;
		}

		/// <summary>
		/// Resolve a path that is relative to a directory file descriptor or to the working
		/// directory of the traced task, which is not always the directory the operation
		/// was started in. Absolute paths are untouched.
		/// </summary>
		std::string ResolveDirectoryRelativePath(pid_t pid, int32_t dirfd, std::string path) {
			if (path.starts_with('/') || (dirfd == AT_FDCWD && path.empty()))
				return path;

			auto link = dirfd == AT_FDCWD ?
				std::format("/proc/{}/cwd", pid) :
				std::format("/proc/{}/fd/{}", pid, dirfd);
			char buffer[4096];
			auto length = readlink(link.c_str(), buffer, sizeof(buffer) - 1);
			if (length <= 0)
				return path;

			auto directory = std::string(buffer, length);
			if (path.empty() || path == ".")
				return directory;
			if (!directory.ends_with('/'))
				directory += '/';
			return directory + path;
		}

		SysCallStatus GetSysCallArgs(pid_t pid) {
			user_regs_struct regs;
			iovec io;
			io.iov_base = &regs;
			io.iov_len = sizeof(regs);

			if (ptrace(PTRACE_GETREGSET, pid, (void *)NT_PRSTATUS, (void *)&io) == -1) {
				if (errno == ESRCH)
					throw TraceeGoneException();
				throw std::runtime_error("PTRACE_GETREGSET failed");
			}

			auto returnValue = (long)regs.rax;
			auto error = 0;
			if (returnValue < 0) {
				error = -returnValue;
				returnValue = -1;
			}

			return {(long)regs.orig_rax,
					returnValue,
					error,
					std::array<long, 6>({
						(long)regs.rdi,
						(long)regs.rsi,
						(long)regs.rdx,
						(long)regs.r10,
						(long)regs.r8,
						(long)regs.r9,
					})};
		}

		/// <summary>
		/// Read a string from the memory of the traced task. Returns no value when the
		/// address, or any part of the string before its end, is not readable.
		/// </summary>
		std::optional<std::string> ReadNullTerminatedStringValue(pid_t pid, long addr) {
			auto result = std::string(MaxStringSize, '\0');

			char *laddr = result.data();

			unsigned long len = MaxStringSize;
			unsigned int nread = 0;
			unsigned int residue = addr & (sizeof(long) - 1);
			void *const orig_addr = laddr;

			// aligned address
			addr &= -sizeof(long);

			while (len) {
				errno = 0;
				dissected_long_t u = {.val = ptrace(PTRACE_PEEKDATA, pid, addr, 0)};

				switch (errno) {
					case 0:
						break;
					case ESRCH:
						throw TraceeGoneException();
					case EINVAL:
						throw std::runtime_error("Could be seen if the process is gone");
					case EFAULT:
					case EIO:
						// A bad pointer passed by the traced program
						return std::nullopt;
					case EPERM:
						throw std::runtime_error("address space is inaccessible");
					default:
						throw std::runtime_error("all the rest is strange and should be reported");
				}

				unsigned long m = std::min(sizeof(long) - residue, len);
				memcpy(laddr, &u.data[residue], m);

				// Only the bytes after the starting offset of this word were copied
				unsigned int start = residue;
				while (residue < sizeof(long)) {
					if (u.data[residue++] == '\0') {
						result.resize(nread + (residue - 1 - start));
						return result;
					}
				}

				residue = 0;
				addr += sizeof(long);
				laddr += m;
				nread += m;
				len -= m;
			}

			return result;
		}
	};
}
