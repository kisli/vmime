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

#include "vmime/contentDispositionField.hpp"
#include "vmime/contentTypeField.hpp"


VMIME_TEST_SUITE_BEGIN(parameterTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testParse)
		VMIME_TEST(testParseEmptyValue)
		VMIME_TEST(testTypedAccessorsEmptyValue)
		VMIME_TEST(testParseRFC2231)
		VMIME_TEST(testParseRFC2231Sections)
		VMIME_TEST(testGenerate)
		VMIME_TEST(testGenerateEmptyValue)
		VMIME_TEST(testGetGeneratedSize)
		VMIME_TEST(testGenerateRFC2231)
		VMIME_TEST(testGetGeneratedSizeRFC2231)
		VMIME_TEST(testGenerateRFC2047)
		VMIME_TEST(testGenerateControlChars)
		VMIME_TEST(testGenerateNoEncoding)
		VMIME_TEST(testNonStandardEncodedParam)
		VMIME_TEST(testParseNonSignificantWS)
		VMIME_TEST(testEncodeTSpecials)
		VMIME_TEST(testEncodeTSpecialsInRFC2231)
		VMIME_TEST(testEncodeRFC2231Values)
		VMIME_TEST(testWhitespaceBreaksTheValue)
		VMIME_TEST(testParseParameters)
		VMIME_TEST(testParse8bit)
	VMIME_TEST_LIST_END


	// HACK: parameterizedHeaderField constructor is private
	class parameterizedHeaderField : public vmime::parameterizedHeaderField {

	public:

		parameterizedHeaderField() {

			setName("F");
			setValue(vmime::headerFieldFactory::getInstance()->createValue(getName()));
			setValue(vmime::word("X"));
		}

		using vmime::parameterizedHeaderField::generate;

		vmime::string generate(
			const vmime::generationContext::EncodedParameterValueModes genMode,
			const vmime::size_t maxLineLength = 0
		) const {

			vmime::generationContext ctx(vmime::generationContext::getDefaultContext());
			ctx.setEncodedParameterValueMode(genMode);

			if (maxLineLength != 0) {
				ctx.setMaxLineLength(maxLineLength);
			}

			std::ostringstream oss;
			vmime::utility::outputStreamAdapter adapter(oss);

			vmime::parameterizedHeaderField::generate(ctx, adapter);

			return oss.str();
		}
	};


	vmime::string generateParameter(
		const vmime::parameter& param,
		const vmime::generationContext& ctx,
		const vmime::size_t maxLineLength = 0
	) const {

		vmime::generationContext ctx2(ctx);

		if (maxLineLength != 0) {
			ctx2.setMaxLineLength(maxLineLength);
		}

		std::ostringstream oss;
		vmime::utility::outputStreamAdapter adapter(oss);

		param.generate(ctx2, adapter);

		return oss.str();
	}


#define FIELD_VALUE(f) (f.getValue()->generate())
#define PARAM_VALUE(p, n) (p.getParameterAt(n)->getValue().generate())
#define PARAM_NAME(p, n) (p.getParameterAt(n)->getName())
#define PARAM_CHARSET(p, n) \
	(p.getParameterAt(n)->getValue().getCharset().generate())
#define PARAM_LANG(p, n) \
	(p.getParameterAt(n)->getValue().getLanguage())
#define PARAM_BUFFER(p, n) \
	(p.getParameterAt(n)->getValue().getBuffer())


	void testParse() {

		// Simple parameter
		parameterizedHeaderField p1;
		p1.parse("X; param1=value1;\r\n");

		VASSERT_EQ("1.1", 1, p1.getParameterCount());
		VASSERT_EQ("1.2", "param1", PARAM_NAME(p1, 0));
		VASSERT_EQ("1.3", "value1", PARAM_VALUE(p1, 0));

		// Multi-section parameters (1/2)
		parameterizedHeaderField p2a;
		p2a.parse(
			"X; param1=value1;\r\n"
			"  param2*0=\"val\";\r\n"
			"  param2*1=\"ue2\";"
		);

		VASSERT_EQ("2a.1", 2, p2a.getParameterCount());
		VASSERT_EQ("2a.2", "param1", PARAM_NAME(p2a, 0));
		VASSERT_EQ("2a.3", "value1", PARAM_VALUE(p2a, 0));
		VASSERT_EQ("2a.4", "param2", PARAM_NAME(p2a, 1));
		VASSERT_EQ("2a.5", "value2", PARAM_VALUE(p2a, 1));

		// Multi-section parameters (2/2)
		parameterizedHeaderField p2b;
		p2b.parse(
			"X; param1=value1;\r\n"
			"  param2=\"should be ignored\";\r\n"
			"  param2*0=\"val\";\r\n"
			"  param2*1=\"ue2\";"
		);

		VASSERT_EQ("2b.1", 2, p2b.getParameterCount());
		VASSERT_EQ("2b.2", "param1", PARAM_NAME(p2b, 0));
		VASSERT_EQ("2b.3", "value1", PARAM_VALUE(p2b, 0));
		VASSERT_EQ("2b.4", "param2", PARAM_NAME(p2b, 1));
		VASSERT_EQ("2b.5", "value2", PARAM_VALUE(p2b, 1));

		// Extended parameter (charset and language information)
		parameterizedHeaderField p3;
		p3.parse("X; param1*=charset'language'value1;\r\n");

		VASSERT_EQ("3.1", 1, p3.getParameterCount());
		VASSERT_EQ("3.2", "param1", PARAM_NAME(p3, 0));
		VASSERT_EQ("3.3", "charset", PARAM_CHARSET(p3, 0));
		VASSERT_EQ("3.4", "value1", PARAM_BUFFER(p3, 0));

		// Encoded characters in extended parameter values
		parameterizedHeaderField p4;
		p4.parse("X; param1*=a%20value%20with%20multiple%20word%73");  // 0x73 = 's'

		VASSERT_EQ("4.1", 1, p4.getParameterCount());
		VASSERT_EQ("4.2", "param1", PARAM_NAME(p4, 0));
		VASSERT_EQ("4.3", "a value with multiple words", PARAM_VALUE(p4, 0));

		// Invalid encoded character
		parameterizedHeaderField p5;
		p5.parse("X; param1*=test%20value%");

		VASSERT_EQ("5.1", 1, p5.getParameterCount());
		VASSERT_EQ("5.2", "param1", PARAM_NAME(p5, 0));
		VASSERT_EQ("5.3", "test value%", PARAM_VALUE(p5, 0));

		// Spaces before and after '='
		parameterizedHeaderField p6;
		p6.parse("X; param1\t=  \"value1\"");

		VASSERT_EQ("6.1", 1, p6.getParameterCount());
		VASSERT_EQ("6.2", "param1", PARAM_NAME(p6, 0));
		VASSERT_EQ("6.3", "value1", PARAM_VALUE(p6, 0));

		// Quoted strings and escaped chars
		parameterizedHeaderField p7;
		p7.parse("X; param1=\"this is a slash: \\\"\\\\\\\"\"");  // \"\\\"

		VASSERT_EQ("7.1", 1, p7.getParameterCount());
		VASSERT_EQ("7.2", "param1", PARAM_NAME(p7, 0));
		VASSERT_EQ("7.3", "this is a slash: \"\\\"", PARAM_VALUE(p7, 0));
	}

	// An empty value is well-formed as a quoted-string, but not as a token,
	// which has at least one character (RFC 2045, section 5.1)
	void testParseEmptyValue() {

		// Quoted-string: kept, and generated again as is
		parameterizedHeaderField p1;
		p1.parse("X; param1=\"\"");

		VASSERT_EQ("1.1", 1, p1.getParameterCount());
		VASSERT_EQ("1.2", "param1", PARAM_NAME(p1, 0));
		VASSERT_EQ("1.3", "", PARAM_BUFFER(p1, 0));
		VASSERT_EQ("1.4", "F: X; param1=\"\"", p1.generate());

		// Empty token: ignored
		parameterizedHeaderField p2;
		p2.parse("X; param1= ; param2=value2");

		VASSERT_EQ("2.1", 1, p2.getParameterCount());
		VASSERT_EQ("2.2", "param2", PARAM_NAME(p2, 0));
		VASSERT_EQ("2.3", "value2", PARAM_BUFFER(p2, 0));

		parameterizedHeaderField p3;
		p3.parse("X; param1=");

		VASSERT_EQ("3", 0, p3.getParameterCount());

		// Quoted-string without its closing quote: ignored
		parameterizedHeaderField p4;
		p4.parse("X; param1=\"");

		VASSERT_EQ("4", 0, p4.getParameterCount());

		// Empty first section of a multi-section parameter (RFC 2231, section 3)
		parameterizedHeaderField p5;
		p5.parse("X; param1*0=\"\"; param1*1=value1");

		VASSERT_EQ("5.1", 1, p5.getParameterCount());
		VASSERT_EQ("5.2", "param1", PARAM_NAME(p5, 0));
		VASSERT_EQ("5.3", "value1", PARAM_BUFFER(p5, 0));
	}

	// The typed accessors treat a parameter with an empty value as if it
	// were absent
	void testTypedAccessorsEmptyValue() {

		vmime::header hdr;
		hdr.parse(
			"Content-Type: text/plain; charset=\"\"; boundary=\"\"; report-type=\"\"\r\n"
			"Content-Disposition: attachment; filename=\"\"; size=\"\"; creation-date=\"\"; modification-date=\"\"; read-date=\"\"\r\n"
		);

		vmime::shared_ptr <const vmime::contentTypeField> ctf =
			hdr.findField <vmime::contentTypeField>(vmime::fields::CONTENT_TYPE);

		VASSERT_EQ("ct.count", 3, ctf->getParameterCount());
		VASSERT("ct.charset", !ctf->hasCharset());
		VASSERT_EQ("ct.charset.value", vmime::charset(), ctf->getCharset());
		VASSERT("ct.boundary", !ctf->hasBoundary());
		VASSERT_EQ("ct.boundary.value", "", ctf->getBoundary());
		VASSERT("ct.report-type", !ctf->hasReportType());
		VASSERT_EQ("ct.report-type.value", "", ctf->getReportType());

		vmime::shared_ptr <const vmime::contentDispositionField> cdf =
			hdr.findField <vmime::contentDispositionField>(vmime::fields::CONTENT_DISPOSITION);

		VASSERT_EQ("cd.count", 5, cdf->getParameterCount());
		VASSERT("cd.filename", !cdf->hasFilename());
		VASSERT("cd.filename.value", cdf->getFilename().isEmpty());
		VASSERT("cd.size", !cdf->hasSize());
		VASSERT_EQ("cd.size.value", "", cdf->getSize());
		VASSERT("cd.creation-date", !cdf->hasCreationDate());
		VASSERT("cd.modification-date", !cdf->hasModificationDate());
		VASSERT("cd.read-date", !cdf->hasReadDate());
	}

	void testParseRFC2231() {

		// Extended parameter with charset specified in more than one
		// section (this is forbidden by RFC, but is should not fail)
		parameterizedHeaderField p1;
		p1.parse(
			"X; param1*0*=charset1'language1'value1;\r\n"
			"   param1*1*=charset2'language2'value2;"
		);

		VASSERT_EQ("1.1", 1, p1.getParameterCount());
		VASSERT_EQ("1.2", "param1", PARAM_NAME(p1, 0));
		VASSERT_EQ("1.3", "charset1", PARAM_CHARSET(p1, 0));
		VASSERT_EQ("1.4", "value1charset2'language2'value2", PARAM_BUFFER(p1, 0));

		// Charset not specified in the first section (that is not encoded),
		// but specified in the second one (legal)
		parameterizedHeaderField p2;
		p2.parse(
			"X; param1*0=value1;\r\n"
			"   param1*1*=charset'language'value2;"
		);

		VASSERT_EQ("2.1", 1, p2.getParameterCount());
		VASSERT_EQ("2.2", "param1", PARAM_NAME(p2, 0));
		VASSERT_EQ("2.3", "charset", PARAM_CHARSET(p2, 0));
		VASSERT_EQ("2.4", "value1value2", PARAM_BUFFER(p2, 0));

		// Characters prefixed with '%' in a simple (not extended) section
		// should not be decoded
		parameterizedHeaderField p3;
		p3.parse("X; param1=val%20ue1");

		VASSERT_EQ("3.1", 1, p3.getParameterCount());
		VASSERT_EQ("3.2", "param1", PARAM_NAME(p3, 0));
		VASSERT_EQ("3.3", "val%20ue1", PARAM_VALUE(p3, 0));

		// Multiple sections + charset specified and encoding
		parameterizedHeaderField p4;
		p4.parse(
			"X; param1*0*=charset'language'value1a%20;"
			"   param1*1*=value1b%20;"
			"   param1*2=value1c"
		);

		VASSERT_EQ("4.1", 1, p4.getParameterCount());
		VASSERT_EQ("4.2", "param1", PARAM_NAME(p4, 0));
		VASSERT_EQ("4.3", "charset", PARAM_CHARSET(p4, 0));
		VASSERT_EQ("4.4", "value1a value1b value1c", PARAM_BUFFER(p4, 0));

		// No charset specified: defaults to US-ASCII
		parameterizedHeaderField p5;
		p5.parse("X; param1*='language'value1");

		VASSERT_EQ("5.1", 1, p5.getParameterCount());
		VASSERT_EQ("5.2", "param1", PARAM_NAME(p5, 0));
		VASSERT_EQ("5.3", "us-ascii", PARAM_CHARSET(p5, 0));
		VASSERT_EQ("5.4", "value1", PARAM_BUFFER(p5, 0));

		// Language specification
		parameterizedHeaderField p6;
		p6.parse("X; param1*=us-ascii'en-us'This%20is%20%2A%2A%2Afun%2A%2A%2A");

		VASSERT_EQ("6.1", 1, p6.getParameterCount());
		VASSERT_EQ("6.2", "param1", PARAM_NAME(p6, 0));
		VASSERT_EQ("6.3", "us-ascii", PARAM_CHARSET(p6, 0));
		VASSERT_EQ("6.4", "en-us", PARAM_LANG(p6, 0));
		VASSERT_EQ("6.5", "This is ***fun***", PARAM_BUFFER(p6, 0));
	}

	// Sections of a multi-section parameter are ordered by their number,
	// not by their position in the field (RFC-2231, section 3)
	void testParseRFC2231Sections() {

		// Sections in reverse order
		parameterizedHeaderField p1;
		p1.parse("X; param1*1=\"ue1\"; param1*0=\"val\"");

		VASSERT_EQ("1.1", 1, p1.getParameterCount());
		VASSERT_EQ("1.2", "param1", PARAM_NAME(p1, 0));
		VASSERT_EQ("1.3", "value1", PARAM_BUFFER(p1, 0));

		// Charset and language are taken from the first section, wherever it is
		parameterizedHeaderField p2;
		p2.parse(
			"X; param1*2=value1c;"
			"   param1*0*=charset'language'value1a%20;"
			"   param1*1*=value1b%20"
		);

		VASSERT_EQ("2.1", 1, p2.getParameterCount());
		VASSERT_EQ("2.2", "charset", PARAM_CHARSET(p2, 0));
		VASSERT_EQ("2.3", "language", PARAM_LANG(p2, 0));
		VASSERT_EQ("2.4", "value1a value1b value1c", PARAM_BUFFER(p2, 0));

		// Numeric order, not lexicographic order
		parameterizedHeaderField p3;
		p3.parse(
			"X; p*10=k; p*9=j; p*8=i; p*7=h; p*6=g; p*5=f;"
			"   p*4=e; p*3=d; p*2=c; p*1=b; p*0=a"
		);

		VASSERT_EQ("3.1", 1, p3.getParameterCount());
		VASSERT_EQ("3.2", "abcdefghijk", PARAM_BUFFER(p3, 0));

		// Gap in the sequence: the value stops before it
		parameterizedHeaderField p4;
		p4.parse("X; param1*0=a; param1*2=c; param1*3=d");

		VASSERT_EQ("4.1", 1, p4.getParameterCount());
		VASSERT_EQ("4.2", "a", PARAM_BUFFER(p4, 0));

		// No first section: the parameter is ignored
		parameterizedHeaderField p5;
		p5.parse("X; param1*1=b; param1*2=c; param2=value2");

		VASSERT_EQ("5.1", 1, p5.getParameterCount());
		VASSERT_EQ("5.2", "param2", PARAM_NAME(p5, 0));

		// Leading zeroes and overflowing numbers are not valid section numbers
		parameterizedHeaderField p6;
		p6.parse("X; param1*0=a; param1*01=b; param1*1=c; param1*00=d; param1*99999999999=e");

		VASSERT_EQ("6.1", 1, p6.getParameterCount());
		VASSERT_EQ("6.2", "ac", PARAM_BUFFER(p6, 0));

		// A duplicate section replaces the first one
		parameterizedHeaderField p7;
		p7.parse("X; param1*0=a; param1*1=b; param1*1=c");

		VASSERT_EQ("7.1", 1, p7.getParameterCount());
		VASSERT_EQ("7.2", "ac", PARAM_BUFFER(p7, 0));

		// A normal parameter after a multi-section one is ignored
		parameterizedHeaderField p8;
		p8.parse("X; param1*0=\"val\"; param1*1=\"ue1\"; param1=\"should be ignored\"");

		VASSERT_EQ("8.1", 1, p8.getParameterCount());
		VASSERT_EQ("8.2", "value1", PARAM_BUFFER(p8, 0));

		// Likewise after an extended one
		parameterizedHeaderField p9;
		p9.parse("X; param1*=us-ascii''value1; param1=\"should be ignored\"");

		VASSERT_EQ("9.1", 1, p9.getParameterCount());
		VASSERT_EQ("9.2", "value1", PARAM_BUFFER(p9, 0));
	}

	void testGenerate() {

		// Simple parameter/value
		parameterizedHeaderField p1;
		p1.appendParameter(vmime::make_shared <vmime::parameter>("param1", "value1"));

		VASSERT_EQ("1", "F: X; param1=value1", p1.generate());

		// Value that needs quoting (1/2)
		parameterizedHeaderField p2a;
		p2a.appendParameter(vmime::make_shared <vmime::parameter>("param1", "value1a;value1b"));

		VASSERT_EQ("2a", "F: X; param1=\"value1a;value1b\"", p2a.generate());

		// Value that needs quoting (2/2)
		parameterizedHeaderField p2b;
		p2b.appendParameter(vmime::make_shared <vmime::parameter>("param1", "va\\lue\"1"));

		VASSERT_EQ("2b", "F: X; param1=\"va\\\\lue\\\"1\"", p2b.generate());
	}

	// A token cannot be empty: an empty value is generated as a quoted-string
	// (RFC 2045, section 5.1), whatever the mode, the charset and the language
	void testGenerateEmptyValue() {

		const vmime::generationContext::EncodedParameterValueModes modes[] = {
			vmime::generationContext::PARAMETER_VALUE_NO_ENCODING,
			vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY,
			vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY,
			vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047
		};

		for (const vmime::generationContext::EncodedParameterValueModes mode : modes) {

			const std::string label = std::to_string(mode);

			parameterizedHeaderField p1;
			p1.appendParameter(vmime::make_shared <vmime::parameter>("param1", ""));

			VASSERT_EQ(label + ".1", "F: X; param1=\"\"", p1.generate(mode));

			// Charset whose values are encoded as a whole in an extended parameter
			parameterizedHeaderField p2;
			p2.appendParameter(
				vmime::make_shared <vmime::parameter>(
					"param1", vmime::word("", vmime::charset("iso-2022-jp"))
				)
			);

			VASSERT_EQ(label + ".2", "F: X; param1=\"\"", p2.generate(mode));

			// Value with a language
			parameterizedHeaderField p3;
			p3.appendParameter(
				vmime::make_shared <vmime::parameter>(
					"param1", vmime::word("", vmime::charset("utf-8"), "fr")
				)
			);

			VASSERT_EQ(label + ".3", "F: X; param1=\"\"", p3.generate(mode));
		}

		const vmime::generationContext& ctx = vmime::generationContext::getDefaultContext();
		vmime::parameter p4("param1", "");

		VASSERT("4", p4.getGeneratedSize(ctx) >= generateParameter(p4, ctx).length());
	}

	void testGetGeneratedSize() {

		vmime::generationContext ctx(vmime::generationContext::getDefaultContext());

		vmime::parameter p1("param1", "value1");
		VASSERT("1", p1.getGeneratedSize(ctx) >= generateParameter(p1, ctx).length());

		vmime::parameter p2a("param1", "value1a;value1b");
		VASSERT("2&", p2a.getGeneratedSize(ctx) >= generateParameter(p2a, ctx).length());

		vmime::parameter p2b("param1", "va\\lue\"1");
		VASSERT("1", p2b.getGeneratedSize(ctx) >= generateParameter(p2b, ctx).length());
	}

	void testGenerateRFC2231() {

		// Extended parameter with charset specifier
		parameterizedHeaderField p1;
		p1.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word("value 1\xe9", vmime::charset("charset"))
			)
		);

		VASSERT_EQ(
			"1.no-encoding",
			"F: X; param1=\"value 1\"",
			p1.generate(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING)
		);

		VASSERT_EQ(
			"1.rfc2047",
			"F: X; param1=\"=?charset?Q?value_1=E9?=\"",
			p1.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY)
		);

		VASSERT_EQ(
			"1.rfc2231",
			"F: X; param1*=charset''value%201%E9",
			p1.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY)
		);

		VASSERT_EQ(
			"1.both",
			"F: X; param1=\"=?charset?Q?value_1=E9?=\";param1*=charset''value%201%E9",
			p1.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047)
		);

		// Value that spans on multiple lines
		parameterizedHeaderField p2;
		p2.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word(
					"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ",
					vmime::charset("charset")
				)
			)
		);

		VASSERT_EQ(
			"2.no-encoding",
			"F: X; \r\n "
			"param1=abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ",
			p2.generate(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING, 25)  // max line length = 25
		);

		VASSERT_EQ(
			"2.rfc2047",
			"F: X; \r\n "
			"param1=abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ",
			p2.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY, 25)  // max line length = 25
		);

		VASSERT_EQ(
			"2.rfc2231",
			"F: X; \r\n "
			"param1*0*=charset''ab;\r\n "
			"param1*1*=cdefghijk;\r\n "
			"param1*2*=lmnopqrst;\r\n "
			"param1*3*=uvwxyzABC;\r\n "
			"param1*4*=DEFGHIJKL;\r\n "
			"param1*5*=MNOPQRSTU;\r\n "
			"param1*6*=VWXYZ",
			p2.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY, 25)  // max line length = 25
		);

		VASSERT_EQ(
			"2.both",
			"F: X; \r\n "
			"param1=abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ;\r\n "
			"param1*0*=charset''ab;\r\n "
			"param1*1*=cdefghijk;\r\n "
			"param1*2*=lmnopqrst;\r\n "
			"param1*3*=uvwxyzABC;\r\n "
			"param1*4*=DEFGHIJKL;\r\n "
			"param1*5*=MNOPQRSTU;\r\n "
			"param1*6*=VWXYZ",
			p2.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047, 25)  // max line length = 25
		);

		// Non-ASCII parameter value
		parameterizedHeaderField p3;
		p3.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word(
					"δσσσσσσσσσσσσσσσσσσσσδσδα δσαδσδσαδσαδασδασ δσαδασδσα δσαδασδσα δασδασδασ δασαχφδδσα 2008.doc",
					vmime::charset("utf-8")
				)
			)
		);

		VASSERT_EQ(
			"3.no-encoding",
			"F: X; \r\n "
			"param1=\"      2008.doc\"",
			p3.generate(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING, 80)  // max line length = 80
		);

		VASSERT_EQ(
			"3.7bit-only",
			"F: X; \r\n "
			"param1=\"=?utf-8?B?zrTPg8+Dz4PPg8+Dz4PPg8+Dz4PPg8+Dz4PPg8+Dz4PPg8+Dz4M=?=\r\n "
			"=?utf-8?B?z4PPg860z4POtM6xIM60z4POsc60z4POtM+DzrHOtM+DzrHOtM6xz4POtM6x?=\r\n "
			"=?utf-8?B?z4MgzrTPg86xzrTOsc+DzrTPg86xIM60z4POsc60zrHPg860z4POsSDOtM6x?=\r\n "
			"=?utf-8?B?z4POtM6xz4POtM6xz4MgzrTOsc+DzrHPh8+GzrTOtM+DzrEgMjAwOC5kb2M=?=\"",
			p3.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY, 80)  // max line length = 80
		);

		VASSERT_EQ(
			"3.both",
			"F: X; \r\n "
			"param1=\"=?utf-8?B?zrTPg8+Dz4PPg8+Dz4PPg8+Dz4PPg8+Dz4PPg8+Dz4PPg8+Dz4M=?=\r\n "
			"=?utf-8?B?z4PPg860z4POtM6xIM60z4POsc60z4POtM+DzrHOtM+DzrHOtM6xz4POtM6x?=\r\n "
			"=?utf-8?B?z4MgzrTPg86xzrTOsc+DzrTPg86xIM60z4POsc60zrHPg860z4POsSDOtM6x?=\r\n "
			"=?utf-8?B?z4POtM6xz4POtM6xz4MgzrTOsc+DzrHPh8+GzrTOtM+DzrEgMjAwOC5kb2M=?=\";\r\n "
			"param1*0*=utf-8''%CE%B4%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83;\r\n "
			"param1*1*=%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83;\r\n "
			"param1*2*=%CE%B4%CF%83%CE%B4%CE%B1%20%CE%B4%CF%83%CE%B1%CE%B4%CF%83%CE%B4%CF;\r\n "
			"param1*3*=%83%CE%B1%CE%B4%CF%83%CE%B1%CE%B4%CE%B1%CF%83%CE%B4%CE%B1%CF%83%20;\r\n "
			"param1*4*=%CE%B4%CF%83%CE%B1%CE%B4%CE%B1%CF%83%CE%B4%CF%83%CE%B1%20%CE%B4%CF;\r\n "
			"param1*5*=%83%CE%B1%CE%B4%CE%B1%CF%83%CE%B4%CF%83%CE%B1%20%CE%B4%CE%B1%CF%83;\r\n "
			"param1*6*=%CE%B4%CE%B1%CF%83%CE%B4%CE%B1%CF%83%20%CE%B4%CE%B1%CF%83%CE%B1%CF;\r\n "
			"param1*7*=%87%CF%86%CE%B4%CE%B4%CF%83%CE%B1%202008.doc",
			p3.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047, 80)  // max line length = 80
		);

		VASSERT_EQ(
			"3.either",
			"F: X; param1*0*=utf-8''%CE%B4%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83;\r\n "
			"param1*1*=%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83%CF%83;\r\n "
			"param1*2*=%CF%83%CE%B4%CF%83%CE%B4%CE%B1%20%CE%B4%CF%83%CE%B1%CE%B4%CF%83%CE;\r\n "
			"param1*3*=%B4%CF%83%CE%B1%CE%B4%CF%83%CE%B1%CE%B4%CE%B1%CF%83%CE%B4%CE%B1%CF;\r\n "
			"param1*4*=%83%20%CE%B4%CF%83%CE%B1%CE%B4%CE%B1%CF%83%CE%B4%CF%83%CE%B1%20%CE;\r\n "
			"param1*5*=%B4%CF%83%CE%B1%CE%B4%CE%B1%CF%83%CE%B4%CF%83%CE%B1%20%CE%B4%CE%B1;\r\n "
			"param1*6*=%CF%83%CE%B4%CE%B1%CF%83%CE%B4%CE%B1%CF%83%20%CE%B4%CE%B1%CF%83%CE;\r\n "
			"param1*7*=%B1%CF%87%CF%86%CE%B4%CE%B4%CF%83%CE%B1%202008.doc",
			p3.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY, 80)  // max line length = 80
		);

		// The first section starts after the field value, and a
		// parameter following the last section goes on a new line
		parameterizedHeaderField p6;
		p6.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word(
					"\xc3\xa4\xc3\xb6\xc3\xbc\xc3\xa4\xc3\xb6\xc3\xbc\xc3\xa4\xc3\xb6\xc3\xbc",
					vmime::charset("utf-8")
				)
			)
		);
		p6.appendParameter(
			vmime::make_shared <vmime::parameter>("param2", vmime::word("value2"))
		);

		VASSERT_EQ(
			"6.rfc2231",
			"F: X; param1*0*=utf-8''%C3%A4%C3%B6%C3;\r\n "
			"param1*1*=%BC%C3%A4%C3%B6%C3%BC%C3;\r\n "
			"param1*2*=%A4%C3%B6%C3%BC; \r\n "
			"param2=value2",
			p6.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY, 40)  // max line length = 40
		);

		// No encoding needed
		parameterizedHeaderField p4;
		p4.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word("va lue", vmime::charset("charset"))
			)
		);

		VASSERT_EQ(
			"4.no-encoding",
			"F: X; param1=\"va lue\"",
			p4.generate(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING)
		);

		VASSERT_EQ(
			"4.rfc2047",
			"F: X; param1=\"va lue\"",
			p4.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY)
		);

		VASSERT_EQ(
			"4.rfc2231",
			"F: X; param1=\"va lue\"",
			p4.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY)
		);

		VASSERT_EQ(
			"4.both",
			"F: X; param1=\"va lue\"",
			p4.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047)
		);

		// Language specification
		parameterizedHeaderField p5;
		p5.appendParameter(
			vmime::make_shared <vmime::parameter>("param1",
			vmime::word("This is ***fun***", vmime::charset("us-ascii"), "en-us"))
		);

		VASSERT_EQ(
			"5.no-encoding",
			"F: X; param1=\"This is ***fun***\"",
			p5.generate(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING)
		);

		VASSERT_EQ(
			"5.rfc2047",
			"F: X; param1=\"=?us-ascii*en-us?Q?This_is_***fun***?=\"",
			p5.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY)
		);

		VASSERT_EQ(
			"5.rfc2231",
			"F: X; param1*=us-ascii'en-us'This%20is%20%2A%2A%2Afun%2A%2A%2A",
			p5.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY)
		);

		VASSERT_EQ(
			"5.both",
			"F: X; "
			"param1=\"=?us-ascii*en-us?Q?This_is_***fun***?=\";\r\n "
			"param1*=us-ascii'en-us'This%20is%20%2A%2A%2Afun%2A%2A%2A",
			p5.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047));
	}

	void testGetGeneratedSizeRFC2231() {

		vmime::generationContext ctx(vmime::generationContext::getDefaultContext());

		// Extended parameter with charset specifier
		vmime::parameter p1(
			"param1",
			vmime::word("value 1\xe9", vmime::charset("charset"))
		);

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING);
		VASSERT("1.no-encoding", p1.getGeneratedSize(ctx) >= generateParameter(p1, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY);
		VASSERT("1.rfc2047", p1.getGeneratedSize(ctx) >= generateParameter(p1, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY);
		VASSERT("1.rfc2231", p1.getGeneratedSize(ctx) >= generateParameter(p1, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047);
		VASSERT("1.both", p1.getGeneratedSize(ctx) >= generateParameter(p1, ctx).length());

		// Value that spans on multiple lines
		vmime::parameter p2(
			"param1",
			vmime::word(
				"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ",
				vmime::charset("charset")
			)
		);

		ctx.setMaxLineLength(25);
		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING);
		VASSERT("2.no-encoding", p2.getGeneratedSize(ctx) >= generateParameter(p2, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY);
		VASSERT("2.rfc2047", p2.getGeneratedSize(ctx) >= generateParameter(p2, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY);
		VASSERT("2.rfc2231", p2.getGeneratedSize(ctx) >= generateParameter(p2, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047);
		VASSERT("2.both", p2.getGeneratedSize(ctx) >= generateParameter(p2, ctx).length());

		// Non-ASCII parameter value
		vmime::parameter p3(
			"param1",
			vmime::word(
				"δσσσσσσσσσσσσσσσσσσσσδσδα δσαδσδσαδσαδασδασ δσαδασδσα δσαδασδσα δασδασδασ δασαχφδδσα 2008.doc",
				vmime::charset("utf-8")
			)
		);

		ctx.setMaxLineLength(vmime::generationContext::getDefaultContext().getMaxLineLength());
		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING);
		VASSERT("3.no-encoding", p3.getGeneratedSize(ctx) >= generateParameter(p3, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY);
		VASSERT("3.rfc2047", p3.getGeneratedSize(ctx) >= generateParameter(p3, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY);
		VASSERT("3.rfc2231", p3.getGeneratedSize(ctx) >= generateParameter(p3, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047);
		VASSERT("3.both", p3.getGeneratedSize(ctx) >= generateParameter(p3, ctx).length());

		// No encoding needed
		vmime::parameter p4(
			"param1",
			vmime::word("va lue", vmime::charset("charset"))
		);

		ctx.setMaxLineLength(vmime::generationContext::getDefaultContext().getMaxLineLength());
		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING);
		VASSERT("4.no-encoding", p4.getGeneratedSize(ctx) >= generateParameter(p4, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY);
		VASSERT("4.rfc2047", p4.getGeneratedSize(ctx) >= generateParameter(p4, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY);
		VASSERT("4.rfc2231", p4.getGeneratedSize(ctx) >= generateParameter(p4, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047);
		VASSERT("4.both", p4.getGeneratedSize(ctx) >= generateParameter(p4, ctx).length());

		// Language specification
		vmime::parameter p5(
			"param1",
			vmime::word("This is ***fun***", vmime::charset("us-ascii"), "en-us")
		);

		ctx.setMaxLineLength(vmime::generationContext::getDefaultContext().getMaxLineLength());
		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING);
		VASSERT("5.no-encoding", p5.getGeneratedSize(ctx) >= generateParameter(p5, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY);
		VASSERT("5.rfc2047", p5.getGeneratedSize(ctx) >= generateParameter(p5, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY);
		VASSERT("5.rfc2231", p5.getGeneratedSize(ctx) >= generateParameter(p5, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047);
		VASSERT("5.both", p5.getGeneratedSize(ctx) >= generateParameter(p5, ctx).length());

		// All bytes encoded (ISO-8859-1), value from RFC 2047, section 8
		vmime::parameter p6(
			"param1",
			vmime::word("Keld J\xf8rn Simonsen", vmime::charset("iso-8859-1"))
		);

		ctx.setMaxLineLength(25);
		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY);
		VASSERT("6.rfc2231", p6.getGeneratedSize(ctx) >= generateParameter(p6, ctx).length());

		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047);
		VASSERT("6.both", p6.getGeneratedSize(ctx) >= generateParameter(p6, ctx).length());

		// No room for the value on a section line
		vmime::parameter p7(
			"filename",
			vmime::word("\xc3\xa9t\xc3\xa9.pdf", vmime::charset("utf-8"))
		);

		ctx.setMaxLineLength(17);
		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY);
		VASSERT("7.rfc2231", p7.getGeneratedSize(ctx) >= generateParameter(p7, ctx).length());

		// More than 100 sections
		vmime::string value8;

		for (int i = 0 ; i < 40 ; ++i) {
			value8 += "\xc3\xa9t\xc3\xa9 ";
		}

		vmime::parameter p8("param1", vmime::word(value8, vmime::charset("utf-8")));

		ctx.setMaxLineLength(25);
		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY);
		VASSERT("8.rfc2231", p8.getGeneratedSize(ctx) >= generateParameter(p8, ctx).length());
	}

	void testGenerateRFC2047() {

		// Encoded word from RFC 2047, section 8: folded from the current
		// position, and followed by the next parameter
		parameterizedHeaderField p1;
		p1.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word("Keld J\xf8rn Simonsen", vmime::charset("iso-8859-1"))
			)
		);
		p1.appendParameter(
			vmime::make_shared <vmime::parameter>("param2", vmime::word("value2"))
		);

		VASSERT_EQ(
			"1.rfc2047",
			"F: X; param1=\"=?iso-8859-1?Q?Keld_J=F8rn_Simonsen?=\"; param2=value2",
			p1.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY)
		);

		VASSERT_EQ(
			"1.rfc2047.folded",
			"F: X; \r\n "
			"param1=\"=?iso-8859-1?Q?Keld_J=F8rn_?=\r\n "
			"=?iso-8859-1?Q?Simonsen?=\"; \r\n "
			"param2=value2",
			p1.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY, 40)  // max line length = 40
		);

		VASSERT_EQ(
			"1.both.folded",
			"F: X; \r\n "
			"param1=\"=?iso-8859-1?Q?Keld_J=F8rn_?=\r\n "
			"=?iso-8859-1?Q?Simonsen?=\";\r\n "
			"param1*0*=iso-8859-1''Keld%20J%F8rn%20;\r\n "
			"param1*1*=Simonsen; \r\n "
			"param2=value2",
			p1.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047, 40)  // max line length = 40
		);

		// Encoded word from RFC 2047, section 8, at the end of a line: no
		// fold after the opening quote, which would add a space to the value
		parameterizedHeaderField p2a;
		p2a.appendParameter(
			vmime::make_shared <vmime::parameter>("param0", vmime::word("abcd"))
		);
		p2a.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word("Andr\xe9", vmime::charset("iso-8859-1"))
			)
		);

		VASSERT_EQ(
			"2.rfc2047.end-of-line",
			"F: X; param0=abcd; \r\n "
			"param1=\"=?iso-8859-1?Q?Andr=E9?=\"",
			p2a.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY, 40)  // max line length = 40
		);

		// Even on a new line, there is not enough room for an encoded word
		parameterizedHeaderField p2b;
		p2b.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word("Andr\xe9", vmime::charset("iso-8859-1"))
			)
		);

		VASSERT_EQ(
			"2.rfc2047.short-lines",
			"F: X; \r\n "
			"param1=\"=?iso-8859-1?Q?Andr?=\r\n "
			"=?iso-8859-1?Q?=E9?=\"",
			p2b.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY, 25)  // max line length = 25
		);

		// Example from RFC 2183, section 2: an ASCII value is not encoded,
		// but folded at white-space in the quoted-string (RFC 5322, section
		// 3.2.4), and followed by another parameter
		parameterizedHeaderField p3;
		p3.setValue(vmime::word("attachment"));
		p3.appendParameter(
			vmime::make_shared <vmime::parameter>("filename", vmime::word("genome.jpeg"))
		);
		p3.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"modification-date",
				vmime::word("Wed, 12 Feb 1997 16:29:51 -0500", vmime::charset("us-ascii"))
			)
		);
		p3.appendParameter(
			vmime::make_shared <vmime::parameter>("param3", vmime::word("value3"))
		);

		VASSERT_EQ(
			"3.rfc2047",
			"F: attachment; \r\n "
			"filename=genome.jpeg; \r\n "
			"modification-date=\"Wed, 12 Feb 1997\r\n "
			"16:29:51 -0500\"; param3=value3",
			p3.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY, 40)  // max line length = 40
		);

		// Value and language from RFC 2231, section 4, in encoded words
		// with a language (RFC 2231, section 5)
		parameterizedHeaderField p4;
		p4.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"title",
				vmime::word("This is even more ***fun*** isn't it!", vmime::charset("us-ascii"), "en")
			)
		);

		VASSERT_EQ(
			"4.rfc2047",
			"F: X; \r\n "
			"title=\"=?us-ascii*en?Q?This_is_even?=\r\n "
			"=?us-ascii*en?Q?_more_***fun***_isn?=\r\n "
			"=?us-ascii*en?Q?=27t_it!?=\"",
			p4.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY, 40)  // max line length = 40
		);

		vmime::generationContext ctx(vmime::generationContext::getDefaultContext());
		ctx.setEncodedParameterValueMode(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047);
		ctx.setMaxLineLength(40);

		VASSERT(
			"4.size",
			p4.getGeneratedSize(ctx) >=
				p4.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047, 40).length()
		);

		// A special character after the first line also needs quoting
		parameterizedHeaderField p5;
		p5.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word(
					"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ;0123456789",
					vmime::charset("us-ascii")
				)
			)
		);

		VASSERT_EQ(
			"5.rfc2047",
			"F: X; \r\n "
			"param1=\"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ;0123456789\"",
			p5.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY, 40)  // max line length = 40
		);

		// Quotes cannot be escaped in a folded value: it is encoded
		parameterizedHeaderField p6;
		p6.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word("a \"quoted\" value, too long for one line", vmime::charset("us-ascii"))
			)
		);

		VASSERT_EQ(
			"6.rfc2047",
			"F: X; \r\n "
			"param1=\"=?us-ascii?Q?a_=22quoted=22?=\r\n "
			"=?us-ascii?Q?_value=2C_too_long_for?=\r\n "
			"=?us-ascii?Q?_one_line?=\"",
			p6.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY, 40)  // max line length = 40
		);
	}

	// Control characters other than tab are not allowed in a quoted-string
	// (RFC 5322, section 3.2.4) nor unencoded in an extended value (RFC 2231,
	// section 7), and CR or LF would end the header field
	void testGenerateControlChars() {

		parameterizedHeaderField p1;
		p1.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"filename",
				vmime::word("x.txt\r\nBcc: victim@vmime.org", vmime::charset("us-ascii"))
			)
		);

		VASSERT_EQ(
			"1.no-encoding",
			"F: X; filename=\"x.txtBcc: victim@vmime.org\"",
			p1.generate(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING)
		);

		VASSERT_EQ(
			"1.rfc2047",
			"F: X; filename=\"=?us-ascii?Q?x=2Etxt=0D=0ABcc=3A_victim=40vmime=2Eorg?=\"",
			p1.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY)
		);

		VASSERT_EQ(
			"1.rfc2231",
			"F: X; filename*=us-ascii''x.txt%0D%0ABcc%3A%20victim%40vmime.org",
			p1.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY)
		);

		VASSERT_EQ(
			"1.both",
			"F: X; filename=\"=?us-ascii?Q?x=2Etxt=0D=0ABcc=3A_victim=40vmime=2Eorg?=\";\r\n "
			"filename*=us-ascii''x.txt%0D%0ABcc%3A%20victim%40vmime.org",
			p1.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047)
		);

		// Other control characters; tab is white-space
		parameterizedHeaderField p2;
		p2.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word("a\tb\x01" "c\x7f", vmime::charset("us-ascii"))
			)
		);

		VASSERT_EQ(
			"2.no-encoding",
			"F: X; param1=\"a\tbc\"",
			p2.generate(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING)
		);

		VASSERT_EQ(
			"2.rfc2047",
			"F: X; param1=\"=?us-ascii?Q?a=09b=01c=7F?=\"",
			p2.generate(vmime::generationContext::PARAMETER_VALUE_RFC2047_ONLY)
		);

		VASSERT_EQ(
			"2.rfc2231",
			"F: X; param1*=us-ascii''a%09b%01c%7F",
			p2.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY)
		);

		parameterizedHeaderField p3;
		p3.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word("a\tb", vmime::charset("us-ascii"))
			)
		);

		VASSERT_EQ(
			"3.rfc2231",
			"F: X; param1=\"a\tb\"",
			p3.generate(vmime::generationContext::PARAMETER_VALUE_RFC2231_ONLY)
		);

		// The value is kept when parsed
		parameterizedHeaderField p4;
		p4.parse("X; filename*=us-ascii''x.txt%0D%0ABcc%3A%20victim%40vmime.org");

		VASSERT_EQ("4", "x.txt\r\nBcc: victim@vmime.org", PARAM_BUFFER(p4, 0));
	}

	// Values which do not fit on the line are not cut
	void testGenerateNoEncoding() {

		// Example from RFC 2183, section 2: folded at white-space in the
		// quoted-string (RFC 5322, section 3.2.4)
		parameterizedHeaderField p1;
		p1.setValue(vmime::word("attachment"));
		p1.appendParameter(
			vmime::make_shared <vmime::parameter>("filename", vmime::word("genome.jpeg"))
		);
		p1.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"modification-date",
				vmime::word("Wed, 12 Feb 1997 16:29:51 -0500", vmime::charset("us-ascii"))
			)
		);
		p1.appendParameter(
			vmime::make_shared <vmime::parameter>("param3", vmime::word("value3"))
		);

		VASSERT_EQ(
			"1",
			"F: attachment; \r\n "
			"filename=genome.jpeg; \r\n "
			"modification-date=\"Wed, 12 Feb 1997\r\n "
			"16:29:51 -0500\"; param3=value3",
			p1.generate(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING, 40)  // max line length = 40
		);

		// Quotes and backslashes are escaped
		parameterizedHeaderField p2;
		p2.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word("a \"quoted\" value, with a \\ too long for one line", vmime::charset("us-ascii"))
			)
		);

		VASSERT_EQ(
			"2",
			"F: X; \r\n "
			"param1=\"a \\\"quoted\\\" value, with a\r\n "
			"\\\\ too long for one line\"",
			p2.generate(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING, 40)  // max line length = 40
		);

		// No white-space: on a longer line
		parameterizedHeaderField p3;
		p3.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"filename",
				vmime::word(
					"Annual_report_of_the_board_of_directors_for_the_financial_year_2025_final_version.pdf",
					vmime::charset("us-ascii")
				)
			)
		);

		VASSERT_EQ(
			"3",
			"F: X; \r\n "
			"filename=Annual_report_of_the_board_of_directors_for_the_financial_year_2025_final_version.pdf",
			p3.generate(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING)
		);

		// 8-bit characters are removed, value from RFC 2047, section 8
		parameterizedHeaderField p4;
		p4.appendParameter(
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word("Keld J\xf8rn Simonsen", vmime::charset("iso-8859-1"))
			)
		);

		VASSERT_EQ(
			"4",
			"F: X; \r\n "
			"param1=\"Keld Jrn\r\n "
			"Simonsen\"",
			p4.generate(vmime::generationContext::PARAMETER_VALUE_NO_ENCODING, 25)  // max line length = 25
		);
	}

	void testNonStandardEncodedParam() {

		// This syntax is non-standard (expressly prohibited
		// by RFC-2047), but is used by Mozilla:
		//
		// Content-Type: image/png;
		//    name="=?us-ascii?Q?Logo_VMime=2Epng?="

		parameterizedHeaderField p1;
		p1.parse("image/png; name=\"=?us-ascii?Q?Logo_VMime=2Epng?=\"");

		VASSERT_EQ("1.1", 1, p1.getParameterCount());
		VASSERT_EQ("1.2", "name", PARAM_NAME(p1, 0));
		VASSERT_EQ("1.3", "Logo VMime.png", PARAM_VALUE(p1, 0));

		parameterizedHeaderField p2;
		p2.parse("image/png; name=\"Logo =?us-ascii?Q?VMime=2Epng?=\"");

		VASSERT_EQ("2.1", 1, p2.getParameterCount());
		VASSERT_EQ("2.2", "name", PARAM_NAME(p2, 0));
		VASSERT_EQ("2.3", "Logo VMime.png", PARAM_VALUE(p2, 0));

		// Encoded word with a language, from RFC 2231, section 5
		parameterizedHeaderField p3;
		p3.parse("X; name=\"=?US-ASCII*EN?Q?Keith_Moore?=\"");

		VASSERT_EQ("3.1", 1, p3.getParameterCount());
		VASSERT_EQ("3.2", "Keith Moore", PARAM_BUFFER(p3, 0));
		VASSERT_EQ("3.3", "us-ascii", PARAM_CHARSET(p3, 0));
		VASSERT_EQ("3.4", "EN", PARAM_LANG(p3, 0));

		// Several encoded words with a language, as generated
		parameterizedHeaderField p4;
		p4.parse(
			"X; \r\n "
			"title=\"=?us-ascii*en?Q?This_is_even?=\r\n "
			"=?us-ascii*en?Q?_more_***fun***_isn?=\r\n "
			"=?us-ascii*en?Q?=27t_it!?=\""
		);

		VASSERT_EQ("4.1", 1, p4.getParameterCount());
		VASSERT_EQ("4.2", "This is even more ***fun*** isn't it!", PARAM_BUFFER(p4, 0));
		VASSERT_EQ("4.3", "en", PARAM_LANG(p4, 0));
	}

	// Parse parameters with non-significant whitespaces
	void testParseNonSignificantWS() {

		parameterizedHeaderField p1;
		p1.parse(" \t X   \r\n");

		VASSERT_EQ("1.1", "X", FIELD_VALUE(p1));

		parameterizedHeaderField p2;
		p2.parse(" X  ; param1 =  value1 \r\n");

		VASSERT_EQ("2.1", 1, p2.getParameterCount());
		VASSERT_EQ("2.2", "X", FIELD_VALUE(p2));
		VASSERT_EQ("2.3", "param1", PARAM_NAME(p2, 0));
		VASSERT_EQ("2.4", "value1", PARAM_VALUE(p2, 0));
	}

	// Encode "tspecials"
	void testEncodeTSpecials() {

		VASSERT_EQ(" 1", "p=\"val(ue\"",  vmime::make_shared <vmime::parameter>("p", "val(ue")->generate());
		VASSERT_EQ(" 2", "p=\"val)ue\"",  vmime::make_shared <vmime::parameter>("p", "val)ue")->generate());
		VASSERT_EQ(" 3", "p=\"val<ue\"",  vmime::make_shared <vmime::parameter>("p", "val<ue")->generate());
		VASSERT_EQ(" 4", "p=\"val>ue\"",  vmime::make_shared <vmime::parameter>("p", "val>ue")->generate());
		VASSERT_EQ(" 5", "p=\"val@ue\"",  vmime::make_shared <vmime::parameter>("p", "val@ue")->generate());
		VASSERT_EQ(" 6", "p=\"val,ue\"",  vmime::make_shared <vmime::parameter>("p", "val,ue")->generate());
		VASSERT_EQ(" 7", "p=\"val;ue\"",  vmime::make_shared <vmime::parameter>("p", "val;ue")->generate());
		VASSERT_EQ(" 8", "p=\"val:ue\"",  vmime::make_shared <vmime::parameter>("p", "val:ue")->generate());
		VASSERT_EQ(" 9", "p=\"val/ue\"",  vmime::make_shared <vmime::parameter>("p", "val/ue")->generate());
		VASSERT_EQ("10", "p=\"val[ue\"",  vmime::make_shared <vmime::parameter>("p", "val[ue")->generate());
		VASSERT_EQ("11", "p=\"val]ue\"",  vmime::make_shared <vmime::parameter>("p", "val]ue")->generate());
		VASSERT_EQ("12", "p=\"val?ue\"",  vmime::make_shared <vmime::parameter>("p", "val?ue")->generate());
		VASSERT_EQ("13", "p=\"val=ue\"",  vmime::make_shared <vmime::parameter>("p", "val=ue")->generate());
		VASSERT_EQ("14", "p=\"val ue\"",  vmime::make_shared <vmime::parameter>("p", "val ue")->generate());
		VASSERT_EQ("15", "p=\"val\tue\"", vmime::make_shared <vmime::parameter>("p", "val\tue")->generate());
	}

	// http://sourceforge.net/projects/vmime/forums/forum/237356/topic/3812278
	void testEncodeTSpecialsInRFC2231() {

		VASSERT_EQ(
			"1",
			"filename*=UTF-8''my_file_name_%C3%B6%C3%A4%C3%BC_%281%29.txt",
			vmime::make_shared <vmime::parameter>(
				"filename",
				vmime::word("my_file_name_\xc3\xb6\xc3\xa4\xc3\xbc_(1).txt", "UTF-8")
			)->generate()
		);
	}

	// Only attribute-chars are not encoded (RFC 2231, section 7)
	void testEncodeRFC2231Values() {

		// Example from RFC 2231, section 4, with a language
		VASSERT_EQ(
			"1",
			"title*=us-ascii'en-us'This%20is%20%2A%2A%2Afun%2A%2A%2A",
			vmime::make_shared <vmime::parameter>(
				"title",
				vmime::word("This is ***fun***", vmime::charset("us-ascii"), "en-us")
			)->generate()
		);

		// Value from RFC 2231, section 4, with a quote
		VASSERT_EQ(
			"2",
			"title*=us-ascii'en'This%20is%20even%20more%20%2A%2A%2Afun%2A%2A%2A%20isn%27t%20it!",
			vmime::make_shared <vmime::parameter>(
				"title",
				vmime::word("This is even more ***fun*** isn't it!", vmime::charset("us-ascii"), "en")
			)->generate()
		);

		// Value from RFC 2047, section 8: in ISO-8859-1, ASCII characters
		// are as in US-ASCII
		VASSERT_EQ(
			"3",
			"param1*=iso-8859-1''Keld%20J%F8rn%20Simonsen",
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word("Keld J\xf8rn Simonsen", vmime::charset("iso-8859-1"))
			)->generate()
		);

		// Example from RFC 2183, section 2: no extended parameter is needed
		VASSERT_EQ(
			"4",
			"filename=genome.jpeg",
			vmime::make_shared <vmime::parameter>(
				"filename",
				vmime::word("genome.jpeg", vmime::charset("iso-8859-1"))
			)->generate()
		);

		// In ISO-2022-JP, bytes in the ASCII range stand for other characters
		VASSERT_EQ(
			"5",
			"param1*=iso-2022-jp''%1B%24%42%24%33%24%73%24%4B%24%41%24%4F%1B%28%42",
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word("\x1b$B$3$s$K$A$O\x1b(B", vmime::charset("iso-2022-jp"))
			)->generate()
		);

		// Backslashes and quotes are tspecials
		VASSERT_EQ(
			"6",
			"param1*=utf-8''C%3A%5Ctemp%5C%22%C3%A9t%C3%A9%22.txt",
			vmime::make_shared <vmime::parameter>(
				"param1",
				vmime::word("C:\\temp\\\"\xc3\xa9t\xc3\xa9\".txt", vmime::charset("utf-8"))
			)->generate()
		);
	}

	void testWhitespaceBreaksTheValue() {

		parameterizedHeaderField p;
		p.parse("xxx yyy; param1=value1 \r\n");

		VASSERT_EQ("count", 1, p.getParameterCount());
		VASSERT_EQ("value", "xxx", FIELD_VALUE(p));
		VASSERT_EQ("param1.name", "param1", PARAM_NAME(p, 0));
		VASSERT_EQ("param1.value", "value1", PARAM_VALUE(p, 0));
	}

	// Parameters which are already split and unquoted, as in the body
	// structure returned by an IMAP server
	void testParseParameters() {

		vmime::parsingContext ctx;

		// Simple parameters, and values which would need quoting in a field
		parameterizedHeaderField p1;
		p1.parseParameters(ctx, {
			{ "param1", "value1" },
			{ "param2", "a \"quoted\" value; with \\ specials" },
		});

		VASSERT_EQ("1.1", 2, p1.getParameterCount());
		VASSERT_EQ("1.2", "param1", PARAM_NAME(p1, 0));
		VASSERT_EQ("1.3", "value1", PARAM_BUFFER(p1, 0));
		VASSERT_EQ("1.4", "param2", PARAM_NAME(p1, 1));
		VASSERT_EQ("1.5", "a \"quoted\" value; with \\ specials", PARAM_BUFFER(p1, 1));

		// Multi-section parameter (RFC-2231)
		parameterizedHeaderField p2;
		p2.parseParameters(ctx, {
			{ "param1*0", "val" },
			{ "param1*1", "ue1" },
		});

		VASSERT_EQ("2.1", 1, p2.getParameterCount());
		VASSERT_EQ("2.2", "param1", PARAM_NAME(p2, 0));
		VASSERT_EQ("2.3", "value1", PARAM_BUFFER(p2, 0));

		// Extended parameters, with one or more sections (RFC-2231)
		parameterizedHeaderField p3;
		p3.parseParameters(ctx, {
			{ "param1*", "UTF-8''%C3%A9t%C3%A9.pdf" },
			{ "param2*0*", "UTF-8'fr'%C3%A9t%C3%A9-" },
			{ "param2*1*", "long.bin" },
		});

		VASSERT_EQ("3.1", 2, p3.getParameterCount());
		VASSERT_EQ("3.2", "param1", PARAM_NAME(p3, 0));
		VASSERT_EQ("3.3", "\xc3\xa9t\xc3\xa9.pdf", PARAM_BUFFER(p3, 0));
		VASSERT_EQ("3.4", vmime::charset(vmime::charsets::UTF_8), p3.getParameterAt(0)->getValue().getCharset());
		VASSERT_EQ("3.5", "param2", PARAM_NAME(p3, 1));
		VASSERT_EQ("3.6", "\xc3\xa9t\xc3\xa9-long.bin", PARAM_BUFFER(p3, 1));
		VASSERT_EQ("3.7", vmime::charset(vmime::charsets::UTF_8), p3.getParameterAt(1)->getValue().getCharset());
		VASSERT_EQ("3.8", "fr", PARAM_LANG(p3, 1));

		// Sections out of order (RFC-2231)
		parameterizedHeaderField p3b;
		p3b.parseParameters(ctx, {
			{ "param1*1*", "long.bin" },
			{ "param1*0*", "UTF-8'fr'%C3%A9t%C3%A9-" },
		});

		VASSERT_EQ("3b.1", 1, p3b.getParameterCount());
		VASSERT_EQ("3b.2", "\xc3\xa9t\xc3\xa9-long.bin", PARAM_BUFFER(p3b, 0));
		VASSERT_EQ("3b.3", vmime::charset(vmime::charsets::UTF_8), p3b.getParameterAt(0)->getValue().getCharset());

		// Encoded words (non-standard, but used by some mailers)
		parameterizedHeaderField p4;
		p4.parseParameters(ctx, {
			{ "name", "=?UTF-8?Q?=C3=A9t=C3=A9.pdf?=" },
		});

		VASSERT_EQ("4.1", 1, p4.getParameterCount());
		VASSERT_EQ("4.2", "\xc3\xa9t\xc3\xa9.pdf", PARAM_BUFFER(p4, 0));
		VASSERT_EQ("4.3", vmime::charset(vmime::charsets::UTF_8), p4.getParameterAt(0)->getValue().getCharset());

		// 8-bit value, in UTF-8 (RFC 6532)
		parameterizedHeaderField p5;
		p5.parseParameters(ctx, {
			{ "name", "\xc3\xa9t\xc3\xa9.pdf" },
		});

		VASSERT_EQ("5.1", 1, p5.getParameterCount());
		VASSERT_EQ("5.2", "\xc3\xa9t\xc3\xa9.pdf", PARAM_BUFFER(p5, 0));
		VASSERT_EQ("5.3", vmime::charset(vmime::charsets::UTF_8), p5.getParameterAt(0)->getValue().getCharset());

		// Parameters without a name are ignored, empty values are kept, and
		// the current parameters are replaced
		parameterizedHeaderField p6;
		p6.parse("X; param1=value1");
		p6.parseParameters(ctx, {
			{ "", "value2" },
			{ "param3", "" },
			{ "param4", "value4" },
		});

		VASSERT_EQ("6.1", 2, p6.getParameterCount());
		VASSERT_EQ("6.2", "param3", PARAM_NAME(p6, 0));
		VASSERT_EQ("6.3", "", PARAM_BUFFER(p6, 0));
		VASSERT_EQ("6.4", "param4", PARAM_NAME(p6, 1));
		VASSERT_EQ("6.5", "value4", PARAM_BUFFER(p6, 1));

		// 8-bit value which is not UTF-8: in the fallback charset
		vmime::parsingContext ctx7;
		ctx7.setHeaderFallbackCharset(vmime::charset("iso-8859-1"));

		parameterizedHeaderField p7;
		p7.parseParameters(ctx7, {
			{ "name", "\xe9t\xe9.pdf" },
		});

		VASSERT_EQ("7.1", 1, p7.getParameterCount());
		VASSERT_EQ("7.2", "\xe9t\xe9.pdf", PARAM_BUFFER(p7, 0));
		VASSERT_EQ("7.3", vmime::charset("iso-8859-1"), p7.getParameterAt(0)->getValue().getCharset());
	}

	// Unencoded 8-bit values are UTF-8 (RFC 6532, section 3.2), or in the
	// fallback charset if they are not
	void testParse8bit() {

		// UTF-8
		{
			vmime::parsingContext ctx;

			parameterizedHeaderField p;
			p.parse(ctx, "attachment; filename=\"\xc3\xa9t\xc3\xa9.pdf\"");

			VASSERT_EQ("1.1", 1, p.getParameterCount());
			VASSERT_EQ("1.2", "\xc3\xa9t\xc3\xa9.pdf", PARAM_BUFFER(p, 0));
			VASSERT_EQ("1.3", vmime::charset("utf-8"), p.getParameterAt(0)->getValue().getCharset());
			VASSERT_EQ("1.4", "F: attachment; filename*=utf-8''%C3%A9t%C3%A9.pdf", p.generate());
		}

		// UTF-8, with a fallback charset: valid UTF-8 is always UTF-8
		{
			vmime::parsingContext ctx;
			ctx.setHeaderFallbackCharset(vmime::charset("iso-8859-1"));

			parameterizedHeaderField p;
			p.parse(ctx, "attachment; filename=\"\xc3\xa9t\xc3\xa9.pdf\"");

			VASSERT_EQ("2.1", 1, p.getParameterCount());
			VASSERT_EQ("2.2", vmime::charset("utf-8"), p.getParameterAt(0)->getValue().getCharset());
		}

		// Not UTF-8, with a fallback charset
		{
			vmime::parsingContext ctx;
			ctx.setHeaderFallbackCharset(vmime::charset("iso-8859-1"));

			parameterizedHeaderField p;
			p.parse(ctx, "attachment; filename=\"\xe9t\xe9.pdf\"");

			VASSERT_EQ("3.1", 1, p.getParameterCount());
			VASSERT_EQ("3.2", "\xe9t\xe9.pdf", PARAM_BUFFER(p, 0));
			VASSERT_EQ("3.3", vmime::charset("iso-8859-1"), p.getParameterAt(0)->getValue().getCharset());
			VASSERT_EQ(
				"3.4", "\xc3\xa9t\xc3\xa9.pdf",
				p.getParameterAt(0)->getValue().getConvertedText(vmime::charset("utf-8"))
			);
		}
	}

VMIME_TEST_SUITE_END
