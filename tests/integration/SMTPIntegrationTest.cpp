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


// Sending messages is not tested yet: the submission service of Dovecot
// needs a relay MTA (see dovecot/vmime.conf)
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
	VMIME_TEST_LIST_END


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

VMIME_TEST_SUITE_END
