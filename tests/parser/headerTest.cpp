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


VMIME_TEST_SUITE_BEGIN(headerTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testHas1)
		VMIME_TEST(testHas2)

		VMIME_TEST(testAppend1)
		VMIME_TEST(testAppend2)

		VMIME_TEST(testInsertFieldBefore1)
		VMIME_TEST(testInsertFieldBefore2)

		VMIME_TEST(testInsertFieldAfter1)
		VMIME_TEST(testInsertFieldAfter2)

		VMIME_TEST(testReplaceField)

		VMIME_TEST(testRemoveField1)
		VMIME_TEST(testRemoveField2)

		VMIME_TEST(testRemoveAllFields)

		VMIME_TEST(testgetFieldCount)

		VMIME_TEST(testIsEmpty1)
		VMIME_TEST(testIsEmpty2)

		VMIME_TEST(testGetFieldAt)

		VMIME_TEST(testGetFieldList1)
		VMIME_TEST(testGetFieldList2)

		VMIME_TEST(testFind1)

		VMIME_TEST(testFindAllFields1)
		VMIME_TEST(testFindAllFields2)
		VMIME_TEST(testFindAllFields3)

		VMIME_TEST(testParseFromStream)
		VMIME_TEST(testGenerateLineBreaks)
		VMIME_TEST(testGetGeneratedSize)
	VMIME_TEST_LIST_END


	static std::string getFieldValue(const vmime::headerField& field) {

		std::ostringstream oss;
		vmime::utility::outputStreamAdapter voss(oss);
		field.generate(voss);

		return oss.str();
	}

	// has function tests
	void testHas1() {

		vmime::header hdr;
		hdr.parse("From: x\r\nTo: y\r\nTo: z\r\n");

		bool res = hdr.hasField("Z");

		VASSERT_EQ("Value", false, res);
	}

	void testHas2() {

		vmime::header hdr;
		hdr.parse("X: x\r\nTo: y\r\nTo: z\r\n");

		bool res = hdr.hasField("To");

		VASSERT_EQ("Value", true, res);
	}

	// appendField function tests
	void testAppend1() {

		vmime::header hdr;
		hdr.parse("");

		vmime::shared_ptr <vmime::headerField> hf = vmime::headerFieldFactory::getInstance()->create("A", "a");
		hdr.appendField(hf);

		std::vector <vmime::shared_ptr <vmime::headerField> > res = hdr.getFieldList();

		VASSERT_EQ("Count", static_cast <unsigned int>(1), res.size());
		VASSERT_EQ("First value", "A: a", headerTest::getFieldValue(*res[0]));
	}

	void testAppend2() {

		vmime::header hdr;
		hdr.parse("A: a\r\n");

		vmime::shared_ptr <vmime::headerField> hf = vmime::headerFieldFactory::getInstance()->create("B", "b");
		hdr.appendField(hf);

		std::vector <vmime::shared_ptr <vmime::headerField> > res = hdr.getFieldList();

		VASSERT_EQ("Count", static_cast <unsigned int>(2), res.size());
		VASSERT_EQ("First value", "A: a", headerTest::getFieldValue(*res[0]));
		VASSERT_EQ("Second value", "B: b", headerTest::getFieldValue(*res[1]));
	}

	// insertFieldBefore
	void testInsertFieldBefore1() {

		vmime::header hdr;
		hdr.parse("A: a\r\nC: c\r\n");

		vmime::shared_ptr <vmime::headerField> hf = vmime::headerFieldFactory::getInstance()->create("B", "b");
		hdr.insertFieldBefore(hdr.getField("C"), hf);

		std::vector <vmime::shared_ptr <vmime::headerField> > res = hdr.getFieldList();

		VASSERT_EQ("Count", static_cast <unsigned int>(3), res.size());
		VASSERT_EQ("First value", "A: a", headerTest::getFieldValue(*res[0]));
		VASSERT_EQ("Second value", "B: b", headerTest::getFieldValue(*res[1]));
		VASSERT_EQ("Third value", "C: c", headerTest::getFieldValue(*res[2]));
	}

	void testInsertFieldBefore2() {

		vmime::header hdr;
		hdr.parse("A: a\r\nC: c\r\n");

		vmime::shared_ptr <vmime::headerField> hf = vmime::headerFieldFactory::getInstance()->create("B", "b");
		hdr.insertFieldBefore(1, hf);

		std::vector <vmime::shared_ptr <vmime::headerField> > res = hdr.getFieldList();

		VASSERT_EQ("Count", static_cast <unsigned int>(3), res.size());
		VASSERT_EQ("First value", "A: a", headerTest::getFieldValue(*res[0]));
		VASSERT_EQ("Second value", "B: b", headerTest::getFieldValue(*res[1]));
		VASSERT_EQ("Third value", "C: c", headerTest::getFieldValue(*res[2]));
	}

	// insertFieldAfter
	void testInsertFieldAfter1() {

		vmime::header hdr;
		hdr.parse("A: a\r\nC: c\r\n");

		vmime::shared_ptr <vmime::headerField> hf = vmime::headerFieldFactory::getInstance()->create("B", "b");
		hdr.insertFieldAfter(hdr.getField("A"), hf);

		std::vector <vmime::shared_ptr <vmime::headerField> > res = hdr.getFieldList();

		VASSERT_EQ("Count", static_cast <unsigned int>(3), res.size());
		VASSERT_EQ("First value", "A: a", headerTest::getFieldValue(*res[0]));
		VASSERT_EQ("Second value", "B: b", headerTest::getFieldValue(*res[1]));
		VASSERT_EQ("Third value", "C: c", headerTest::getFieldValue(*res[2]));
	}

	void testInsertFieldAfter2() {

		vmime::header hdr;
		hdr.parse("A: a\r\nC: c\r\n");

		vmime::shared_ptr <vmime::headerField> hf = vmime::headerFieldFactory::getInstance()->create("B", "b");
		hdr.insertFieldAfter(0, hf);

		std::vector <vmime::shared_ptr <vmime::headerField> > res = hdr.getFieldList();

		VASSERT_EQ("Count", static_cast <unsigned int>(3), res.size());
		VASSERT_EQ("First value", "A: a", headerTest::getFieldValue(*res[0]));
		VASSERT_EQ("Second value", "B: b", headerTest::getFieldValue(*res[1]));
		VASSERT_EQ("Third value", "C: c", headerTest::getFieldValue(*res[2]));
	}

	// replaceField
	void testReplaceField() {

		vmime::header hdr;
		hdr.parse("A: a\r\nB: b\r\nC: c\r\n");

		vmime::shared_ptr <vmime::headerField> hf = vmime::headerFieldFactory::getInstance()->create("Z", "z");
		hdr.replaceField(hdr.getField("B"), hf);

		std::vector <vmime::shared_ptr <vmime::headerField> > res = hdr.getFieldList();

		VASSERT_EQ("Count", static_cast <unsigned int>(3), res.size());
		VASSERT_EQ("First value", "A: a", headerTest::getFieldValue(*res[0]));
		VASSERT_EQ("Second value", "Z: z", headerTest::getFieldValue(*res[1]));
		VASSERT_EQ("Third value", "C: c", headerTest::getFieldValue(*res[2]));
	}

	// removeField
	void testRemoveField1() {

		vmime::header hdr1, hdr2;
		hdr1.parse("A: a\r\nB: b\r\nC: c\r\n");
		hdr2.parse("A: a\r\nB: b\r\nC: c\r\n");

		hdr1.removeField(hdr1.getField("B"));
		hdr2.removeField(1);

		std::vector <vmime::shared_ptr <vmime::headerField> > res1 = hdr1.getFieldList();

		VASSERT_EQ("Count", static_cast <unsigned int>(2), res1.size());
		VASSERT_EQ("First value", "A: a", headerTest::getFieldValue(*res1[0]));
		VASSERT_EQ("Second value", "C: c", headerTest::getFieldValue(*res1[1]));

		std::vector <vmime::shared_ptr <vmime::headerField> > res2 = hdr2.getFieldList();

		VASSERT_EQ("Count", static_cast <unsigned int>(2), res2.size());
		VASSERT_EQ("First value", "A: a", headerTest::getFieldValue(*res2[0]));
		VASSERT_EQ("Second value", "C: c", headerTest::getFieldValue(*res2[1]));
	}

	void testRemoveField2() {

		vmime::header hdr1, hdr2;
		hdr1.parse("A: a\r\n");
		hdr2.parse("A: a\r\n");

		hdr1.removeField(hdr1.getField("A"));
		hdr2.removeField(0);

		std::vector <vmime::shared_ptr <vmime::headerField> > res1 = hdr1.getFieldList();
		VASSERT_EQ("Count", static_cast <unsigned int>(0), res1.size());

		std::vector <vmime::shared_ptr <vmime::headerField> > res2 = hdr2.getFieldList();
		VASSERT_EQ("Count", static_cast <unsigned int>(0), res2.size());
	}

	// removeAllFields
	void testRemoveAllFields() {

		vmime::header hdr1, hdr2;
		hdr1.parse("A: a\r\n");
		hdr2.parse("A: a\r\nB: b\r\n");

		hdr1.removeAllFields();
		hdr2.removeAllFields();

		std::vector <vmime::shared_ptr <vmime::headerField> > res1 = hdr1.getFieldList();
		VASSERT_EQ("Count", static_cast <unsigned int>(0), res1.size());

		std::vector <vmime::shared_ptr <vmime::headerField> > res2 = hdr2.getFieldList();
		VASSERT_EQ("Count", static_cast <unsigned int>(0), res2.size());
	}

	// getFieldCount
	void testgetFieldCount() {

		vmime::header hdr;
		hdr.parse("A: a\r\nB: b\r\nC: c\r\nD: d\r\n");

		VASSERT_EQ("Value", 4, hdr.getFieldCount());
	}

	// isEmpty
	void testIsEmpty1() {

		vmime::header hdr;
		hdr.parse("A: a\r\nB: b\r\nC: c\r\n");

		VASSERT_EQ("Value", false, hdr.isEmpty());
	}

	void testIsEmpty2() {

		vmime::header hdr;
		hdr.parse("\r\n");

		VASSERT_EQ("Value", true, hdr.isEmpty());
	}

	// getFieldAt
	void testGetFieldAt() {

		vmime::header hdr;
		hdr.parse("B: b\r\nA: a\r\nC: c\r\n");

		vmime::shared_ptr <vmime::headerField> res = hdr.getFieldAt(2);

		VASSERT_EQ("Value", "C: c", getFieldValue(*res));
	}

	// getFieldList
	void testGetFieldList1() {

		vmime::header hdr;
		hdr.parse("A: a\r\nB: b1\r\nC: c\r\nB: b2\r\n");

		std::vector <vmime::shared_ptr <vmime::headerField> > res = hdr.getFieldList();

		VASSERT_EQ("Count", static_cast <unsigned int>(4), res.size());
		VASSERT_EQ("First value", "A: a", headerTest::getFieldValue(*res[0]));
		VASSERT_EQ("Second value", "B: b1", headerTest::getFieldValue(*res[1]));
		VASSERT_EQ("Third value", "C: c", headerTest::getFieldValue(*res[2]));
		VASSERT_EQ("Thourth value", "B: b2", headerTest::getFieldValue(*res[3]));
	}

	void testGetFieldList2() {

		vmime::header hdr;
		hdr.parse("\r\n");

		std::vector <vmime::shared_ptr <vmime::headerField> > res = hdr.getFieldList();

		VASSERT_EQ("Count", static_cast <unsigned int>(0), res.size());
	}

	// find function tests
	void testFind1() {

		vmime::header hdr;
		hdr.parse("A: a\r\nB: b\r\nC: c\r\nB: d\r\n");

		vmime::shared_ptr <vmime::headerField> res = hdr.findField("B");

		VASSERT_EQ("Value", "B: b", getFieldValue(*res));
	}

	// getAllByName function tests
	void testFindAllFields1() {

		vmime::header hdr;
		hdr.parse("A: a1\nC: c1\n");

		std::vector <vmime::shared_ptr <vmime::headerField> > res = hdr.findAllFields("B");

		VASSERT_EQ("Count", static_cast <unsigned int>(0), res.size());
	}

	void testFindAllFields2() {

		vmime::header hdr;
		hdr.parse("A: a1\nB: b1\nB: b2\nC: c1\n");

		std::vector <vmime::shared_ptr <vmime::headerField> > res = hdr.findAllFields("B");

		VASSERT_EQ("Count", static_cast <unsigned int>(2), res.size());
		VASSERT_EQ("First value", "B: b1", headerTest::getFieldValue(*res[0]));
		VASSERT_EQ("Second value", "B: b2", headerTest::getFieldValue(*res[1]));
	}

	void testFindAllFields3() {

		vmime::header hdr;
		hdr.parse("A: a1\nB: b1\nB: b2\nC: c1\nC: c3\nC: c2\n");

		std::vector <vmime::shared_ptr <vmime::headerField> > res = hdr.findAllFields("C");

		VASSERT_EQ("Count", static_cast <unsigned int>(3), res.size());
		VASSERT_EQ("First value", "C: c1", headerTest::getFieldValue(*res[0]));
		VASSERT_EQ("Second value", "C: c3", headerTest::getFieldValue(*res[1]));
		VASSERT_EQ("Second value", "C: c2", headerTest::getFieldValue(*res[2]));
	}

	void testParseFromStream() {

		// When parsing from a stream, the header is only extracted up to the
		// first empty line: results must be the same as from a string
		struct TestCase {
			const char* data;
			vmime::headerParseRecoveryMethod::headerLineError recovery;
			size_t fieldCount;
			size_t end;
		};

		static const vmime::headerParseRecoveryMethod::headerLineError SKIP_LINE =
			vmime::headerParseRecoveryMethod::SKIP_LINE;
		static const vmime::headerParseRecoveryMethod::headerLineError ASSUME_END_OF_HEADERS =
			vmime::headerParseRecoveryMethod::ASSUME_END_OF_HEADERS;

		static const TestCase testCases[] = {
			{ "A: a\r\nB: b\r\n\r\nBODY: x\r\n\r\n", SKIP_LINE, 2, 14 },
			{ "A: a\nB: b\n\nBODY: x\n\n", SKIP_LINE, 2, 11 },
			{ "A: a\r\nB: b\r\n", SKIP_LINE, 2, 12 },  // no empty line
			{ "\r\nBODY: x\r\n", SKIP_LINE, 0, 2 },
			{ "\nBODY: x\n", SKIP_LINE, 0, 1 },
			{ "A: a\r\n \r\nB: b\r\n\r\nBODY: x\r\n", SKIP_LINE, 2, 17 },  // folding
			{ "A: a\r\n\tfolded\r\n\r\nBODY: x\r\n", SKIP_LINE, 1, 17 },
			{ "A: a\r\n\r\r\nB: b\r\n\r\nBODY: x\r\n", SKIP_LINE, 2, 17 },  // not empty
			{ " lead\r\nA: a\r\n\r\nBODY: x\r\n", SKIP_LINE, 1, 15 },
			{ "A: a\r\ngarbage\r\nB: b\r\n\r\nBODY: x\r\n", SKIP_LINE, 2, 23 },
			{ "A: a\r\ngarbage\r\nB: b\r\n\r\nBODY: x\r\n", ASSUME_END_OF_HEADERS, 1, 6 },
		};

		for (size_t i = 0 ; i < sizeof(testCases) / sizeof(testCases[0]) ; ++i) {

			const TestCase& tc = testCases[i];
			const vmime::string data(tc.data);

			std::ostringstream oss;
			oss << "Test case #" << i;
			const vmime::string msg = oss.str();

			vmime::parsingContext ctx;
			ctx.setHeaderParseErrorRecoveryMethod(tc.recovery);

			vmime::header hdr1;
			size_t end1 = 0;
			hdr1.parse(ctx, data, 0, data.length(), &end1);

			vmime::header hdr2;
			size_t end2 = 0;
			hdr2.parse(ctx, vmime::make_shared <vmime::utility::inputStreamStringAdapter>(data), 0, data.length(), &end2);

			VASSERT_EQ(msg + ": field count", tc.fieldCount, hdr1.getFieldCount());
			VASSERT_EQ(msg + ": end", tc.end, end1);

			VASSERT_EQ(msg + ": stream field count", hdr1.getFieldCount(), hdr2.getFieldCount());
			VASSERT_EQ(msg + ": stream end", end1, end2);
			VASSERT_EQ(msg + ": stream length", hdr1.getParsedLength(), hdr2.getParsedLength());
			VASSERT_EQ(msg + ": stream generate", hdr1.generate(), hdr2.generate());
		}
	}

	// A line break which is not a fold would end the field (RFC 5322,
	// section 2.2.3), and start another one, or the body
	void testGenerateLineBreaks() {

		vmime::header hdr;
		hdr.getField("Subject")->setValue(vmime::text("subject"));
		hdr.getField("Message-Id")->setValue(vmime::messageId("id", "vmime.org\r\nBcc: victim@vmime.org"));

		std::ostringstream oss;
		vmime::utility::outputStreamAdapter os(oss);

		VASSERT_THROW("1", hdr.generate(vmime::generationContext::getDefaultContext(), os), vmime::exceptions::invalid_argument);
		VASSERT_EQ("1.output", "Subject: subject\r\nMessage-Id: <id@vmime.org", oss.str());

		vmime::header hdr2;
		hdr2.getField("Content-Type")->setValue(vmime::mediaType("text", "plain\nBcc: victim@vmime.org"));

		VASSERT_THROW("2", hdr2.generate(), vmime::exceptions::invalid_argument);

		// Ending the field
		vmime::header hdr3;
		hdr3.getField("Content-Type")->setValue(vmime::mediaType("text", "plain\r\n"));

		VASSERT_THROW("3", hdr3.generate(), vmime::exceptions::invalid_argument);

		// Local part decoded from a received message, not encoded again
		// with Internationalized Email (RFC 6532)
		vmime::mailbox mbox;
		mbox.parse("=?utf-8?Q?mailt=C3=A9st=0D=0ABcc=3A_victim=40vmime=2Eorg?=@vmime.org");

		vmime::header hdr4;
		hdr4.getField("From")->setValue(mbox);

		vmime::generationContext ctx;
		ctx.setInternationalizedEmailSupport(true);

		std::ostringstream oss4;
		vmime::utility::outputStreamAdapter os4(oss4);

		VASSERT_THROW("4", hdr4.generate(ctx, os4), vmime::exceptions::invalid_argument);

		// Folds are not line breaks
		vmime::header hdr5;
		hdr5.getField("Subject")->setValue(
			vmime::text("a long subject, which is folded at the maximum line length of the generation context")
		);

		std::ostringstream oss5;
		vmime::utility::outputStreamAdapter os5(oss5);

		VASSERT_NO_THROW("5", hdr5.generate(vmime::generationContext::getDefaultContext(), os5));
		VASSERT("5.folded", oss5.str().find("\r\n ") != std::string::npos);
	}

	// The size of a header is its actual size: the folding of a field depends
	// on the position of its value on the line, after the name of the field
	void testGetGeneratedSize() {

		const vmime::generationContext& ctx = vmime::generationContext::getDefaultContext();

		vmime::header hdr;
		hdr.getField("Subject")->setValue(
			vmime::text("a long subject, which is folded at the maximum line length of the generation context, twice or more")
		);
		hdr.getField("X-A-Rather-Long-Field-Name")->setValue(
			vmime::text("a value which would be folded at another place if it started at the beginning of the line")
		);

		vmime::dynamicCast <vmime::contentDispositionField>(hdr.ContentDisposition())->setFilename(
			vmime::word("un nom de fichier assez long pour \xc3\xaatre d\xc3\xa9" "coup\xc3\xa9 en sections.pdf", vmime::charset("utf-8"))
		);

		std::ostringstream oss;
		vmime::utility::outputStreamAdapter os(oss);

		hdr.generate(ctx, os);

		VASSERT_EQ("1", oss.str().length(), hdr.getGeneratedSize(ctx));

		// As the header is generated, a line break which is not a fold is
		// refused, as by generate() (see testGenerateLineBreaks())
		vmime::header hdr2;
		hdr2.getField("Content-Type")->setValue(vmime::mediaType("text", "plain\nBcc: victim@vmime.org"));

		VASSERT_THROW("2", hdr2.getGeneratedSize(ctx), vmime::exceptions::invalid_argument);
	}

VMIME_TEST_SUITE_END
