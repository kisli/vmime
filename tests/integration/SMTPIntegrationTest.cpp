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

#include "tests/integration/integrationTestUtils.hpp"

#include "vmime/net/smtp/SMTPExceptions.hpp"
#include "vmime/net/smtp/SMTPSendOptions.hpp"


// Connection and authentication are tested with the submission service of
// Dovecot, and sending messages with Postfix, which delivers them to Dovecot
VMIME_TEST_SUITE_BEGIN(SMTPIntegrationTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testConnectTLS)
		VMIME_TEST(testConnectSTARTTLS)
		VMIME_TEST(testPlaintextRefused)
		VMIME_TEST(testPlaintextAllowed)
		VMIME_TEST(testWrongPassword)
		VMIME_TEST(testSASL_PLAIN)
		VMIME_TEST(testSASL_PLAIN_LongPassword)
		VMIME_TEST(testSASL_LOGIN)
#if VMIME_HAVE_GSASL
		VMIME_TEST(testSASL_SCRAM_SHA_256)
		VMIME_TEST(testSASL_SCRAM_SHA_256_PLUS)
#endif // VMIME_HAVE_GSASL
		VMIME_TEST(testSend_DATA)
		VMIME_TEST(testSend_BDAT)
		VMIME_TEST(testSend_8BITMIME)
		VMIME_TEST(testSend_SMTPUTF8)
		VMIME_TEST(testSend_UnknownRecipient)
		VMIME_TEST(testSend_SizeExceeded)
		VMIME_TEST(testSend_Submission)
	VMIME_TEST_LIST_END


	static vmime::mailbox testMailbox() {

		return vmime::mailbox("vmime@vmime.org");
	}

	// Sends data from and to the default account
	static void sendData(
		const vmime::shared_ptr <vmime::net::transport>& transport,
		const vmime::string& data,
		const vmime::mailbox& expeditor = testMailbox(),
		const vmime::net::transport::sendOptions& options = vmime::net::transport::sendOptions()
	) {

		vmime::mailboxList recipients;
		recipients.appendMailbox(vmime::make_shared <vmime::mailbox>(testMailbox()));

		vmime::utility::inputStreamStringAdapter is(data);

		transport->send(expeditor, recipients, is, data.length(), NULL, vmime::mailbox(), options);
	}

	// Checks that the message has been delivered as sent: the servers only
	// add trace fields (eg. "Received") before the header
	static void checkDelivered(const vmime::string& id, const vmime::string& data) {

		const vmime::string delivered = fetchDeliveredMessage(id);

		VASSERT_FALSE("Delivered", delivered.empty());
		VASSERT_TRUE("Delivered size", delivered.length() >= data.length());
		VASSERT_EQ("Delivered data", data, delivered.substr(delivered.length() - data.length()));
	}


	void testConnectTLS() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport =
			createTransport(SECURITY_TLS, defaultAccount(), tracer);

		VASSERT_NO_THROW("Connect", transport->connect());
		VASSERT_TRUE("Connected", transport->isConnected());
		VASSERT_TRUE("Secured", transport->isSecuredConnection());
		VASSERT_TRUE("AUTH", hasSentLine(tracer, "AUTH "));

		transport->disconnect();
	}

	void testConnectSTARTTLS() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport =
			createTransport(SECURITY_STARTTLS, defaultAccount(), tracer);

		VASSERT_NO_THROW("Connect", transport->connect());
		VASSERT_TRUE("Secured", transport->isSecuredConnection());
		VASSERT_TRUE("STARTTLS", hasSentLine(tracer, "STARTTLS"));

		transport->disconnect();
	}

	void testPlaintextRefused() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport =
			createTransport(SECURITY_NONE, defaultAccount(), tracer);

		forceSASLMechanism(transport, "PLAIN");

		VASSERT_THROW(
			"Connect",
			transport->connect(),
			vmime::exceptions::authentication_error
		);

		VASSERT_FALSE("No AUTH", hasSentLine(tracer, "AUTH"));
	}

	void testPlaintextAllowed() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport =
			createTransport(SECURITY_NONE, defaultAccount(), tracer);

		transport->setProperty("auth.allow-plaintext", true);
		forceSASLMechanism(transport, "PLAIN");

		VASSERT_NO_THROW("Connect", transport->connect());
		VASSERT_FALSE("Not secured", transport->isSecuredConnection());
		VASSERT_TRUE("AUTH PLAIN", hasSentLine(tracer, "AUTH PLAIN"));

		transport->disconnect();
	}

	void testWrongPassword() {

		const testAccount account = { defaultAccount().username, "wrong-password" };

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport =
			createTransport(SECURITY_TLS, account, tracer);

		VASSERT_THROW(
			"Connect",
			transport->connect(),
			vmime::exceptions::authentication_error
		);

		VASSERT_FALSE("Disconnected", transport->isConnected());
	}

	void testSASL_PLAIN() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport =
			createTransport(SECURITY_TLS, defaultAccount(), tracer);

		forceSASLMechanism(transport, "PLAIN");

		VASSERT_NO_THROW("Connect", transport->connect());
		VASSERT_TRUE("Initial response", hasSentLine(tracer, "AUTH PLAIN {initial-response}"));

		transport->disconnect();
	}

	void testSASL_PLAIN_LongPassword() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport =
			createTransport(SECURITY_TLS, longPasswordAccount(), tracer);

		forceSASLMechanism(transport, "PLAIN");

		VASSERT_NO_THROW("Connect", transport->connect());

		// The AUTH command would exceed 512 octets (RFC 4954, section 4)
		VASSERT_TRUE("AUTH PLAIN", hasSentLine(tracer, "AUTH PLAIN"));
		VASSERT_FALSE("No initial response", hasSentLine(tracer, "AUTH PLAIN {initial-response}"));

		transport->disconnect();
	}

	void testSASL_LOGIN() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport =
			createTransport(SECURITY_TLS, defaultAccount(), tracer);

		forceSASLMechanism(transport, "LOGIN");

		VASSERT_NO_THROW("Connect", transport->connect());
		VASSERT_TRUE("AUTH LOGIN", hasSentLine(tracer, "AUTH LOGIN"));

		transport->disconnect();
	}

#if VMIME_HAVE_GSASL

	void testSASL_SCRAM_SHA_256() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport =
			createTransport(SECURITY_TLS, defaultAccount(), tracer);

		forceSASLMechanism(transport, "SCRAM-SHA-256");

		VASSERT_NO_THROW("Connect", transport->connect());
		VASSERT_TRUE("AUTH", hasSentLine(tracer, "AUTH SCRAM-SHA-256 "));

		transport->disconnect();
	}

	void testSASL_SCRAM_SHA_256_PLUS() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport =
			createTransport(SECURITY_TLS, defaultAccount(), tracer);

		// With channel binding
		forceSASLMechanism(transport, "SCRAM-SHA-256-PLUS");

		VASSERT_NO_THROW("Connect", transport->connect());
		VASSERT_TRUE("AUTH", hasSentLine(tracer, "AUTH SCRAM-SHA-256-PLUS "));

		transport->disconnect();
	}

#endif // VMIME_HAVE_GSASL

	void testSend_DATA() {

		const vmime::string id = makeUniqueName("vmime-message");
		const vmime::string data = makeTestMessage(id);

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport = createPostfixTransport(tracer);

		transport->setProperty("options.chunking", false);
		transport->connect();

		VASSERT_NO_THROW("Send", sendData(transport, data));

		transport->disconnect();

		VASSERT_TRUE("DATA", hasSentLine(tracer, "DATA"));
		VASSERT_FALSE("No BDAT", hasSentLine(tracer, "BDAT"));

		checkDelivered(id, data);
	}

	void testSend_BDAT() {

		const vmime::string id = makeUniqueName("vmime-message");
		const vmime::string data = makeTestMessage(id);

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport = createPostfixTransport(tracer);

		// Postfix supports CHUNKING (RFC 3030)
		transport->connect();

		VASSERT_NO_THROW("Send", sendData(transport, data));

		transport->disconnect();

		VASSERT_TRUE("BDAT", hasSentLine(tracer, "BDAT"));
		VASSERT_FALSE("No DATA", hasSentLine(tracer, "DATA"));

		checkDelivered(id, data);
	}

	void testSend_8BITMIME() {

		const vmime::string id = makeUniqueName("vmime-message");
		const vmime::string data =
			"From: VMime <vmime@vmime.org>\r\n"
			"To: VMime <vmime@vmime.org>\r\n"
			"Subject: " + id + "\r\n"
			"Message-ID: <" + id + "@vmime.org>\r\n"
			"MIME-Version: 1.0\r\n"
			"Content-Type: text/plain; charset=utf-8\r\n"
			"Content-Transfer-Encoding: 8bit\r\n"
			"\r\n"
			"Hello from VMime \xe2\x9c\x89\r\n";

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport = createPostfixTransport(tracer);

		transport->connect();

		// 8-bit data must be declared (RFC 6152, section 3)
		vmime::net::smtp::SMTPSendOptions options;
		options.set8bitMessage(true);

		VASSERT_NO_THROW("Send", sendData(transport, data, testMailbox(), options));

		transport->disconnect();

		VASSERT_TRUE(
			"BODY=8BITMIME",
			findSentLine(tracer, "MAIL FROM:").find(" BODY=8BITMIME") != vmime::string::npos
		);

		checkDelivered(id, data);
	}

	void testSend_SMTPUTF8() {

		const vmime::string id = makeUniqueName("vmime-message");
		const vmime::string data =
			"From: Exp\xc3\xa9" "diteur <exp\xc3\xa9" "diteur@vmime.org>\r\n"
			"To: VMime <vmime@vmime.org>\r\n"
			"Subject: \xc3\x89t\xc3\xa9 " + id + "\r\n"
			"Message-ID: <" + id + "@vmime.org>\r\n"
			"MIME-Version: 1.0\r\n"
			"Content-Type: text/plain; charset=utf-8\r\n"
			"Content-Transfer-Encoding: 8bit\r\n"
			"\r\n"
			"Hello from VMime \xe2\x9c\x89\r\n";

		const vmime::mailbox expeditor(
			vmime::emailAddress(
				vmime::word("exp\xc3\xa9" "diteur", vmime::charsets::UTF_8),
				vmime::word("vmime.org")
			)
		);

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport = createPostfixTransport(tracer);

		transport->connect();

		// The UTF-8 address needs SMTPUTF8 (RFC 6531)
		VASSERT_NO_THROW("Send", sendData(transport, data, expeditor));

		transport->disconnect();

		VASSERT_TRUE(
			"SMTPUTF8",
			findSentLine(tracer, "MAIL FROM:").find(" SMTPUTF8") != vmime::string::npos
		);

		checkDelivered(id, data);
	}

	void testSend_UnknownRecipient() {

		const vmime::string id = makeUniqueName("vmime-message");
		const vmime::string data = makeTestMessage(id);

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport = createPostfixTransport(tracer);

		// The DATA command is pipelined with RCPT (RFC 2920): Postfix rejects
		// it, as no recipient has been accepted
		transport->setProperty("options.chunking", false);
		transport->connect();

		vmime::mailboxList recipients;
		recipients.appendMailbox(vmime::make_shared <vmime::mailbox>("unknown@vmime.org"));

		vmime::utility::inputStreamStringAdapter is(data);

		try {

			transport->send(testMailbox(), recipients, is, data.length());

			VASSERT("Exception", false);

		} catch (vmime::net::smtp::SMTPCommandError& e) {

			VASSERT_EQ("Status code", 550, e.statusCode());
			VASSERT_EQ("Enhanced status code", 1, e.extendedStatusCode().subject);
		}

		// All the responses have been read: the connection is still usable
		VASSERT_TRUE("Connected", transport->isConnected());
		VASSERT_NO_THROW("Send", sendData(transport, data));

		transport->disconnect();

		checkDelivered(id, data);
	}

	void testSend_SizeExceeded() {

		const vmime::string id = makeUniqueName("vmime-message");
		vmime::string data = makeTestMessage(id);

		// Postfix refuses messages over 1 MiB (see postfix/Dockerfile)
		while (data.length() <= 1024 * 1024) {
			data += vmime::string(76, 'x') + "\r\n";
		}

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport = createPostfixTransport(tracer);

		transport->connect();

		// The size is declared in MAIL (RFC 1870): the data is not sent
		VASSERT_THROW(
			"Send",
			sendData(transport, data),
			vmime::net::smtp::SMTPMessageSizeExceedsMaxLimitsException
		);

		VASSERT_FALSE("No BDAT", hasSentLine(tracer, "BDAT"));
		VASSERT_TRUE("Connected", transport->isConnected());

		transport->disconnect();
	}

	// Through the submission service of Dovecot, which relays to Postfix
	void testSend_Submission() {

		const vmime::string id = makeUniqueName("vmime-message");
		const vmime::string data = makeTestMessage(id);

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::transport> transport =
			createTransport(SECURITY_TLS, defaultAccount(), tracer);

		transport->connect();

		VASSERT_NO_THROW("Send", sendData(transport, data));

		transport->disconnect();

		checkDelivered(id, data);
	}

VMIME_TEST_SUITE_END
