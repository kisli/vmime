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


// Seekable stream which counts the bytes read from it
class readCountingInputStream : public vmime::utility::seekableInputStream {

public:

	readCountingInputStream(const vmime::string& str)
		: m_stream(str), m_readCount(0) {

	}

	bool eof() const { return m_stream.eof(); }
	void reset() { m_stream.reset(); }
	size_t skip(const size_t count) { return m_stream.skip(count); }
	size_t getPosition() const { return m_stream.getPosition(); }
	void seek(const size_t pos) { m_stream.seek(pos); }

	size_t read(vmime::byte_t* const data, const size_t count) {

		const size_t n = m_stream.read(data, count);
		m_readCount += n;

		return n;
	}

	size_t getReadCount() const { return m_readCount; }

private:

	vmime::utility::inputStreamStringAdapter m_stream;
	size_t m_readCount;
};


VMIME_TEST_SUITE_BEGIN(bodyPartTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testParse)
		VMIME_TEST(testGenerate)
		VMIME_TEST(testGenerate_EncodingFromContents)
		VMIME_TEST(testParseGuessBoundary)
		VMIME_TEST(testParseGuessBoundaryWithTransportPadding)
		VMIME_TEST(testParseGuessBoundaryLongTransportPadding)
		VMIME_TEST(testParseGuessBoundaryAtEnd)
		VMIME_TEST(testParseGuessBoundaryEmptyParameter)
		VMIME_TEST(testCopyGuessedBoundary)
		VMIME_TEST(testParseMissingLastBoundary)
		VMIME_TEST(testPrologEpilog)
		VMIME_TEST(testPrologEncoding)
		VMIME_TEST(testPrologEpilogKeptAsIs)
		VMIME_TEST(testSuccessiveBoundaries)
		VMIME_TEST(testTransportPaddingInBoundary)
		VMIME_TEST(testGenerate7bit)
		VMIME_TEST(testTextUsageForQPEncoding)
		VMIME_TEST(testParseVeryBigMessage)
		VMIME_TEST(testParseHeaderDoesNotReadBody)
		VMIME_TEST(testParseBoundaryPrefix)
		VMIME_TEST(testParseMissingLastBoundaryAtEnd)
		VMIME_TEST(testParseMissingLastBoundaryInSubPart)
		VMIME_TEST(testParseMaxNestingDepth)
		VMIME_TEST(testParseDeeplyNestedParts)
	VMIME_TEST_LIST_END


	static vmime::string extractComponentString(
		const vmime::string& buffer,
		const vmime::component& c
	) {

		return vmime::string(
			buffer.begin() + c.getParsedOffset(),
			buffer.begin() + c.getParsedOffset() + c.getParsedLength()
		);
	}

	static vmime::string extractContents(
		const vmime::shared_ptr <const vmime::contentHandler>& cts
	) {

		std::ostringstream oss;
		vmime::utility::outputStreamAdapter os(oss);

		cts->extract(os);

		return oss.str();
	}

	// Returns a message whose innermost part, which contains "LEAF",
	// is at the specified depth
	static vmime::string buildNestedMessage(const size_t depth) {

		std::ostringstream oss;

		for (size_t i = 0 ; i < depth ; ++i) {

			oss << "Content-Type: multipart/mixed; boundary=\"b" << i << "\"\r\n"
			    << "\r\n"
			    << "--b" << i << "\r\n";
		}

		oss << "Content-Type: text/plain\r\n"
		    << "\r\n"
		    << "LEAF";

		for (size_t i = depth ; i > 0 ; --i) {
			oss << "\r\n--b" << (i - 1) << "--";
		}

		oss << "\r\n";

		return oss.str();
	}


	void testParse() {

		vmime::string str1 = "HEADER\r\n\r\nBODY";
		vmime::bodyPart p1;
		p1.parse(str1);

		VASSERT_EQ("1", "HEADER\r\n\r\n", extractComponentString(str1, *p1.getHeader()));
		VASSERT_EQ("2", "BODY", extractComponentString(str1, *p1.getBody()));

		vmime::string str2 = "HEADER\n\nBODY";
		vmime::bodyPart p2;
		p2.parse(str2);

		VASSERT_EQ("3", "HEADER\n\n", extractComponentString(str2, *p2.getHeader()));
		VASSERT_EQ("4", "BODY", extractComponentString(str2, *p2.getBody()));

		vmime::string str3 = "HEADER\r\n\nBODY";
		vmime::bodyPart p3;
		p3.parse(str3);

		VASSERT_EQ("5", "HEADER\r\n\n", extractComponentString(str3, *p3.getHeader()));
		VASSERT_EQ("6", "BODY", extractComponentString(str3, *p3.getBody()));
	}

	void testParseMissingLastBoundary() {

		vmime::string str =
			"Content-Type: multipart/mixed; boundary=\"MY-BOUNDARY\""
			"\r\n\r\n"
			"--MY-BOUNDARY\r\nHEADER1\r\n\r\nBODY1\r\n"
			"--MY-BOUNDARY\r\nHEADER2\r\n\r\nBODY2";

		vmime::bodyPart p;
		p.parse(str);

		VASSERT_EQ("count", 2, p.getBody()->getPartCount());

		VASSERT_EQ("part1-body", "BODY1", extractContents(p.getBody()->getPartAt(0)->getBody()->getContents()));
		VASSERT_EQ("part2-body", "BODY2", extractContents(p.getBody()->getPartAt(1)->getBody()->getContents()));
	}

	void testGenerate() {

		vmime::bodyPart p1;
		p1.getHeader()->getField("Foo")->setValue(vmime::string("bar"));
		p1.getBody()->setContents(vmime::make_shared <vmime::stringContentHandler>("Baz"));

		VASSERT_EQ("1", "Foo: bar\r\n\r\nBaz", p1.generate());
	}

	// If a part has no Content-Transfer-Encoding field, its contents are
	// written with their own encoding, which must then be declared, as 7bit
	// is assumed if the field is not present (RFC 2045, section 6.1)
	void testGenerate_EncodingFromContents() {

		const vmime::encoding base64(vmime::encodingTypes::BASE64);

		// Base64 data
		{
			vmime::bodyPart p;
			p.getHeader()->ContentType()->setValue(vmime::mediaType("application/octet-stream"));
			p.getBody()->setContents(vmime::make_shared <vmime::stringContentHandler>("SGVsbG8=", base64));

			const vmime::string generated = p.generate();

			VASSERT_EQ(
				"1.1",
				"Content-Type: application/octet-stream\r\n"
				"Content-Transfer-Encoding: base64\r\n"
				"\r\n"
				"SGVsbG8=",
				generated
			);

			VASSERT_EQ(
				"1.2 Size",
				generated.length(),
				p.getGeneratedSize(vmime::generationContext::getDefaultContext())
			);

			// The field is only written: the header is not modified
			VASSERT_FALSE("1.3 Header", p.getHeader()->hasField(vmime::fields::CONTENT_TRANSFER_ENCODING));

			// The data is decoded when the part is parsed
			vmime::bodyPart parsed;
			parsed.parse(generated);

			vmime::string decoded;
			vmime::utility::outputStreamStringAdapter os(decoded);
			parsed.getBody()->getContents()->extract(os);

			VASSERT_EQ("1.4 Decoded", "Hello", decoded);
		}

		// 8-bit data
		{
			vmime::bodyPart p;
			p.getBody()->setContents(
				vmime::make_shared <vmime::stringContentHandler>(
					"Caf\xc3\xa9", vmime::encoding(vmime::encodingTypes::EIGHT_BIT)
				)
			);

			VASSERT_EQ("2", "Content-Transfer-Encoding: 8bit\r\n\r\nCaf\xc3\xa9", p.generate());
		}

		// 7bit is not declared, as it is assumed: a part parsed without the
		// field is generated as it was parsed
		{
			const vmime::string data = "Content-Type: text/plain\r\n\r\nHello\r\n";

			vmime::bodyPart p;
			p.parse(data);

			VASSERT_EQ("3", data, p.generate());
		}

		// The field of the header is used if it is present
		{
			vmime::bodyPart p;
			p.getHeader()->ContentTransferEncoding()->setValue(
				vmime::encoding(vmime::encodingTypes::QUOTED_PRINTABLE)
			);
			p.getBody()->setContents(vmime::make_shared <vmime::stringContentHandler>("SGVsbG8=", base64));

			VASSERT_EQ("4", "Content-Transfer-Encoding: quoted-printable\r\n\r\nHello", p.generate());
		}

		// The contents of a multipart body are not written
		{
			vmime::bodyPart p;
			p.getBody()->setContents(vmime::make_shared <vmime::stringContentHandler>("SGVsbG8=", base64));
			p.getBody()->appendPart(vmime::make_shared <vmime::bodyPart>());

			VASSERT_EQ("5", vmime::string::npos, p.generate().find("Content-Transfer-Encoding"));
		}
	}

	void testPrologEpilog() {

		const char testMail[] =
			"To: test@vmime.org\r\n"
			"From: test@vmime.org\r\n"
			"Subject: Prolog and epilog test\r\n"
			"Content-Type: multipart/mixed; \r\n"
			" boundary=\"=_boundary\"\r\n"
			"\r\n"
			"Prolog text\r\n"
			"--=_boundary\r\n"
			"Content-Type: text/plain\r\n"
			"\r\n"
			"Part1\r\n"
			"--=_boundary--\r\n"
			"Epilog text";

		vmime::bodyPart part;
		part.parse(testMail);

		VASSERT_EQ("prolog", "Prolog text", part.getBody()->getPrologText());
		VASSERT_EQ("epilog", "Epilog text", part.getBody()->getEpilogText());
	}

	// Test for bug fix: prolog should not be encoded
	// http://sourceforge.net/tracker/?func=detail&atid=525568&aid=3174903&group_id=69724
	void testPrologEncoding() {

		const char testmail[] =
			"To: test@vmime.org\r\n"
			"From: test@vmime.org\r\n"
			"Subject: Prolog encoding test\r\n"
			"Content-Type: multipart/mixed; \r\n"
			" boundary=\"=_+ZWjySayKqSf2CyrfnNpaAcO6-G1HpoXdHZ4YyswAWqEY39Q\"\r\n"
			"\r\n"
			"This is a multi-part message in MIME format. Your mail reader does not\r\n"
			"understand MIME message format.\r\n"
			"--=_+ZWjySayKqSf2CyrfnNpaAcO6-G1HpoXdHZ4YyswAWqEY39Q\r\n"
			"Content-Type: text/html; charset=windows-1251\r\n"
			"Content-Transfer-Encoding: quoted-printable\r\n"
			"\r\n"
			"=DD=F2=EE =F2=E5=EA=F1=F2=EE=E2=E0=FF =F7=E0=F1=F2=FC =F1=EB=EE=E6=ED=EE=E3=\r\n"
			"=EE =F1=EE=EE=E1=F9=E5=ED=E8=FF\r\n"
			"--=_+ZWjySayKqSf2CyrfnNpaAcO6-G1HpoXdHZ4YyswAWqEY39Q\r\n"
			"Content-Type: application/octet-stream; charset=windows-1251\r\n"
			"Content-Disposition: attachment; filename=FNS.zip\r\n"
			"Content-Transfer-Encoding: base64\r\n"
			"\r\n"
			"UEsDBB...snap...EEAAAAAA==\r\n"
			"--=_+ZWjySayKqSf2CyrfnNpaAcO6-G1HpoXdHZ4YyswAWqEY39Q--\r\n"
			"Epilog text";

		vmime::shared_ptr<vmime::message> msg = vmime::make_shared<vmime::message>();

		std::string istr(testmail);

		std::string ostr;
		vmime::utility::outputStreamStringAdapter out(ostr);

		for (int i = 0 ; i < 10 ; ++i) {

			ostr.clear();

			msg->parse(istr);
			msg->generate(out);

			istr = ostr;
		}

		VASSERT_EQ("prolog", "This is a multi-part message in MIME format. Your mail reader"
					   " does not\r\nunderstand MIME message format.", msg->getBody()->getPrologText());
		VASSERT_EQ("epilog", "Epilog text", msg->getBody()->getEpilogText());
	}

	// The preamble and epilogue are not header fields: they are kept as is,
	// neither unfolded nor decoded (RFC 2046, section 5.1.1), and generated
	// again identically
	void testPrologEpilogKeptAsIs() {

		const vmime::string body =
			"Line 1 =?utf-8?q?caf=C3=A9?=\r\n"
			"  Line 2\r\n"
			"--b\r\n"
			"Content-Type: text/plain\r\n"
			"\r\n"
			"Part1\r\n"
			"--b--\r\n"
			"End 1\r\n"
			"\r\n"
			"End 2\r\n";

		vmime::bodyPart part;
		part.parse("Content-Type: multipart/mixed; boundary=\"b\"\r\n\r\n" + body);

		VASSERT_EQ("1.1", "Line 1 =?utf-8?q?caf=C3=A9?=\r\n  Line 2", part.getBody()->getPrologText());
		VASSERT_EQ("1.2", "End 1\r\n\r\nEnd 2", part.getBody()->getEpilogText());
		VASSERT_EQ("1.3", body, part.getBody()->generate());

		// Message stored with LF only
		vmime::bodyPart part2;
		part2.parse(
			"Content-Type: multipart/mixed; boundary=\"b\"\n"
			"\n"
			"Line 1\nLine 2\n"
			"--b\n"
			"\n"
			"Part1\n"
			"--b--\n"
			"End 1\nEnd 2\n"
		);

		VASSERT_EQ("2.1", "Line 1\nLine 2", part2.getBody()->getPrologText());
		VASSERT_EQ("2.2", "End 1\nEnd 2", part2.getBody()->getEpilogText());
		VASSERT_EQ(
			"2.3",
			"Line 1\r\nLine 2\r\n--b\r\n\r\nPart1\r\n--b--\r\nEnd 1\r\nEnd 2\r\n",
			part2.getBody()->generate()
		);
	}

	void testSuccessiveBoundaries() {

		vmime::string str =
			"Content-Type: multipart/mixed; boundary=\"MY-BOUNDARY\""
			"\r\n\r\n"
			"--MY-BOUNDARY\r\nHEADER1\r\n\r\nBODY1\r\n"
			"--MY-BOUNDARY\r\n"
			"--MY-BOUNDARY--\r\n";

		vmime::bodyPart p;
		p.parse(str);

		VASSERT_EQ("count", 2, p.getBody()->getPartCount());

		VASSERT_EQ("part1-body", "BODY1", extractContents(p.getBody()->getPartAt(0)->getBody()->getContents()));
		VASSERT_EQ("part2-body", "", extractContents(p.getBody()->getPartAt(1)->getBody()->getContents()));
	}

	void testTransportPaddingInBoundary() {

		vmime::string str =
			"Content-Type: multipart/mixed; boundary=\"MY-BOUNDARY\""
			"\r\n\r\n"
			"--MY-BOUNDARY  \t \r\nHEADER1\r\n\r\nBODY1\r\n"
			"--MY-BOUNDARY\r\n"
			"--MY-BOUNDARY-- \r\n";

		vmime::bodyPart p;
		p.parse(str);

		VASSERT_EQ("count", 2, p.getBody()->getPartCount());

		VASSERT_EQ("part1-body", "BODY1", extractContents(p.getBody()->getPartAt(0)->getBody()->getContents()));
		VASSERT_EQ("part2-body", "", extractContents(p.getBody()->getPartAt(1)->getBody()->getContents()));
	}

	/** Ensure '7bit' encoding is used when body is 7-bit only. */
	void testGenerate7bit() {

		vmime::shared_ptr <vmime::plainTextPart> p1 = vmime::make_shared <vmime::plainTextPart>();
		p1->setText(vmime::make_shared <vmime::stringContentHandler>("Part1 is US-ASCII only."));

		vmime::shared_ptr <vmime::message> msg = vmime::make_shared <vmime::message>();
		p1->generateIn(msg, msg);

		vmime::shared_ptr <vmime::header> header1 = msg->getBody()->getPartAt(0)->getHeader();
		VASSERT_EQ("1", "7bit", header1->ContentTransferEncoding()->getValue()->generate());
	}

	void testTextUsageForQPEncoding() {

		vmime::shared_ptr <vmime::plainTextPart> part = vmime::make_shared <vmime::plainTextPart>();
		part->setText(vmime::make_shared <vmime::stringContentHandler>("Part1-line1\r\nPart1-line2\r\n\x89"));

		vmime::shared_ptr <vmime::message> msg = vmime::make_shared <vmime::message>();
		part->generateIn(msg, msg);

		vmime::shared_ptr <vmime::body> body = msg->getBody()->getPartAt(0)->getBody();
		vmime::shared_ptr <vmime::header> header = msg->getBody()->getPartAt(0)->getHeader();

		std::ostringstream oss;
		vmime::utility::outputStreamAdapter os(oss);
		body->generate(os, 80);

		VASSERT_EQ("1", "quoted-printable", header->ContentTransferEncoding()->getValue()->generate());

		// This should *NOT* be:
		//    Part1-line1=0D=0APart1-line2=0D=0A=89
		VASSERT_EQ("2", "Part1-line1\r\nPart1-line2\r\n=89", oss.str());
	}

	void testParseGuessBoundary() {

		// Boundary is not specified in "Content-Type" field
		// Parser will try to guess it from message contents.

		vmime::string str =
			"Content-Type: multipart/mixed"
			"\r\n\r\n"
			"--UNKNOWN-BOUNDARY\r\nHEADER1\r\n\r\nBODY1\r\n"
			"--UNKNOWN-BOUNDARY\r\nHEADER2\r\n\r\nBODY2\r\n"
			"--UNKNOWN-BOUNDARY--";

		vmime::bodyPart p;
		p.parse(str);

		VASSERT_EQ("count", 2, p.getBody()->getPartCount());

		VASSERT_EQ("part1-body", "BODY1", extractContents(p.getBody()->getPartAt(0)->getBody()->getContents()));
		VASSERT_EQ("part2-body", "BODY2", extractContents(p.getBody()->getPartAt(1)->getBody()->getContents()));
	}

	void testParseGuessBoundaryWithTransportPadding() {

		// Boundary is not specified in "Content-Type" field
		// Parser will try to guess it from message contents.
		// Transport padding white spaces should be ignored.

		vmime::string str =
			"Content-Type: multipart/mixed"
			"\r\n\r\n"
			"--UNKNOWN-BOUNDARY  \t \r\nHEADER1\r\n\r\nBODY1\r\n"
			"--UNKNOWN-BOUNDARY\r\nHEADER2\r\n\r\nBODY2\r\n"
			"--UNKNOWN-BOUNDARY--";

		vmime::bodyPart p;
		p.parse(str);

		VASSERT_EQ("count", 2, p.getBody()->getPartCount());

		VASSERT_EQ("part1-body", "BODY1", extractContents(p.getBody()->getPartAt(0)->getBody()->getContents()));
		VASSERT_EQ("part2-body", "BODY2", extractContents(p.getBody()->getPartAt(1)->getBody()->getContents()));
	}

	void testParseGuessBoundaryLongTransportPadding() {

		// More padding than the parser reads to guess the boundary:
		// it must not read past its buffer, and no boundary is found
		const vmime::string body = "--" + vmime::string(300, ' ');
		const vmime::string str = "Content-Type: multipart/mixed\r\n\r\n" + body;

		vmime::bodyPart p;
		p.parse(str);

		VASSERT_EQ("count", 0, p.getBody()->getPartCount());
		VASSERT_EQ("contents", body, extractContents(p.getBody()->getContents()));
	}

	void testParseGuessBoundaryAtEnd() {

		// Padded boundary at the very end of the body: the guessed
		// boundary must not include the bytes after the body
		vmime::bodyPart p;
		p.parse("Content-Type: multipart/mixed\r\n\r\n--  A");

		VASSERT_EQ("count", 1, p.getBody()->getPartCount());
		VASSERT_NEQ("boundary", vmime::string::npos, p.generate().find("\r\n--A\r\n"));
	}

	// An empty "boundary" parameter is kept, but it is not a valid boundary
	// (RFC 2046, section 5.1.1), so the parser guesses it
	void testParseGuessBoundaryEmptyParameter() {

		vmime::bodyPart p;
		p.parse(
			"Content-Type: multipart/mixed; boundary=\"\"\r\n"
			"\r\n"
			"--UNKNOWN-BOUNDARY\r\nContent-Type: text/plain\r\n\r\nBODY1\r\n"
			"--UNKNOWN-BOUNDARY\r\nContent-Type: text/plain\r\n\r\nBODY2\r\n"
			"--UNKNOWN-BOUNDARY--\r\n"
		);

		VASSERT_EQ("count", 2, p.getBody()->getPartCount());
		VASSERT_EQ("part1-body", "BODY1", extractContents(p.getBody()->getPartAt(0)->getBody()->getContents()));
		VASSERT_EQ("part2-body", "BODY2", extractContents(p.getBody()->getPartAt(1)->getBody()->getContents()));

		VASSERT_NEQ("boundary", vmime::string::npos, p.generate().find("\r\n--UNKNOWN-BOUNDARY\r\n"));
	}

	// A copy of a body generates the same data, with the boundary which was
	// guessed when the body was parsed
	void testCopyGuessedBoundary() {

		vmime::bodyPart p;
		p.parse(
			"Content-Type: multipart/mixed\r\n"
			"\r\n"
			"--UNKNOWN-BOUNDARY\r\nContent-Type: text/plain\r\n\r\nBODY1\r\n"
			"--UNKNOWN-BOUNDARY\r\nContent-Type: text/plain\r\n\r\nBODY2\r\n"
			"--UNKNOWN-BOUNDARY--\r\n"
		);

		const vmime::string generated = p.generate();

		VASSERT_NEQ("boundary", vmime::string::npos, generated.find("\r\n--UNKNOWN-BOUNDARY\r\n"));

		vmime::bodyPart copy;
		copy.copyFrom(p);

		VASSERT_EQ("copy", generated, copy.generate());

		// Body without a parent part
		vmime::shared_ptr <vmime::body> clone = vmime::dynamicCast <vmime::body>(p.getBody()->clone());

		VASSERT_EQ("clone.count", 2, clone->getPartCount());
		VASSERT_EQ("clone", p.getBody()->generate(), clone->generate());
	}

	void testParseHeaderDoesNotReadBody() {

		// When parsing from a stream, the body which follows the header
		// should not be read (nor copied) to parse the header
		const vmime::string body(1024 * 1024, 'x');
		const vmime::string str =
			"Content-Type: application/octet-stream\r\n"
			"Content-Transfer-Encoding: binary\r\n"
			"\r\n"
			+ body;

		vmime::shared_ptr <readCountingInputStream> is =
			vmime::make_shared <readCountingInputStream>(str);

		vmime::bodyPart p;
		p.parse(is, str.length());

		VASSERT_EQ("field-count", 2, p.getHeader()->getFieldCount());
		VASSERT_EQ("body-length", body.length(), p.getBody()->getContents()->getLength());
		VASSERT("read-count", is->getReadCount() < 4096);
	}

	void testParseVeryBigMessage() {

		// When parsing from a seekable input stream, body contents should not
		// be kept in memory in a "stringContentHandler" object. Instead, content
		// should be accessible via a "streamContentHandler" object.

		static const std::string BODY1_BEGIN = "BEGIN1BEGIN1BEGIN1";
		static const std::string BODY1_LINE = "BODY1BODY1BODY1BODY1BODY1BODY1BODY1BODY1BODY1BODY1BODY1BODY1BODY1";
		static const std::string BODY1_END = "END1END1";
		static const unsigned int BODY1_REPEAT = 35000;
		static const size_t BODY1_LENGTH =
			BODY1_BEGIN.length() + BODY1_LINE.length() * BODY1_REPEAT + BODY1_END.length();

		static const std::string BODY2_LINE = "BODY2BODY2BODY2BODY2BODY2BODY2BODY2BODY2BODY2BODY2BODY2BODY2BODY2";
		static const unsigned int BODY2_REPEAT = 20000;

		std::ostringstream oss;
		oss << "Content-Type: multipart/mixed; boundary=\"MY-BOUNDARY\""
		    << "\r\n\r\n"
		    << "--MY-BOUNDARY\r\n"
		    << "HEADER1\r\n"
		    << "\r\n";

		oss << BODY1_BEGIN;

		for (unsigned int i = 0 ; i < BODY1_REPEAT ; ++i) {
			oss << BODY1_LINE;
		}

		oss << BODY1_END;

		oss << "\r\n"
		    << "--MY-BOUNDARY\r\n"
		    << "HEADER2\r\n"
		    << "\r\n";

		for (unsigned int i = 0 ; i < BODY2_REPEAT ; ++i) {
			oss << BODY2_LINE;
		}

		oss << "\r\n"
		    << "--MY-BOUNDARY--\r\n";

		vmime::shared_ptr <vmime::utility::inputStreamStringAdapter> is =
			vmime::make_shared <vmime::utility::inputStreamStringAdapter>(oss.str());

		vmime::shared_ptr <vmime::message> msg = vmime::make_shared <vmime::message>();
		msg->parse(is, oss.str().length());

		vmime::shared_ptr <vmime::body> body1 = msg->getBody()->getPartAt(0)->getBody();
		vmime::shared_ptr <const vmime::contentHandler> body1Cts = body1->getContents();

		vmime::shared_ptr <vmime::body> body2 = msg->getBody()->getPartAt(1)->getBody();
		vmime::shared_ptr <const vmime::contentHandler> body2Cts = body2->getContents();

		vmime::string body1CtsExtracted;
		vmime::utility::outputStreamStringAdapter body1CtsExtractStream(body1CtsExtracted);
		body1Cts->extract(body1CtsExtractStream);

		VASSERT_EQ("1.1", BODY1_LENGTH, body1Cts->getLength());
		VASSERT("1.2", vmime::dynamicCast <const vmime::streamContentHandler>(body1Cts) != NULL);
		VASSERT_EQ("1.3", BODY1_LENGTH, body1CtsExtracted.length());
		VASSERT_EQ("1.4", BODY1_BEGIN, body1CtsExtracted.substr(0, BODY1_BEGIN.length()));
		VASSERT_EQ("1.5", BODY1_END, body1CtsExtracted.substr(BODY1_LENGTH - BODY1_END.length(), BODY1_END.length()));

		VASSERT_EQ("2.1", BODY2_LINE.length() * BODY2_REPEAT, body2Cts->getLength());
		VASSERT("2.2", vmime::dynamicCast <const vmime::streamContentHandler>(body2Cts) != NULL);
	}

	void testParseBoundaryPrefix() {
		/*
		 * Clients are not supposed to create boundary identifiers that
		 * contain a prefix of another (RFC 2046 section 5.1), but alas
		 * CANCOM FortiMail produces this garbage.
		 */
		vmime::string str =
			"Content-Type: multipart/related; boundary=\"--b12\"\r\n"
			"\r\n"
			"----b12\r\n"
			"Content-Type: multipart/alternative; boundary=\"--b12-1\"\r\n"
			"\r\n"
			"----b12-1\r\n"
			"Content-Type: text/plain; charset=utf-8\r\n"
			"\r\n"
			"P11\r\n"
			"----b12-1\r\n"
			"Content-Type: text/html; charset=utf-8\r\n"
			"\r\n"
			"P12\r\n"
			"----b12-1--\r\n"
			"----b12\r\n"
			"\r\n"
			"P2\r\n"
			"----b12--\r\n";

		vmime::bodyPart relco;
		relco.parse(str);
		auto relbd = relco.getBody();
		VASSERT_EQ("global-partcount", 2, relbd->getPartCount());
		auto altbd = relbd->getPartAt(0)->getBody();
		VASSERT_EQ("part1-partcount", 2, altbd->getPartCount());
		VASSERT_EQ("part1.1-body", "P11", extractContents(altbd->getPartAt(0)->getBody()->getContents()));
		VASSERT_EQ("part1.2-body", "P12", extractContents(altbd->getPartAt(1)->getBody()->getContents()));
		VASSERT_EQ("part2-body", "P2", extractContents(relbd->getPartAt(1)->getBody()->getContents()));
	}

	void testParseMissingLastBoundaryAtEnd() {

		// No empty part should be created after the last boundary
		vmime::string str =
			"Content-Type: multipart/mixed; boundary=\"MY-BOUNDARY\""
			"\r\n\r\n"
			"--MY-BOUNDARY\r\nHEADER1\r\n\r\nBODY1\r\n"
			"--MY-BOUNDARY\r\n";

		vmime::bodyPart p;
		p.parse(str);

		VASSERT_EQ("count", 1, p.getBody()->getPartCount());

		VASSERT_EQ("part1-body", "BODY1", extractContents(p.getBody()->getPartAt(0)->getBody()->getContents()));
	}

	void testParseMissingLastBoundaryInSubPart() {

		// The boundary of the sub-part found after the end of the
		// enclosing part must not be taken into account
		vmime::string str =
			"Content-Type: multipart/mixed; boundary=\"OUTER\"\r\n"
			"\r\n"
			"--OUTER\r\n"
			"Content-Type: multipart/mixed; boundary=\"INNER\"\r\n"
			"\r\n"
			"--INNER\r\n"
			"\r\n"
			"BODY1\r\n"
			"--OUTER--\r\n"
			"--INNER\r\n"
			"\r\n"
			"EPILOG\r\n";

		vmime::bodyPart p;
		p.parse(str);

		VASSERT_EQ("count", 1, p.getBody()->getPartCount());

		vmime::shared_ptr <vmime::body> inner = p.getBody()->getPartAt(0)->getBody();

		VASSERT_EQ("inner-count", 1, inner->getPartCount());
		VASSERT_EQ("inner-part-body", "BODY1", extractContents(inner->getPartAt(0)->getBody()->getContents()));
	}

	void testParseMaxNestingDepth() {

		vmime::parsingContext ctx;
		ctx.setMaxNestingDepth(3);

		vmime::bodyPart p;
		p.parse(ctx, buildNestedMessage(4));

		vmime::shared_ptr <vmime::body> body = p.getBody();

		for (size_t depth = 1 ; depth <= 3 ; ++depth) {

			VASSERT_EQ("count", 1, body->getPartCount());

			body = body->getPartAt(0)->getBody();
		}

		// Part at maximum depth is not split, contents are kept as is
		VASSERT_EQ("max-depth-count", 0, body->getPartCount());
		VASSERT_EQ(
			"max-depth-contents",
			"--b3\r\nContent-Type: text/plain\r\n\r\nLEAF\r\n--b3--",
			extractContents(body->getContents())
		);

		VASSERT("generate", p.generate().find("\r\nLEAF\r\n--b3--\r\n") != vmime::string::npos);
	}

	void testParseDeeplyNestedParts() {

		// Would exhaust the stack if depth was not limited
		vmime::parsingContext ctx;

		VASSERT_EQ("default-max-depth", 100, ctx.getMaxNestingDepth());

		vmime::bodyPart p;
		p.parse(ctx, buildNestedMessage(10000));

		vmime::shared_ptr <vmime::body> body = p.getBody();

		for (size_t depth = 1 ; depth <= 100 ; ++depth) {

			VASSERT_EQ("count", 1, body->getPartCount());

			body = body->getPartAt(0)->getBody();
		}

		VASSERT_EQ("max-depth-count", 0, body->getPartCount());

		const vmime::string contents = extractContents(body->getContents());

		VASSERT_EQ("max-depth-contents-begin", "--b100\r\n", contents.substr(0, 8));
		VASSERT_EQ("max-depth-contents-end", "\r\n--b100--", contents.substr(contents.length() - 10));
	}

VMIME_TEST_SUITE_END
