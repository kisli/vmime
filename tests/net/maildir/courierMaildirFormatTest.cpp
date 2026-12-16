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

#include "vmime/net/maildir/format/courierMaildirFormat.hpp"


// Gives access to the protected functions
class testCourierMaildirFormat : public vmime::net::maildir::format::courierMaildirFormat {

public:

	using courierMaildirFormat::toModifiedUTF7;
	using courierMaildirFormat::fromModifiedUTF7;
};


#define FC(x) vmime::net::folder::path::component(x, vmime::charsets::UTF_8)


VMIME_TEST_SUITE_BEGIN(courierMaildirFormatTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testToModifiedUTF7)
		VMIME_TEST(testFromModifiedUTF7)
		VMIME_TEST(testRoundTrip)
	VMIME_TEST_LIST_END


	void testToModifiedUTF7() {

		// Example from http://www.courier-mta.org/?maildir.html
		VASSERT_EQ("1", "R&AOk-sum&AOk-", testCourierMaildirFormat::toModifiedUTF7(FC("R\xc3\xa9sum\xc3\xa9")));

		// Period and slash are encoded as UTF-16 code units
		VASSERT_EQ("period", "a&AC4-b", testCourierMaildirFormat::toModifiedUTF7(FC("a.b")));
		VASSERT_EQ("slash", "a&AC8-b", testCourierMaildirFormat::toModifiedUTF7(FC("a/b")));

		VASSERT_EQ("plus", "C++", testCourierMaildirFormat::toModifiedUTF7(FC("C++")));
		VASSERT_EQ("minus", "a-b", testCourierMaildirFormat::toModifiedUTF7(FC("a-b")));
	}

	void testFromModifiedUTF7() {

		VASSERT_EQ("1", FC("R\xc3\xa9sum\xc3\xa9"), testCourierMaildirFormat::fromModifiedUTF7("R&AOk-sum&AOk-"));

		VASSERT_EQ("period", FC("a.b"), testCourierMaildirFormat::fromModifiedUTF7("a&AC4-b"));
		VASSERT_EQ("slash", FC("a/b"), testCourierMaildirFormat::fromModifiedUTF7("a&AC8-b"));
		VASSERT_EQ("ampersand", FC("a&b"), testCourierMaildirFormat::fromModifiedUTF7("a&-b"));

		VASSERT_EQ("plus", FC("C++"), testCourierMaildirFormat::fromModifiedUTF7("C++"));
		VASSERT_EQ("minus", FC("a-b"), testCourierMaildirFormat::fromModifiedUTF7("a-b"));
	}

	void testRoundTrip() {

		// The exact encoding of some of these names depends on the UTF-7
		// encoder of the charset converter, so only check the round trip
		static const char* const names[] = {
			"a.b", "a/b", "a&b", "a+b", "a-b",
			"\xc3\xa9.x", "\xc3\xa9/x", "\xc3\xa9&x", "\xc3\xa9+x", "\xc3\xa9-x",
			"\xc3\xa9 x/y.z",
			"&-+./",
			NULL
		};

		for (const char* const* name = names ; *name != NULL ; ++name) {

			const vmime::string encoded = testCourierMaildirFormat::toModifiedUTF7(FC(*name));

			VASSERT_EQ(*name, FC(*name), testCourierMaildirFormat::fromModifiedUTF7(encoded));

			// Period separates folders, and slash separates directories
			VASSERT_EQ(*name, vmime::string::npos, encoded.find_first_of("./"));
		}
	}

VMIME_TEST_SUITE_END
