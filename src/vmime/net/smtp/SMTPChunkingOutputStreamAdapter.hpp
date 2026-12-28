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

#ifndef VMIME_NET_SMTP_SMTPCHUNKINGOUTPUTSTREAMADAPTER_HPP_INCLUDED
#define VMIME_NET_SMTP_SMTPCHUNKINGOUTPUTSTREAMADAPTER_HPP_INCLUDED


#include "vmime/config.hpp"


#if VMIME_HAVE_MESSAGING_FEATURES && VMIME_HAVE_MESSAGING_PROTO_SMTP


#include "vmime/utility/outputStream.hpp"
#include "vmime/utility/progressListener.hpp"

#include <vector>


namespace vmime {
namespace net {
namespace smtp {


class SMTPConnection;


/** An output stream adapter used with ESMTP CHUNKING extension.
  */
class VMIME_EXPORT SMTPChunkingOutputStreamAdapter : public utility::outputStream {

public:

	SMTPChunkingOutputStreamAdapter(
		const shared_ptr <SMTPConnection>& conn,
		const size_t size,
		utility::progressListener* progress
	);

	void flush();

	/** Cancel the transfer, before the last chunk has been sent: the data
	  * which has not been sent yet is discarded, and so are the chunks
	  * already sent, by resetting the transaction. The connection can then
	  * be used to send another message.
	  */
	void cancel();

	/** Returns whether the transfer can be cancelled with cancel(). It
	  * cannot once the last chunk has been sent, nor after an error while
	  * sending a chunk, as the server may then expect the rest of it.
	  *
	  * @return true if the transfer can be cancelled, false otherwise
	  */
	bool canCancel() const;

	size_t getBlockSize();

protected:

	void writeImpl(const byte_t* const data, const size_t count);

private:

	SMTPChunkingOutputStreamAdapter(const SMTPChunkingOutputStreamAdapter&);


	void sendChunk(const byte_t* const data, const size_t count, const bool last);


	shared_ptr <SMTPConnection> m_connection;

	// Data of the chunk being filled (256 KB): it is allocated on the heap,
	// as the adapter is usually on the stack, which may be small
	std::vector <byte_t> m_buffer;
	size_t m_bufferSize;

	unsigned int m_chunkCount;
	bool m_canCancel;

	size_t m_totalSize;
	size_t m_totalSent;
	utility::progressListener* m_progress;
};


} // smtp
} // net
} // vmime


#endif // VMIME_HAVE_MESSAGING_FEATURES && VMIME_HAVE_MESSAGING_PROTO_SMTP

#endif // VMIME_NET_SMTP_SMTPCHUNKINGOUTPUTSTREAMADAPTER_HPP_INCLUDED
