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

#ifndef VMIME_TESTS_INTEGRATION_INTEGRATIONTESTUTILS_HPP_INCLUDED
#define VMIME_TESTS_INTEGRATION_INTEGRATIONTESTUTILS_HPP_INCLUDED


#include "tests/testUtils.hpp"


// Helpers for the tests run against the servers of compose.yml


/** Test account (see dovecot/users).
  */
struct testAccount {

	vmime::string username;
	vmime::string password;
};

/** Default account. */
const testAccount& defaultAccount();

/** Account with a 400-character password, so that the initial response of
  * SASL PLAIN exceeds the length limit of the POP3 and SMTP AUTH command. */
const testAccount& longPasswordAccount();

/** Account with a password containing characters which must be quoted
  * or escaped (spaces, double quote and backslash). */
const testAccount& quotedPasswordAccount();


/** How the connection to the server is secured.
  */
enum connectionSecurity {
	SECURITY_NONE,       /**< Clear text. */
	SECURITY_STARTTLS,   /**< STARTTLS (STLS for POP3), required. */
	SECURITY_TLS         /**< TLS from the start (eg. "imaps"). */
};


/** Creates a store (not connected) for the given protocol ("imap" or "pop3").
  * Lines sent and received are recorded by the returned tracer.
  */
vmime::shared_ptr <vmime::net::store> createStore(
	const vmime::string& protocol,
	const connectionSecurity security,
	const testAccount& account,
	vmime::shared_ptr <recordingTracer>& tracer
);

/** Creates a SMTP transport (not connected) to the submission service,
  * which requires authentication. Lines sent and received are recorded by
  * the returned tracer.
  */
vmime::shared_ptr <vmime::net::transport> createTransport(
	const connectionSecurity security,
	const testAccount& account,
	vmime::shared_ptr <recordingTracer>& tracer
);

/** Creates a SMTP transport (not connected) to Postfix, which accepts
  * messages for vmime@vmime.org without authentication, and delivers them
  * to the INBOX of the default account. Lines sent and received are
  * recorded by the returned tracer.
  */
vmime::shared_ptr <vmime::net::transport> createPostfixTransport(
	vmime::shared_ptr <recordingTracer>& tracer
);

/** Makes the service use only the given SASL mechanism (eg. "PLAIN"):
  * authentication fails instead of trying another mechanism, or falling
  * back to a non-SASL authentication (IMAP LOGIN, POP3 APOP/USER/PASS).
  */
void forceSASLMechanism(
	const vmime::shared_ptr <vmime::net::service>& serv,
	const vmime::string& mechName
);

/** Returns whether a line sent starts with the given text
  * (for IMAP, after the tag).
  */
bool hasSentLine(
	const vmime::shared_ptr <recordingTracer>& tracer,
	const vmime::string& start
);

/** Returns the first line sent which starts with the given text (for IMAP,
  * after the tag), or an empty string if there is none.
  */
vmime::string findSentLine(
	const vmime::shared_ptr <recordingTracer>& tracer,
	const vmime::string& start
);

/** Returns a string which is unique for each call, to name test folders
  * and messages.
  */
vmime::string makeUniqueName(const vmime::string& prefix);

/** Returns the raw data of a test message (multipart/mixed, with a text
  * part and an attachment).
  *
  * @param id unique identifier, used as subject and in the Message-ID
  */
vmime::string makeTestMessage(const vmime::string& id);

/** Contents of the attachment of the test message, once decoded. */
vmime::string getTestMessageAttachment();

/** Waits until the message with the given identifier (see makeTestMessage())
  * is delivered to the INBOX of the default account, then deletes it.
  *
  * @param id identifier of the message
  * @param wait if false, the INBOX is only searched once, without waiting
  * @return raw data of the message, or an empty string if it is not
  * delivered within 10 seconds (or at once, if wait is false)
  */
vmime::string fetchDeliveredMessage(const vmime::string& id, const bool wait = true);


#endif // VMIME_TESTS_INTEGRATION_INTEGRATIONTESTUTILS_HPP_INCLUDED
