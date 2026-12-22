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
		// Input
		std::shared_ptr<ILinuxSystemMonitor> m_monitor;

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
					auto path = ReadPath(pid, args[0]);
					m_monitor->OnCreat(path, result);
					break;
				}
				case SCMP_SYS(link): {
					auto oldpath = ReadPath(pid, args[0]);
					auto newpath = ReadPath(pid, args[1]);
					m_monitor->OnLink(oldpath, newpath, result);
					break;
				}
				case SCMP_SYS(linkat): {
					auto olddirfd = (int32_t)args[0];
					auto oldpath = ResolveDirectoryRelativePath(
						pid, olddirfd, ReadNullTerminatedStringValue(pid, args[1]));
					auto newdirfd = (int32_t)args[2];
					auto newpath = ResolveDirectoryRelativePath(
						pid, newdirfd, ReadNullTerminatedStringValue(pid, args[3]));
					auto flags = (int32_t)args[4];
					m_monitor->OnLinkAt(olddirfd, oldpath, newdirfd, newpath, flags, result);
					break;
				}
				case SCMP_SYS(mkdir): {
					auto path = ReadPath(pid, args[0]);
					auto mode = (uint32_t)args[1];
					m_monitor->OnMkdir(path, mode, result);
					break;
				}
				case SCMP_SYS(mkdirat): {
					auto dirfd = (int32_t)args[0];
					auto path = ResolveDirectoryRelativePath(
						pid, dirfd, ReadNullTerminatedStringValue(pid, args[1]));
					auto mode = (uint32_t)args[2];
					m_monitor->OnMkdirAt(dirfd, path, mode, result);
					break;
				}
				case SCMP_SYS(open): {
					auto path = ReadPath(pid, args[0]);
					auto oflag = (int32_t)args[1];
					m_monitor->OnOpen(path, oflag, result);
					break;
				}
				case SCMP_SYS(openat): {
					auto dirfd = (int32_t)args[0];
					auto path = ResolveDirectoryRelativePath(
						pid, dirfd, ReadNullTerminatedStringValue(pid, args[1]));
					auto oflag = (int32_t)args[2];
					m_monitor->OnOpenAt(dirfd, path, oflag, result);
					break;
				}
				case SCMP_SYS(openat2): {
					auto dirfd = (int32_t)args[0];
					auto path = ResolveDirectoryRelativePath(
						pid, dirfd, ReadNullTerminatedStringValue(pid, args[1]));

					// The third argument is a struct open_how, its first field is the flags
					errno = 0;
					auto how = ptrace(PTRACE_PEEKDATA, pid, args[2], 0);
					if (how == -1 && errno != 0) {
						if (errno == ESRCH)
							throw TraceeGoneException();
						throw std::runtime_error("Failed to read open_how");
					}

					auto oflag = (int32_t)how;
					m_monitor->OnOpenAt2(dirfd, path, oflag, result);
					break;
				}
				case SCMP_SYS(rename): {
					auto oldpath = ReadPath(pid, args[0]);
					auto newpath = ReadPath(pid, args[1]);
					m_monitor->OnRename(oldpath, newpath, result);
					break;
				}
				case SCMP_SYS(renameat): {
					auto oldfd = (int32_t)args[0];
					auto oldpath = ResolveDirectoryRelativePath(
						pid, oldfd, ReadNullTerminatedStringValue(pid, args[1]));
					auto newfd = (int32_t)args[2];
					auto newpath = ResolveDirectoryRelativePath(
						pid, newfd, ReadNullTerminatedStringValue(pid, args[3]));
					m_monitor->OnRenameAt(oldfd, oldpath, newfd, newpath, result);
					break;
				}
				case SCMP_SYS(renameat2): {
					auto oldfd = (int32_t)args[0];
					auto oldpath = ResolveDirectoryRelativePath(
						pid, oldfd, ReadNullTerminatedStringValue(pid, args[1]));
					auto newfd = (int32_t)args[2];
					auto newpath = ResolveDirectoryRelativePath(
						pid, newfd, ReadNullTerminatedStringValue(pid, args[3]));
					m_monitor->OnRenameAt2(oldfd, oldpath, newfd, newpath, result);
					break;
				}
				case SCMP_SYS(rmdir): {
					auto pathname = ReadPath(pid, args[0]);
					m_monitor->OnRmdir(pathname, result);
					break;
				}
				case SCMP_SYS(stat):
				case SCMP_SYS(lstat): {
					// stat(path, buf)
					auto path = ReadPath(pid, args[0]);
					bool followSymlinks = registers.Command == SCMP_SYS(stat);
					if (!path.empty())
						m_monitor->OnStat(path, followSymlinks, result, registers.Error);
					break;
				}
				case SCMP_SYS(newfstatat):
				case SCMP_SYS(statx): {
					// newfstatat(dirfd, path, buf, flags)
					// statx(dirfd, path, flags, mask, buf)
					auto dirfd = (int32_t)args[0];
					auto name = ReadNullTerminatedStringValue(pid, args[1]);
					auto flags =
						(int32_t)(registers.Command == SCMP_SYS(statx) ? args[2] : args[3]);

					// An empty path asks about the file descriptor itself
					if (!name.empty()) {
						auto path = ResolveDirectoryRelativePath(pid, dirfd, std::move(name));
						bool followSymlinks = (flags & AT_SYMLINK_NOFOLLOW) == 0;
						m_monitor->OnStat(path, followSymlinks, result, registers.Error);
					}
					break;
				}
				case SCMP_SYS(access): {
					// access(path, mode)
					auto path = ReadPath(pid, args[0]);
					if (!path.empty())
						m_monitor->OnAccess(path, true, result, registers.Error);
					break;
				}
				case SCMP_SYS(faccessat):
				case SCMP_SYS(faccessat2): {
					// faccessat(dirfd, path, mode), the system call has no flags
					// faccessat2(dirfd, path, mode, flags)
					auto dirfd = (int32_t)args[0];
					auto name = ReadNullTerminatedStringValue(pid, args[1]);
					auto flags = registers.Command == SCMP_SYS(faccessat2) ? (int32_t)args[3] : 0;

					// An empty path asks about the file descriptor itself
					if (!name.empty()) {
						auto path = ResolveDirectoryRelativePath(pid, dirfd, std::move(name));
						bool followSymlinks = (flags & AT_SYMLINK_NOFOLLOW) == 0;
						m_monitor->OnAccess(path, followSymlinks, result, registers.Error);
					}
					break;
				}
				case SCMP_SYS(readlink): {
					// readlink(path, buf, size), returns the length of the target
					auto path = ReadPath(pid, args[0]);
					if (!path.empty())
						m_monitor->OnReadLink(path, result, registers.Error);
					break;
				}
				case SCMP_SYS(readlinkat): {
					// readlinkat(dirfd, path, buf, size)
					auto dirfd = (int32_t)args[0];
					auto name = ReadNullTerminatedStringValue(pid, args[1]);

					// An empty path asks about the file descriptor itself
					if (!name.empty()) {
						auto path = ResolveDirectoryRelativePath(pid, dirfd, std::move(name));
						m_monitor->OnReadLink(path, result, registers.Error);
					}
					break;
				}
				case SCMP_SYS(unlink): {
					auto pathname = ReadPath(pid, args[0]);
					m_monitor->OnUnlink(pathname, result);
					break;
				}
				case SCMP_SYS(unlinkat): {
					auto dirfd = (int32_t)args[0];
					auto pathname = ResolveDirectoryRelativePath(
						pid, dirfd, ReadNullTerminatedStringValue(pid, args[1]));
					auto flags = (int32_t)args[2];
					if ((flags & AT_REMOVEDIR) != 0)
						m_monitor->OnRmdir(pathname, result);
					else
						m_monitor->OnUnlink(pathname, result);
					break;
				}

				// ProcessApi
				case SCMP_SYS(clone): {
					m_monitor->OnClone(result);
					break;
				}
				case SCMP_SYS(clone3): {
					m_monitor->OnClone3(result);
					break;
				}
				case SCMP_SYS(execve):
				case SCMP_SYS(execveat): {
					// Only reached when the call failed, a successful exec is recorded
					// from the exec event with the resolved executable
					break;
				}
				case SCMP_SYS(fork): {
					m_monitor->OnFork(result);
					break;
				}
				case SCMP_SYS(vfork): {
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
		/// <summary>
		/// Read a path argument that is relative to the working directory of the traced task
		/// </summary>
		std::string ReadPath(pid_t pid, long addr) {
			return ResolveDirectoryRelativePath(
				pid, AT_FDCWD, ReadNullTerminatedStringValue(pid, addr));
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

		std::string ReadNullTerminatedStringValue(pid_t pid, long addr) {
			auto result = std::string(1024, '\0');

			char *laddr = result.data();

			unsigned long len = 1024;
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
