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
					auto path = std::string();
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, path))
						m_monitor->OnCreat(path, result);
					break;
				}
				case SCMP_SYS(link): {
					auto oldpath = std::string();
					auto newpath = std::string();
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, oldpath) &&
						TryReadPath(pid, AT_FDCWD, args[1], registers, newpath))
						m_monitor->OnLink(oldpath, newpath, result);
					break;
				}
				case SCMP_SYS(linkat): {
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
					auto path = std::string();
					auto mode = (uint32_t)args[1];
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, path))
						m_monitor->OnMkdir(path, mode, result);
					break;
				}
				case SCMP_SYS(mkdirat): {
					auto dirfd = (int32_t)args[0];
					auto path = std::string();
					auto mode = (uint32_t)args[2];
					if (TryReadPath(pid, dirfd, args[1], registers, path))
						m_monitor->OnMkdirAt(dirfd, path, mode, result);
					break;
				}
				case SCMP_SYS(open): {
					auto path = std::string();
					auto oflag = (int32_t)args[1];
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, path))
						m_monitor->OnOpen(path, oflag, result);
					break;
				}
				case SCMP_SYS(openat): {
					auto dirfd = (int32_t)args[0];
					auto path = std::string();
					auto oflag = (int32_t)args[2];
					if (TryReadPath(pid, dirfd, args[1], registers, path))
						m_monitor->OnOpenAt(dirfd, path, oflag, result);
					break;
				}
				case SCMP_SYS(openat2): {
					auto dirfd = (int32_t)args[0];
					auto path = std::string();
					int32_t oflag = 0;
					if (TryReadPath(pid, dirfd, args[1], registers, path) &&
						TryReadOpenHowFlags(pid, args[2], registers, oflag))
						m_monitor->OnOpenAt2(dirfd, path, oflag, result);
					break;
				}
				case SCMP_SYS(rename): {
					auto oldpath = std::string();
					auto newpath = std::string();
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, oldpath) &&
						TryReadPath(pid, AT_FDCWD, args[1], registers, newpath))
						m_monitor->OnRename(oldpath, newpath, result);
					break;
				}
				case SCMP_SYS(renameat): {
					auto oldfd = (int32_t)args[0];
					auto oldpath = std::string();
					auto newfd = (int32_t)args[2];
					auto newpath = std::string();
					if (TryReadPath(pid, oldfd, args[1], registers, oldpath) &&
						TryReadPath(pid, newfd, args[3], registers, newpath))
						m_monitor->OnRenameAt(oldfd, oldpath, newfd, newpath, result);
					break;
				}
				case SCMP_SYS(renameat2): {
					auto oldfd = (int32_t)args[0];
					auto oldpath = std::string();
					auto newfd = (int32_t)args[2];
					auto newpath = std::string();
					if (TryReadPath(pid, oldfd, args[1], registers, oldpath) &&
						TryReadPath(pid, newfd, args[3], registers, newpath))
						m_monitor->OnRenameAt2(oldfd, oldpath, newfd, newpath, result);
					break;
				}
				case SCMP_SYS(rmdir): {
					auto pathname = std::string();
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, pathname))
						m_monitor->OnRmdir(pathname, result);
					break;
				}
				case SCMP_SYS(unlink): {
					auto pathname = std::string();
					if (TryReadPath(pid, AT_FDCWD, args[0], registers, pathname))
						m_monitor->OnUnlink(pathname, result);
					break;
				}
				case SCMP_SYS(unlinkat): {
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
