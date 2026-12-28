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

#include "vmime/config.hpp"


#if VMIME_HAVE_MESSAGING_FEATURES && VMIME_HAVE_MESSAGING_PROTO_SMTP


#include "vmime/net/smtp/SMTPTransport.hpp"
#include "vmime/net/smtp/SMTPResponse.hpp"
#include "vmime/net/smtp/SMTPCommand.hpp"
#include "vmime/net/smtp/SMTPCommandSet.hpp"
#include "vmime/net/smtp/SMTPChunkingOutputStreamAdapter.hpp"
#include "vmime/net/smtp/SMTPExceptions.hpp"
#include "vmime/net/smtp/SMTPSendOptions.hpp"

#include "vmime/emptyContentHandler.hpp"
#include "vmime/exception.hpp"
#include "vmime/mailboxList.hpp"
#include "vmime/message.hpp"
#include "vmime/stringContentHandler.hpp"

#include "vmime/utility/filteredStream.hpp"
#include "vmime/utility/idna.hpp"
#include "vmime/utility/stringUtils.hpp"
#include "vmime/utility/outputStreamSocketAdapter.hpp"
#include "vmime/utility/outputStreamStringAdapter.hpp"
#include "vmime/utility/streamUtils.hpp"
#include "vmime/utility/details/bufferedOutputStream.hpp"
#include "vmime/utility/details/progressOutputStream.hpp"


namespace vmime {
namespace net {
namespace smtp {


namespace {

	/** An output stream which tells the type of the data written to it,
	  * without writing it anywhere.
	  *
	  * The data is 8-bit if it contains octets greater than 127, and binary
	  * if it contains NUL, or lines longer than 998 octets, which are not
	  * allowed in 7-bit and 8-bit data (RFC 2045, sections 2.7 and 2.8).
	  * CR and LF alone are counted as line endings, as they are converted
	  * to CRLF in 7-bit and 8-bit data.
	  */
	class dataScanner : public utility::outputStream {

	public:

		dataScanner()
			: m_lineLength(0),
			  m_8bit(false),
			  m_binary(false) {

		}

		/** Return whether the data written so far contains 8-bit data.
		  *
		  * @return true if an octet greater than 127 has been written
		  */
		bool has8bitData() const {

			return m_8bit;
		}

		/** Return whether the data written so far contains binary data.
		  *
		  * @return true if a NUL, or a line longer than 998 octets, has
		  * been written
		  */
		bool hasBinaryData() const {

			return m_binary;
		}

		void flush() {

		}

	protected:

		void writeImpl(const byte_t* const data, const size_t count) {

			for (size_t i = 0 ; i < count ; ++i) {

				const byte_t c = data[i];

				if (c == '\r' || c == '\n') {

					m_lineLength = 0;
					continue;
				}

				++m_lineLength;

				if (c == 0 || m_lineLength > 998) {
					m_binary = true;
				} else if (c >= 0x80) {
					m_8bit = true;
				}
			}
		}

	private:

		size_t m_lineLength;
		bool m_8bit;
		bool m_binary;
	};


	/** A filtered output stream which only lets through the message data
	  * allowed by the type declared in the MAIL command: 8-bit data must be
	  * declared with BODY=8BITMIME (RFC 6152, section 3), and binary data
	  * with BODY=BINARYMIME (RFC 3030, section 3). See dataScanner for what
	  * 8-bit and binary data are.
	  *
	  * The data is checked before it is written: if a block of data contains
	  * data which has not been declared, an exception is thrown, and nothing
	  * of this block is written to the next stream, so that the transfer can
	  * be cancelled before any undeclared data is sent (with BDAT).
	  *
	  * The exception tells whether the message can be sent again, declared
	  * with the right type: if the server does not support the extension
	  * needed, the message cannot be sent at all.
	  */
	class dataCheckingOutputStream : public utility::outputStream {

	public:

		/** Construct a new filter for the specified output stream.
		  *
		  * @param os stream into which write the checked data
		  * @param bodyType type with which the message data has been
		  * declared in the MAIL command
		  * @param has8bitMIME true if the server supports 8BITMIME
		  * @param hasBinaryMIME true if BINARYMIME can be used (the server
		  * supports it, and CHUNKING can be used)
		  */
		dataCheckingOutputStream(
			utility::outputStream& os,
			const SMTPCommand::BodyType bodyType,
			const bool has8bitMIME,
			const bool hasBinaryMIME
		)
			: m_os(os),
			  m_bodyType(bodyType),
			  m_has8bitMIME(has8bitMIME),
			  m_hasBinaryMIME(hasBinaryMIME) {

		}

		void flush() {

			m_os.flush();
		}

	protected:

		/** Check a block of data, then write it to the next stream.
		  *
		  * @throw SMTPUndeclaredBinaryDataException if the data contains
		  * binary data, which has not been declared, but can be sent
		  * @throw SMTPBINARYMIMEExtensionNotSupportedException if the data
		  * contains binary data, which cannot be sent
		  * @throw SMTPUndeclared8bitDataException if the data contains 8-bit
		  * data, which has not been declared, but can be sent
		  * @throw SMTP8BITMIMEExtensionNotSupportedException if the data
		  * contains 8-bit data, which cannot be sent
		  */
		void writeImpl(const byte_t* const data, const size_t count) {

			m_scanner.write(data, count);

			// The message can be sent again with the right type, if the
			// server supports it (binary data includes 8-bit data)
			if (m_scanner.hasBinaryData() && m_bodyType != SMTPCommand::BODY_BINARYMIME) {

				if (m_hasBinaryMIME) {
					throw SMTPUndeclaredBinaryDataException();
				} else {
					throw SMTPBINARYMIMEExtensionNotSupportedException();
				}

			} else if (m_scanner.has8bitData() && m_bodyType == SMTPCommand::BODY_7BIT) {

				if (m_has8bitMIME) {
					throw SMTPUndeclared8bitDataException();
				} else {
					throw SMTP8BITMIMEExtensionNotSupportedException();
				}
			}

			m_os.write(data, count);
		}

	private:

		utility::outputStream& m_os;
		const SMTPCommand::BodyType m_bodyType;
		const bool m_has8bitMIME;
		const bool m_hasBinaryMIME;

		dataScanner m_scanner;
	};


	/** A part of a message which has no sub-parts.
	  */
	struct leafPart {

		shared_ptr <bodyPart> part;

		// Parts which contain it, from the root part of the message
		std::vector <shared_ptr <bodyPart> > ancestors;

		// Whether it is within a multipart/signed part: its contents and its
		// MIME header fields are signed, so it must not be modified (RFC 1847,
		// section 2.1)
		bool isSigned;
	};


	void getLeafParts(
		const shared_ptr <bodyPart>& part,
		std::vector <leafPart>& leaves,
		std::vector <shared_ptr <bodyPart> >& ancestors,
		const bool isSigned
	) {

		const shared_ptr <body> bdy = part->getBody();

		if (bdy->getPartCount() == 0) {

			leafPart leaf;
			leaf.part = part;
			leaf.ancestors = ancestors;
			leaf.isSigned = isSigned;

			leaves.push_back(leaf);

		} else {

			const bool isSignedPart =
				isSigned || bdy->getContentType() == mediaType(mediaTypes::MULTIPART, "signed");

			ancestors.push_back(part);

			for (size_t i = 0 ; i < bdy->getPartCount() ; ++i) {
				getLeafParts(bdy->getPartAt(i), leaves, ancestors, isSignedPart);
			}

			ancestors.pop_back();
		}
	}


	// Get the parts of a message which have no sub-parts, in the order in
	// which they are generated
	std::vector <leafPart> getLeafParts(const shared_ptr <bodyPart>& part) {

		std::vector <leafPart> leaves;
		std::vector <shared_ptr <bodyPart> > ancestors;

		getLeafParts(part, leaves, ancestors, /* isSigned */ false);

		return leaves;
	}


	// Generate the header of a part, and the headers of its sub-parts
	void generateHeaders(const bodyPart& part, const generationContext& ctx, utility::outputStream& os) {

		part.getHeader()->generate(ctx, os);

		const shared_ptr <const body> bdy = part.getBody();

		for (size_t i = 0 ; i < bdy->getPartCount() ; ++i) {
			generateHeaders(*bdy->getPartAt(i), ctx, os);
		}
	}


	// Size of a message to declare in the MAIL command, or 0 if it is not
	// known. It should usually be larger than the actual size, if it is not
	// equal to it (RFC 1870, section 6), wich cannot be known for contents
	// which can only be read once, and whose length is not known (0): then,
	// no size is declared, which RFC 1870 allows (section 7)
	size_t getMessageSize(const shared_ptr <vmime::message>& msg, const generationContext& ctx) {

		for (const leafPart& leaf : getLeafParts(msg)) {

			const shared_ptr <const contentHandler> contents = leaf.part->getBody()->getContents();

			if (!contents->isBuffered() && contents->getLength() == 0) {
				return 0;
			}
		}

		return msg->getGeneratedSize(ctx);
	}


	// Rank of an identity encoding by the data it allows (RFC 2045, sections
	// 2.7 to 2.9 and 6.2): 0 for 7bit (lines of at most 998 bytes, separated
	// by CRLF, without bytes greater than 127 nor NUL), 1 for 8bit (bytes
	// greater than 127 allowed), 2 for binary (any sequence of bytes), or -1
	// for another encoding. A multipart declared with a lower rank than one
	// of its parts declares data which it does not contain (RFC 2045,
	// section 6.4), so it is declared again with the rank of this part
	int getIdentityRank(const encoding& enc) {

		if (enc == encoding(encodingTypes::SEVEN_BIT)) {
			return 0;
		} else if (enc == encoding(encodingTypes::EIGHT_BIT)) {
			return 1;
		} else if (enc == encoding(encodingTypes::BINARY)) {
			return 2;
		}

		return -1;
	}

}


SMTPTransport::SMTPTransport(
	const shared_ptr <session>& sess,
	const shared_ptr <security::authenticator>& auth,
	const bool secured
)
	: transport(sess, getInfosInstance(), auth),
	  m_isSMTPS(secured),
	  m_needReset(false) {

}


SMTPTransport::~SMTPTransport() {

	try {

		if (isConnected()) {
			disconnect();
		}

	} catch (...) {

		// Don't throw in destructor
	}
}


string SMTPTransport::getProtocolName() const {

	return "smtp";
}


bool SMTPTransport::isSMTPS() const {

	return m_isSMTPS;
}


void SMTPTransport::connect() {

	if (isConnected()) {
		throw exceptions::already_connected();
	}

	m_connection = make_shared <SMTPConnection>(
		dynamicCast <SMTPTransport>(shared_from_this()), getAuthenticator()
	);

	// No transaction has been started on this connection: there is nothing
	// to reset before the first message, even if a message has been sent on
	// a previous connection
	m_needReset = false;

	m_connection->connect();
}


bool SMTPTransport::isConnected() const {

	return m_connection && m_connection->isConnected();
}


bool SMTPTransport::isSecuredConnection() const {

	if (!m_connection) {
		return false;
	}

	return m_connection->isSecuredConnection();
}


shared_ptr <connectionInfos> SMTPTransport::getConnectionInfos() const {

	if (!m_connection) {
		return null;
	}

	return m_connection->getConnectionInfos();
}


shared_ptr <SMTPConnection> SMTPTransport::getConnection() {

	return m_connection;
}


void SMTPTransport::disconnect() {

	// Connection may have been lost (eg. after a network error):
	// this is not an error, but it still needs to be cleaned up
	const bool wasConnected = !!m_connection;

	if (m_connection) {

		if (m_connection->isConnected()) {
			m_connection->disconnect();
		}

		m_connection = null;
	}

	if (!wasConnected) {
		throw exceptions::not_connected();
	}
}


void SMTPTransport::noop() {

	if (!isConnected()) {
		throw exceptions::not_connected();
	}

	m_connection->sendRequest(SMTPCommand::NOOP());

	shared_ptr <SMTPResponse> resp = m_connection->readResponse();

	if (resp->getCode() != 250) {
		throw SMTPCommandError("NOOP", resp->getText(), resp->getCode(), resp->getEnhancedCode());
	}
}


// static
bool SMTPTransport::mailboxNeedsUTF8(const mailbox& mb) {

	// A non-ASCII local part needs SMTPUTF8, but the domain part can be
	// written as IDNA A-labels, which are not "internationalized" (RFC 6531,
	// section 3.2), unless it is not a valid internationalized domain name
	// or IDNA is not supported. The display name is written as RFC 2047
	// encoded-words.
	const emailAddress& email = mb.getEmail();
	string asciiDomain;

	return !utility::stringUtils::is7bit(email.getLocalName().getBuffer()) ||
	       !utility::idna::toASCII(email.getDomainName().getConvertedText(vmime::charsets::UTF_8), asciiDomain);
}


// static
bool SMTPTransport::componentNeedsUTF8(component& comp) {

	if (const mailbox* mb = dynamic_cast <const mailbox*>(&comp)) {
		return mailboxNeedsUTF8(*mb);
	}

	for (const auto& child : comp.getChildComponents()) {

		if (componentNeedsUTF8(*child)) {
			return true;
		}
	}

	return false;
}


bool SMTPTransport::needSMTPUTF8(
	const mailbox& expeditor,
	const mailboxList& recipients,
	const mailbox& sender,
	const shared_ptr <vmime::message>& msg,
	const sendOptions& options
) const {

	auto opts = dynamic_cast <const SMTPSendOptions*>(&options);

	// The caller may tell that the message has UTF-8 header fields, which
	// VMime cannot know when it sends raw message data
	bool need = (opts && opts->isInternationalizedMessage()) ||
		mailboxNeedsUTF8(sender.isEmpty() ? expeditor : sender);

	for (size_t i = 0 ; !need && i < recipients.getMailboxCount() ; ++i) {
		need = mailboxNeedsUTF8(*recipients.getMailboxAt(i));
	}

	// Addresses in the header fields of the message, at any level within
	// its MIME structure (RFC 6531, sections 3.2 and 3.6)
	if (!need && msg) {
		need = componentNeedsUTF8(*msg);
	}

	// Other header fields which contain 8-bit data, even when they are
	// generated without Internationalized Email support (eg. a Message-ID,
	// or a Received field of a message received with SMTPUTF8): the message
	// is an internationalized message (RFC 6531, sections 3.4 and 3.6)
	if (!need && msg) {

		generationContext ctx(generationContext::getDefaultContext());
		ctx.setInternationalizedEmailSupport(false);

		dataScanner scanner;
		generateHeaders(*msg, ctx, scanner);

		need = scanner.has8bitData();
	}

	// An internationalized message must not be sent to a server which
	// does not support SMTPUTF8 (RFC 6531, section 3.5). A server which
	// supports it must also announce 8BITMIME (RFC 6531, section 3.1),
	// without which 8-bit data must not be sent (RFC 6152, section 3)
	if (need && (!m_connection->hasExtension("SMTPUTF8") ||
	             !m_connection->hasExtension("8BITMIME"))) {

		throw SMTPUTF8ExtensionNotSupportedException();
	}

	return need;
}


SMTPCommand::BodyType SMTPTransport::getBodyType(
	const bool utf8,
	const bool has8bitData,
	const bool hasBinaryData,
	const sendOptions& options
) {

	auto opts = dynamic_cast <const SMTPSendOptions*>(&options);

	// Binary data must not be sent to a server which does not support
	// BINARYMIME, which can only be used with CHUNKING (RFC 3030, section 3)
	if (hasBinaryData || (opts && opts->isBinaryMessage())) {

		if (!canUseBinaryMIME()) {
			throw SMTPBINARYMIMEExtensionNotSupportedException();
		}

		return SMTPCommand::BODY_BINARYMIME;
	}

	// UTF-8 header fields are 8-bit data, and a server which supports
	// SMTPUTF8 also supports 8BITMIME (see needSMTPUTF8())
	if (utf8) {
		return SMTPCommand::BODY_8BITMIME;
	}

	// 8-bit data must not be sent to a server which does not support
	// 8BITMIME (RFC 6152, section 3)
	if (has8bitData || (opts && opts->is8bitMessage())) {

		if (!m_connection->hasExtension("8BITMIME")) {
			throw SMTP8BITMIMEExtensionNotSupportedException();
		}

		return SMTPCommand::BODY_8BITMIME;
	}

	return SMTPCommand::BODY_7BIT;
}


shared_ptr <vmime::message> SMTPTransport::prepareMessage(
	const shared_ptr <vmime::message>& msg,
	const sendOptions& options,
	bool& has8bitData,
	bool& hasBinaryData
) {

	auto opts = dynamic_cast <const SMTPSendOptions*>(&options);

	has8bitData = false;
	hasBinaryData = false;

	const std::vector <leafPart> leaves = getLeafParts(msg);

	// Contents which can only be read once, and have already been read (eg.
	// when the message was sent before), would be sent as empty parts
	for (const leafPart& leaf : leaves) {

		if (leaf.part->getBody()->getContents()->isConsumed()) {
			throw exceptions::illegal_state("contents can only be read once, and have already been read");
		}
	}

	// The message is declared as binary: it is sent as is
	if (opts && opts->isBinaryMessage()) {
		return msg;
	}

	const bool convert = !opts || opts->getConvertParts();
	const bool is8bitMessage = opts && opts->is8bitMessage();
	const bool binaryMIME = canUseBinaryMIME();
	const bool eightBitMIME = m_connection->hasExtension("8BITMIME");

	// Data which is not as declared, and is sent as is: the message must be
	// declared accordingly (see SMTPSendOptions), and the server support it
	auto checkUndeclaredData = [&](const dataScanner& scanner) {

		if (scanner.hasBinaryData()) {

			if (binaryMIME) {
				throw SMTPUndeclaredBinaryDataException();
			} else {
				throw SMTPBINARYMIMEExtensionNotSupportedException();
			}

		} else if (scanner.has8bitData()) {

			if (!eightBitMIME) {
				throw SMTP8BITMIMEExtensionNotSupportedException();
			} else if (!is8bitMessage) {
				throw SMTPUndeclared8bitDataException();
			}

			has8bitData = true;
		}
	};

	// Changes to make to the parts: new encoding, and new contents
	std::vector <string> encodings(leaves.size());
	std::vector <shared_ptr <const contentHandler> > contents(leaves.size());
	bool modified = false;

	for (size_t i = 0 ; i < leaves.size() ; ++i) {

		const body& bdy = *leaves[i].part->getBody();
		const shared_ptr <const contentHandler> cts = bdy.getContents();
		const mediaType type = bdy.getContentType();
		const encoding enc = bdy.getEncoding();

		// A message or a multipart cannot be encoded (RFC 2046, section 5.2.1,
		// and RFC 2045, section 6.4)
		const bool encodable =
			type.getType() != mediaTypes::MESSAGE && type.getType() != mediaTypes::MULTIPART;

		// Data is converted to 7-bit data in Quoted-Printable for text, whose
		// CR and LF are line endings, and in Base64 otherwise
		const string sevenBitEncoding = (type.getType() == mediaTypes::TEXT)
			? encodingTypes::QUOTED_PRINTABLE : encodingTypes::BASE64;

		// Signed parts must not be modified (RFC 1847, section 2.1)
		const bool canConvert = convert && !leaves[i].isSigned;

		const bool identity =
			enc == encoding(encodingTypes::SEVEN_BIT) || enc == encoding(encodingTypes::EIGHT_BIT);

		if (enc == encoding(encodingTypes::BINARY)) {

			// Binary data is sent as is with BINARYMIME, or otherwise
			// encoded in Base64, which keeps it as is (RFC 3030, section 3)
			if (binaryMIME) {

				hasBinaryData = true;

			} else if (canConvert && encodable) {

				encodings[i] = encodingTypes::BASE64;
				modified = true;

			} else {

				throw SMTPBINARYMIMEExtensionNotSupportedException();
			}

		} else if (enc == encoding(encodingTypes::EIGHT_BIT) && !eightBitMIME) {

			// 8-bit data must not be sent to a server which does not support
			// 8BITMIME, but it can be converted to 7-bit data (RFC 6152,
			// section 3)
			if (!canConvert || !encodable) {
				throw SMTP8BITMIMEExtensionNotSupportedException();
			}

			encodings[i] = sevenBitEncoding;
			modified = true;

		} else if (identity && !cts->isBuffered()) {

			// Contents which can only be read once are not read before they
			// are sent: they may contain 8-bit data, so the message is
			// declared as 8-bit (RFC 6152, section 3), or they are converted
			// to 7-bit data; otherwise, they are checked while they are sent
			if (eightBitMIME) {

				has8bitData = true;

			} else if (canConvert && encodable) {

				encodings[i] = sevenBitEncoding;
				modified = true;
			}

		} else if (identity) {

			// As generated: the decoded contents, copied as is
			dataScanner scanner;
			cts->extract(scanner);

			if (scanner.hasBinaryData()) {

				// Data declared as 7bit or 8bit, which is not (NUL, or lines
				// longer than 998 bytes: RFC 2045, sections 2.7 and 2.8); a
				// part which cannot be encoded is declared as binary
				if (!canConvert) {

					checkUndeclaredData(scanner);

				} else if (encodable) {

					encodings[i] = sevenBitEncoding;
					modified = true;

				} else if (binaryMIME) {

					encodings[i] = encodingTypes::BINARY;
					modified = true;
					hasBinaryData = true;

				} else {

					throw SMTPBINARYMIMEExtensionNotSupportedException();
				}

			} else if (scanner.has8bitData() && enc == encoding(encodingTypes::SEVEN_BIT)) {

				// 8-bit data declared as 7bit, as sent by some old mailers: it
				// is declared as 8bit (RFC 2045, section 6.2), except in a
				// message/partial or message/external-body part, which must be
				// 7bit (RFC 2046, sections 5.2.2 and 5.2.3); without 8BITMIME,
				// it is converted to 7-bit data
				const bool canRelabel =
					type != mediaType(mediaTypes::MESSAGE, mediaTypes::MESSAGE_PARTIAL) &&
					type != mediaType(mediaTypes::MESSAGE, mediaTypes::MESSAGE_EXTERNAL_BODY);

				if (canConvert && eightBitMIME && canRelabel) {

					encodings[i] = encodingTypes::EIGHT_BIT;
					modified = true;
					has8bitData = true;

				} else if (canConvert && !eightBitMIME && encodable) {

					encodings[i] = sevenBitEncoding;
					modified = true;

				} else {

					checkUndeclaredData(scanner);
				}

			} else if (scanner.has8bitData()) {

				has8bitData = true;
			}

		} else if (cts->isBuffered() && cts->getEncoding() == enc &&
		           (enc == encoding(encodingTypes::QUOTED_PRINTABLE) ||
		            enc == encoding(encodingTypes::BASE64))) {

			// Encoded data, copied as is: it must be 7-bit data (RFC 2045,
			// sections 6.7 and 6.8)
			dataScanner scanner;
			cts->extractRaw(scanner);

			if (!scanner.has8bitData() && !scanner.hasBinaryData()) {

				// Valid data

			} else if (canConvert) {

				// Invalid data: decoded, then encoded again when it is sent
				string data;
				utility::outputStreamStringAdapter os(data);

				cts->extract(os);

				contents[i] = make_shared <stringContentHandler>(std::move(data));
				modified = true;

			} else {

				checkUndeclaredData(scanner);
			}
		}
	}

	if (!modified) {
		return msg;
	}

	// Convert a copy of the message, which shares the data of its parts
	shared_ptr <vmime::message> copy = make_shared <vmime::message>();
	copy->copyFrom(*msg);

	const std::vector <leafPart> copyLeaves = getLeafParts(copy);

	for (size_t i = 0 ; i < copyLeaves.size() ; ++i) {

		const shared_ptr <body> bdy = copyLeaves[i].part->getBody();

		if (contents[i]) {
			bdy->setContents(contents[i]);
		}

		if (encodings[i].empty()) {
			continue;
		}

		const encoding enc(encodings[i]);
		bdy->setEncoding(enc);

		// The parts which contain it must not be declared with an encoding
		// which does not allow its data (see getIdentityRank())
		for (const shared_ptr <bodyPart>& ancestor : copyLeaves[i].ancestors) {

			const shared_ptr <const headerField> field =
				ancestor->getHeader()->findField(fields::CONTENT_TRANSFER_ENCODING);

			if (field) {

				const int rank = getIdentityRank(*field->getValue <encoding>());

				if (rank >= 0 && rank < getIdentityRank(enc)) {
					ancestor->getBody()->setEncoding(enc);
				}
			}
		}
	}

	return copy;
}


void SMTPTransport::checkEnvelope(
	const mailbox& expeditor,
	const mailboxList& recipients,
	const sendOptions& options
) {

	auto opts = dynamic_cast <const SMTPSendOptions*>(&options);

	// If no recipient/expeditor was found, throw an exception
	if (recipients.isEmpty()) {
		throw exceptions::no_recipient();
	} else if (expeditor.isEmpty()) {
		throw exceptions::no_expeditor();
	}

	// If DSN extension is used, ensure it is supported by the server
	if (opts && opts->getDSNAttributes() && !m_connection->hasExtension("DSN")) {
		throw SMTPDSNExtensionNotSupportedException();
	}
}


void SMTPTransport::sendEnvelope(
	const mailbox& expeditor,
	const mailboxList& recipients,
	const mailbox& sender,
	const bool utf8,
	const SMTPCommand::BodyType bodyType,
	bool sendDATACommand,
	const size_t size,
	const sendOptions& options
) {

	auto opts = dynamic_cast <const SMTPSendOptions*>(&options);

	const bool needReset = m_needReset;
	const bool hasPipelining = canUsePipelining();

	shared_ptr <SMTPResponse> resp;
	shared_ptr <SMTPCommandSet> commands = SMTPCommandSet::create(hasPipelining);

	// Emit a "RSET" command if we previously sent a message on this connection
	if (needReset) {
		commands->addCommand(SMTPCommand::RSET());
	}

	// Emit the "MAIL" command
	const bool hasSize = m_connection->hasExtension("SIZE");

	if (!sender.isEmpty()) {

		commands->addCommand(
			SMTPCommand::MAIL(
				sender, utf8, bodyType, hasSize ? size : 0,
				opts ? opts->getDSNAttributes() : nullptr
			)
		);

	} else {

		commands->addCommand(
			SMTPCommand::MAIL(
				expeditor, utf8, bodyType, hasSize ? size : 0,
				opts ? opts->getDSNAttributes() : nullptr
			)
		);
	}

	// Now, we will need to reset next time
	m_needReset = true;

	// Emit a "RCPT TO" command for each recipient
	for (size_t i = 0 ; i < recipients.getMailboxCount() ; ++i) {

		const mailbox& mbox = *recipients.getMailboxAt(i);
		commands->addCommand(
			SMTPCommand::RCPT(
				mbox, utf8,
				opts ? opts->getDSNAttributes() : nullptr
			)
		);
	}

	// Prepare sending of message data
	if (sendDATACommand) {
		commands->addCommand(SMTPCommand::DATA());
	}

	// Read response for "RSET" command
	if (needReset) {

		m_connection->sendRequest(commands);

		resp = m_connection->readResponse();

		if (resp->getCode() != 250 &&
		    resp->getCode() != 200) {   // RFC-876: << In reply to a RSET and/or a NOOP command,
		                                //             some servers reply "200" >>

			disconnect();

			throw SMTPCommandError(
				commands->getLastCommandSent()->getText(), resp->getText(),
				resp->getCode(), resp->getEnhancedCode()
			);
		}
	}

	// Read response for "MAIL" command
	m_connection->sendRequest(commands);

	if ((resp = m_connection->readResponse())->getCode() != 250) {
		throwEnvelopeError(commands, resp, sendDATACommand, /* recipientAccepted */ false);
	}

	// Read responses for "RCPT TO" commands
	for (size_t i = 0 ; i < recipients.getMailboxCount() ; ++i) {

		m_connection->sendRequest(commands);

		resp = m_connection->readResponse();
		auto code = resp->getCode();

		if (code != 250 && code != 251) {
			throwEnvelopeError(commands, resp, sendDATACommand, /* recipientAccepted */ i != 0);
		}
	}

	// Read response for "DATA" command
	if (sendDATACommand) {

		m_connection->sendRequest(commands);
		auto resp = m_connection->readResponse();
		auto code = resp->getCode();

		if (code != 354) {

			throw SMTPCommandError(
				commands->getLastCommandSent()->getText(), resp->getText(),
				code, resp->getEnhancedCode()
			);
		}
	}
}


void SMTPTransport::throwEnvelopeError(
	const shared_ptr <SMTPCommandSet>& commands,
	const shared_ptr <SMTPResponse>& resp,
	const bool sendDATACommand,
	bool recipientAccepted
) {

	const SMTPCommandError error(
		commands->getLastCommandSent()->getText(), resp->getText(),
		resp->getCode(), resp->getEnhancedCode()
	);

	// With pipelining, the next commands have already been sent: all their
	// responses must be checked (RFC 2920, section 3.1), otherwise they would
	// be taken for the responses to the commands of the next message
	try {

		while (commands->hasPendingResponses()) {

			// Nothing is sent: this only advances to the next command
			m_connection->sendRequest(commands);

			const int code = m_connection->readResponse()->getCode();

			// Response to a "RCPT TO" command
			if (!sendDATACommand || commands->hasPendingResponses()) {

				if (code == 250 || code == 251) {
					recipientAccepted = true;
				}

			// Response to the "DATA" command, which may be accepted even if the
			// envelope has been rejected: the server then waits for the data
			} else if (code == 354) {

				if (recipientAccepted) {

					// The message must not be delivered to the recipients which
					// have been accepted: abort the transaction by closing the
					// connection, without sending the end-of-data delimiter
					m_connection->closeConnection();

				} else {

					// No message can be delivered: end the transaction with a
					// single dot (RFC 2920, section 3.1), so that the connection
					// remains usable
					m_connection->sendRequest(SMTPCommand::createCommand("."));
					m_connection->readResponse();
				}
			}
		}

	} catch (exception&) {

		// The connection has been closed (eg. the server closed it after
		// rejecting the command): the error is reported anyway
	}

	// SIZE extension: insufficient system storage
	if (error.statusCode() == 452) {

		throw SMTPMessageSizeExceedsCurLimitsException(error);

	// SIZE extension: message size exceeds fixed maximum message size
	} else if (error.statusCode() == 552) {

		throw SMTPMessageSizeExceedsMaxLimitsException(error);

	// Other error
	} else {

		throw error;
	}
}


void SMTPTransport::send(
	const mailbox& expeditor,
	const mailboxList& recipients,
	utility::inputStream& is,
	const size_t size,
	utility::progressListener* progress,
	const mailbox& sender,
	const sendOptions& options
) {

	if (!isConnected()) {
		throw exceptions::not_connected();
	}

	checkEnvelope(expeditor, recipients, options);

	// The message data is not parsed: only the envelope and the options
	// tell whether SMTPUTF8 is needed
	const bool utf8 = needSMTPUTF8(expeditor, recipients, sender, nullptr, options);

	// Likewise, only the options tell whether the message is 8-bit or
	// binary; otherwise, the data is checked while it is sent
	const SMTPCommand::BodyType bodyType =
		getBodyType(utf8, /* has8bitData */ false, /* hasBinaryData */ false, options);

	const std::function <void (utility::outputStream&)> writeData =
		[&is](utility::outputStream& os) {
			utility::bufferedStreamCopy(is, os);
		};

	// Send the data by chunks if possible: unlike with DATA, the transfer
	// can then be cancelled without closing the connection
	if (canUseChunking()) {

		sendEnvelope(expeditor, recipients, sender, utf8, bodyType, /* sendDATACommand */ false, size, options);

		// Binary data is sent as is (RFC 3030, section 3)
		sendChunks(
			writeData, size, progress, bodyType,
			/* canonicalize */ bodyType != SMTPCommand::BODY_BINARYMIME
		);

	} else {

		sendEnvelope(expeditor, recipients, sender, utf8, bodyType, /* sendDATACommand */ true, size, options);

		sendData(writeData, size, progress, bodyType, /* canonicalize */ true);
	}
}


void SMTPTransport::sendData(
	const std::function <void (utility::outputStream&)>& writeData,
	const size_t size,
	utility::progressListener* progress,
	const SMTPCommand::BodyType bodyType,
	const bool canonicalize
) {

	size_t dataSize = 0;

	// If an error occurs while sending the message data (network error, but
	// also eg. error while reading the input stream or generating the message,
	// or undeclared 8-bit or binary data), the server still expect the end
	// of the data, so the connection is not usable anymore: close it, without
	// sending the end-of-data delimiter, so that the server cancels the
	// transaction (RFC 5321, section 4.1.1.10): the incomplete message must
	// not be delivered
	try {

		utility::outputStreamSocketAdapter sos(*m_connection->getSocket());

		// The data is sent in blocks, rather than in many small writes (eg.
		// for each dot doubled, which is written separately)
		utility::details::bufferedOutputStream bos(sos);

		// Dot-stuffing (RFC 5321, section 4.5.2)
		utility::dotFilteredOutputStream fos(bos);

		// Lines must end with CRLF (RFC 5321, section 2.3.8)
		utility::LFToCRLFFilteredOutputStream crlfStream(fos);

		utility::outputStream& dataStream =
			canonicalize ? static_cast <utility::outputStream&>(crlfStream) : fos;

		dataCheckingOutputStream checkingStream(
			dataStream, bodyType, m_connection->hasExtension("8BITMIME"), canUseBinaryMIME()
		);

		// Progress of the message data, not counting the dots doubled
		utility::details::progressOutputStream progressStream(checkingStream, progress, size);

		writeData(progressStream);

		progressStream.stop();
		dataSize = progressStream.getCount();

		// Send end-of-data delimiter, with the end of the data: its first
		// CRLF is the one which ends the last line of the data, or the DATA
		// command if there is no data, so an extra CRLF must not be added,
		// unless the data does not end with CRLF (RFC 5321, section 4.1.1.4)
		const string endOfData = fos.isAtLineStart() ? ".\r\n" : "\r\n.\r\n";

		bos.write(endOfData.data(), endOfData.length());
		bos.flush();

	} catch (...) {

		m_connection->closeConnection();
		throw;
	}

	if (m_connection->getTracer()) {
		m_connection->getTracer()->traceSendBytes(dataSize);
		m_connection->getTracer()->traceSend(".");
	}

	shared_ptr <SMTPResponse> resp = m_connection->readResponse();
	auto code = resp->getCode();

	if (code != 250) {
		throw SMTPCommandError("DATA", resp->getText(), code, resp->getEnhancedCode());
	}
}


void SMTPTransport::send(
	const shared_ptr <vmime::message>& msg,
	const mailbox& expeditor,
	const mailboxList& recipients,
	utility::progressListener* progress,
	const mailbox& sender,
	const sendOptions& options
) {

	if (!isConnected()) {
		throw exceptions::not_connected();
	}

	// Everything which does not need the contents of the parts is checked
	// first: a message which is refused does not read contents which can
	// only be read once
	checkEnvelope(expeditor, recipients, options);

	// Generate the message with Internationalized Email support (RFC 6532)
	// only if it is sent with SMTPUTF8, which is required for UTF-8 header
	// fields (RFC 6531, section 3.4); otherwise, non-ASCII text is encoded
	const bool utf8 = needSMTPUTF8(expeditor, recipients, sender, msg, options);

	generationContext ctx(generationContext::getDefaultContext());
	ctx.setInternationalizedEmailSupport(utf8);

	// Lines of data encoded by VMime must not be longer than 998 bytes, so
	// that it is 7-bit data (RFC 2045, section 2.7), nor lines of header
	// fields (RFC 5322, section 2.1.1)
	if (ctx.getMaxLineLength() > lineLengthLimits::max) {
		ctx.setMaxLineLength(lineLengthLimits::max);
	}

	// Header fields which contain NUL or lines longer than 998 bytes, even
	// when folded (eg. a long Message-ID), cannot be sent (RFC 5322, sections
	// 2.1.1 and 2.2)
	dataScanner headerScanner;
	generateHeaders(*msg, ctx, headerScanner);

	if (headerScanner.hasBinaryData()) {
		throw exceptions::invalid_argument();
	}

	// Structure of the message, without the contents of its parts: header
	// fields, and preamble, epilogue and boundaries of multipart bodies
	dataScanner structureScanner;

	{
		shared_ptr <vmime::message> skeleton = make_shared <vmime::message>();
		skeleton->copyFrom(*msg);

		for (const leafPart& leaf : getLeafParts(skeleton)) {
			leaf.part->getBody()->setContents(make_shared <emptyContentHandler>());
		}

		skeleton->generate(ctx, structureScanner);
	}

	// The options, and the structure, may need an extension which the
	// server does not support
	getBodyType(utf8, structureScanner.has8bitData(), structureScanner.hasBinaryData(), options);

	// Then, the parts which cannot be sent as is are converted (in a copy of
	// the message), and the data of the parts is checked
	bool has8bitData = false, hasBinaryData = false;
	const shared_ptr <vmime::message> msgToSend = prepareMessage(msg, options, has8bitData, hasBinaryData);

	const SMTPCommand::BodyType bodyType = getBodyType(
		utf8,
		structureScanner.has8bitData() || has8bitData,
		structureScanner.hasBinaryData() || hasBinaryData,
		options
	);

	// Size declared in the MAIL command, and total notified to the progress
	// listener: it is only computed if needed, as contents may be read again
	// to compute it
	const size_t msgSize =
		(m_connection->hasExtension("SIZE") || progress) ? getMessageSize(msgToSend, ctx) : 0;

	// The message is generated while it is sent, rather then in memory
	// before, so that a large message is not held in memory: the contents
	// which can only be read once (eg. from a socket) are only read then
	const std::function <void (utility::outputStream&)> writeMessage =
		[&msgToSend, &ctx](utility::outputStream& os) {
			msgToSend->generate(ctx, os);
		};

	// The generated message already has canonical line endings, and
	// binary data must not be altered
	if (canUseChunking()) {

		sendEnvelope(expeditor, recipients, sender, utf8, bodyType, /* sendDATACommand */ false, msgSize, options);

		sendChunks(writeMessage, msgSize, progress, bodyType, /* canonicalize */ false);

	} else {

		sendEnvelope(expeditor, recipients, sender, utf8, bodyType, /* sendDATACommand */ true, msgSize, options);

		sendData(writeMessage, msgSize, progress, bodyType, /* canonicalize */ false);
	}
}


bool SMTPTransport::canUsePipelining() {

	return m_connection->hasExtension("PIPELINING") &&
		getInfos().getPropertyValue <bool>(getSession(),
			dynamic_cast <const SMTPServiceInfos&>(getInfos()).getProperties().PROPERTY_OPTIONS_PIPELINING);
}


bool SMTPTransport::canUseChunking() {

	return m_connection->hasExtension("CHUNKING") &&
		getInfos().getPropertyValue <bool>(getSession(),
			dynamic_cast <const SMTPServiceInfos&>(getInfos()).getProperties().PROPERTY_OPTIONS_CHUNKING);
}


bool SMTPTransport::canUseBinaryMIME() {

	// BINARYMIME can only be used with CHUNKING (RFC 3030, section 3)
	return m_connection->hasExtension("BINARYMIME") && canUseChunking();
}


void SMTPTransport::sendChunks(
	const std::function <void (utility::outputStream&)>& writeData,
	const size_t size,
	utility::progressListener* progress,
	const SMTPCommand::BodyType bodyType,
	const bool canonicalize
) {

	SMTPChunkingOutputStreamAdapter chunkStream(m_connection, size, progress, canUsePipelining());

	try {

		// Lines must end with CRLF (RFC 5321, section 2.3.8)
		utility::LFToCRLFFilteredOutputStream crlfStream(chunkStream);

		utility::outputStream& dataStream =
			canonicalize ? static_cast <utility::outputStream&>(crlfStream) : chunkStream;

		dataCheckingOutputStream checkingStream(
			dataStream, bodyType, m_connection->hasExtension("8BITMIME"), canUseBinaryMIME()
		);

		// Send the message by chunks
		writeData(checkingStream);

		chunkStream.flush();

	} catch (...) {

		// If the error occurred while the data was written (eg. error while
		// generating the message, or undeclared 8-bit data), the chunk being
		// filled has not been sent: the transfer is cancelled by resetting the
		// transaction (RFC 3030, section 2), so that the incomplete message is
		// not delivered, and the connection remains usable
		bool cancelled = false;

		// Connection may have been closed already, if the server rejected a chunk
		if (m_connection && chunkStream.canCancel()) {

			try {

				chunkStream.cancel();
				cancelled = true;

				m_needReset = false;  // already reset

			} catch (...) {

				// The error which occurred first is reported
			}
		}

		// Otherwise (eg. network error), the server may still expect the
		// rest of a chunk, so the connection is not usable anymore: close it,
		// without sending the last chunk
		if (!cancelled && m_connection) {
			m_connection->closeConnection();
		}

		throw;
	}
}



// Service infos

SMTPServiceInfos SMTPTransport::sm_infos(false);


const serviceInfos& SMTPTransport::getInfosInstance() {

	return sm_infos;
}


const serviceInfos& SMTPTransport::getInfos() const {

	return sm_infos;
}


} // smtp
} // net
} // vmime


#endif // VMIME_HAVE_MESSAGING_FEATURES && VMIME_HAVE_MESSAGING_PROTO_SMTP

