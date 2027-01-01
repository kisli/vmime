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

#include "vmime/net/imap/IMAPTag.hpp"
#include "vmime/net/imap/IMAPParser.hpp"


VMIME_TEST_SUITE_BEGIN(IMAPParserTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testExtraSpaceInCapaResponse)
		VMIME_TEST(testContinueReqWithoutSpace)
		VMIME_TEST(testNILValueInBodyFldEnc)
		VMIME_TEST(testFETCHResponse_optional_body_fld_lang)
		VMIME_TEST(testFETCHBodyStructure_NIL_body_fld_param_value)
		VMIME_TEST(testFETCHBodyStructure_empty_body_fld_param_instead_of_NIL)
		VMIME_TEST(testFETCHResponse_empty_msg_att)
		VMIME_TEST(testFETCHBodyStructure_nestingDepth)
		VMIME_TEST(testFETCHBodyStructure_bodyExtensionNestingDepth)
		VMIME_TEST(testPipelining)
		VMIME_TEST(testStarFlagWithoutBackslash)
		VMIME_TEST(testUnquotedMailboxName)
		VMIME_TEST(testInvalidCharsInAstring)
		VMIME_TEST(testExtraSpaceInSEARCHResponse)
		VMIME_TEST(test8BitCharsInQuotedString)
		VMIME_TEST(testIDResponse)
		VMIME_TEST(testIDResponse_NIL)
		VMIME_TEST(testKeywords_TurkishLocale)
		VMIME_TEST(testReadResponseElement)
	VMIME_TEST_LIST_END


	// For Apple iCloud IMAP server
	void testExtraSpaceInCapaResponse() {

		const char* resp =
			"* CAPABILITY IMAP4rev1 AUTH=ATOKEN AUTH=PLAIN \r\n"  // extra space at end
			"a001 OK Capability completed.\r\n";

		// Strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			socket->localSend(resp);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();
			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(vmime::make_shared <testTimeoutHandler>());
			parser->setStrict(true);

			VASSERT_THROW("strict mode", parser->readResponse(*tag), vmime::exceptions::invalid_response);
		}

		// Non-strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			socket->localSend(resp);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();
			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(vmime::make_shared <testTimeoutHandler>());
			parser->setStrict(false);

			VASSERT_NO_THROW("non-strict mode", std::unique_ptr <vmime::net::imap::IMAPParser::response>(parser->readResponse(*tag)));
		}
	}

	// For Apple iCloud/Exchange IMAP server
	void testContinueReqWithoutSpace() {

		// continue_req   ::= "+" SPACE (resp_text / base64)
		//
		// Some servers do not send SPACE when response text is empty.
		// IMAP parser should allow this in non-strict mode.
		//
		// Eg:
		//
		//   C: a002 AUTHENTICATE xxx[CR][LF]
		//   S: +[CR][LF]

		vmime::shared_ptr <testSocket> socket = vmime::make_shared <testSocket>();
		vmime::shared_ptr <vmime::net::timeoutHandler> toh = vmime::make_shared <testTimeoutHandler>();

		vmime::shared_ptr <vmime::net::imap::IMAPTag> tag =
				vmime::make_shared <vmime::net::imap::IMAPTag>();

		socket->localSend("+\r\n");

		vmime::shared_ptr <vmime::net::imap::IMAPParser> parser =
			vmime::make_shared <vmime::net::imap::IMAPParser>();

		parser->setSocket(socket);
		parser->setTimeoutHandler(toh);

		parser->setStrict(false);
		VASSERT_NO_THROW("non-strict mode", std::unique_ptr <vmime::net::imap::IMAPParser::response>(parser->readResponse(*tag)));

		++(*tag);

		socket->localSend("+\r\n");

		parser->setStrict(true);
		VASSERT_THROW("strict mode", parser->readResponse(*tag), vmime::exceptions::invalid_response);
	}

	// When an IMAP4 client sends a FETCH (bodystructure) request to a server
	// that is running the Exchange Server 2007 IMAP4 service, a corrupted
	// response is sent as a reply
	// --> http://support.microsoft.com/kb/975918/en-us
	void testNILValueInBodyFldEnc() {

		const char* resp = "* 7970 FETCH (UID 8036 FLAGS () BODYSTRUCTURE (\"text\" \"html\" (\"charset\" \"utf-8\") NIL NIL NIL 175501 1651 NIL NIL NIL NIL) RFC822.HEADER {3}\r\nx\r\n)\r\na001 OK FETCH complete\r\n";

		// Strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			socket->localSend(resp);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();
			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(vmime::make_shared <testTimeoutHandler>());
			parser->setStrict(true);

			VASSERT_THROW("strict mode", parser->readResponse(*tag), vmime::exceptions::invalid_response);
		}

		// Non-strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			socket->localSend(resp);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();
			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(vmime::make_shared <testTimeoutHandler>());
			parser->setStrict(false);

			VASSERT_NO_THROW("non-strict mode", std::unique_ptr <vmime::net::imap::IMAPParser::response>(parser->readResponse(*tag)));
		}
	}

	// "body_fld_lang" is optional after "body_fld_dsp" in "body_ext_mpart" (Yahoo)
	void testFETCHResponse_optional_body_fld_lang() {

		vmime::shared_ptr <testSocket> socket = vmime::make_shared <testSocket>();
		vmime::shared_ptr <vmime::net::timeoutHandler> toh = vmime::make_shared <testTimeoutHandler>();

		vmime::shared_ptr <vmime::net::imap::IMAPTag> tag =
			vmime::make_shared <vmime::net::imap::IMAPTag>();

		const char* resp = "* 1 FETCH (UID 7 RFC822.SIZE 694142 BODYSTRUCTURE (((\"text\" \"plain\" (\"charset\" \"utf-8\") NIL NIL \"7bit\" 0 0 NIL NIL NIL NIL)(\"text\" \"html\" (\"charset\" \"utf-8\") NIL NIL \"7bit\" 193 0 NIL NIL NIL NIL) \"alternative\" (\"boundary\" \"----=_Part_536_109505883.1410847112666\") NIL)(\"image\" \"jpeg\" NIL \"<4db20d0e-e9f8-729b-aaf7-688b5956d0bc@yahoo.com>\" NIL \"base64\" 351784 NIL (\"attachment\" (\"name\" \"att2\" \"filename\" \"9.jpg\")) NIL NIL)(\"image\" \"jpeg\" NIL \"<542417d7-c0ed-db72-f9fc-d9ab2c7e0a6f@yahoo.com>\" NIL \"base64\" 337676 NIL (\"attachment\" (\"name\" \"att3\" \"filename\" \"10.jpg\")) NIL NIL) \"mixed\" (\"boundary\" \"----=_Part_537_1371134700.1410847112668\") NIL) RFC822.HEADER {3}\r\nx\r\n)\r\na001 OK FETCH complete\r\n";

		socket->localSend(resp);

		vmime::shared_ptr <vmime::net::imap::IMAPParser> parser =
			vmime::make_shared <vmime::net::imap::IMAPParser>();

		parser->setSocket(socket);
		parser->setTimeoutHandler(toh);

		VASSERT_NO_THROW("parse", std::unique_ptr <vmime::net::imap::IMAPParser::response>(parser->readResponse(*tag)));
	}

	// Support for NIL boundary, for mail.ru IMAP server:
	// https://www.ietf.org/mail-archive/web/imapext/current/msg05442.html
	void testFETCHBodyStructure_NIL_body_fld_param_value() {

		// ...("boundary" NIL)))... is an invalid syntax for a "body_fld_param_item"
		const char* resp = "* 1 FETCH (BODYSTRUCTURE ((\"text\" \"plain\" (\"charset\" \"utf-8\") NIL NIL \"8bit\" 536 0 NIL NIL NIL NIL)(\"text\" \"html\" (\"charset\" \"utf-8\") NIL NIL \"8bit\" 7130 0 NIL NIL NIL NIL) \"alternative\" (\"boundary\" NIL)))\r\na001 OK FETCH complete\r\n";

		// Strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			socket->localSend(resp);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();
			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(vmime::make_shared <testTimeoutHandler>());
			parser->setStrict(true);

			VASSERT_THROW("strict mode", parser->readResponse(*tag), vmime::exceptions::invalid_response);
		}

		// Non-strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			socket->localSend(resp);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();
			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(vmime::make_shared <testTimeoutHandler>());
			parser->setStrict(false);

			VASSERT_NO_THROW("non-strict mode", std::unique_ptr <vmime::net::imap::IMAPParser::response>(parser->readResponse(*tag)));
		}
	}

	void testFETCHBodyStructure_empty_body_fld_param_instead_of_NIL() {

		const char* resp = "* 1 FETCH (BODYSTRUCTURE ((\"text\" \"html\" (\"charset\" \"cp1251\") NIL NIL \"base64\" 84056 0 NIL (\"inline\" NIL) NIL NIL)(\"image\" \"gif\" () \"25b2b55b5d97f04e9ea939fe32a46a65.gif\" NIL \"base64\" 20776 NIL (\"inline\" NIL) NIL NIL) \"related\" (\"boundary\" NIL)))\r\na001 OK FETCH complete\r\n";

		// Strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			socket->localSend(resp);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();
			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(vmime::make_shared <testTimeoutHandler>());
			parser->setStrict(true);

			VASSERT_THROW("strict mode", parser->readResponse(*tag), vmime::exceptions::invalid_response);
		}

		// Non-strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			socket->localSend(resp);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();
			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(vmime::make_shared <testTimeoutHandler>());
			parser->setStrict(false);

			VASSERT_NO_THROW("non-strict mode", std::unique_ptr <vmime::net::imap::IMAPParser::response>(parser->readResponse(*tag)));
		}
	}

	// msg-att contains at least one item (RFC 9051, section 9): an empty
	// list must be rejected, not parsed as a list with a NULL item
	void testFETCHResponse_empty_msg_att() {

		const char* resp = "* 1 FETCH ()\r\na001 OK FETCH complete\r\n";

		for (const bool strict : { true, false }) {

			auto socket = vmime::make_shared <testSocket>();
			socket->localSend(resp);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();
			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(vmime::make_shared <testTimeoutHandler>());
			parser->setStrict(strict);

			VASSERT_THROW("parse", parser->readResponse(*tag), vmime::exceptions::invalid_response);
		}
	}

	// Each level of a body structure is parsed recursively: a server must
	// not be able to exhaust the stack with deeply nested parentheses
	void testFETCHBodyStructure_nestingDepth() {

		// A text part, wrapped into multipart parts up to the given depth
		auto bodyStructure = [](const size_t depth) {

			std::string str = "(\"text\" \"plain\" NIL NIL NIL \"7bit\" 0 0)";

			for (size_t i = 1 ; i < depth ; ++i) {
				str = "(" + str + " \"mixed\")";
			}

			return str;
		};

		auto socket = vmime::make_shared <testSocket>();
		auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();
		auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

		parser->setSocket(socket);
		parser->setTimeoutHandler(vmime::make_shared <testTimeoutHandler>());

		socket->localSend("* 1 FETCH (BODYSTRUCTURE " + std::string(100000, '(') + "\r\n");
		VASSERT_THROW("unbalanced", parser->readResponse(*tag), vmime::exceptions::invalid_response);

		socket->localSend("* 1 FETCH (BODYSTRUCTURE " + bodyStructure(101) + ")\r\n");
		VASSERT_THROW("101 levels", parser->readResponse(*tag), vmime::exceptions::invalid_response);

		// Also checks that the depth is back to 0 after a failure
		socket->localSend("* 1 FETCH (BODYSTRUCTURE " + bodyStructure(100) + ")\r\n");
		socket->localSend("a001 OK FETCH complete\r\n");

		std::unique_ptr <vmime::net::imap::IMAPParser::response> resp;
		VASSERT_NO_THROW("100 levels", resp.reset(parser->readResponse(*tag)));

		const auto* body = resp->continue_req_or_response_data[0]->
			response_data->message_data->msg_att->items[0]->body.get();
		size_t depth = 1;

		while (body->body_type_mpart) {
			body = body->body_type_mpart->list[0].get();
			++depth;
		}

		VASSERT_EQ("depth", 100, depth);
		VASSERT("text part", body->body_type_1part->body_type_text);
	}

	// Same for the lists of body extensions, which can be nested too
	void testFETCHBodyStructure_bodyExtensionNestingDepth() {

		auto response = [](const std::string& extension) {

			return "* 1 FETCH (BODYSTRUCTURE (\"text\" \"plain\" NIL NIL NIL \"7bit\" 0 0 "
				"NIL NIL NIL " + extension + "))\r\n";
		};

		auto socket = vmime::make_shared <testSocket>();
		auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();
		auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

		parser->setSocket(socket);
		parser->setTimeoutHandler(vmime::make_shared <testTimeoutHandler>());

		socket->localSend(response(std::string(100000, '(')));
		VASSERT_THROW("unbalanced", parser->readResponse(*tag), vmime::exceptions::invalid_response);

		socket->localSend(response(std::string(50, '(') + "\"x\"" + std::string(50, ')')));
		socket->localSend("a001 OK FETCH complete\r\n");

		std::unique_ptr <vmime::net::imap::IMAPParser::response> resp;
		VASSERT_NO_THROW("50 levels", resp.reset(parser->readResponse(*tag)));

		const auto* ext = resp->continue_req_or_response_data[0]->response_data->message_data->
			msg_att->items[0]->body->body_type_1part->body_ext_1part->body_extensions[0].get();
		size_t depth = 0;

		while (!ext->body_extensions.empty()) {
			ext = ext->body_extensions[0].get();
			++depth;
		}

		VASSERT_EQ("depth", 50, depth);
		VASSERT_EQ("value", "x", ext->nstring->value);
	}

	// Test pipelined and out-of-order replies
	void testPipelining() {

		/*
		[C] a001 SELECT "INBOX"
		[C] a002 UID FETCH 42 (INTERNALDATE)
		[C] a003 UID FETCH 43 (INTERNALDATE)
		[S] * NO Error for a001
		[S] a001 NO Access denied
		[S] * NO Error for a003
		[S] a003 BAD No mailbox selected
		[S] * NO Error for a002
		[S] a002 BAD No mailbox selected
		*/

		vmime::shared_ptr <testSocket> socket = vmime::make_shared <testSocket>();
		vmime::shared_ptr <vmime::net::timeoutHandler> toh = vmime::make_shared <testTimeoutHandler>();

		vmime::net::imap::IMAPTag tag1;  // a001
		vmime::net::imap::IMAPTag tag2(tag1);  // a002
		++tag2;
		vmime::net::imap::IMAPTag tag3(tag2);  // a003
		++tag3;

		socket->localSend(
			"* NO Error for a001\r\n"
			"a001 NO Access denied\r\n"
			"* NO Error for a003\r\n"
			"a003 BAD No mailbox selected a003\r\n"
			"* NO Error for a002\r\n"
			"a002 BAD No mailbox selected a002\r\n"
		);

		vmime::shared_ptr <vmime::net::imap::IMAPParser> parser =
			vmime::make_shared <vmime::net::imap::IMAPParser>();

		parser->setSocket(socket);
		parser->setTimeoutHandler(toh);

		// Test response a001
		vmime::scoped_ptr <vmime::net::imap::IMAPParser::response> resp1(parser->readResponse(tag1, /* literalHandler */ NULL));
		VASSERT("a001 response", resp1);
		VASSERT("a001 response_done", resp1->response_done);
		VASSERT_EQ("a001 response tag", "a001", resp1->response_done->response_tagged->tag->tagString);
		VASSERT_EQ("a001 response text", "Access denied", resp1->response_done->response_tagged->resp_cond_state->resp_text->text);
		VASSERT_EQ("a001 resp_data.size()", 1, resp1->continue_req_or_response_data.size());
		VASSERT("a001 resp_data[0]", resp1->continue_req_or_response_data[0]->response_data);
		VASSERT("a001 resp_cond_state", resp1->continue_req_or_response_data[0]->response_data->resp_cond_state);
		VASSERT_EQ("a001 resp_cond_state.text", "Error for a001", resp1->continue_req_or_response_data[0]->response_data->resp_cond_state->resp_text->text);
		VASSERT_EQ("a001 resp_cond_state.status", vmime::net::imap::IMAPParser::resp_cond_state::NO, resp1->continue_req_or_response_data[0]->response_data->resp_cond_state->status);

		// Test response a002
		vmime::scoped_ptr <vmime::net::imap::IMAPParser::response> resp2(parser->readResponse(tag2, /* literalHandler */ NULL));
		VASSERT("a002 response", resp2);
		VASSERT("a002 response_done", resp2->response_done);
		VASSERT_EQ("a002 response tag", "a002", resp2->response_done->response_tagged->tag->tagString);
		VASSERT_EQ("a002 response text", "No mailbox selected a002", resp2->response_done->response_tagged->resp_cond_state->resp_text->text);
		VASSERT_EQ("a002 resp_data.size()", 1, resp2->continue_req_or_response_data.size());
		VASSERT("a002 resp_data[0]", resp2->continue_req_or_response_data[0]->response_data);
		VASSERT("a002 resp_cond_state", resp2->continue_req_or_response_data[0]->response_data->resp_cond_state);
		VASSERT_EQ("a002 resp_cond_state.text", "Error for a002", resp2->continue_req_or_response_data[0]->response_data->resp_cond_state->resp_text->text);
		VASSERT_EQ("a002 resp_cond_state.status", vmime::net::imap::IMAPParser::resp_cond_state::NO, resp2->continue_req_or_response_data[0]->response_data->resp_cond_state->status);

		// Test response a003
		vmime::scoped_ptr <vmime::net::imap::IMAPParser::response> resp3(parser->readResponse(tag3, /* literalHandler */ NULL));
		VASSERT("a003 response", resp3);
		VASSERT("a003 response_done", resp3->response_done);
		VASSERT_EQ("a003 response tag", "a003", resp3->response_done->response_tagged->tag->tagString);
		VASSERT_EQ("a003 response text", "No mailbox selected a003", resp3->response_done->response_tagged->resp_cond_state->resp_text->text);
		VASSERT_EQ("a003 resp_data.size()", 1, resp3->continue_req_or_response_data.size());
		VASSERT("a003 resp_data[0]", resp3->continue_req_or_response_data[0]->response_data);
		VASSERT("a003 resp_cond_state", resp3->continue_req_or_response_data[0]->response_data->resp_cond_state);
		VASSERT_EQ("a003 resp_cond_state.text", "Error for a003", resp3->continue_req_or_response_data[0]->response_data->resp_cond_state->resp_text->text);
		VASSERT_EQ("a003 resp_cond_state.status", vmime::net::imap::IMAPParser::resp_cond_state::NO, resp3->continue_req_or_response_data[0]->response_data->resp_cond_state->status);
	}

	// Some IMAP servers return "*" instead of "\*" in PERMANENTFLAGS
	void testStarFlagWithoutBackslash() {

		const char* resp =
			"* OK [PERMANENTFLAGS (Answered Flagged Deleted Seen Draft *)] Flags permitted.\r\n"
			"a001 OK Completed.\r\n";

		// Strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			auto toh = vmime::make_shared <testTimeoutHandler>();

			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			socket->localSend(resp);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(toh);
			parser->setStrict(true);

			VASSERT_THROW("strict mode", parser->readResponse(*tag), vmime::exceptions::invalid_response);
		}

		// Non-strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			auto toh = vmime::make_shared <testTimeoutHandler>();

			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			socket->localSend(resp);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(toh);
			parser->setStrict(false);

			VASSERT_NO_THROW("non-strict mode", std::unique_ptr <vmime::net::imap::IMAPParser::response>(parser->readResponse(*tag)));
		}
	}

	// Some broken IMAP servers return unquoted strings for mailbox names
	void testUnquotedMailboxName() {

		const char* respText =
			R"END(* LIST (\HasNoChildren \UnMarked) "/" [Gmail]/Starred)END"
			"\r\n"
			R"END(a001 OK Completed.)END"
			"\r\n";

		// Strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			auto toh = vmime::make_shared <testTimeoutHandler>();

			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			socket->localSend(respText);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(toh);
			parser->setStrict(true);

			VASSERT_THROW("strict mode", parser->readResponse(*tag), vmime::exceptions::invalid_response);
		}

		// Non-strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			auto toh = vmime::make_shared <testTimeoutHandler>();

			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			socket->localSend(respText);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(toh);
			parser->setStrict(false);

			std::unique_ptr <vmime::net::imap::IMAPParser::response> resp;

			VASSERT_NO_THROW("non-strict mode", resp.reset(parser->readResponse(*tag)));

			VASSERT_EQ("resp size", 1, resp->continue_req_or_response_data.size());
			VASSERT("resp data", resp->continue_req_or_response_data[0]->response_data);
			VASSERT("mbox data", resp->continue_req_or_response_data[0]->response_data->mailbox_data);
			VASSERT("mbox list", resp->continue_req_or_response_data[0]->response_data->mailbox_data->mailbox_list);
			VASSERT("mbox", resp->continue_req_or_response_data[0]->response_data->mailbox_data->mailbox_list->mailbox);
			VASSERT_EQ("mbox name", "[Gmail]/Starred", resp->continue_req_or_response_data[0]->response_data->mailbox_data->mailbox_list->mailbox->name);
		}
	}

	// Some broken IMAP servers return non-ASCII chars in astring.
	// Server returns UTF-8 instead of modified UTF-7.
	void testInvalidCharsInAstring() {

		const char* respText =
			R"END(* STATUS Segregator/Społeczności (MESSAGES 3 UIDNEXT 4 UIDVALIDITY 1519867193 UNSEEN 0))END"
			"\r\n"
			R"END(a001 OK Completed.)END"
			"\r\n";

		// Strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			auto toh = vmime::make_shared <testTimeoutHandler>();

			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			socket->localSend(respText);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(toh);
			parser->setStrict(true);

			VASSERT_THROW("strict mode", parser->readResponse(*tag), vmime::exceptions::invalid_response);
		}

		// Non-strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			auto toh = vmime::make_shared <testTimeoutHandler>();

			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			socket->localSend(respText);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(toh);
			parser->setStrict(false);

			std::unique_ptr <vmime::net::imap::IMAPParser::response> resp;

			VASSERT_NO_THROW("non-strict mode", resp.reset(parser->readResponse(*tag)));

			VASSERT_EQ("resp size", 1, resp->continue_req_or_response_data.size());
			VASSERT("resp data", resp->continue_req_or_response_data[0]->response_data);
			VASSERT("mbox data", resp->continue_req_or_response_data[0]->response_data->mailbox_data);
			VASSERT("mbox", resp->continue_req_or_response_data[0]->response_data->mailbox_data->mailbox);
			VASSERT_EQ("mbox name", "Segregator/Społeczności", resp->continue_req_or_response_data[0]->response_data->mailbox_data->mailbox->name);
		}
	}

	// Some broken IMAP servers (eg. AOL) put a space before the final CRLF on the line.
	// This causes a specific issue with IMAP SEARCH command response.
	void testExtraSpaceInSEARCHResponse() {

		const char* respText =
			R"END(* SEARCH 1 2 3 4 )END"  // note the space just before the CRLF sequence
			"\r\n"
			R"END(a001 OK Completed.)END"
			"\r\n";

		// Strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			auto toh = vmime::make_shared <testTimeoutHandler>();

			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			socket->localSend(respText);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(toh);
			parser->setStrict(true);

			VASSERT_THROW("strict mode", parser->readResponse(*tag), vmime::exceptions::invalid_response);
		}

		// Non-strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			auto toh = vmime::make_shared <testTimeoutHandler>();

			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			socket->localSend(respText);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(toh);
			parser->setStrict(false);

			std::unique_ptr <vmime::net::imap::IMAPParser::response> resp;

			VASSERT_NO_THROW("non-strict mode", resp.reset(parser->readResponse(*tag)));

			VASSERT_EQ("resp size", 1, resp->continue_req_or_response_data.size());
			VASSERT("resp data", resp->continue_req_or_response_data[0]->response_data);
			VASSERT("mbox data", resp->continue_req_or_response_data[0]->response_data->mailbox_data);
			VASSERT_EQ("mbox search type", vmime::net::imap::IMAPParser::mailbox_data::SEARCH, resp->continue_req_or_response_data[0]->response_data->mailbox_data->type);
			VASSERT_EQ("mbox search size", 4, resp->continue_req_or_response_data[0]->response_data->mailbox_data->search_nz_number_list.size());
			VASSERT_EQ("mbox search 1", 1, resp->continue_req_or_response_data[0]->response_data->mailbox_data->search_nz_number_list[0]->value);
			VASSERT_EQ("mbox search 2", 2, resp->continue_req_or_response_data[0]->response_data->mailbox_data->search_nz_number_list[1]->value);
			VASSERT_EQ("mbox search 3", 3, resp->continue_req_or_response_data[0]->response_data->mailbox_data->search_nz_number_list[2]->value);
			VASSERT_EQ("mbox search 4", 4, resp->continue_req_or_response_data[0]->response_data->mailbox_data->search_nz_number_list[3]->value);
		}
	}


	// Some IMAP servers send raw 8-bit (eg. UTF-8) characters in quoted strings,
	// for example in ENVELOPE subject (issue #317)
	void test8BitCharsInQuotedString() {

		const char* respText =
			"* 5882 FETCH (FLAGS (\\Seen) UID 24371 ENVELOPE (\"Mon, 02 Dec 2024 11:11:51 +0000\" "
			"\"Kun For Deg! F\xc3\xa5 Et GRATIS Bil N\xc3\xb8" "dssett Fra NAF!\" "
			"((\"=?UTF-8?Q?Eksklusiv=20NAF?=\" NIL \"marketing\" \"mail.iex.nl\")) "
			"((\"=?UTF-8?Q?Eksklusiv=20NAF?=\" NIL \"marketing\" \"mail.iex.nl\")) "
			"((\"=?UTF-8?Q?Eksklusiv=20NAF?=\" NIL \"marketing\" \"mail.iex.nl\")) "
			"((NIL NIL \"xxxxxxx\" \"online.no\")) NIL NIL NIL "
			"\"<202412021111.4B2BBp0G115507@mail119c60.megamailservers.eu>\"))\r\n"
			"a001 OK FETCH complete\r\n";

		// Strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			auto toh = vmime::make_shared <testTimeoutHandler>();

			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			socket->localSend(respText);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(toh);
			parser->setStrict(true);

			VASSERT_THROW("strict mode", parser->readResponse(*tag), vmime::exceptions::invalid_response);
		}

		// Non-strict mode
		{
			auto socket = vmime::make_shared <testSocket>();
			auto toh = vmime::make_shared <testTimeoutHandler>();

			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			socket->localSend(respText);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(toh);
			parser->setStrict(false);

			std::unique_ptr <vmime::net::imap::IMAPParser::response> resp;

			VASSERT_NO_THROW("non-strict mode", resp.reset(parser->readResponse(*tag)));

			VASSERT_EQ("resp size", 1, resp->continue_req_or_response_data.size());
			VASSERT("resp data", resp->continue_req_or_response_data[0]->response_data);
			VASSERT("msg data", resp->continue_req_or_response_data[0]->response_data->message_data);

			const auto& items = resp->continue_req_or_response_data[0]->response_data->message_data->msg_att->items;

			VASSERT_EQ("items size", 3, items.size());
			VASSERT("envelope", items[2]->envelope);
			VASSERT_EQ(
				"subject",
				"Kun For Deg! F\xc3\xa5 Et GRATIS Bil N\xc3\xb8" "dssett Fra NAF!",
				items[2]->envelope->env_subject->value
			);
		}
	}

	// ID extension (RFC 2971)
	void testIDResponse() {

		const char* respText =
			"* ID (\"name\" \"Cyrus\" \"version\" \"1.5\" \"os\" \"sunos\" "
			"\"os-version\" \"5.5\" \"support-url\" \"mailto:cyrus-bugs+@andrew.cmu.edu\" "
			"\"vendor\" NIL)\r\n"
			"a001 OK ID completed\r\n";

		auto socket = vmime::make_shared <testSocket>();
		auto toh = vmime::make_shared <testTimeoutHandler>();

		auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

		socket->localSend(respText);

		auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();

		parser->setSocket(socket);
		parser->setTimeoutHandler(toh);
		parser->setStrict(true);

		std::unique_ptr <vmime::net::imap::IMAPParser::response> resp;

		VASSERT_NO_THROW("parse", resp.reset(parser->readResponse(*tag)));

		VASSERT_EQ("resp size", 1, resp->continue_req_or_response_data.size());
		VASSERT("resp data", resp->continue_req_or_response_data[0]->response_data);
		VASSERT("id response", resp->continue_req_or_response_data[0]->response_data->id_response);

		const auto& params = resp->continue_req_or_response_data[0]->response_data->id_response->params;

		VASSERT_EQ("params size", 6, params.size());
		VASSERT_EQ("field 1", "name", params[0]->field->value);
		VASSERT_EQ("value 1", "Cyrus", params[0]->value->value);
		VASSERT_EQ("field 5", "support-url", params[4]->field->value);
		VASSERT_EQ("value 5", "mailto:cyrus-bugs+@andrew.cmu.edu", params[4]->value->value);
		VASSERT_EQ("field 6", "vendor", params[5]->field->value);
		VASSERT_TRUE("value 6", params[5]->value->isNIL);
	}

	void testIDResponse_NIL() {

		const char* respTexts[] = {
			"* ID NIL\r\na001 OK ID completed\r\n",
			"* ID ()\r\na001 OK ID completed\r\n"
		};

		for (const char* respText : respTexts) {

			auto socket = vmime::make_shared <testSocket>();
			auto toh = vmime::make_shared <testTimeoutHandler>();

			auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

			socket->localSend(respText);

			auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();

			parser->setSocket(socket);
			parser->setTimeoutHandler(toh);
			parser->setStrict(true);

			std::unique_ptr <vmime::net::imap::IMAPParser::response> resp;

			VASSERT_NO_THROW("parse", resp.reset(parser->readResponse(*tag)));

			VASSERT_EQ("resp size", 1, resp->continue_req_or_response_data.size());
			VASSERT("resp data", resp->continue_req_or_response_data[0]->response_data);
			VASSERT("id response", resp->continue_req_or_response_data[0]->response_data->id_response);
			VASSERT_EQ("params size", 0, resp->continue_req_or_response_data[0]->response_data->id_response->params.size());
		}
	}

	// Keywords must be compared with the classic locale: in a Turkish
	// locale, the lower case of "I" (eg. in "CAPABILITY") is not "i"
	void testKeywords_TurkishLocale() {

		turkishCaseLocale loc;

		const char* respText =
			"* CAPABILITY IMAP4rev1 IDLE\r\n"
			"a001 OK [UIDVALIDITY 42] Done\r\n";

		auto socket = vmime::make_shared <testSocket>();
		auto toh = vmime::make_shared <testTimeoutHandler>();

		auto tag = vmime::make_shared <vmime::net::imap::IMAPTag>();

		socket->localSend(respText);

		auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();

		parser->setSocket(socket);
		parser->setTimeoutHandler(toh);
		parser->setStrict(true);

		std::unique_ptr <vmime::net::imap::IMAPParser::response> resp;

		VASSERT_NO_THROW("parse", resp.reset(parser->readResponse(*tag)));

		VASSERT_EQ("resp size", 1, resp->continue_req_or_response_data.size());
		VASSERT("resp data", resp->continue_req_or_response_data[0]->response_data);
		VASSERT("capability data", resp->continue_req_or_response_data[0]->response_data->capability_data);
		VASSERT_EQ(
			"capabilities",
			2,
			resp->continue_req_or_response_data[0]->response_data->capability_data->capabilities.size()
		);

		const auto* code = resp->response_done->response_tagged->resp_cond_state->resp_text->resp_text_code.get();

		VASSERT("resp text code", code);
		VASSERT_EQ("UIDVALIDITY", vmime::net::imap::IMAPParser::resp_text_code::UIDVALIDITY, code->type);
		VASSERT_EQ("UIDVALIDITY value", 42, code->nz_number->value);
	}

	// Used for IDLE: each element of a response is read separately
	void testReadResponseElement() {

		const char* respText =
			"+ idling\r\n"
			"* 4 EXISTS\r\n"
			"a001 OK IDLE terminated\r\n";

		auto socket = vmime::make_shared <testSocket>();
		auto toh = vmime::make_shared <testTimeoutHandler>();

		socket->localSend(respText);

		auto parser = vmime::make_shared <vmime::net::imap::IMAPParser>();

		parser->setSocket(socket);
		parser->setTimeoutHandler(toh);

		std::unique_ptr <vmime::net::imap::IMAPParser::response> resp;

		// Continuation request
		VASSERT("wait 1", parser->waitForLine(10));
		VASSERT_NO_THROW("parse 1", resp.reset(parser->readResponseElement()));
		VASSERT_EQ("size 1", 1, resp->continue_req_or_response_data.size());
		VASSERT("continue req", resp->continue_req_or_response_data[0]->continue_req);
		VASSERT("done 1", !resp->response_done);

		// Untagged response
		VASSERT("wait 2", parser->waitForLine(10));
		VASSERT_NO_THROW("parse 2", resp.reset(parser->readResponseElement()));
		VASSERT_EQ("size 2", 1, resp->continue_req_or_response_data.size());
		VASSERT("resp data", resp->continue_req_or_response_data[0]->response_data);
		VASSERT("mailbox data", resp->continue_req_or_response_data[0]->response_data->mailbox_data);
		VASSERT("done 2", !resp->response_done);

		// Tagged response
		VASSERT("wait 3", parser->waitForLine(10));
		VASSERT_NO_THROW("parse 3", resp.reset(parser->readResponseElement()));
		VASSERT_EQ("size 3", 0, resp->continue_req_or_response_data.size());
		VASSERT("done 3", resp->response_done);
		VASSERT("tagged", resp->response_done->response_tagged);
		VASSERT_EQ(
			"status",
			vmime::net::imap::IMAPParser::resp_cond_state::OK,
			resp->response_done->response_tagged->resp_cond_state->status
		);

		// No more data
		VASSERT("wait 4", !parser->waitForLine(10));

		// Incomplete line
		socket->localSend("* 5 EXI");
		VASSERT("wait 5", !parser->waitForLine(10));

		socket->localSend("STS\r\n");
		VASSERT("wait 6", parser->waitForLine(10));

		// Invalid response
		socket->localSend("* FOO BAR\r\n");

		VASSERT_NO_THROW("parse 6", resp.reset(parser->readResponseElement()));
		VASSERT_THROW("parse 7", parser->readResponseElement(), vmime::exceptions::invalid_response);
	}

VMIME_TEST_SUITE_END
