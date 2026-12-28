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


#include "vmime/net/smtp/SMTPChunkingOutputStreamAdapter.hpp"

#include "vmime/net/smtp/SMTPConnection.hpp"
#include "vmime/net/smtp/SMTPTransport.hpp"

#include <algorithm>


namespace vmime {
namespace net {
namespace smtp {


SMTPChunkingOutputStreamAdapter::SMTPChunkingOutputStreamAdapter(
	const shared_ptr <SMTPConnection>& conn,
	const size_t size,
	utility::progressListener* progress
)
	: m_connection(conn),
	  m_buffer(262144 /* 256 KB */),
	  m_bufferSize(0),
	  m_chunkCount(0),
	  m_canCancel(true),
	  m_totalSize(size),
	  m_totalSent(0),
	  m_progress(progress) {

	if (progress) {
		progress->start(size);
	}
}


void SMTPChunkingOutputStreamAdapter::sendChunk(
	const byte_t* const data,
	const size_t count,
	const bool last
) {

	if (count == 0 && !last) {
		// Nothing to send
		return;
	}

	// If an error occurs while this chunk is being sent, the server may
	// expect the rest of it: the transfer cannot be cancelled anymore
	m_canCancel = false;

	// Send this chunk
	m_connection->sendRequest(SMTPCommand::BDAT(count, last));
	m_connection->getSocket()->sendRaw(data, count);

	++m_chunkCount;

	if (m_progress) {

		m_totalSent += count;
		m_totalSize = std::max(m_totalSize, m_totalSent);

		m_progress->progress(m_totalSent, m_totalSize);
	}

	if (m_connection->getTracer()) {
		m_connection->getTracer()->traceSendBytes(count);
	}

	// If PIPELINING is not supported, read one response for this BDAT command
	if (!m_connection->hasExtension("PIPELINING")) {

		shared_ptr <SMTPResponse> resp = m_connection->readResponse();

		if (resp->getCode() != 250) {
			m_connection->getTransport()->disconnect();
			throw exceptions::command_error("BDAT", resp->getText());
		}

	// If PIPELINING is supported, read one response for each chunk (ie. number
	// of BDAT commands issued) after the last chunk has been sent
	} else if (last) {

		bool invalidReply = false;
		shared_ptr <SMTPResponse> resp;

		for (unsigned int i = 0 ; i < m_chunkCount ; ++i) {

			resp = m_connection->readResponse();

			if (resp->getCode() != 250) {
				invalidReply = true;
			}
		}

		if (invalidReply) {
			m_connection->getTransport()->disconnect();
			throw exceptions::command_error("BDAT", resp->getText());
		}
	}

	m_canCancel = !last;
}


void SMTPChunkingOutputStreamAdapter::writeImpl(
	const byte_t* const data,
	const size_t count
) {

	const byte_t* curData = data;
	size_t curCount = count;

	while (curCount != 0) {

		// Fill the buffer
		const size_t remaining = m_buffer.size() - m_bufferSize;
		const size_t bytesToCopy = std::min(remaining, curCount);

		std::copy(curData, curData + bytesToCopy, m_buffer.begin() + m_bufferSize);

		m_bufferSize += bytesToCopy;
		curData += bytesToCopy;
		curCount -= bytesToCopy;

		// If the buffer is full, send this chunk
		if (m_bufferSize >= m_buffer.size()) {

			sendChunk(&m_buffer[0], m_bufferSize, /* last */ false);
			m_bufferSize = 0;
		}
	}
}


void SMTPChunkingOutputStreamAdapter::flush() {

	sendChunk(&m_buffer[0], m_bufferSize, /* last */ true);
	m_bufferSize = 0;

	// The final total is the size of the data actually sent, which may be
	// lower than the size given (eg. if it was estimated)
	if (m_progress) {
		m_progress->stop(m_totalSent);
	}
}


void SMTPChunkingOutputStreamAdapter::cancel() {

	m_bufferSize = 0;
	m_canCancel = false;

	// Read the responses for the chunks already sent, if they were pipelined
	if (m_connection->hasExtension("PIPELINING")) {

		for (unsigned int i = 0 ; i < m_chunkCount ; ++i) {
			m_connection->readResponse();
		}
	}

	m_chunkCount = 0;

	// A RSET command issued after the first BDAT and before the BDAT LAST
	// clears all the chunks sent during the transaction (RFC 3030, section 2)
	m_connection->sendRequest(SMTPCommand::RSET());

	shared_ptr <SMTPResponse> resp = m_connection->readResponse();

	if (resp->getCode() != 250 && resp->getCode() != 200) {
		m_connection->getTransport()->disconnect();
		throw exceptions::command_error("RSET", resp->getText());
	}
}


bool SMTPChunkingOutputStreamAdapter::canCancel() const {

	return m_canCancel;
}


size_t SMTPChunkingOutputStreamAdapter::getBlockSize() {

	return m_buffer.size();
}


} // smtp
} // net
} // vmime


#endif // VMIME_HAVE_MESSAGING_FEATURES && VMIME_HAVE_MESSAGING_PROTO_SMTP
