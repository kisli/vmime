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

#include "vmime/net/imap/IMAPFolder.hpp"
#include "vmime/net/imap/IMAPSearchAttributes.hpp"
#include "vmime/security/cert/defaultCertificateVerifier.hpp"

#include <chrono>
#include <thread>


using namespace vmime::net::imap;


/** Records the numbers of the messages added.
  */
class addedMessagesListener : public vmime::net::events::messageCountListener {

public:

	void messagesAdded(const vmime::shared_ptr <vmime::net::events::messageCountEvent>& event) {

		added.push_back(event->getNumbers());
	}

	void messagesRemoved(const vmime::shared_ptr <vmime::net::events::messageCountEvent>& /* event */) {

	}

	std::vector <std::vector <size_t> > added;
};


VMIME_TEST_SUITE_BEGIN(IMAPIntegrationTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testConnectTLS)
		VMIME_TEST(testConnectSTARTTLS)
		VMIME_TEST(testUntrustedCertificate)
		VMIME_TEST(testCertificateHostnameMismatch)
		VMIME_TEST(testPlaintextRefused_LOGIN)
		VMIME_TEST(testPlaintextRefused_SASL)
		VMIME_TEST(testPlaintextAllowed)
		VMIME_TEST(testWrongPassword)
		VMIME_TEST(testLOGIN)
		VMIME_TEST(testLOGIN_QuotedPassword)
		VMIME_TEST(testSASL_PLAIN)
		VMIME_TEST(testSASL_PLAIN_LongPassword)
		VMIME_TEST(testSASL_LOGIN)
#if VMIME_HAVE_GSASL
		VMIME_TEST(testSASL_SCRAM_SHA_256)
		VMIME_TEST(testSASL_SCRAM_SHA_256_NoTLS)
		VMIME_TEST(testSASL_SCRAM_SHA_256_PLUS)
#endif // VMIME_HAVE_GSASL
		VMIME_TEST(testFolders)
		VMIME_TEST(testAppendAndFetch)
		VMIME_TEST(testFlags)
		VMIME_TEST(testSearch)
		VMIME_TEST(testCopy)
		VMIME_TEST(testDelete)
		VMIME_TEST(testIdle_NewMessage)
		VMIME_TEST(testIdle_Interrupt)
		VMIME_TEST(testIdle_Timeout)
	VMIME_TEST_LIST_END


	static vmime::net::folder::path::component makeFolderName() {

		return vmime::net::folder::path::component(
			makeUniqueName("vmime-test"), vmime::charsets::UTF_8
		);
	}


	/** Connects with the default account over TLS and creates a folder,
	  * which is destroyed at the end of the test.
	  */
	class testFolder {

	public:

		testFolder() {

			vmime::shared_ptr <recordingTracer> tracer;
			m_store = createStore("imap", SECURITY_TLS, defaultAccount(), tracer);
			m_store->connect();

			m_folder = m_store->getRootFolder()->getFolder(makeFolderName());
			m_folder->create(vmime::net::folderAttributes());
			m_folder->open(vmime::net::folder::MODE_READ_WRITE);
		}

		~testFolder() {

			try {
				m_folder->close(false);
				m_folder->destroy();
				m_store->disconnect();
			} catch (...) {
				// Ignore
			}
		}

		vmime::shared_ptr <vmime::net::store> getStore() { return m_store; }
		vmime::shared_ptr <vmime::net::folder> getFolder() { return m_folder; }

		// Adds a test message, returns its raw data
		vmime::string addMessage(const vmime::string& id, const int flags = -1) {

			const vmime::string data = makeTestMessage(id);
			vmime::utility::inputStreamStringAdapter is(data);

			m_folder->addMessage(is, data.length(), flags);

			return data;
		}

	private:

		vmime::shared_ptr <vmime::net::store> m_store;
		vmime::shared_ptr <vmime::net::folder> m_folder;
	};


	static vmime::string getSubject(const vmime::shared_ptr <vmime::net::message>& msg) {

		return msg->getHeader()->Subject()->getValue <vmime::text>()->getWholeBuffer();
	}


	void testConnectTLS() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_TLS, defaultAccount(), tracer);

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("Connected", store->isConnected());
		VASSERT_TRUE("Secured", store->isSecuredConnection());

		store->disconnect();
	}

	void testConnectSTARTTLS() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_STARTTLS, defaultAccount(), tracer);

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("Secured", store->isSecuredConnection());
		VASSERT_TRUE("STARTTLS", hasSentLine(tracer, "STARTTLS"));

		store->disconnect();
	}

	void testUntrustedCertificate() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_TLS, defaultAccount(), tracer);

		// No trusted CA
		store->setCertificateVerifier(
			vmime::make_shared <vmime::security::cert::defaultCertificateVerifier>()
		);

		VASSERT_THROW(
			"Connect",
			store->connect(),
			vmime::security::cert::certificateException
		);

		VASSERT_FALSE("No credentials sent", hasSentLine(tracer, "AUTHENTICATE"));
		VASSERT_FALSE("No credentials sent", hasSentLine(tracer, "LOGIN"));
	}

	void testCertificateHostnameMismatch() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_TLS, defaultAccount(), tracer);

		// The certificate is only valid for "localhost"
		store->setProperty("server.address", "127.0.0.1");

		VASSERT_THROW(
			"Connect",
			store->connect(),
			vmime::security::cert::serverIdentityException
		);

		VASSERT_FALSE("No credentials sent", hasSentLine(tracer, "AUTHENTICATE"));
		VASSERT_FALSE("No credentials sent", hasSentLine(tracer, "LOGIN"));
	}

	void testPlaintextRefused_LOGIN() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_NONE, defaultAccount(), tracer);

		store->setProperty("options.sasl", false);

		VASSERT_THROW(
			"Connect",
			store->connect(),
			vmime::exceptions::plaintext_authentication_not_allowed
		);

		VASSERT_FALSE("No LOGIN", hasSentLine(tracer, "LOGIN"));
	}

	void testPlaintextRefused_SASL() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_NONE, defaultAccount(), tracer);

		forceSASLMechanism(store, "PLAIN");

		VASSERT_THROW(
			"Connect",
			store->connect(),
			vmime::exceptions::authentication_error
		);

		VASSERT_FALSE("No AUTHENTICATE", hasSentLine(tracer, "AUTHENTICATE"));
		VASSERT_FALSE("No LOGIN", hasSentLine(tracer, "LOGIN"));
	}

	void testPlaintextAllowed() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_NONE, defaultAccount(), tracer);

		store->setProperty("auth.allow-plaintext", true);
		forceSASLMechanism(store, "PLAIN");

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_FALSE("Not secured", store->isSecuredConnection());
		VASSERT_TRUE("AUTHENTICATE PLAIN", hasSentLine(tracer, "AUTHENTICATE PLAIN"));

		store->disconnect();
	}

	void testWrongPassword() {

		const testAccount account = { defaultAccount().username, "wrong-password" };

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_TLS, account, tracer);

		VASSERT_THROW(
			"Connect",
			store->connect(),
			vmime::exceptions::authentication_error
		);

		VASSERT_FALSE("Disconnected", store->isConnected());
	}

	void testLOGIN() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_TLS, defaultAccount(), tracer);

		store->setProperty("options.sasl", false);

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("LOGIN", hasSentLine(tracer, "LOGIN "));

		store->disconnect();
	}

	void testLOGIN_QuotedPassword() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_TLS, quotedPasswordAccount(), tracer);

		store->setProperty("options.sasl", false);

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("LOGIN", hasSentLine(tracer, "LOGIN "));

		store->disconnect();
	}

	void testSASL_PLAIN() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_TLS, defaultAccount(), tracer);

		forceSASLMechanism(store, "PLAIN");

		VASSERT_NO_THROW("Connect", store->connect());

		// The server supports SASL-IR (RFC 4959)
		VASSERT_TRUE(
			"Initial response",
			hasSentLine(tracer, "AUTHENTICATE PLAIN {initial-response}")
		);

		store->disconnect();
	}

	void testSASL_PLAIN_LongPassword() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_TLS, longPasswordAccount(), tracer);

		forceSASLMechanism(store, "PLAIN");

		VASSERT_NO_THROW("Connect", store->connect());

		// No length limit for the initial response in IMAP
		VASSERT_TRUE(
			"Initial response",
			hasSentLine(tracer, "AUTHENTICATE PLAIN {initial-response}")
		);

		store->disconnect();
	}

	void testSASL_LOGIN() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_TLS, defaultAccount(), tracer);

		forceSASLMechanism(store, "LOGIN");

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("AUTHENTICATE LOGIN", hasSentLine(tracer, "AUTHENTICATE LOGIN"));

		store->disconnect();
	}

#if VMIME_HAVE_GSASL

	void testSASL_SCRAM_SHA_256() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_TLS, defaultAccount(), tracer);

		forceSASLMechanism(store, "SCRAM-SHA-256");

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("AUTHENTICATE", hasSentLine(tracer, "AUTHENTICATE SCRAM-SHA-256 "));

		store->disconnect();
	}

	void testSASL_SCRAM_SHA_256_NoTLS() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_NONE, defaultAccount(), tracer);

		// Allowed without TLS, as the password is not sent
		forceSASLMechanism(store, "SCRAM-SHA-256");

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_FALSE("Not secured", store->isSecuredConnection());

		store->disconnect();
	}

	void testSASL_SCRAM_SHA_256_PLUS() {

		vmime::shared_ptr <recordingTracer> tracer;
		vmime::shared_ptr <vmime::net::store> store =
			createStore("imap", SECURITY_TLS, defaultAccount(), tracer);

		// With channel binding
		forceSASLMechanism(store, "SCRAM-SHA-256-PLUS");

		VASSERT_NO_THROW("Connect", store->connect());
		VASSERT_TRUE("AUTHENTICATE", hasSentLine(tracer, "AUTHENTICATE SCRAM-SHA-256-PLUS "));

		store->disconnect();
	}

#endif // VMIME_HAVE_GSASL

	void testFolders() {

		testFolder tf;

		vmime::shared_ptr <vmime::net::folder> root = tf.getStore()->getRootFolder();
		const vmime::net::folder::path::component name = tf.getFolder()->getName();

		bool found = false;

		for (const auto& f : root->getFolders(false)) {

			if (f->getName() == name) {
				found = true;
			}
		}

		VASSERT_TRUE("Listed", found);
		VASSERT_TRUE("Exists", tf.getFolder()->exists());

		// Sub-folder
		vmime::shared_ptr <vmime::net::folder> sub =
			tf.getFolder()->getFolder(vmime::net::folder::path::component("sub", vmime::charsets::UTF_8));
		sub->create(vmime::net::folderAttributes());

		VASSERT_TRUE("Sub-folder exists", sub->exists());
		VASSERT_EQ("Sub-folder listed", 1, tf.getFolder()->getFolders(false).size());

		sub->destroy();

		VASSERT_FALSE("Sub-folder destroyed", sub->exists());
	}

	void testAppendAndFetch() {

		testFolder tf;

		const vmime::string id = makeUniqueName("vmime-message");
		const vmime::string data = tf.addMessage(id);

		vmime::shared_ptr <vmime::net::folder> folder = tf.getFolder();

		VASSERT_EQ("Count", 1, folder->getMessageCount());

		vmime::shared_ptr <vmime::net::message> msg = folder->getMessage(1);

		folder->fetchMessage(
			msg,
			vmime::net::fetchAttributes::ENVELOPE |
			vmime::net::fetchAttributes::STRUCTURE |
			vmime::net::fetchAttributes::FULL_HEADER |
			vmime::net::fetchAttributes::FLAGS |
			vmime::net::fetchAttributes::SIZE |
			vmime::net::fetchAttributes::UID
		);

		VASSERT_EQ("Size", data.length(), msg->getSize());
		VASSERT_EQ("Subject", id, getSubject(msg));
		VASSERT_EQ(
			"Message-ID",
			id + "@vmime.org",
			msg->getHeader()->MessageId()->getValue <vmime::messageId>()->getId()
		);
		VASSERT_FALSE("UID", vmime::string(msg->getUID()).empty());

		// Structure
		vmime::shared_ptr <const vmime::net::messageStructure> structure = msg->getStructure();

		VASSERT_EQ("Part count", 1, structure->getPartCount());
		VASSERT_EQ("Type", "multipart/mixed", structure->getPartAt(0)->getType().generate());

		vmime::shared_ptr <const vmime::net::messageStructure> parts =
			structure->getPartAt(0)->getStructure();

		VASSERT_EQ("Sub-part count", 2, parts->getPartCount());
		VASSERT_EQ("Sub-part 1 type", "text/plain", parts->getPartAt(0)->getType().generate());
		VASSERT_EQ("Sub-part 2 type", "application/octet-stream", parts->getPartAt(1)->getType().generate());
		VASSERT_EQ("Sub-part 2 name", "data.bin", parts->getPartAt(1)->getName().getBuffer());

		// Whole message, as added
		vmime::string extracted;
		vmime::utility::outputStreamStringAdapter os(extracted);
		msg->extract(os);

		VASSERT_EQ("Extract", data, extracted);

		// Parsed message (parts are fetched on demand)
		vmime::shared_ptr <vmime::message> parsed = msg->getParsedMessage();

		VASSERT_EQ("Parsed part count", 2, parsed->getBody()->getPartCount());

		vmime::string text;
		vmime::utility::outputStreamStringAdapter textOs(text);
		parsed->getBody()->getPartAt(0)->getBody()->getContents()->extract(textOs);

		VASSERT_EQ("Text", "Hello from VMime \xe2\x9c\x89", text);

		vmime::string attachment;
		vmime::utility::outputStreamStringAdapter attachmentOs(attachment);
		parsed->getBody()->getPartAt(1)->getBody()->getContents()->extract(attachmentOs);

		VASSERT_EQ("Attachment", getTestMessageAttachment(), attachment);
	}

	void testFlags() {

		testFolder tf;
		tf.addMessage(makeUniqueName("vmime-message"), vmime::net::message::FLAG_SEEN);

		vmime::shared_ptr <vmime::net::folder> folder = tf.getFolder();
		vmime::shared_ptr <vmime::net::message> msg = folder->getMessage(1);

		folder->fetchMessage(msg, vmime::net::fetchAttributes::FLAGS);

		VASSERT_EQ("Initial flags", vmime::net::message::FLAG_SEEN, msg->getFlags());

		msg->setFlags(vmime::net::message::FLAG_MARKED, vmime::net::message::FLAG_MODE_ADD);
		msg->setFlags(vmime::net::message::FLAG_SEEN, vmime::net::message::FLAG_MODE_REMOVE);

		// Check flags on the server
		msg = folder->getMessage(1);
		folder->fetchMessage(msg, vmime::net::fetchAttributes::FLAGS);

		VASSERT_EQ("Flags", vmime::net::message::FLAG_MARKED, msg->getFlags());
	}

	void testSearch() {

		testFolder tf;

		const vmime::string id1 = makeUniqueName("vmime-message");
		const vmime::string id2 = makeUniqueName("vmime-message");

		tf.addMessage(id1);
		tf.addMessage(id2, vmime::net::message::FLAG_MARKED);

		vmime::shared_ptr <IMAPFolder> folder = vmime::dynamicCast <IMAPFolder>(tf.getFolder());

		IMAPSearchAttributes bySubject;
		bySubject.add(IMAPSearchTokenFactory::SUBJECT(id2));

		std::vector <size_t> nums = folder->getMessageNumbersMatchingSearchAttributes(bySubject);

		VASSERT_EQ("Subject count", 1, nums.size());
		VASSERT_EQ("Subject number", 2, nums[0]);

		IMAPSearchAttributes byFlag;
		byFlag.add(IMAPSearchTokenFactory::UNFLAGGED());

		nums = folder->getMessageNumbersMatchingSearchAttributes(byFlag);

		VASSERT_EQ("Flag count", 1, nums.size());
		VASSERT_EQ("Flag number", 1, nums[0]);
	}

	void testCopy() {

		testFolder tf;

		const vmime::string id = makeUniqueName("vmime-message");
		tf.addMessage(id);

		vmime::shared_ptr <vmime::net::folder> dest =
			tf.getStore()->getRootFolder()->getFolder(makeFolderName());

		dest->create(vmime::net::folderAttributes());

		try {

			tf.getFolder()->copyMessages(dest->getFullPath(), vmime::net::messageSet::byNumber(1));

			dest->open(vmime::net::folder::MODE_READ_ONLY);

			VASSERT_EQ("Count", 1, dest->getMessageCount());

			vmime::shared_ptr <vmime::net::message> msg = dest->getMessage(1);
			dest->fetchMessage(msg, vmime::net::fetchAttributes::ENVELOPE);

			VASSERT_EQ("Subject", id, getSubject(msg));

			dest->close(false);
			dest->destroy();

		} catch (...) {

			dest->destroy();
			throw;
		}
	}

	void testDelete() {

		testFolder tf;

		const vmime::string id1 = makeUniqueName("vmime-message");
		const vmime::string id2 = makeUniqueName("vmime-message");
		const vmime::string id3 = makeUniqueName("vmime-message");

		tf.addMessage(id1);
		tf.addMessage(id2);
		tf.addMessage(id3);

		vmime::shared_ptr <vmime::net::folder> folder = tf.getFolder();

		folder->deleteMessages(vmime::net::messageSet::byNumber(2));
		folder->expunge();

		VASSERT_EQ("Count", 2, folder->getMessageCount());

		std::vector <vmime::shared_ptr <vmime::net::message> > msgs =
			folder->getMessages(vmime::net::messageSet::byNumber(1, 2));

		folder->fetchMessages(msgs, vmime::net::fetchAttributes::ENVELOPE);

		VASSERT_EQ("Subject 1", id1, getSubject(msgs[0]));
		VASSERT_EQ("Subject 2", id3, getSubject(msgs[1]));
	}

	// A message added from another connection is reported during IDLE
	void testIdle_NewMessage() {

		testFolder tf;

		vmime::shared_ptr <IMAPFolder> folder = vmime::dynamicCast <IMAPFolder>(tf.getFolder());

		addedMessagesListener listener;
		folder->addMessageCountListener(&listener);

		bool added = false;

		std::thread other([&]() {

			try {

				// Let the first connection start IDLE
				std::this_thread::sleep_for(std::chrono::seconds(1));

				vmime::shared_ptr <recordingTracer> tracer;
				vmime::shared_ptr <vmime::net::store> store =
					createStore("imap", SECURITY_TLS, defaultAccount(), tracer);

				store->connect();

				vmime::shared_ptr <vmime::net::folder> f =
					store->getFolder(folder->getFullPath());

				f->open(vmime::net::folder::MODE_READ_WRITE);

				const vmime::string data = makeTestMessage(makeUniqueName("vmime-message"));
				vmime::utility::inputStreamStringAdapter is(data);

				f->addMessage(is, data.length());
				f->close(false);

				store->disconnect();

				added = true;

			} catch (...) {

				// Checked below
			}
		});

		IMAPFolder::IdleResult result = IMAPFolder::IDLE_TIMEOUT;

		try {
			result = folder->idle(20);
		} catch (...) {
			other.join();
			folder->removeMessageCountListener(&listener);
			throw;
		}

		other.join();
		folder->removeMessageCountListener(&listener);

		VASSERT_TRUE("Added", added);
		VASSERT_EQ("Result", IMAPFolder::IDLE_CHANGES, result);
		VASSERT_EQ("Count", 1, folder->getMessageCount());
		VASSERT_EQ("Added events", 1, listener.added.size());
		VASSERT_EQ("Added number", 1, listener.added[0][0]);
	}

	void testIdle_Interrupt() {

		testFolder tf;

		vmime::shared_ptr <IMAPFolder> folder = vmime::dynamicCast <IMAPFolder>(tf.getFolder());

		std::thread other([&]() {

			std::this_thread::sleep_for(std::chrono::seconds(1));
			folder->interruptIdle();
		});

		IMAPFolder::IdleResult result = IMAPFolder::IDLE_TIMEOUT;

		try {
			result = folder->idle(20);
		} catch (...) {
			other.join();
			throw;
		}

		other.join();

		VASSERT_EQ("Result", IMAPFolder::IDLE_INTERRUPTED, result);

		// The folder can be used after IDLE
		VASSERT_NO_THROW("NOOP", folder->noop());
		VASSERT_EQ("Count", 0, folder->getMessageCount());
	}

	void testIdle_Timeout() {

		testFolder tf;

		vmime::shared_ptr <IMAPFolder> folder = vmime::dynamicCast <IMAPFolder>(tf.getFolder());

		VASSERT_EQ("Result", IMAPFolder::IDLE_TIMEOUT, folder->idle(2));

		// The folder can be used after IDLE
		VASSERT_NO_THROW("NOOP", folder->noop());
	}

VMIME_TEST_SUITE_END
