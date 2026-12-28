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

#ifndef VMIME_NET_SMTP_SMTPTRANSPORT_HPP_INCLUDED
#define VMIME_NET_SMTP_SMTPTRANSPORT_HPP_INCLUDED


#include "vmime/config.hpp"


#if VMIME_HAVE_MESSAGING_FEATURES && VMIME_HAVE_MESSAGING_PROTO_SMTP


#include "vmime/net/transport.hpp"
#include "vmime/net/socket.hpp"
#include "vmime/net/timeoutHandler.hpp"

#include "vmime/net/smtp/SMTPServiceInfos.hpp"
#include "vmime/net/smtp/SMTPConnection.hpp"
#include "vmime/net/smtp/SMTPCommand.hpp"

#include <functional>


namespace vmime {
namespace net {
namespace smtp {


class SMTPCommand;
class SMTPCommandSet;


/** SMTP transport service.
  */
class VMIME_EXPORT SMTPTransport : public transport {

public:

	SMTPTransport(
		const shared_ptr <session>& sess,
		const shared_ptr <security::authenticator>& auth,
		const bool secured = false
	);

	~SMTPTransport();

	string getProtocolName() const;

	static const serviceInfos& getInfosInstance();
	const serviceInfos& getInfos() const;

	void connect();
	bool isConnected() const;
	void disconnect();

	void noop();

	void send(
		const mailbox& expeditor,
		const mailboxList& recipients,
		utility::inputStream& is,
		const size_t size,
		utility::progressListener* progress = NULL,
		const mailbox& sender = mailbox(),
		const sendOptions& options = sendOptions()
	);

	/** Send a message object. Its data is checked before anything is sent,
	  * and the parts which cannot be sent as is may be converted (see
	  * SMTPSendOptions). Then, the message is generated while it is sent,
	  * rather than in memory before, so that a large message is not hold
	  * in memory.
	  *
	  * The contents which can only be read once (see
	  * contentHandler::isBuffered()) are only read while the message is
	  * sent, so the message can only be sent once. Other contents may be
	  * read several times: to check their data, and to compute the size of
	  * the message, if the server supports the SIZE extension or a progress
	  * listener is given (the size is not declared if the length of contents
	  * which can only be read once is not known).
	  *
	  * If an error occurs while the message is generated (eg. read error
	  * on an attachment), the message is not delivered. If the message is
	  * sent with BDAT commands (CHUNKING extension), the transaction is
	  * reset, and the connection remains usable. Otherwise, the connection
	  * is closed, as the transfer of the data cannot be cancelled.
	  *
	  * @param msg message to send
	  * @param expeditor expeditor mailbox
	  * @param recipients list of recipient mailboxes
	  * @param progress progress listener, or NULL if not used
	  * @param sender envelope sender (if empty, expeditor will be used)
	  * @param options sending options (see SMTPSendOptions)
	  */
	void send(
		const shared_ptr <vmime::message>& msg,
		const mailbox& expeditor,
		const mailboxList& recipients,
		utility::progressListener* progress = NULL,
		const mailbox& sender = mailbox(),
		const sendOptions& options = sendOptions()
	);

	bool isSecuredConnection() const;
	shared_ptr <connectionInfos> getConnectionInfos() const;
	shared_ptr <SMTPConnection> getConnection();

	bool isSMTPS() const;

private:

	static bool mailboxNeedsUTF8(const mailbox& mb);
	static bool componentNeedsUTF8(component& comp);

	/** Check the envelope of a message, before anything is sent.
	  *
	  * @param expeditor expeditor mailbox
	  * @param recipients list of recipient mailboxes
	  * @param options send options
	  * @throw exceptions::no_recipient if there is no recipient
	  * @throw exceptions::no_expeditor if there is no expeditor
	  * @throw SMTPDSNExtensionNotSupportedException if DSN attributes are
	  * specified, but the server does not support the DSN extension
	  */
	void checkEnvelope(
		const mailbox& expeditor,
		const mailboxList& recipients,
		const sendOptions& options
	);

	/** Check whether the SMTPUTF8 extension (RFC 6531) is needed to send
	  * a message, and ensure that it is supported by the server. It is
	  * needed for non-ASCII addresses, and for header fields which contain
	  * 8-bit data even when they are generated without Internationalized
	  * Email support.
	  *
	  * @param expeditor expeditor mailbox
	  * @param recipients list of recipient mailboxes
	  * @param sender envelope sender (if empty, expeditor will be used)
	  * @param msg message to send, or NULL if only the envelope is known
	  * @param options send options
	  * @return true if the SMTPUTF8 extension must be used, false otherwise
	  * @throw SMTPUTF8ExtensionNotSupportedException if the SMTPUTF8
	  * extension is needed but not supported by the server (or if the
	  * server does not announce 8BITMIME along with it)
	  */
	bool needSMTPUTF8(
		const mailbox& expeditor,
		const mailboxList& recipients,
		const mailbox& sender,
		const shared_ptr <vmime::message>& msg,
		const sendOptions& options
	) const;

	/** Return the type with which a message must be declared (RFC 6152,
	  * RFC 3030), and ensure that the server supports it.
	  *
	  * @param utf8 true if the SMTPUTF8 extension is used
	  * @param has8bitData true if the message is known to contain 8-bit data
	  * @param hasBinaryData true if the message is known to contain binary data
	  * @param options send options
	  * @return type of the message data
	  * @throw SMTP8BITMIMEExtensionNotSupportedException if the message must
	  * be declared as 8-bit but the server does not support 8BITMIME
	  * @throw SMTPBINARYMIMEExtensionNotSupportedException if the message
	  * must be declared as binary but BINARYMIME cannot be used
	  */
	SMTPCommand::BodyType getBodyType(
		const bool utf8,
		const bool has8bitData,
		const bool hasBinaryData,
		const sendOptions& options
	);

	/** Prepare a message object to be sent: the parts which cannot be sent
	  * as is are converted if needed (see SMTPSendOptions::setConvertParts()),
	  * in a copy of the message.
	  *
	  * The data of the parts which can be read again, and which is copied as
	  * is (7bit, 8bit, or encoded data), is checked. The contents which can
	  * only be read once are not read: they are converted, or declared as
	  * 8-bit, as a precaution, if they are declared as 7bit or 8bit.
	  *
	  * @param msg message to send
	  * @param options send options
	  * @param has8bitData set to true if the message to send contains 8-bit
	  * data, which must then be sent with 8BITMIME
	  * @param hasBinaryData set to true if the message to send contains
	  * binary data, which must then be sent with BINARYMIME
	  * @return message to send: the specified one, or a converted copy
	  * @throw exceptions::illegal_state if contents which can only be read
	  * once have already been read
	  * @throw SMTPBINARYMIMEExtensionNotSupportedException if a part contains
	  * binary data, which cannot be sent nor converted
	  * @throw SMTPUndeclaredBinaryDataException if a part contains binary
	  * data, but is declared otherwise, and cannot be converted
	  * @throw SMTP8BITMIMEExtensionNotSupportedException if a part contains
	  * 8-bit data, which the server does not support, and cannot be converted
	  * @throw SMTPUndeclared8bitDataException if a part contains 8-bit data,
	  * but is declared otherwise, and cannot be converted
	  */
	shared_ptr <vmime::message> prepareMessage(
		const shared_ptr <vmime::message>& msg,
		const sendOptions& options,
		bool& has8bitData,
		bool& hasBinaryData
	);

	/** Send the MAIL and RCPT commands to the server, checking the
	  * response, and using pipelining if supported by the server (the
	  * envelope must have been checked with checkEnvelope()).
	  * Optionally, the DATA command can also be sent.
	  *
	  * @param expeditor expeditor mailbox
	  * @param recipients list of recipient mailboxes
	  * @param sender envelope sender (if empty, expeditor will be used)
	  * @param utf8 if true, the SMTPUTF8 extension will be used
	  * @param bodyType type with which the message data is declared
	  * @param sendDATACommand if true, the DATA command will be sent
	  * @param size message size, in bytes (or 0, if not known)
	  * @param dsnAttributes attributes for Delivery Status Notification (if needed)
	  */
	void sendEnvelope(
		const mailbox& expeditor,
		const mailboxList& recipients,
		const mailbox& sender,
		const bool utf8,
		const SMTPCommand::BodyType bodyType,
		bool sendDATACommand,
		const size_t size,
		const sendOptions& options = sendOptions()
	);

	/** Throw the exception for a MAIL or RCPT command rejected by the
	  * server. With pipelining, the responses to the next commands are
	  * read first, as they have already been sent: if the DATA command
	  * has been accepted, the transaction is ended without delivering
	  * any message.
	  *
	  * @param commands envelope commands, the last command sent being
	  * the one which has been rejected
	  * @param resp response to the rejected command
	  * @param sendDATACommand if true, the DATA command is the last
	  * command of the envelope
	  * @param recipientAccepted true if a recipient has already been
	  * accepted in the envelope
	  */
	void throwEnvelopeError(
		const shared_ptr <SMTPCommandSet>& commands,
		const shared_ptr <SMTPResponse>& resp,
		const bool sendDATACommand,
		bool recipientAccepted
	);

	/** Send the message data, after the DATA command has been accepted,
	  * and check the response. If an error occurs while the data is
	  * written, the connection is closed, as the transfer cannot be
	  * cancelled, so that the message is not delivered.
	  *
	  * @param writeData function which writes the message data to a stream
	  * @param size size of the message data (estimated, or 0 if not known)
	  * @param progress progress listener, or NULL if not used
	  * @param bodyType type with which the message data has been declared:
	  * the data must not contain other data (8-bit or binary)
	  * @param canonicalize if true, line endings are converted to CRLF
	  * (for raw message data, which may use another convention)
	  */
	void sendData(
		const std::function <void (utility::outputStream&)>& writeData,
		const size_t size,
		utility::progressListener* progress,
		const SMTPCommand::BodyType bodyType,
		const bool canonicalize
	);

	/** Return whether the PIPELINING extension (RFC 2920) can be used: it
	  * must be supported by the server, and enabled in the service properties.
	  *
	  * @return true if commands can be sent without waiting for the
	  * responses to the previous ones
	  */
	bool canUsePipelining();

	/** Return whether the CHUNKING extension (RFC 3030) can be used: it must
	  * be supported by the server, and enabled in the service properties.
	  *
	  * @return true if the message data can be sent with BDAT commands
	  */
	bool canUseChunking();

	/** Return whether the BINARYMIME extension (RFC 3030) can be used: it
	  * must be supported by the server, and the CHUNKING extension must
	  * also be usable.
	  *
	  * @return true if binary data can be sent
	  */
	bool canUseBinaryMIME();

	/** Send the message data with BDAT commands (CHUNKING extension), after
	  * the envelope has been sent, and check the responses. If an error
	  * occurs while the data is written (eg. undeclared 8-bit or binary
	  * data, or error while generating the message), the transfer is
	  * cancelled before the chunk being filled is sent, so that the message
	  * is not delivered and the connection remains usable. If an error
	  * occurs while a chunk is sent, the connection is closed.
	  *
	  * @param writeData function which writes the message data to a stream
	  * @param size size of the message data (estimated, if not known)
	  * @param progress progress listener, or NULL if not used
	  * @param bodyType type with which the message data has been declared:
	  * the data must not contain other data (8-bit or binary)
	  * @param canonicalize if true, line endings are converted to CRLF
	  * (for raw message data, which may use another convention)
	  */
	void sendChunks(
		const std::function <void (utility::outputStream&)>& writeData,
		const size_t size,
		utility::progressListener* progress,
		const SMTPCommand::BodyType bodyType,
		const bool canonicalize
	);


	shared_ptr <SMTPConnection> m_connection;


	const bool m_isSMTPS;

	bool m_needReset;

	// Service infos
	static SMTPServiceInfos sm_infos;
};


} // smtp
} // net
} // vmime


#endif // VMIME_HAVE_MESSAGING_FEATURES && VMIME_HAVE_MESSAGING_PROTO_SMTP

#endif // VMIME_NET_SMTP_SMTPTRANSPORT_HPP_INCLUDED
