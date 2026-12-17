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

#include "tests/testUtils.hpp"


#if VMIME_PLATFORM_IS_POSIX && VMIME_HAVE_FILESYSTEM_FEATURES


#include "vmime/utility/childProcess.hpp"

#include <cerrno>
#include <cstdlib>

#include <signal.h>
#include <unistd.h>


VMIME_TEST_SUITE_BEGIN(posixChildProcessTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testRedirectStdIn)
		VMIME_TEST(testRedirectStdOut)
		VMIME_TEST(testRedirectStdInAndStdOut)
		VMIME_TEST(testSkipStdOut)
		VMIME_TEST(testArguments)
		VMIME_TEST(testExitStatus)
		VMIME_TEST(testSignal)
		VMIME_TEST(testExecFailure)
		VMIME_TEST(testWaitWithoutStart)
		VMIME_TEST(testDestroyWhileRunning)
		VMIME_TEST(testWriteAfterStdInClosed)
	VMIME_TEST_LIST_END


	static vmime::shared_ptr <vmime::utility::childProcess> createProcess(const vmime::string& path) {

		vmime::shared_ptr <vmime::platform::handler> handler = vmime::platform::getHandler();

		return handler->getChildProcessFactory()->create(
			handler->getFileSystemFactory()->stringToPath(path)
		);
	}

	static std::vector <vmime::string> shellArgs(const vmime::string& script) {

		std::vector <vmime::string> args;
		args.push_back("-c");
		args.push_back(script);

		return args;
	}

	static vmime::string readAll(vmime::utility::inputStream& is) {

		vmime::string data;
		vmime::byte_t buffer[256];

		while (const vmime::size_t n = is.read(buffer, sizeof(buffer))) {
			data.append(reinterpret_cast <const char*>(buffer), n);
		}

		return data;
	}

	static vmime::string readLine(vmime::utility::inputStream& is) {

		vmime::string line;
		vmime::byte_t c;

		while (is.read(&c, 1) == 1 && c != '\n') {
			line += static_cast <char>(c);
		}

		return line;
	}

	static vmime::string getExceptionMessage(vmime::utility::childProcess& proc) {

		try {
			proc.waitForFinish();
		} catch (vmime::exceptions::system_error& e) {
			return e.what();
		}

		return "";
	}


	void testRedirectStdIn() {

		vmime::shared_ptr <vmime::utility::childProcess> proc = createProcess("/bin/sh");

		// The child process must read end-of-file, so it must not
		// have inherited the write end of the pipe
		proc->start(
			shellArgs("test \"$(cat)\" = 'hello world'"),
			vmime::utility::childProcess::FLAG_REDIRECT_STDIN
		);

		const vmime::string data = "hello world\n";
		proc->getStdIn()->write(data.data(), data.length());

		VASSERT_NO_THROW("wait", proc->waitForFinish());
	}

	void testRedirectStdOut() {

		vmime::shared_ptr <vmime::utility::childProcess> proc = createProcess("/bin/sh");

		proc->start(
			shellArgs("echo hello"),
			vmime::utility::childProcess::FLAG_REDIRECT_STDOUT
		);

		VASSERT_EQ("output", "hello\n", readAll(*proc->getStdOut()));
		VASSERT_NO_THROW("wait", proc->waitForFinish());
	}

	void testRedirectStdInAndStdOut() {

		vmime::shared_ptr <vmime::utility::childProcess> proc = createProcess("/bin/cat");

		proc->start(
			std::vector <vmime::string>(),
			vmime::utility::childProcess::FLAG_REDIRECT_STDIN |
			vmime::utility::childProcess::FLAG_REDIRECT_STDOUT
		);

		const vmime::string data = "abc";
		proc->getStdIn()->write(data.data(), data.length());

		VASSERT_NO_THROW("wait", proc->waitForFinish());
		VASSERT_EQ("output", "abc", readAll(*proc->getStdOut()));
	}

	void testSkipStdOut() {

		vmime::shared_ptr <vmime::utility::childProcess> proc = createProcess("/bin/sh");

		proc->start(
			shellArgs("printf 'hello world'"),
			vmime::utility::childProcess::FLAG_REDIRECT_STDOUT
		);

		vmime::utility::inputStream& is = *proc->getStdOut();

		VASSERT_EQ("skip", 6, is.skip(6));
		VASSERT_FALSE("not eof", is.eof());
		VASSERT_EQ("output", "world", readAll(is));

		// Skipping stops at the end of the data
		VASSERT_EQ("skip at end", 0, is.skip(10));
		VASSERT_TRUE("eof", is.eof());

		VASSERT_NO_THROW("wait", proc->waitForFinish());
	}

	void testArguments() {

		vmime::shared_ptr <vmime::utility::childProcess> proc = createProcess("/bin/sh");

		// Arguments are passed as is, without shell expansion
		std::vector <vmime::string> args = shellArgs(
			"test \"$0\" = 'name' && test \"$1\" = 'a b' && test \"$2\" = '$x' && test $# = 2"
		);

		args.push_back("name");
		args.push_back("a b");
		args.push_back("$x");

		proc->start(args);

		VASSERT_NO_THROW("wait", proc->waitForFinish());
	}

	void testExitStatus() {

		vmime::shared_ptr <vmime::utility::childProcess> proc = createProcess("/bin/sh");

		proc->start(shellArgs("exit 3"));

		VASSERT_EQ("message", "Process exited with status 3", getExceptionMessage(*proc));
	}

	void testSignal() {

		vmime::shared_ptr <vmime::utility::childProcess> proc = createProcess("/bin/sh");

		proc->start(shellArgs("kill -TERM $$"));

		VASSERT_EQ("message", "Process exited with signal SIGTERM", getExceptionMessage(*proc));
	}

	void testExecFailure() {

		vmime::shared_ptr <vmime::utility::childProcess> proc =
			createProcess("/nonexistent/vmime-test-program");

		VASSERT_THROW(
			"start",
			proc->start(
				std::vector <vmime::string>(),
				vmime::utility::childProcess::FLAG_REDIRECT_STDIN
			),
			vmime::exceptions::system_error
		);
	}

	void testWaitWithoutStart() {

		vmime::shared_ptr <vmime::utility::childProcess> proc = createProcess("/bin/sh");

		VASSERT_NO_THROW("wait", proc->waitForFinish());
	}

	void testDestroyWhileRunning() {

		// File which the child process creates when it reads end-of-file
		char marker[] = "/tmp/vmime-posixChildProcessTest-XXXXXX";
		const int fd = ::mkstemp(marker);

		VASSERT("mkstemp", fd != -1);

		::close(fd);
		::unlink(marker);

		vmime::shared_ptr <vmime::utility::childProcess> proc = createProcess("/bin/sh");

		std::vector <vmime::string> args =
			shellArgs("echo $$; cat > /dev/null; touch \"$1\"");

		args.push_back("sh");
		args.push_back(marker);

		proc->start(
			args,
			vmime::utility::childProcess::FLAG_REDIRECT_STDIN |
			vmime::utility::childProcess::FLAG_REDIRECT_STDOUT
		);

		const pid_t pid = static_cast <pid_t>(std::atoi(readLine(*proc->getStdOut()).c_str()));

		const vmime::string data = "partial data";
		proc->getStdIn()->write(data.data(), data.length());

		// Destroyed without calling waitForFinish(), as when an
		// exception is thrown while writing the data
		proc = vmime::null;

		// The process was killed and waited for, and did not read end-of-file
		const int killResult = ::kill(pid, 0);
		const int killError = errno;

		const bool eofRead = (::access(marker, F_OK) == 0);
		::unlink(marker);

		VASSERT_EQ("waited for", -1, killResult);
		VASSERT_EQ("waited for (errno)", ESRCH, killError);
		VASSERT_FALSE("end-of-file read", eofRead);
	}

	void testWriteAfterStdInClosed() {

		vmime::shared_ptr <vmime::utility::childProcess> proc = createProcess("/bin/sh");

		// The process closes its standard input without reading it, as
		// a sendmail program which fails to connect to its relay
		proc->start(
			shellArgs("exec 0<&-; echo closed"),
			vmime::utility::childProcess::FLAG_REDIRECT_STDIN |
			vmime::utility::childProcess::FLAG_REDIRECT_STDOUT
		);

		VASSERT_EQ("closed", "closed", readLine(*proc->getStdOut()));

		// Writing fails with an exception, instead of raising SIGPIPE,
		// which would terminate the test program
		const vmime::string data = "data";

		VASSERT_THROW(
			"write",
			proc->getStdIn()->write(data.data(), data.length()),
			vmime::exceptions::system_error
		);

		// No SIGPIPE is left pending, and the signal mask is restored
		sigset_t pending, mask;
		sigemptyset(&pending);
		sigemptyset(&mask);

		sigpending(&pending);
		pthread_sigmask(SIG_SETMASK, NULL, &mask);

		VASSERT_FALSE("SIGPIPE pending", sigismember(&pending, SIGPIPE) == 1);
		VASSERT_FALSE("SIGPIPE blocked", sigismember(&mask, SIGPIPE) == 1);

		VASSERT_NO_THROW("wait", proc->waitForFinish());
	}

VMIME_TEST_SUITE_END


#endif // VMIME_PLATFORM_IS_POSIX && VMIME_HAVE_FILESYSTEM_FEATURES
