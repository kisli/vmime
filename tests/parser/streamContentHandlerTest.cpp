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

#include "vmime/utility/outputStreamAdapter.hpp"


VMIME_TEST_SUITE_BEGIN(streamContentHandlerTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testIsEmpty)
		VMIME_TEST(testGetLength)
		VMIME_TEST(testIsEncoded)
		VMIME_TEST(testGetLength_Encoded)
		VMIME_TEST(testExtract)
		VMIME_TEST(testExtract_Encoded)
		VMIME_TEST(testExtractRaw_Encoded)
		VMIME_TEST(testGenerate)
		VMIME_TEST(testGenerate_Encoded)
		VMIME_TEST(testGenerate_IdentityEncodings)
		VMIME_TEST(testIsConsumed_Buffered)
		VMIME_TEST(testIsConsumed_ReadOnce)
		VMIME_TEST(testIsConsumed_UnknownLength)
	VMIME_TEST_LIST_END


	void testIsEmpty() {

		vmime::streamContentHandler cth;

		VASSERT_TRUE("empty", cth.isEmpty());
	}

	void testGetLength() {

		vmime::string data("Test Data");
		vmime::shared_ptr <vmime::utility::inputStream> stream =
			vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data);

		vmime::streamContentHandler cth(stream, data.length());

		VASSERT_FALSE("empty", cth.isEmpty());
		VASSERT_EQ("length", 9, cth.getLength());
	}

	void testIsEncoded() {

		vmime::string data("Test Data");
		vmime::shared_ptr <vmime::utility::inputStream> stream =
			vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data);

		vmime::streamContentHandler cth(stream, data.length());

		VASSERT_FALSE("encoded", cth.isEncoded());
		VASSERT_EQ("encoding", vmime::contentHandler::NO_ENCODING, cth.getEncoding());


		vmime::string data2("Zm9vEjRWYmFy=");
		vmime::shared_ptr <vmime::utility::inputStream> stream2 =
			vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data2);

		vmime::streamContentHandler cth2(stream2, data2.length(), vmime::encoding("base64"));

		VASSERT_TRUE("encoded", cth2.isEncoded());
		VASSERT_EQ("encoding", "base64", cth2.getEncoding().generate());
	}

	void testGetLength_Encoded() {

		vmime::string data("foo=12=34=56bar");
		vmime::shared_ptr <vmime::utility::inputStream> stream =
			vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data);

		vmime::streamContentHandler cth(stream, data.length(), vmime::encoding("quoted-printable"));

		// Reported length should be the length of encoded data
		VASSERT_EQ("length", 15, cth.getLength());
	}

	void testExtract() {

		vmime::string data("Test Data");
		vmime::shared_ptr <vmime::utility::inputStream> stream =
			vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data);

		vmime::streamContentHandler cth(stream, data.length());

		std::ostringstream oss;
		vmime::utility::outputStreamAdapter osa(oss);

		cth.extract(osa);

		VASSERT_EQ("extract", "Test Data", oss.str());
	}

	void testExtract_Encoded() {

		vmime::string data(
			"QUJDREVGR0hJSktMTU5PUFFSU1RVVldYWVphYmNkZWZnaGlqa2xtbm9wcXJzdHV2d3h5ejAxMjM0NTY3ODk="
		);

		vmime::shared_ptr <vmime::utility::inputStream> stream =
			vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data);

		vmime::streamContentHandler cth(stream, data.length(), vmime::encoding("base64"));

		std::ostringstream oss;
		vmime::utility::outputStreamAdapter osa(oss);

		cth.extract(osa);

		// Data should be decoded from B64
		VASSERT_EQ(
			"extract",
			"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789",
			oss.str()
		);
	}

	void testExtractRaw_Encoded()
	{
		vmime::string data(
			"QUJDREVGR0hJSktMTU5PUFFSU1RVVldYWVphYmNkZWZnaGlqa2xtbm9wcXJzdHV2d3h5ejAxMjM0NTY3ODk="
		);
		vmime::shared_ptr <vmime::utility::inputStream> stream =
			vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data);

		vmime::streamContentHandler cth(stream, data.length(), vmime::encoding("base64"));

		std::ostringstream oss;
		vmime::utility::outputStreamAdapter osa(oss);

		cth.extractRaw(osa);

		// Data should not be decoded
		VASSERT_EQ(
			"extractRaw",
			"QUJDREVGR0hJSktMTU5PUFFSU1RVVldYWVphYmNkZWZnaGlqa2xtbm9wcXJzdHV2d3h5ejAxMjM0NTY3ODk=",
			oss.str()
		);
	}

	void testGenerate() {

		vmime::string data("foo\x12\x34\x56 bar");
		vmime::shared_ptr <vmime::utility::inputStream> stream =
			vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data);

		vmime::streamContentHandler cth(stream, data.length());

		std::ostringstream oss;
		vmime::utility::outputStreamAdapter osa(oss);

		cth.generate(osa, vmime::encoding("base64"));

		// Data should be encoded to B64
		VASSERT_EQ("generate", "Zm9vEjRWIGJhcg==", oss.str());
	}

	void testGenerate_Encoded() {

		vmime::string data("foo=12=34=56bar");
		vmime::shared_ptr <vmime::utility::inputStream> stream =
			vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data);

		vmime::streamContentHandler cth(stream, data.length(), vmime::encoding("quoted-printable"));

		std::ostringstream oss;
		vmime::utility::outputStreamAdapter osa(oss);

		cth.generate(osa, vmime::encoding("base64"));

		// Data should be reencoded from QP to B64
		VASSERT_EQ("generate", "Zm9vEjRWYmFy", oss.str());
	}

	// Data encoded with an identity encoding is the decoded data (RFC 2045,
	// section 6.2): it is copied as is to another identity encoding, and
	// generated with another encoding as data which is not encoded
	void testGenerate_IdentityEncodings() {

		const vmime::string data("Gr\xc3\xbc\xc3\x9f" "e\r\nLine 2\n");

		const char* const identities[][2] = {
			{ "7bit", "8bit" }, { "8bit", "7bit" }, { "8bit", "binary" }, { "binary", "8bit" }, { "8bits", "8bit" }
		};

		for (const auto& encodings : identities) {

			vmime::streamContentHandler cth(
				vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data),
				data.length(), vmime::encoding(encodings[0])
			);

			std::ostringstream oss;
			vmime::utility::outputStreamAdapter osa(oss);

			cth.generate(osa, vmime::encoding(encodings[1]));

			VASSERT_EQ(vmime::string(encodings[0]) + " to " + encodings[1], data, oss.str());
		}

		vmime::streamContentHandler cthEncoded(
			vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data),
			data.length(), vmime::encoding("8bit")
		);

		vmime::streamContentHandler cthNotEncoded(
			vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data), data.length()
		);

		cthEncoded.setContentTypeHint(vmime::mediaType("text", "plain"));
		cthNotEncoded.setContentTypeHint(vmime::mediaType("text", "plain"));

		std::ostringstream oss1, oss2;
		vmime::utility::outputStreamAdapter osa1(oss1), osa2(oss2);

		cthEncoded.generate(osa1, vmime::encoding("quoted-printable"));
		cthNotEncoded.generate(osa2, vmime::encoding("quoted-printable"));

		VASSERT_EQ("8bit to quoted-printable", oss2.str(), oss1.str());

		// Encoded data generated with an identity encoding is decoded
		const vmime::string qp("foo=12=34=56bar");

		vmime::streamContentHandler cthQP(
			vmime::make_shared <vmime::utility::inputStreamStringAdapter>(qp),
			qp.length(), vmime::encoding("quoted-printable")
		);

		std::ostringstream oss3;
		vmime::utility::outputStreamAdapter osa3(oss3);

		cthQP.generate(osa3, vmime::encoding("8bit"));

		VASSERT_EQ("quoted-printable to 8bit", "foo\x12\x34\x56" "bar", oss3.str());
	}

	// Data which can be read again is never consumed
	void testIsConsumed_Buffered() {

		const vmime::string data("Test Data");

		vmime::streamContentHandler cth(
			vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data), data.length()
		);

		VASSERT_TRUE("Buffered", cth.isBuffered());
		VASSERT_FALSE("Before", cth.isConsumed());

		std::ostringstream oss;
		vmime::utility::outputStreamAdapter osa(oss);

		cth.extract(osa);
		cth.extract(osa);

		VASSERT_FALSE("After", cth.isConsumed());
		VASSERT_EQ("Data", data + data, oss.str());
	}

	// Data which can only be read once cannot be generated nor extracted
	// again: it would give no data, without any error
	void testIsConsumed_ReadOnce() {

		const vmime::string data("Test Data");

		vmime::shared_ptr <readOnceInputStream> is = vmime::make_shared <readOnceInputStream>(data);
		vmime::streamContentHandler cth(is, data.length());

		VASSERT_FALSE("Buffered", cth.isBuffered());
		VASSERT_FALSE("Before", cth.isConsumed());

		std::ostringstream oss;
		vmime::utility::outputStreamAdapter osa(oss);

		cth.extract(osa);

		VASSERT_EQ("Data", data, oss.str());
		VASSERT_TRUE("After", cth.isConsumed());

		// Copies share the stream
		VASSERT_TRUE("Clone", cth.clone()->isConsumed());

		VASSERT_THROW("extract", cth.extract(osa), vmime::exceptions::illegal_state);
		VASSERT_THROW("extractRaw", cth.extractRaw(osa), vmime::exceptions::illegal_state);
		VASSERT_THROW("generate", cth.generate(osa, vmime::encoding("base64")), vmime::exceptions::illegal_state);
		VASSERT_EQ("No more data", data, oss.str());
	}

	// Data whose length is not known (0) is never seen as consumed, as it
	// may be empty
	void testIsConsumed_UnknownLength() {

		const vmime::string data("Test Data");

		vmime::streamContentHandler cth(vmime::make_shared <readOnceInputStream>(data), 0);

		std::ostringstream oss;
		vmime::utility::outputStreamAdapter osa(oss);

		cth.extract(osa);

		VASSERT_FALSE("After", cth.isConsumed());
		VASSERT_NO_THROW("extract", cth.extract(osa));
		VASSERT_EQ("Data", data, oss.str());
	}

VMIME_TEST_SUITE_END
