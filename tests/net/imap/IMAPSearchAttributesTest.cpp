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

// <windows.h> defines a TEXT() macro: check that it does not clash with
// IMAPSearchTokenFactory::TEXT() (issue #442)
#ifdef _WIN32
	#include <windows.h>
#endif

#include "vmime/net/imap/IMAPSearchAttributes.hpp"


using namespace vmime::net::imap;


VMIME_TEST_SUITE_BEGIN(IMAPSearchAttributesTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testStringToken)
		VMIME_TEST(testTextToken)
		VMIME_TEST(testHeaderToken)
		VMIME_TEST(testFlagToken)
	VMIME_TEST_LIST_END


	void testStringToken() {

		IMAPSearchAttributes attrs;
		attrs.add(IMAPSearchTokenFactory::SUBJECT("hello world"));
		attrs.add(IMAPSearchTokenFactory::FROM("say \"hello\" \\o/"));
		attrs.add(IMAPSearchTokenFactory::BODY("text\r\nA001 LOGOUT"));

		const std::vector <vmime::string> keys = attrs.generate();

		VASSERT_EQ("size", 3, keys.size());
		VASSERT_EQ("1", "SUBJECT \"hello world\"", keys[0]);
		VASSERT_EQ("2", "FROM \"say \\\"hello\\\" \\\\o/\"", keys[1]);
		VASSERT_EQ("3", "BODY \"textA001 LOGOUT\"", keys[2]);
	}

	void testTextToken() {

		IMAPSearchAttributes attrs;
		attrs.add((IMAPSearchTokenFactory::TEXT)("hello world"));

		const std::vector <vmime::string> keys = attrs.generate();

		VASSERT_EQ("size", 1, keys.size());
		VASSERT_EQ("1", "TEXT \"hello world\"", keys[0]);
	}

	void testHeaderToken() {

		IMAPSearchAttributes attrs;
		attrs.add(IMAPSearchTokenFactory::HEADER("X-Test"));
		attrs.add(IMAPSearchTokenFactory::HEADER("X-Test", "a \"quoted\" value"));

		const std::vector <vmime::string> keys = attrs.generate();

		VASSERT_EQ("size", 2, keys.size());
		VASSERT_EQ("1", "HEADER X-Test \"\"", keys[0]);
		VASSERT_EQ("2", "HEADER X-Test \"a \\\"quoted\\\" value\"", keys[1]);
	}

	// System flags have their own search keys: KEYWORD only matches keywords
	// (RFC 3501, section 6.4.4)
	void testFlagToken() {

		IMAPSearchAttributes attrs;
		attrs.add(IMAPSearchTokenFactory::KEYWORD(vmime::net::message::FLAG_SEEN));
		attrs.add(IMAPSearchTokenFactory::KEYWORD(vmime::net::message::FLAG_REPLIED));
		attrs.add(IMAPSearchTokenFactory::KEYWORD(vmime::net::message::FLAG_MARKED));
		attrs.add(IMAPSearchTokenFactory::KEYWORD(vmime::net::message::FLAG_DRAFT));
		attrs.add(IMAPSearchTokenFactory::KEYWORD(vmime::net::message::FLAG_DELETED));
		attrs.add(IMAPSearchTokenFactory::UNKEYWORD(vmime::net::message::FLAG_SEEN));
		attrs.add(IMAPSearchTokenFactory::UNKEYWORD(vmime::net::message::FLAG_REPLIED));
		attrs.add(IMAPSearchTokenFactory::UNKEYWORD(vmime::net::message::FLAG_MARKED));
		attrs.add(IMAPSearchTokenFactory::UNKEYWORD(vmime::net::message::FLAG_DRAFT));
		attrs.add(IMAPSearchTokenFactory::UNKEYWORD(vmime::net::message::FLAG_DELETED));

		const std::vector <vmime::string> keys = attrs.generate();

		VASSERT_EQ("size", 10, keys.size());
		VASSERT_EQ("1", "SEEN", keys[0]);
		VASSERT_EQ("2", "ANSWERED", keys[1]);
		VASSERT_EQ("3", "FLAGGED", keys[2]);
		VASSERT_EQ("4", "DRAFT", keys[3]);
		VASSERT_EQ("5", "DELETED", keys[4]);
		VASSERT_EQ("6", "UNSEEN", keys[5]);
		VASSERT_EQ("7", "UNANSWERED", keys[6]);
		VASSERT_EQ("8", "UNFLAGGED", keys[7]);
		VASSERT_EQ("9", "UNDRAFT", keys[8]);
		VASSERT_EQ("10", "UNDELETED", keys[9]);

		// No search key for these flags
		VASSERT_THROW(
			"KEYWORD RECENT",
			IMAPSearchTokenFactory::KEYWORD(vmime::net::message::FLAG_RECENT),
			vmime::exceptions::operation_not_supported
		);

		VASSERT_THROW(
			"UNKEYWORD PASSED",
			IMAPSearchTokenFactory::UNKEYWORD(vmime::net::message::FLAG_PASSED),
			vmime::exceptions::operation_not_supported
		);
	}

VMIME_TEST_SUITE_END
