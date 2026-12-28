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


/** Accepts connection and fails on greeting.
  */
class greetingErrorSMTPTestSocket : public lineBasedTestSocket {

public:

	void onConnected() {

		localSend("421 test.vmime.org Service not available, closing transmission channel\r\n");
		disconnect();
	}

	void processCommand() {

		if (!haveMoreLines()) {
			return;
		}

		getNextLine();

		localSend("502 Command not implemented\r\n");
		processCommand();
	}
};


/** SMTP test server 1.
  *
  * Test send().
  * Ensure MAIL and RCPT commands are sent correctly.
  */
class MAILandRCPTSMTPTestSocket : public lineBasedTestSocket {

public:

	MAILandRCPTSMTPTestSocket() {

		m_recipients.insert("recipient1@test.vmime.org");
		m_recipients.insert("recipient2@test.vmime.org");
		m_recipients.insert("recipient3@test.vmime.org");

		m_state = STATE_NOT_CONNECTED;
		m_ehloSent = m_heloSent = m_mailSent = m_rcptSent = m_dataSent = m_quitSent = false;
	}

	~MAILandRCPTSMTPTestSocket() {

		VASSERT("Client must send the DATA command", m_dataSent);
		VASSERT("Client must send the QUIT command", m_quitSent);
	}

	void onConnected() {

		localSend("220 test.vmime.org Service ready\r\n");
		processCommand();

		m_state = STATE_COMMAND;
	}

	void processCommand() {

		if (!haveMoreLines()) {
			return;
		}

		vmime::string line = getNextLine();
		std::istringstream iss(line);

		switch (m_state) {

		case STATE_NOT_CONNECTED:

			localSend("451 Requested action aborted: invalid state\r\n");
			break;

		case STATE_COMMAND: {

			std::string cmd;
			iss >> cmd;

			if (cmd.empty()) {

				localSend("500 Syntax error, command unrecognized\r\n");

			} else if (cmd == "EHLO") {

				localSend("502 Command not implemented\r\n");

				m_ehloSent = true;

			} else if (cmd == "HELO") {

				VASSERT("Client must send the EHLO command before HELO", m_ehloSent);

				localSend("250 OK\r\n");

				m_heloSent = true;

			} else if (cmd == "MAIL") {

				VASSERT("Client must send the HELO command", m_heloSent);
				VASSERT("The MAIL command must be sent only one time", !m_mailSent);

				VASSERT_EQ("MAIL", std::string("MAIL FROM:<expeditor@test.vmime.org>"), line);

				localSend("250 OK\r\n");

				m_mailSent = true;

			} else if (cmd == "RCPT") {

				const vmime::size_t lt = line.find('<');
				const vmime::size_t gt = line.find('>');

				VASSERT("RCPT <", lt != vmime::string::npos);
				VASSERT("RCPT >", gt != vmime::string::npos);
				VASSERT("RCPT ><", gt >= lt);

				const vmime::string recip =
					vmime::string(line.begin() + lt + 1, line.begin() + gt);

				std::set <vmime::string>::iterator it =
					m_recipients.find(recip);

				VASSERT(
					std::string("Recipient not found: '") + recip + "'",
					it != m_recipients.end()
				);

				m_recipients.erase(it);

				localSend("250 OK, recipient accepted\r\n");

				m_rcptSent = true;

			} else if (cmd == "DATA") {

				VASSERT("Client must send the MAIL command", m_mailSent);
				VASSERT("Client must send the RCPT command", m_rcptSent);
				VASSERT("All recipients", m_recipients.empty());

				localSend("354 Ready to accept data; end with <CRLF>.<CRLF>\r\n");

				m_state = STATE_DATA;
				m_msgData.clear();

				m_dataSent = true;

			} else if (cmd == "NOOP") {

				localSend("250 Completed\r\n");

			} else if (cmd == "QUIT") {

				m_quitSent = true;

				localSend("221 test.vmime.org Service closing transmission channel\r\n");

			} else {

				localSend("502 Command not implemented\r\n");
			}

			break;
		}
		case STATE_DATA: {

			if (line == ".") {

				VASSERT_EQ("Data", "Message data\r\n", m_msgData);

				localSend("250 Message accepted for delivery\r\n");
				m_state = STATE_COMMAND;

			} else {

				m_msgData += line + "\r\n";
			}

			break;
		}

		}

		processCommand();
	}

private:

	enum State {
		STATE_NOT_CONNECTED,
		STATE_COMMAND,
		STATE_DATA
	};

	int m_state;

	std::set <vmime::string> m_recipients;

	std::string m_msgData;

	bool m_ehloSent, m_heloSent, m_mailSent, m_rcptSent,
	     m_dataSent, m_quitSent;
};



/** SMTP test server 2.
  *
  * Test CHUNKING extension/BDAT command.
  */
class chunkingSMTPTestSocket : public testSocket {

public:

	chunkingSMTPTestSocket() {

		m_state = STATE_NOT_CONNECTED;
		m_bdatChunkCount = 0;
		m_bdatChunkSize = m_bdatChunkReceived = 0;
		m_ehloSent = m_mailSent = m_rcptSent = m_quitSent = false;
	}

	~chunkingSMTPTestSocket() {

		VASSERT_EQ("BDAT chunk count", 3, m_bdatChunkCount);
		VASSERT("Client must send the QUIT command", m_quitSent);
	}

	void onConnected() {

		localSend("220 test.vmime.org Service ready\r\n");
		processCommand();

		m_state = STATE_COMMAND;
	}

	void onDataReceived() {

		if (m_state == STATE_DATA) {

			if (m_bdatChunkReceived != m_bdatChunkSize) {

				const size_t remaining = m_bdatChunkSize - m_bdatChunkReceived;
				const size_t received = localReceiveRaw(NULL, remaining);

				m_bdatChunkReceived += received;
			}

			if (m_bdatChunkReceived == m_bdatChunkSize) {

				m_state = STATE_COMMAND;
			}
		}

		processCommand();
	}

	void processCommand() {

		vmime::string line;

		if (!localReceiveLine(line)) {
			return;
		}

		std::istringstream iss(line);

		switch (m_state) {

		case STATE_NOT_CONNECTED:

			localSend("451 Requested action aborted: invalid state\r\n");
			break;

		case STATE_COMMAND: {

			std::string cmd;
			iss >> cmd;

			if (cmd == "EHLO") {

				localSend("250-test.vmime.org says hello\r\n");
				localSend("250 CHUNKING\r\n");

				m_ehloSent = true;

			} else if (cmd == "HELO") {

				VASSERT("Client must not send the HELO command, as EHLO succeeded", false);

			} else if (cmd == "MAIL") {

				VASSERT("The MAIL command must be sent only one time", !m_mailSent);

				localSend("250 OK\r\n");

				m_mailSent = true;

			} else if (cmd == "RCPT") {

				localSend("250 OK, recipient accepted\r\n");

				m_rcptSent = true;

			} else if (cmd == "DATA") {

				VASSERT("BDAT must be used here!", false);

			} else if (cmd == "BDAT") {

				VASSERT("Client must send the MAIL command", m_mailSent);
				VASSERT("Client must send the RCPT command", m_rcptSent);

				unsigned long chunkSize = 0;
				iss >> chunkSize;

				std::string last;
				iss >> last;

				if (m_bdatChunkCount == 0) {

					VASSERT_EQ("BDAT chunk1 size", 262144, chunkSize);
					VASSERT_EQ("BDAT chunk1 last", "", last);

				} else if (m_bdatChunkCount == 1) {

					VASSERT_EQ("BDAT chunk2 size", 262144, chunkSize);
					VASSERT_EQ("BDAT chunk2 last", "", last);

				} else if (m_bdatChunkCount == 2) {

					VASSERT_EQ("BDAT chunk3 size", 4712, chunkSize);
					VASSERT_EQ("BDAT chunk3 last", "LAST", last);

				} else {

					VASSERT("No more BDAT command should be issued!", false);
				}

				m_bdatChunkSize = chunkSize;
				m_bdatChunkReceived = 0;
				m_bdatChunkCount++;
				m_state = STATE_DATA;

				localSend("250 chunk received\r\n");

			} else if (cmd == "NOOP") {

				localSend("250 Completed\r\n");

			} else if (cmd == "QUIT") {

				localSend("221 test.vmime.org Service closing transmission channel\r\n");

				m_quitSent = true;

			} else {

				localSend("502 Command not implemented\r\n");
			}

			break;
		}

		}

		processCommand();
	}

private:

	enum State {
		STATE_NOT_CONNECTED,
		STATE_COMMAND,
		STATE_DATA
	};

	int m_state;
	int m_bdatChunkCount;
	size_t m_bdatChunkSize, m_bdatChunkReceived;

	bool m_ehloSent, m_mailSent, m_rcptSent, m_quitSent;
};


class SMTPTestMessage : public vmime::message {

public:

	vmime::size_t getChunkBufferSize() const {

		static vmime::net::smtp::SMTPChunkingOutputStreamAdapter chunkStream(vmime::null, 0, NULL, false);
		return chunkStream.getBlockSize();
	}

	// Lines of 80 octets (with CRLF), as longer lines would be binary data
	static vmime::string getLines(const size_t size, const char c) {

		vmime::string lines;

		for (size_t i = 0 ; i < size ; ++i) {
			lines += (i % 80 == 78) ? '\r' : (i % 80 == 79) ? '\n' : c;
		}

		return lines;
	}

	const std::vector <vmime::string>& getChunks() const {

		static std::vector <vmime::string> chunks;

		if (chunks.size() == 0) {
			chunks.push_back(getLines(1000, 'A'));
			chunks.push_back(getLines(3000, 'B'));
			chunks.push_back(getLines(500000, 'C'));
			chunks.push_back(getLines(25000, 'D'));
		}

		return chunks;
	}

	void generateImpl(
		const vmime::generationContext& /* ctx */,
		vmime::utility::outputStream& outputStream,
		const size_t /* curLinePos */ = 0,
		size_t* /* newLinePos */ = NULL
	) const {

		for (size_t i = 0, n = getChunks().size() ; i < n ; ++i) {

			const vmime::string& chunk = getChunks()[i];
			outputStream.write(chunk.data(), chunk.size());
		}
	}
};



/** SMTP test server 3.
  *
  * Test SIZE extension.
  */
template <bool WITH_CHUNKING>
class bigMessageSMTPTestSocket : public testSocket {

public:

	bigMessageSMTPTestSocket() {

		m_state = STATE_NOT_CONNECTED;
		m_ehloSent = m_mailSent = m_rcptSent = m_quitSent = false;
	}

	~bigMessageSMTPTestSocket() {

		VASSERT("Client must send the QUIT command", m_quitSent);
	}

	void onConnected() {

		localSend("220 test.vmime.org Service ready\r\n");
		processCommand();

		m_state = STATE_COMMAND;
	}

	void onDataReceived() {

		processCommand();
	}

	void processCommand() {

		vmime::string line;

		if (!localReceiveLine(line)) {
			return;
		}

		std::istringstream iss(line);

		switch (m_state) {

		case STATE_NOT_CONNECTED:

			localSend("451 Requested action aborted: invalid state\r\n");
			break;

		case STATE_COMMAND: {

			std::string cmd;
			iss >> cmd;

			if (cmd == "EHLO") {

				localSend("250-test.vmime.org says hello\r\n");

				if (WITH_CHUNKING) {
					localSend("250-CHUNKING\r\n");
				}

				localSend("250 SIZE 1000000\r\n");

				m_ehloSent = true;

			} else if (cmd == "HELO") {

				VASSERT("Client must not send the HELO command, as EHLO succeeded", false);

			} else if (cmd == "MAIL") {

				VASSERT("The MAIL command must be sent only one time", !m_mailSent);

				std::string address;
				iss >> address;

				VASSERT_EQ("MAIL/address", "FROM:<expeditor@test.vmime.org>", address);

				std::string option;
				iss >> option;

				VASSERT_EQ("MAIL/size", "SIZE=4194304", option);

				localSend("552 Channel size limit exceeded\r\n");

				m_mailSent = true;

			} else if (cmd == "NOOP") {

				localSend("250 Completed\r\n");

			} else if (cmd == "QUIT") {

				localSend("221 test.vmime.org Service closing transmission channel\r\n");

				m_quitSent = true;

			} else {

				VASSERT("No other command should be sent", false);

				localSend("502 Command not implemented\r\n");
			}

			break;
		}

		}

		processCommand();
	}

private:

	enum State {
		STATE_NOT_CONNECTED,
		STATE_COMMAND,
		STATE_DATA
	};

	int m_state;

	bool m_ehloSent, m_mailSent, m_rcptSent, m_quitSent;
};


template <unsigned long SIZE>
class SMTPBigTestMessage : public vmime::message {

public:

	size_t getGeneratedSize(const vmime::generationContext& /* ctx */) {

		return SIZE;
	}

	void generateImpl(
		const vmime::generationContext& /* ctx */,
		vmime::utility::outputStream& outputStream,
		const vmime::size_t /* curLinePos */ = 0,
		vmime::size_t* /* newLinePos */ = NULL
	) const {

		// Lines of 80 octets (with CRLF), as longer lines would be binary data
		for (unsigned int i = 0, n = SIZE ; i < n ; ++i) {
			outputStream.write((i % 80 == 78) ? "\r" : (i % 80 == 79) ? "\n" : "X", 1);
		}
	}
};

typedef SMTPBigTestMessage <4194304> SMTPBigTestMessage4MB;



/** SMTP test server for SMTPUTF8 extension (RFC 6531).
  *
  * The MAIL and RCPT commands sent by the client are recorded, as well
  * as the message data.
  *
  * A server which supports SMTPUTF8 must also announce 8BITMIME (RFC 6531,
  * section 3.1): set SUPPORTS_8BITMIME to false to simulate a server which
  * does not.
  */
template <bool SUPPORTS_UTF8, bool SUPPORTS_8BITMIME = SUPPORTS_UTF8>
class UTF8SMTPTestSocket : public lineBasedTestSocket {

public:

	UTF8SMTPTestSocket()
		: m_data(false) {

	}

	static void reset() {

		sm_envelopeLines.clear();
		sm_messageData.clear();
	}

	static const std::vector <vmime::string>& getEnvelopeLines() {

		return sm_envelopeLines;
	}

	static const vmime::string& getMessageData() {

		return sm_messageData;
	}

	void onConnected() {

		localSend("220 test.vmime.org Service ready\r\n");
	}

	void processCommand() {

		if (!haveMoreLines()) {
			return;
		}

		const vmime::string line = getNextLine();

		if (m_data) {

			if (line == ".") {

				localSend("250 Message accepted for delivery\r\n");
				m_data = false;

			} else {

				sm_messageData += line + "\r\n";
			}

			processCommand();
			return;
		}

		const vmime::string verb =
			vmime::utility::stringUtils::toUpper(line.substr(0, line.find(' ')));

		if (verb == "EHLO") {

			if (SUPPORTS_UTF8) {

				localSend("250-test.vmime.org\r\n");

				if (SUPPORTS_8BITMIME) {
					localSend("250-8BITMIME\r\n");
				}

				localSend("250 SMTPUTF8\r\n");

			} else {

				localSend("250 test.vmime.org\r\n");
			}

		} else if (verb == "MAIL" || verb == "RCPT") {

			sm_envelopeLines.push_back(line);
			localSend("250 OK\r\n");

		} else if (verb == "DATA") {

			localSend("354 Ready to accept data; end with <CRLF>.<CRLF>\r\n");
			m_data = true;

		} else if (verb == "QUIT") {

			localSend("221 test.vmime.org Service closing transmission channel\r\n");

		} else {

			localSend("502 Command not implemented\r\n");
		}

		processCommand();
	}

private:

	bool m_data;

	static std::vector <vmime::string> sm_envelopeLines;
	static vmime::string sm_messageData;
};


template <bool SUPPORTS_UTF8, bool SUPPORTS_8BITMIME>
std::vector <vmime::string> UTF8SMTPTestSocket <SUPPORTS_UTF8, SUPPORTS_8BITMIME>::sm_envelopeLines;

template <bool SUPPORTS_UTF8, bool SUPPORTS_8BITMIME>
vmime::string UTF8SMTPTestSocket <SUPPORTS_UTF8, SUPPORTS_8BITMIME>::sm_messageData;



/** SMTP test server for 8-bit data (RFC 6152).
  *
  * The extensions announced by the server are set with reset(). The
  * commands sent by the client (except EHLO and QUIT) are recorded, as
  * well as the messages delivered (ie. received with DATA, or with BDAT
  * up to the last chunk), as they were received. With DATA, the CRLF which
  * ends the last line is part of the message, and the dots doubled by the
  * client are removed, as a server does (RFC 5321, section 4.5.2). The
  * number of writes in which the data is received with DATA is also counted,
  * and the commands received before the client has read the responses to
  * the previous ones (ie. pipelined, RFC 2920) are recorded.
  *
  * The addresses whose local part starts with "rejected" are rejected
  * in MAIL and RCPT commands. Like some servers, it accepts the DATA
  * command even if no recipient has been accepted, but then rejects
  * the message data.
  */
class eightBitSMTPTestSocket : public testSocket {

public:

	eightBitSMTPTestSocket()
		: m_state(STATE_COMMAND),
		  m_chunkRemaining(0),
		  m_lastChunk(false),
		  m_transaction(false),
		  m_recipientCount(0) {

	}

	static void reset(const std::vector <vmime::string>& extensions) {

		getExtensions() = extensions;
		getCommands().clear();
		getPipelinedCommands().clear();
		getMessages().clear();
		getDataWriteCount() = 0;
	}

	static std::vector <vmime::string>& getCommands() {

		static std::vector <vmime::string> commands;
		return commands;
	}

	static std::vector <vmime::string>& getPipelinedCommands() {

		static std::vector <vmime::string> commands;
		return commands;
	}

	static std::vector <vmime::string>& getMessages() {

		static std::vector <vmime::string> messages;
		return messages;
	}

	// Number of writes in which the message data has been received after
	// the DATA command
	static size_t& getDataWriteCount() {

		static size_t count = 0;
		return count;
	}

	void onConnected() {

		localSend("220 test.vmime.org Service ready\r\n");
	}

	void onDataReceived() {

		if (m_state == STATE_DATA) {
			++getDataWriteCount();
		}

		// The data is kept as received, to check its line endings
		vmime::byte_t buffer[4096];
		size_t count;

		while ((count = localReceiveRaw(buffer, sizeof(buffer))) != 0) {
			m_input.append(buffer, buffer + count);
		}

		while (true) {

			if (m_state == STATE_BDAT) {

				const size_t count = std::min(m_chunkRemaining, m_input.length());

				m_data.append(m_input, 0, count);
				m_input.erase(0, count);
				m_chunkRemaining -= count;

				if (m_chunkRemaining != 0) {
					return;  // wait for the rest of the chunk
				}

				if (m_lastChunk) {
					getMessages().push_back(m_data);
				}

				localSend("250 Chunk received\r\n");
				m_state = STATE_COMMAND;

			} else if (m_state == STATE_DATA) {

				// The data ends with a line containing only "." (dot-stuffing is
				// ignored): the CRLF before it ends the last line of the data,
				// or the DATA command if there is no data (RFC 5321, section 4.1.1.4)
				size_t end;

				if (m_input.compare(0, 3, ".\r\n") == 0) {

					end = 0;

				} else if ((end = m_input.find("\r\n.\r\n")) != vmime::string::npos) {

					end += 2;

				} else {

					return;  // wait for the rest of the data
				}

				if (m_recipientCount == 0) {

					localSend("554 5.5.1 No valid recipients\r\n");

				} else {

					getMessages().push_back(removeDotStuffing(m_input.substr(0, end)));

					localSend("250 Message accepted for delivery\r\n");
				}

				m_input.erase(0, end + 3);

				m_transaction = false;
				m_state = STATE_COMMAND;

			} else {

				const size_t eol = m_input.find('\n');

				if (eol == vmime::string::npos) {
					return;  // wait for the rest of the command
				}

				vmime::string line = m_input.substr(0, eol);
				m_input.erase(0, eol + 1);

				if (!line.empty() && line[line.length() - 1] == '\r') {
					line.erase(line.length() - 1);
				}

				processCommand(line);
			}
		}
	}

private:

	static std::vector <vmime::string>& getExtensions() {

		static std::vector <vmime::string> extensions;
		return extensions;
	}

	// The first character of a line received with DATA is deleted if it is
	// a dot (RFC 5321, section 4.5.2)
	static vmime::string removeDotStuffing(const vmime::string& data) {

		vmime::string res;
		bool lineStart = true;

		for (size_t i = 0 ; i < data.length() ; ++i) {

			if (!lineStart || data[i] != '.') {
				res += data[i];
			}

			lineStart = (data[i] == '\n' && i != 0 && data[i - 1] == '\r');
		}

		return res;
	}

	void processCommand(const vmime::string& line) {

		std::istringstream iss(line);

		vmime::string verb;
		iss >> verb;

		verb = vmime::utility::stringUtils::toUpper(verb);

		if (verb == "EHLO") {

			const std::vector <vmime::string>& extensions = getExtensions();

			localSend(extensions.empty() ? "250 test.vmime.org\r\n" : "250-test.vmime.org\r\n");

			for (size_t i = 0 ; i < extensions.size() ; ++i) {
				localSend((i + 1 < extensions.size() ? "250-" : "250 ") + extensions[i] + "\r\n");
			}

			return;

		} else if (verb == "QUIT") {

			localSend("221 test.vmime.org Service closing transmission channel\r\n");
			return;
		}

		getCommands().push_back(line);

		if (hasUnreadLocalData()) {
			getPipelinedCommands().push_back(line);
		}

		const bool rejected = (line.find(":<rejected") != vmime::string::npos);

		if (verb == "MAIL") {

			m_data.clear();
			m_recipientCount = 0;

			if (rejected) {

				m_transaction = false;
				localSend("550 5.7.1 Sender rejected\r\n");

			} else {

				m_transaction = true;
				localSend("250 OK\r\n");
			}

		} else if (verb == "RSET") {

			// 200 is also accepted by VMime (RFC 876), and makes any response
			// read out of order detectable, as it is not accepted for MAIL
			m_data.clear();
			m_transaction = false;
			m_recipientCount = 0;
			localSend("200 OK\r\n");

		} else if (verb == "RCPT") {

			if (!m_transaction) {

				localSend("503 5.5.1 Bad sequence of commands\r\n");

			} else if (rejected) {

				localSend("550 5.1.1 Mailbox unavailable\r\n");

			} else {

				++m_recipientCount;
				localSend("250 OK\r\n");
			}

		} else if (verb == "DATA") {

			localSend("354 Ready to accept data; end with <CRLF>.<CRLF>\r\n");
			m_state = STATE_DATA;

		} else if (verb == "BDAT") {

			vmime::string last;
			iss >> m_chunkRemaining >> last;

			m_lastChunk = (vmime::utility::stringUtils::toUpper(last) == "LAST");
			m_state = STATE_BDAT;

		} else {

			localSend("502 Command not implemented\r\n");
		}
	}


	enum State {
		STATE_COMMAND,
		STATE_DATA,
		STATE_BDAT
	};

	State m_state;
	vmime::string m_input;
	vmime::string m_data;
	size_t m_chunkRemaining;
	bool m_lastChunk;
	bool m_transaction;
	size_t m_recipientCount;
};
