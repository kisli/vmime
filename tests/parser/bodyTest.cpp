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

#include "vmime/contentTypeField.hpp"


VMIME_TEST_SUITE_BEGIN(bodyTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testGenerate_Text)
		VMIME_TEST(testGenerate_NonText)
		VMIME_TEST(testGenerate_CanonicalLineEndings)
		VMIME_TEST(testGetGeneratedSize_CanonicalLineEndings)
		VMIME_TEST(testGetGeneratedSize_Encoded)
		VMIME_TEST(testGetGeneratedSize_UnknownLength)
		VMIME_TEST(testGetGeneratedSize_NotBuffered)
		VMIME_TEST(testGetGeneratedSize_Multipart)
		VMIME_TEST(testGenerate_Binary)
		VMIME_TEST(testGenerate_ParsedWithLF)
		VMIME_TEST(testGenerate_MultipartTextLineEndings)
		VMIME_TEST(testSetPrologEpilogText_Invalid)
		VMIME_TEST(testGenerate_IdentityEncodings)
	VMIME_TEST_LIST_END

	void testGenerate_Text() {

		// RFC-2015: [Quoted-Printable encoding] A line break in a text body,
		// represented as a CRLF sequence in the text canonical form, must be
		// represented by a line break which is also a CRLF sequence, in the
		// Quoted-Printable encoding

		vmime::bodyPart p;
		p.getBody()->setContents(
			vmime::make_shared <vmime::stringContentHandler>(
				"Foo éé\r\né bar\r\nbaz"
			),
			vmime::mediaType("text", "plain"),
			vmime::charset("utf-8"),
			vmime::encoding("quoted-printable")
		);

		VASSERT_EQ(
			"generate",
			"Foo =C3=A9=C3=A9\r\n"
			"=C3=A9 bar\r\n"
			"baz",
			p.getBody()->generate()
		);
	}

	void testGenerate_NonText() {

		vmime::bodyPart p;
		p.getBody()->setContents(
			vmime::make_shared <vmime::stringContentHandler>(
				"Binary\xfa\xfb\r\ndata\r\n\r\n\xfc"
			),
			vmime::mediaType("application", "octet-stream"),
			vmime::charset("utf-8"),
			vmime::encoding("quoted-printable")
		);

		VASSERT_EQ(
			"generate",
			"Binary=FA=FB=0D=0Adata=0D=0A=0D=0A=FC",
			p.getBody()->generate()
		);
	}

	static vmime::shared_ptr <vmime::bodyPart> createBodyPart(
		const vmime::string& contents,
		const vmime::mediaType& type,
		const vmime::encoding& enc,
		const vmime::encoding& contentsEnc = vmime::contentHandler::NO_ENCODING
	) {

		vmime::shared_ptr <vmime::bodyPart> p = vmime::make_shared <vmime::bodyPart>();
		p->getBody()->setContents(
			vmime::make_shared <vmime::stringContentHandler>(contents, contentsEnc),
			type, vmime::charset("utf-8"), enc
		);

		return p;
	}

	static vmime::string generateBody(
		const vmime::string& contents,
		const vmime::mediaType& type,
		const vmime::encoding& enc,
		const vmime::encoding& contentsEnc = vmime::contentHandler::NO_ENCODING
	) {

		return createBodyPart(contents, type, enc, contentsEnc)->getBody()->generate();
	}

	// Lines end with CRLF, whatever the convention used by the contents
	// (RFC 5322, section 2.3, and RFC 2045, sections 2.7 and 2.8)
	void testGenerate_CanonicalLineEndings() {

		const vmime::mediaType textPlain("text", "plain");

		VASSERT_EQ(
			"7bit",
			"Line 1\r\nLine 2\r\nLine 3\r\nLine 4\r\n",
			generateBody("Line 1\nLine 2\rLine 3\r\nLine 4\n", textPlain, vmime::encoding("7bit"))
		);

		VASSERT_EQ(
			"8bit",
			"Gr\xc3\xbc\xc3\x9f" "e 1\r\nGr\xc3\xbc\xc3\x9f" "e 2\r\n",
			generateBody("Gr\xc3\xbc\xc3\x9f" "e 1\nGr\xc3\xbc\xc3\x9f" "e 2\n", textPlain, vmime::encoding("8bit"))
		);

		VASSERT_EQ(
			"quoted-printable",
			"Foo =C3=A9=C3=A9\r\n=C3=A9 bar\r\nbaz",
			generateBody("Foo \xc3\xa9\xc3\xa9\n\xc3\xa9 bar\nbaz", textPlain, vmime::encoding("quoted-printable"))
		);

		// Encoded contents, as parsed from a message stored with LF only
		VASSERT_EQ(
			"base64",
			"QUJD\r\nREVG\r\n",
			generateBody(
				"QUJD\nREVG\n", vmime::mediaType("application", "octet-stream"),
				vmime::encoding("base64"), vmime::encoding("base64")
			)
		);
	}

	// The size of contents copied as is takes the conversion of their line
	// endings into account, so that the declared size of a message is not
	// lower than its actual size (RFC 1870, section 6)
	void testGetGeneratedSize_CanonicalLineEndings() {

		const vmime::generationContext& ctx = vmime::generationContext::getDefaultContext();
		const vmime::mediaType textPlain("text", "plain");
		const vmime::mediaType octetStream("application", "octet-stream");

		vmime::shared_ptr <vmime::bodyPart> p1 =
			createBodyPart("Line 1\nLine 2\rLine 3\r\n", textPlain, vmime::encoding("7bit"));

		VASSERT_EQ("7bit", p1->getBody()->generate().length(), p1->getBody()->getGeneratedSize(ctx));

		vmime::shared_ptr <vmime::bodyPart> p2 =
			createBodyPart("Gr\xc3\xbc\xc3\x9f" "e\n", textPlain, vmime::encoding("8bit"));

		VASSERT_EQ("8bit", p2->getBody()->generate().length(), p2->getBody()->getGeneratedSize(ctx));

		vmime::shared_ptr <vmime::bodyPart> p3 = createBodyPart(
			"QUJD\nREVG\n", octetStream, vmime::encoding("base64"), vmime::encoding("base64")
		);

		VASSERT_EQ("base64", p3->getBody()->generate().length(), p3->getBody()->getGeneratedSize(ctx));

		vmime::shared_ptr <vmime::bodyPart> p4 =
			createBodyPart("Binary\ndata\r", octetStream, vmime::encoding("binary"));

		VASSERT_EQ("binary", p4->getBody()->generate().length(), p4->getBody()->getGeneratedSize(ctx));
	}

	// Generate a component with the specified context
	static vmime::string generateWith(const vmime::component& comp, const vmime::generationContext& ctx) {

		vmime::string out;
		vmime::utility::outputStreamStringAdapter os(out);

		comp.generate(ctx, os);

		return out;
	}

	// The size of contents encoded by VMime is the actual size, rather than
	// an estimate (eg. the worst case for Quoted-Printable)
	void testGetGeneratedSize_Encoded() {

		const vmime::generationContext& ctx = vmime::generationContext::getDefaultContext();
		const vmime::mediaType textPlain("text", "plain");

		vmime::string text;

		for (int i = 0 ; i < 100 ; ++i) {
			text += "Voil\xc3\xa0 un texte en fran\xc3\xa7" "ais, assez long pour que ses lignes soient coup\xc3\xa9" "es.\n";
		}

		vmime::shared_ptr <vmime::bodyPart> p1 = createBodyPart(text, textPlain, vmime::encoding("quoted-printable"));

		VASSERT_EQ("1", generateWith(*p1->getBody(), ctx).length(), p1->getBody()->getGeneratedSize(ctx));

		// Contents encoded in Base64, which contain text with LF line endings,
		// and are decoded (their line endings are converted to CRLF)
		vmime::string encoded;
		vmime::utility::outputStreamStringAdapter os(encoded);
		vmime::utility::inputStreamStringAdapter is(text);

		vmime::encoding("base64").getEncoder()->encode(is, os);

		vmime::shared_ptr <vmime::bodyPart> p2 =
			createBodyPart(encoded, textPlain, vmime::encoding("8bit"), vmime::encoding("base64"));

		VASSERT_EQ("2", generateWith(*p2->getBody(), ctx).length(), p2->getBody()->getGeneratedSize(ctx));

		// Contents encoded with an identity encoding, encoded in Base64 by VMime
		vmime::shared_ptr <vmime::bodyPart> p3 =
			createBodyPart(text, textPlain, vmime::encoding("base64"), vmime::encoding("8bit"));

		VASSERT_EQ("3", generateWith(*p3->getBody(), ctx).length(), p3->getBody()->getGeneratedSize(ctx));
	}

	// The size of contents whose length is unknown (0), but which can be
	// read again, is the actual size
	void testGetGeneratedSize_UnknownLength() {

		const vmime::generationContext& ctx = vmime::generationContext::getDefaultContext();

		const vmime::string data(10000, 'x');

		vmime::shared_ptr <vmime::bodyPart> p = vmime::make_shared <vmime::bodyPart>();
		p->getBody()->setContents(
			vmime::make_shared <vmime::streamContentHandler>(
				vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data), 0
			),
			vmime::mediaType("application", "octet-stream"),
			vmime::charset("utf-8"),
			vmime::encoding("base64")
		);

		VASSERT_EQ("1", generateWith(*p->getBody(), ctx).length(), p->getBody()->getGeneratedSize(ctx));
	}

	// Contents which can only be read once are not read to compute their
	// size: it is estimated from their length
	void testGetGeneratedSize_NotBuffered() {

		const vmime::generationContext& ctx = vmime::generationContext::getDefaultContext();

		const vmime::string text = "Voil\xc3\xa0 un texte.\r\n";

		vmime::shared_ptr <readOnceInputStream> is = vmime::make_shared <readOnceInputStream>(text);

		vmime::shared_ptr <vmime::bodyPart> p = vmime::make_shared <vmime::bodyPart>();
		p->getBody()->setContents(
			vmime::make_shared <vmime::streamContentHandler>(is, text.length()),
			vmime::mediaType("text", "plain"),
			vmime::charset("utf-8"),
			vmime::encoding("quoted-printable")
		);

		const size_t size = p->getBody()->getGeneratedSize(ctx);

		VASSERT_EQ("1", 0, is->getPosition());
		VASSERT("2", size >= generateWith(*p->getBody(), ctx).length());
	}

	// The size of a multipart body counts its boundaries, preamble and
	// epilogue exactly
	void testGetGeneratedSize_Multipart() {

		vmime::generationContext ctx(vmime::generationContext::getDefaultContext());
		ctx.setPrologText("This is a multi-part message in MIME format.");
		ctx.setEpilogText("End of the message.");

		// A boundary of 69 characters, and a random boundary (set by
		// appendPart()), for one part and for several parts
		const vmime::string boundaries[] = {
			"0123456789abcdefghijklmnopqrstuvwxyz0123456789abcdefghijklmnopqrstuvw",
			""
		};

		for (const vmime::string& boundary : boundaries) {

			for (int partCount = 1 ; partCount <= 3 ; ++partCount) {

				vmime::message msg;

				msg.getHeader()->ContentType()->setValue(vmime::mediaType("multipart", "mixed"));

				if (!boundary.empty()) {
					vmime::dynamicCast <vmime::contentTypeField>(msg.getHeader()->ContentType())->setBoundary(boundary);
				}

				for (int i = 0 ; i < partCount ; ++i) {
					msg.getBody()->appendPart(
						createBodyPart("Part " + std::to_string(i) + "\r\n", vmime::mediaType("text", "plain"), vmime::encoding("7bit"))
					);
				}

				const std::string label = std::to_string(boundary.length()) + "/" + std::to_string(partCount);

				VASSERT_EQ(label, generateWith(msg, ctx).length(), msg.getGeneratedSize(ctx));
			}
		}

		// A body without a part has no Content-Type field: a random boundary
		// is generated each time, but it always has the same length
		vmime::body body;
		body.appendPart(createBodyPart("Part\r\n", vmime::mediaType("text", "plain"), vmime::encoding("7bit")));

		VASSERT_EQ("no part", generateWith(body, ctx).length(), body.getGeneratedSize(ctx));
	}

	// Any sequence of octets is allowed in binary data (RFC 2045, section 2.9)
	void testGenerate_Binary() {

		VASSERT_EQ(
			"binary",
			"Binary\ndata\r",
			generateBody("Binary\ndata\r", vmime::mediaType("application", "octet-stream"), vmime::encoding("binary"))
		);
	}

	// A part parsed from a message stored with LF only (eg. in a Maildir)
	void testGenerate_ParsedWithLF() {

		vmime::bodyPart p;
		p.parse(
			"Content-Type: multipart/mixed; boundary=\"b\"\n"
			"\n"
			"--b\n"
			"Content-Type: text/plain\n"
			"\n"
			"Line 1\nLine 2\n"
			"--b\n"
			"Content-Type: application/octet-stream\n"
			"Content-Transfer-Encoding: base64\n"
			"\n"
			"QUJD\nREVG\n"
			"--b--\n"
		);

		const vmime::string generated = p.generate();

		for (size_t i = 0 ; i < generated.length() ; ++i) {

			if (generated[i] == '\n') {
				VASSERT("CRLF", i > 0 && generated[i - 1] == '\r');
			} else if (generated[i] == '\r') {
				VASSERT("CRLF", i + 1 < generated.length() && generated[i + 1] == '\n');
			}
		}

		VASSERT("Text", generated.find("\r\n\r\nLine 1\r\nLine 2\r\n--b") != vmime::string::npos);
		VASSERT("Base64", generated.find("\r\n\r\nQUJD\r\nREVG\r\n--b") != vmime::string::npos);
	}

	// The lines of the preamble and epilogue of a multipart body end with
	// CRLF, whatever the convention used by the text, as CR and LF must only
	// occur together (RFC 5322, section 2.3, and RFC 5321, section 2.3.8);
	// each line is folded separately
	void testGenerate_MultipartTextLineEndings() {

		vmime::generationContext ctx(vmime::generationContext::getDefaultContext());
		ctx.setEpilogText("");

		vmime::message msg;
		msg.getHeader()->ContentType()->setValue(vmime::mediaType("multipart", "mixed"));
		vmime::dynamicCast <vmime::contentTypeField>(msg.getHeader()->ContentType())->setBoundary("b");
		msg.getBody()->appendPart(vmime::make_shared <vmime::bodyPart>());

		// Text of the body
		msg.getBody()->setPrologText("Line 1\nLine 2\rLine 3\r\nLine 4");
		msg.getBody()->setEpilogText("End 1\nEnd 2");

		const vmime::string expected1 =
			"Line 1\r\nLine 2\r\nLine 3\r\nLine 4\r\n"
			"--b\r\n\r\n\r\n--b--\r\n"
			"End 1\r\nEnd 2\r\n";

		VASSERT_EQ("1.1", expected1, generateWith(*msg.getBody(), ctx));
		VASSERT_EQ("1.2", expected1.length(), msg.getBody()->getGeneratedSize(ctx));

		// Text of the generation context, with a line longer than the maximum
		// line length, which is folded as if it were alone
		msg.getBody()->setPrologText("");
		msg.getBody()->setEpilogText("");

		ctx.setPrologText(
			"Short line.\n"
			"This is a multi-part message in MIME format. Your mail reader "
			"does not understand MIME message format."
		);

		const vmime::string expected2 =
			"Short line.\r\n"
			"This is a multi-part message in MIME format. Your mail reader does not\r\n"
			"understand MIME message format.\r\n"
			"--b\r\n\r\n\r\n--b--\r\n";

		VASSERT_EQ("2.1", expected2, generateWith(*msg.getBody(), ctx));
		VASSERT_EQ("2.2", expected2.length(), msg.getBody()->getGeneratedSize(ctx));
	}

	// The preamble and epilogue are US-ASCII text, without NUL characters
	// (RFC 2046, section 5.1.1, and RFC 5322, section 3.5)
	void testSetPrologEpilogText_Invalid() {

		VASSERT_TRUE("valid", vmime::body::isValidPrologEpilogText("Line 1\r\nLine 2\nLine 3\r\t~"));
		VASSERT_TRUE("empty", vmime::body::isValidPrologEpilogText(""));
		VASSERT_FALSE("8-bit", vmime::body::isValidPrologEpilogText("Voil\xc3\xa0"));
		VASSERT_FALSE("NUL", vmime::body::isValidPrologEpilogText(vmime::string("a\0b", 3)));

		vmime::body body;
		body.setPrologText("Prolog text");
		body.setEpilogText("Epilog text");

		VASSERT_THROW("prolog", body.setPrologText("Voil\xc3\xa0"), vmime::exceptions::invalid_argument);
		VASSERT_THROW("epilog", body.setEpilogText(vmime::string("a\0b", 3)), vmime::exceptions::invalid_argument);

		// Not modified
		VASSERT_EQ("prolog text", "Prolog text", body.getPrologText());
		VASSERT_EQ("epilog text", "Epilog text", body.getEpilogText());
	}

	// Contents encoded with an identity encoding, generated with another one
	// (eg. a part parsed as 7bit, declared as 8bit): the data is copied as
	// is, and its size takes the conversion of its line endings into account
	void testGenerate_IdentityEncodings() {

		const vmime::generationContext& ctx = vmime::generationContext::getDefaultContext();

		const vmime::string text = "Gr\xc3\xbc\xc3\x9f" "e\nLine 2\n";
		const vmime::string expected = "Gr\xc3\xbc\xc3\x9f" "e\r\nLine 2\r\n";

		vmime::shared_ptr <vmime::bodyPart> p1 = createBodyPart(
			text, vmime::mediaType("text", "plain"), vmime::encoding("8bit"), vmime::encoding("7bit")
		);

		VASSERT_EQ("1.1", expected, p1->getBody()->generate());
		VASSERT_EQ("1.2", expected.length(), p1->getBody()->getGeneratedSize(ctx));

		// A part parsed as 7bit, declared as 8bit
		vmime::bodyPart p2;
		p2.parse(
			"Content-Type: text/plain; charset=utf-8\r\n"
			"Content-Transfer-Encoding: 7bit\r\n"
			"\r\n" + text
		);

		p2.getBody()->setEncoding(vmime::encoding("8bit"));

		VASSERT_EQ("2.1", expected, p2.getBody()->generate());
		VASSERT_EQ("2.2", expected.length(), p2.getBody()->getGeneratedSize(ctx));
	}

VMIME_TEST_SUITE_END
