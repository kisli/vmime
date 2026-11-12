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


VMIME_TEST_SUITE_BEGIN(POP3IntegrationTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testConnectTLS)
		VMIME_TEST(testConnectSTLS)
		VMIME_TEST(testPlaintextRefused_USER)
		VMIME_TEST(testPlaintextRefused_SASL)
		VMIME_TEST(testPlaintextAllowed)
		VMIME_TEST(testWrongPassword)
		VMIME_TEST(testUSER)
		VMIME_TEST(testUSER_QuotedPassword)
		VMIME_TEST(testAPOP)
		VMIME_TEST(testSASL_PLAIN)
		VMIME_TEST(testSASL_PLAIN_LongPassword)
		VMIME_TEST(testSASL_LOGIN)
#if VMIME_HAVE_GSASL
		VMIME_TEST(testSASL_SCRAM_SHA_256)
		VMIME_TEST(testSASL_SCRAM_SHA_256_PLUS)
#endif // VMIME_HAVE_GSASL
		VMIME_TEST(testRetrieveAndDelete)
	VMIME_TEST_LIST_END


	// Returns the number of the message with the given Message-ID in the
	// INBOX, or 0 if not found
	static size_t findMessage(
		const vmime::shared_ptr <vmime::net::folder>& inbox,
		const vmime::string& id
	) {

		if (inbox->getMessageCount() == 0) {
			return 0;
		}

		std::vector <vmime::shared_ptr <vmime::net::message> > msgs =
			inbox->getMessages(vmime::net::messageSet::byNumber(1, -1));

		inbox->fetchMessages(msgs, vmime::net::fetchAttributes::FULL_HEADER);

		for (const auto& msg : msgs) {

			if (msg->getHeader()->MessageId()->getValue <vmime::messageId>()->getId()
					== id + "@vmime.org") {

				return msg->getNumber();
			}
		}

		return 0;
	}


	void testConnectTLS() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_TLS, defaultAccount(), tracer);

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("Connected", store->isConnected());
		VASSERT_TRUE("Secured", store->isSecuredConnection());

		store->disconnect();
	}

	void testConnectSTLS() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_STARTTLS, defaultAccount(), tracer);

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("Secured", store->isSecuredConnection());
		VASSERT_TRUE("STLS", hasSentLine(tracer, "STLS"));

		store->disconnect();
	}

	void testPlaintextRefused_USER() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_NONE, defaultAccount(), tracer);

		store->setProperty("options.sasl", false);
		store->setProperty("options.apop", false);

		VASSERT_THROW(
			"Connect",
			store->connect(),
			vmime::exceptions::plaintext_authentication_not_allowed
		);

		VASSERT_FALSE("No USER", hasSentLine(tracer, "USER"));
		VASSERT_FALSE("No PASS", hasSentLine(tracer, "PASS"));
	}

	void testPlaintextRefused_SASL() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_NONE, defaultAccount(), tracer);

		forceSASLMechanism(store, "PLAIN");

		VASSERT_THROW(
			"Connect",
			store->connect(),
			vmime::exceptions::authentication_error
		);

		VASSERT_FALSE("No AUTH", hasSentLine(tracer, "AUTH"));
		VASSERT_FALSE("No PASS", hasSentLine(tracer, "PASS"));
	}

	void testPlaintextAllowed() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_NONE, defaultAccount(), tracer);

		store->setProperty("auth.allow-plaintext", true);
		forceSASLMechanism(store, "PLAIN");

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_FALSE("Not secured", store->isSecuredConnection());
		VASSERT_TRUE("AUTH PLAIN", hasSentLine(tracer, "AUTH PLAIN"));

		store->disconnect();
	}

	void testWrongPassword() {

		const testAccount account = { defaultAccount().username, "wrong-password" };

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_TLS, account, tracer);

		VASSERT_THROW(
			"Connect",
			store->connect(),
			vmime::exceptions::authentication_error
		);

		VASSERT_FALSE("Disconnected", store->isConnected());
	}

	void testUSER() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_TLS, defaultAccount(), tracer);

		store->setProperty("options.sasl", false);
		store->setProperty("options.apop", false);

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("USER", hasSentLine(tracer, "USER "));
		VASSERT_TRUE("PASS", hasSentLine(tracer, "PASS "));

		store->disconnect();
	}

	void testUSER_QuotedPassword() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_TLS, quotedPasswordAccount(), tracer);

		store->setProperty("options.sasl", false);
		store->setProperty("options.apop", false);

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("PASS", hasSentLine(tracer, "PASS "));

		store->disconnect();
	}

	void testAPOP() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_NONE, defaultAccount(), tracer);

		// Allowed without TLS, as the password is not sent
		store->setProperty("options.sasl", false);
		store->setProperty("options.apop.fallback", false);

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("APOP", hasSentLine(tracer, "APOP " + defaultAccount().username + " "));

		store->disconnect();
	}

	void testSASL_PLAIN() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_TLS, defaultAccount(), tracer);

		forceSASLMechanism(store, "PLAIN");

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("Initial response", hasSentLine(tracer, "AUTH PLAIN {initial-response}"));

		store->disconnect();
	}

	void testSASL_PLAIN_LongPassword() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_TLS, longPasswordAccount(), tracer);

		forceSASLMechanism(store, "PLAIN");

		VASSERT_NO_THROW("Connect", store->connect());

		// The AUTH command would exceed 255 octets (RFC 5034, section 4)
		VASSERT_TRUE("AUTH PLAIN", hasSentLine(tracer, "AUTH PLAIN"));
		VASSERT_FALSE("No initial response", hasSentLine(tracer, "AUTH PLAIN {initial-response}"));

		store->disconnect();
	}

	void testSASL_LOGIN() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_TLS, defaultAccount(), tracer);

		forceSASLMechanism(store, "LOGIN");

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("AUTH LOGIN", hasSentLine(tracer, "AUTH LOGIN"));

		store->disconnect();
	}

#if VMIME_HAVE_GSASL

	void testSASL_SCRAM_SHA_256() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_TLS, defaultAccount(), tracer);

		forceSASLMechanism(store, "SCRAM-SHA-256");

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("AUTH", hasSentLine(tracer, "AUTH SCRAM-SHA-256 "));

		store->disconnect();
	}

	void testSASL_SCRAM_SHA_256_PLUS() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_TLS, defaultAccount(), tracer);

		// With channel binding
		forceSASLMechanism(store, "SCRAM-SHA-256-PLUS");

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("AUTH", hasSentLine(tracer, "AUTH SCRAM-SHA-256-PLUS "));

		store->disconnect();
	}

#endif // VMIME_HAVE_GSASL

	void testRetrieveAndDelete() {

		// Add a message to the INBOX with IMAP
		const vmime::string id = makeUniqueName("vmime-message");
		const vmime::string data = makeTestMessage(id);

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> imapStore =
			createStore("imap", SECURITY_TLS, defaultAccount(), tracer);

		imapStore->connect();

		vmime::shared_ptr <vmime::net::folder> imapInbox = imapStore->getDefaultFolder();
		imapInbox->open(vmime::net::folder::MODE_READ_WRITE);

		vmime::utility::inputStreamStringAdapter is(data);
		imapInbox->addMessage(is, data.length());

		imapInbox->close(false);
		imapStore->disconnect();

		// Retrieve it with POP3
		vmime::shared_ptr <vmime::net::store> store =
			createStore("pop3", SECURITY_TLS, defaultAccount(), tracer);

		store->connect();

		vmime::shared_ptr <vmime::net::folder> inbox = store->getDefaultFolder();
		inbox->open(vmime::net::folder::MODE_READ_WRITE);

		const size_t num = findMessage(inbox, id);

		VASSERT_NEQ("Found", 0, num);

		vmime::shared_ptr <vmime::net::message> msg = inbox->getMessage(num);
		inbox->fetchMessage(msg, vmime::net::fetchAttributes::SIZE | vmime::net::fetchAttributes::UID);

		VASSERT_EQ("Size", data.length(), msg->getSize());
		VASSERT_FALSE("UID", vmime::string(msg->getUID()).empty());

		vmime::string extracted;
		vmime::utility::outputStreamStringAdapter os(extracted);
		msg->extract(os);

		VASSERT_EQ("Extract", data, extracted);

		vmime::shared_ptr <vmime::message> parsed = msg->getParsedMessage();

		vmime::string attachment;
		vmime::utility::outputStreamStringAdapter attachmentOs(attachment);
		parsed->getBody()->getPartAt(1)->getBody()->getContents()->extract(attachmentOs);

		VASSERT_EQ("Attachment", getTestMessageAttachment(), attachment);

		// Delete it (effective on QUIT)
		inbox->deleteMessages(vmime::net::messageSet::byNumber(num));
		inbox->close(true);
		store->disconnect();

		store->connect();

		inbox = store->getDefaultFolder();
		inbox->open(vmime::net::folder::MODE_READ_ONLY);

		VASSERT_EQ("Deleted", 0, findMessage(inbox, id));

		inbox->close(false);
		store->disconnect();
	}

VMIME_TEST_SUITE_END
