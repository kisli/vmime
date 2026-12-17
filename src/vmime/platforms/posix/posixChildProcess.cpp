//
// VMime library (http://www.vmime.org)
// Copyright (C) 2002 Vincent Richard <vincent@vmime.org>
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License as
// published by the Free Software Foundation; either version 3 of
// the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
// General Public License for more details.
//
// You should have received a copy of the GNU General Public License along
// with this program; if not, write to the Free Software Foundation, Inc.,
// 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
//
// Linking this library statically or dynamically with other modules is making
// a combined work based on this library.  Thus, the terms and conditions of
// the GNU General Public License cover the whole combination.
//

#include "vmime/config.hpp"


#if VMIME_PLATFORM_IS_POSIX && VMIME_HAVE_FILESYSTEM_FEATURES


#include "vmime/platforms/posix/posixChildProcess.hpp"
#include "vmime/platforms/posix/posixFile.hpp"

#include "vmime/exception.hpp"
#include "vmime/utility/details/classicOStringStream.hpp"

#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>


namespace vmime {
namespace platforms {
namespace posix {


// posixChildProcessFactory

shared_ptr <utility::childProcess> posixChildProcessFactory::create(const utility::file::path& path) const {

	return make_shared <posixChildProcess>(path);
}



#ifndef VMIME_BUILDING_DOC


// getPosixSignalMessage
// Returns the name of a POSIX signal.

static string getPosixSignalMessage(const int num) {

	switch (num) {
		case SIGHUP:  return "SIGHUP";
		case SIGINT:  return "SIGINT";
		case SIGQUIT: return "SIGQUIT";
		case SIGILL:  return "SIGILL";
		case SIGABRT: return "SIGABRT";
		case SIGFPE:  return "SIGFPE";
		case SIGKILL: return "SIGKILL";
		case SIGSEGV: return "SIGSEGV";
		case SIGPIPE: return "SIGPIPE";
		case SIGALRM: return "SIGALRM";
		case SIGTERM: return "SIGTERM";
		case SIGUSR1: return "SIGUSR1";
		case SIGUSR2: return "SIGUSR2";
		case SIGCHLD: return "SIGCHLD";
		case SIGCONT: return "SIGCONT";
		case SIGSTOP: return "SIGSTOP";
		case SIGTSTP: return "SIGTSTP";
		case SIGTTIN: return "SIGTTIN";
		case SIGTTOU: return "SIGTTOU";
	}

	return "(unknown)";
}


// getPosixErrorMessage
// Returns a message corresponding to an error code.

static string getPosixErrorMessage(const int num) {

#ifdef strerror_r
	char res[256];
	res[0] = '\0';

	strerror_r(num, res, sizeof(res));

	return string(res);
#else
	return string(strerror(num));
#endif

}


// Writing to a pipe whose read end is closed (eg. the child process has
// exited) raises SIGPIPE, which terminates the program by default. This
// blocks SIGPIPE in the calling thread while it exists, so that write()
// only fails with EPIPE, without changing the signal disposition of the
// whole program.

class posixSigPipeBlocker {

public:

	posixSigPipeBlocker() {

		sigemptyset(&m_sigPipeSet);
		sigaddset(&m_sigPipeSet, SIGPIPE);

		pthread_sigmask(SIG_BLOCK, &m_sigPipeSet, &m_oldSigMask);

		m_wasPending = isPending();
	}

	~posixSigPipeBlocker() {

		pthread_sigmask(SIG_SETMASK, &m_oldSigMask, NULL);
	}

	// Discard the SIGPIPE raised by a write() which failed with EPIPE
	// (unless one was already pending, to be delivered as usual)
	void discardSignal() {

		if (!m_wasPending && isPending()) {

			int sig;
			sigwait(&m_sigPipeSet, &sig);
		}
	}

private:

	static bool isPending() {

		sigset_t pending;
		sigemptyset(&pending);

		return sigpending(&pending) == 0 && sigismember(&pending, SIGPIPE) == 1;
	}

	sigset_t m_sigPipeSet;
	sigset_t m_oldSigMask;
	bool m_wasPending;
};


// Output stream adapter for POSIX pipe

class outputStreamPosixPipeAdapter : public utility::outputStream {

public:

	outputStreamPosixPipeAdapter(const int desc)
		: m_desc(desc) {

	}

	void flush() {

		::fsync(m_desc);
	}

protected:

	void writeImpl(const byte_t* const data, const size_t count) {

		posixSigPipeBlocker sigPipeBlocker;

		// write() may write only part of the data, if it is interrupted
		// by a signal
		size_t written = 0;

		while (written < count) {

			const ssize_t n = ::write(m_desc, data + written, count - written);

			if (n == -1) {

				const int error = errno;

				if (error == EINTR) {
					continue;
				} else if (error == EPIPE) {
					sigPipeBlocker.discardSignal();
				}

				throw exceptions::system_error(getPosixErrorMessage(error));
			}

			written += static_cast <size_t>(n);
		}
	}

private:

	const int m_desc;
};


// Input stream adapter for POSIX pipe

class inputStreamPosixPipeAdapter : public utility::inputStream {

public:

	inputStreamPosixPipeAdapter(const int desc)
		: m_desc(desc),
		  m_eof(false) {
	}

	bool eof() const {

		return m_eof;
	}

	void reset() {

		// Do nothing: unsupported
	}

	size_t skip(const size_t count) {

		byte_t buffer[4096];
		size_t bytesSkipped = 0;

		while (bytesSkipped < count) {

			const ssize_t bytesRead = ::read(
				m_desc, buffer, std::min(sizeof(buffer), count - bytesSkipped)
			);

			if (bytesRead == -1) {
				const string errorMsg = getPosixErrorMessage(errno);
				throw exceptions::system_error(errorMsg);
			}

			if (bytesRead == 0) {
				m_eof = true;
				break;
			}

			bytesSkipped += static_cast <size_t>(bytesRead);
		}

		return bytesSkipped;
	}

	size_t read(byte_t* const data, const size_t count) {

		ssize_t bytesRead = 0;

		if ((bytesRead = ::read(m_desc, data, count)) == -1) {
			const string errorMsg = getPosixErrorMessage(errno);
			throw exceptions::system_error(errorMsg);
		}

		m_eof = (bytesRead == 0);

		return static_cast <size_t>(bytesRead);
	}

private:

	const int m_desc;

	bool m_eof;
};


#endif // VMIME_BUILDING_DOC



#ifndef VMIME_BUILDING_DOC


// Pipe whose descriptors are closed on exec(), so that a child process
// only inherits the descriptors it is explicitly given.

class posixPipe {

public:

	posixPipe()
		: m_readFd(-1),
		  m_writeFd(-1) {

	}

	~posixPipe() {

		closeReadEnd();
		closeWriteEnd();
	}

	void create() {

		int fds[2];

		if (::pipe(fds) == -1) {
			throw exceptions::system_error(getPosixErrorMessage(errno));
		}

		m_readFd = fds[0];
		m_writeFd = fds[1];

		::fcntl(m_readFd, F_SETFD, FD_CLOEXEC);
		::fcntl(m_writeFd, F_SETFD, FD_CLOEXEC);
	}

	int readFd() const {

		return m_readFd;
	}

	int writeFd() const {

		return m_writeFd;
	}

	// Give up ownership of the read end
	int releaseReadEnd() {

		const int fd = m_readFd;
		m_readFd = -1;

		return fd;
	}

	// Give up ownership of the write end
	int releaseWriteEnd() {

		const int fd = m_writeFd;
		m_writeFd = -1;

		return fd;
	}

	void closeReadEnd() {

		if (m_readFd != -1) {
			::close(m_readFd);
			m_readFd = -1;
		}
	}

	void closeWriteEnd() {

		if (m_writeFd != -1) {
			::close(m_writeFd);
			m_writeFd = -1;
		}
	}

private:

	int m_readFd;
	int m_writeFd;
};


// Make 'fd' available to the new program as descriptor 'target'.
// Called in the child process, between fork() and exec(): only
// async-signal-safe functions can be used here.

static void redirectDescriptor(const int fd, const int target) {

	if (fd == target) {
		::fcntl(fd, F_SETFD, 0);  // only clear FD_CLOEXEC
	} else {
		::dup2(fd, target);  // the duplicate does not have FD_CLOEXEC
	}
}


#endif // VMIME_BUILDING_DOC



// posixChildProcess

posixChildProcess::posixChildProcess(const utility::file::path& path)
	: m_processPath(path),
	  m_started(false),
	  m_stdIn(null),
	  m_stdOut(null),
	  m_pid(-1),
	  m_stdInFd(-1),
	  m_stdOutFd(-1) {

	sigemptyset(&m_oldSigMask);
}


posixChildProcess::~posixChildProcess() {

	// If the process is still running (eg. an exception was thrown while
	// writing to its standard input), kill it before closing the pipes:
	// otherwise, it would read end-of-file as the normal end of its input
	// (sendmail would send a truncated message). SIGKILL cannot be caught,
	// so the process cannot read end-of-file after the signal.
	if (m_pid != -1) {

		::kill(m_pid, SIGKILL);

		while (::waitpid(m_pid, NULL, 0) == -1 && errno == EINTR) {
			;
		}
	}

	if (m_stdInFd != -1) {
		::close(m_stdInFd);
	}

	if (m_stdOutFd != -1) {
		::close(m_stdOutFd);
	}

	if (m_started) {
		pthread_sigmask(SIG_SETMASK, &m_oldSigMask, NULL);
	}
}


void posixChildProcess::start(const std::vector <string>& args, const int flags) {

	if (m_started) {
		return;
	}

	// Everything that allocates memory must be done before fork(), as
	// the child process of a multi-threaded program can only call
	// async-signal-safe functions until it calls exec().
	const string path = posixFileSystemFactory().pathToString(m_processPath);
	const string name = m_processPath.getLastComponent().getBuffer();

	std::vector <char*> argv;
	argv.reserve(args.size() + 2);

	argv.push_back(const_cast <char*>(name.c_str()));

	for (const string& arg : args) {
		argv.push_back(const_cast <char*>(arg.c_str()));
	}

	argv.push_back(NULL);

	posixPipe stdInPipe, stdOutPipe;

	if (flags & FLAG_REDIRECT_STDIN) {
		stdInPipe.create();
	}

	if (flags & FLAG_REDIRECT_STDOUT) {
		stdOutPipe.create();
	}

	// If exec() fails, the child process writes 'errno' to this pipe.
	// On success, exec() closes it, and the parent reads end-of-file.
	posixPipe execStatusPipe;
	execStatusPipe.create();

	// Keep SIGCHLD blocked in this thread while the child process runs,
	// so that a SIGCHLD handler of the application does not run before
	// waitForFinish() collects the exit status.
	sigset_t sigchldMask;
	sigemptyset(&sigchldMask);
	sigaddset(&sigchldMask, SIGCHLD);

	pthread_sigmask(SIG_BLOCK, &sigchldMask, &m_oldSigMask);

	const pid_t pid = ::fork();

	if (pid == -1) {

		const int error = errno;

		pthread_sigmask(SIG_SETMASK, &m_oldSigMask, NULL);

		throw exceptions::system_error(getPosixErrorMessage(error));
	}

	if (pid == 0) {

		// Child process: the new program starts with the original signal mask
		sigprocmask(SIG_SETMASK, &m_oldSigMask, NULL);

		if (flags & FLAG_REDIRECT_STDIN) {
			redirectDescriptor(stdInPipe.readFd(), STDIN_FILENO);
		}

		if (flags & FLAG_REDIRECT_STDOUT) {
			redirectDescriptor(stdOutPipe.writeFd(), STDOUT_FILENO);
		}

		::execv(path.c_str(), argv.data());

		const int error = errno;

		if (::write(execStatusPipe.writeFd(), &error, sizeof(error)) == -1) {
			// Nothing more can be done: the parent will read end-of-file
		}

		::_exit(127);
	}

	// Parent process: close the descriptors used by the child
	stdInPipe.closeReadEnd();
	stdOutPipe.closeWriteEnd();
	execStatusPipe.closeWriteEnd();

	int execError = 0;
	ssize_t n;

	do {
		n = ::read(execStatusPipe.readFd(), &execError, sizeof(execError));
	} while (n == -1 && errno == EINTR);

	if (n > 0) {

		// exec() failed: the child process has exited
		while (::waitpid(pid, NULL, 0) == -1 && errno == EINTR) {
			;
		}

		pthread_sigmask(SIG_SETMASK, &m_oldSigMask, NULL);

		throw exceptions::system_error(
			"Could not execute '" + path + "': " + getPosixErrorMessage(execError)
		);
	}

	if (flags & FLAG_REDIRECT_STDIN) {
		m_stdInFd = stdInPipe.releaseWriteEnd();
		m_stdIn = make_shared <outputStreamPosixPipeAdapter>(m_stdInFd);
	}

	if (flags & FLAG_REDIRECT_STDOUT) {
		m_stdOutFd = stdOutPipe.releaseReadEnd();
		m_stdOut = make_shared <inputStreamPosixPipeAdapter>(m_stdOutFd);
	}

	m_pid = pid;
	m_started = true;
}


shared_ptr <utility::outputStream> posixChildProcess::getStdIn() {

	return m_stdIn;
}


shared_ptr <utility::inputStream> posixChildProcess::getStdOut() {

	return m_stdOut;
}


void posixChildProcess::waitForFinish() {

	if (m_pid == -1) {
		return;  // not started, or already finished
	}

	// The child process reads end-of-file on its standard input
	if (m_stdInFd != -1) {
		::close(m_stdInFd);
		m_stdInFd = -1;
	}

	int status = 0;
	pid_t res;

	do {
		res = ::waitpid(m_pid, &status, 0);
	} while (res == -1 && errno == EINTR);

	m_pid = -1;

	if (res == -1) {
		throw exceptions::system_error(getPosixErrorMessage(errno));
	}

	if (WIFSIGNALED(status)) {

		throw exceptions::system_error(
			"Process exited with signal " + getPosixSignalMessage(WTERMSIG(status))
		);

	} else if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {

		utility::details::classicOStringStream oss;
		oss << "Process exited with status " << WEXITSTATUS(status);

		throw exceptions::system_error(oss.str());
	}
}


} // posix
} // platforms
} // vmime


#endif // VMIME_PLATFORM_IS_POSIX && VMIME_HAVE_FILESYSTEM_FEATURES

