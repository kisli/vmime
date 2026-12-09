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

#ifndef VMIME_UTILITY_DETAILS_BUFFEREDOUTPUTSTREAM_HPP_INCLUDED
#define VMIME_UTILITY_DETAILS_BUFFEREDOUTPUTSTREAM_HPP_INCLUDED


#include "vmime/utility/filteredStream.hpp"

#include <algorithm>
#include <vector>


namespace vmime {
namespace utility {
namespace details {


/** An output stream which buffers the data written to it, so that it is
  * written to the next stream in blocks of the size of the buffer, rather
  * than in many small writes (eg. one system call, or one TLS record, for
  * each write to a socket).
  *
  * The data buffered is written when the stream is flushed, but not when it
  * is destroyed: if an error occurs, the data not written yet is discarded.
  *
  * This is an internal class: it is not part of the public API.
  */
class bufferedOutputStream : public filteredOutputStream {

public:

	/** Construct a new buffered stream for the specified output stream.
	  *
	  * @param os stream into which write the data
	  * @param bufferSize size of the buffer, in bytes (64 KB by default;
	  * 0 is taken as 1)
	  */
	bufferedOutputStream(outputStream& os, const size_t bufferSize = 65536)
		: m_stream(os),
		  m_buffer(std::max(bufferSize, static_cast <size_t>(1))),
		  m_bufferLength(0) {

	}

	outputStream& getNextOutputStream() override {

		return m_stream;
	}

	/** Write the data buffered to the next stream, then flush it.
	  */
	void flush() override {

		writeBuffer();

		m_stream.flush();
	}

	size_t getBlockSize() override {

		return m_buffer.size();
	}

protected:

	void writeImpl(const byte_t* const data, const size_t count) override {

		const byte_t* pos = data;
		const byte_t* const end = data + count;

		while (pos != end) {

			const size_t length = std::min(
				static_cast <size_t>(end - pos), m_buffer.size() - m_bufferLength
			);

			std::copy(pos, pos + length, m_buffer.begin() + m_bufferLength);

			m_bufferLength += length;
			pos += length;

			if (m_bufferLength == m_buffer.size()) {
				writeBuffer();
			}
		}
	}

private:

	// Write the data buffered to the next stream
	void writeBuffer() {

		if (m_bufferLength != 0) {

			m_stream.write(&m_buffer[0], m_bufferLength);
			m_bufferLength = 0;
		}
	}


	outputStream& m_stream;

	std::vector <byte_t> m_buffer;
	size_t m_bufferLength;  // length of the data buffered
};


} // details
} // utility
} // vmime


#endif // VMIME_UTILITY_DETAILS_BUFFEREDOUTPUTSTREAM_HPP_INCLUDED
