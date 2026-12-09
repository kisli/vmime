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


VMIME_TEST_SUITE_BEGIN(encodingTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testIsIdentity)
	VMIME_TEST_LIST_END


	// 7bit, 8bit and binary are the identity (RFC 2045, section 6.2), as
	// well as the non-standard names accepted for them
	void testIsIdentity() {

		const char* const identities[] = { "7bit", "8bit", "binary", "7-bit", "8-bit", "8bits" };

		for (const char* const name : identities) {
			VASSERT_TRUE(name, vmime::encoding(name).isIdentity());
		}

		const char* const others[] = { "base64", "quoted-printable", "uuencode", "x-uuencode", "x-unknown" };

		for (const char* const name : others) {
			VASSERT_FALSE(name, vmime::encoding(name).isIdentity());
		}

		// Name not converted to lower case
		vmime::encoding enc;
		enc.setName("Binary");

		VASSERT_TRUE("setName", enc.isIdentity());
	}

VMIME_TEST_SUITE_END
