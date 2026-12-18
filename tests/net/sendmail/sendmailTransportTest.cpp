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


#if VMIME_HAVE_MESSAGING_PROTO_SENDMAIL && VMIME_PLATFORM_IS_POSIX


#include <cstdlib>
#include <fstream>
#include <sstream>

#include <sys/stat.h>
#include <unistd.h>



VMIME_TEST_SUITE_BEGIN(sendmailTransportTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testSend)
		VMIME_TEST(testSend_InputError)
		VMIME_TEST(testSend_ExitWithoutReading)
	VMIME_TEST_LIST_END


	void setUp() {

		char dir[] = "/tmp/vmime-sendmailTransportTest-XXXXXX";
		VASSERT("mkdtemp", ::mkdtemp(dir) != NULL);

		m_dir = dir;

		// Fake sendmail: it "sends" the message once it has read all of it
		writeScript(
			"printf '%s\\n' \"$@\" > '" + path("args") + "'\n"
			"cat > '" + path("data") + "' && touch '" + path("sent") + "'\n"
		);
	}

	void tearDown() {

		::unlink(path("sendmail").c_str());
		::unlink(path("args").c_str());
		::unlink(path("data").c_str());
		::unlink(path("sent").c_str());
		::rmdir(m_dir.c_str());
	}


	void testSend() {

		vmime::shared_ptr <vmime::net::transport> tr = createTransport();

		const vmime::string data = "Subject: test\r\n\r\nbody\r\n";
		vmime::utility::inputStreamStringAdapter is(data);

		tr->send(expeditor(), recipients(), is, data.length());

		VASSERT_TRUE("sent", fileExists("sent"));
		VASSERT_EQ("args", "-i\n-f\nfrom@vmime.org\n--\nto@vmime.org\n", readFile("args"));
		VASSERT_EQ("data", "Subject: test\n\nbody\n", readFile("data"));
	}

	void testSend_InputError() {

		vmime::shared_ptr <vmime::net::transport> tr = createTransport();

		failingInputStream is("Subject: test\r\n\r\npartial body");

		VASSERT_THROW(
			"send",
			tr->send(expeditor(), recipients(), is, 0),
			vmime::exceptions::command_error
		);

		// sendmail was killed before reading end-of-file, so it did
		// not send the truncated message
		VASSERT_FALSE("sent", fileExists("sent"));
	}

	void testSend_ExitWithoutReading() {

		// As a sendmail program which fails to connect to its relay
		writeScript("exit 75\n");

		vmime::shared_ptr <vmime::net::transport> tr = createTransport();

		// More data than a pipe can hold, so that writing fails
		const vmime::string data = "Subject: test\r\n\r\n" + vmime::string(1024 * 1024, 'a');
		vmime::utility::inputStreamStringAdapter is(data);

		// An exception is thrown, instead of SIGPIPE terminating the
		// program, with the exit status of sendmail
		try {

			tr->send(expeditor(), recipients(), is, data.length());
			VASSERT("Exception expected", false);

		} catch (vmime::exceptions::command_error& e) {

			VASSERT_NOT_NULL("other", e.other());
			VASSERT_EQ("other", "Process exited with status 75", vmime::string(e.other()->what()));
		}
	}

private:

	vmime::string m_dir;


	void writeScript(const vmime::string& body) {

		std::ofstream script(path("sendmail").c_str());
		script << "#!/bin/sh\n" << body;
		script.close();

		VASSERT("chmod", ::chmod(path("sendmail").c_str(), 0700) == 0);
	}


	static vmime::mailbox expeditor() {

		return vmime::mailbox(vmime::emailAddress("from@vmime.org"));
	}

	static vmime::mailboxList recipients() {

		vmime::mailboxList list;
		list.appendMailbox(vmime::make_shared <vmime::mailbox>(vmime::emailAddress("to@vmime.org")));

		return list;
	}

	vmime::string path(const vmime::string& name) const {

		return m_dir + "/" + name;
	}

	bool fileExists(const vmime::string& name) const {

		return ::access(path(name).c_str(), F_OK) == 0;
	}

	vmime::string readFile(const vmime::string& name) const {

		std::ifstream file(path(name).c_str(), std::ios::binary);
		std::ostringstream oss;
		oss << file.rdbuf();

		return oss.str();
	}

	vmime::shared_ptr <vmime::net::transport> createTransport() {

		vmime::shared_ptr <vmime::net::session> sess = vmime::net::session::create();
		sess->getProperties()["transport.sendmail.binpath"] = path("sendmail");

		vmime::shared_ptr <vmime::net::transport> tr =
			sess->getTransport(vmime::utility::url("sendmail://localhost"));

		tr->connect();

		return tr;
	}

VMIME_TEST_SUITE_END


#endif // VMIME_HAVE_MESSAGING_PROTO_SENDMAIL && VMIME_PLATFORM_IS_POSIX
