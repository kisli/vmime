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

#ifndef VMIME_UTILITY_DETAILS_PROGRESSOUTPUTSTREAM_HPP_INCLUDED
#define VMIME_UTILITY_DETAILS_PROGRESSOUTPUTSTREAM_HPP_INCLUDED


#include "vmime/utility/filteredStream.hpp"
#include "vmime/utility/progressListener.hpp"

#include <algorithm>


namespace vmime {
namespace utility {
namespace details {


/** An output stream which counts the bytes written to it, and notifies a
  * progress listener of them, as they are written to the next stream.
  *
  * The listener are notified that the operation starts when the stream is
  * constructed, of the progress each time a block of data has been written
  * since the previous notification, rather than for each write (eg. 4 bytes
  * at a time by the Base64 encoder), and that the operation stops when
  * stop() is called, but not when the stream is destroyed: if an error
  * occurs, the operation is not notified as stopped.
  *
  * The total notified is the expected number of bytes, or the number of
  * bytes written if it is greater (eg. if the expected number is not known).
  *
  * This is an internal class: it is not part of the public API.
  */
class progressOutputStream : public filteredOutputStream {

public:

	/** Construct a new progress stream for the specified output stream, and
	  * notify the listener that the operation starts.
	  *
	  * @param os stream into which write the data
	  * @param progress listener to notify, or NULL if not used (the bytes
	  * written are still counted)
	  * @param total expected number of bytes, or 0 if not known
	  * @param blockSize number of bytes written between two notifications
	  * of the progress (64 KB by default; 0 is taken as 1)
	  */
	progressOutputStream(
		outputStream& os,
		progressListener* progress,
		const size_t total,
		const size_t blockSize = 65536
	)
		: m_stream(os),
		  m_progress(progress),
		  m_total(total),
		  m_blockSize(std::max(blockSize, static_cast <size_t>(1))),
		  m_count(0),
		  m_notifiedCount(0) {

		if (m_progress) {
			m_progress->start(m_total);
		}
	}

	outputStream& getNextOutputStream() override {

		return m_stream;
	}

	void flush() override {

		m_stream.flush();
	}

	/** Return the number of bytes writen so far.
	  *
	  * @return number of bytes written
	  */
	size_t getCount() const {

		return m_count;
	}

	/** Notify the listener of the bytes written since the previous
	  * notification, if any, then that the operation stops.
	  */
	void stop() {

		if (m_progress) {

			if (m_count != m_notifiedCount) {
				notifyProgress();
			}

			m_progress->stop(m_count);
		}
	}

protected:

	void writeImpl(const byte_t* const data, const size_t count) override {

		m_stream.write(data, count);

		m_count += count;

		if (m_progress && m_count - m_notifiedCount >= m_blockSize) {
			notifyProgress();
		}
	}

private:

	void notifyProgress() {

		m_progress->progress(m_count, std::max(m_total, m_count));

		m_notifiedCount = m_count;
	}


	outputStream& m_stream;
	progressListener* const m_progress;

	const size_t m_total;
	const size_t m_blockSize;

	size_t m_count;          // number of bytes written
	size_t m_notifiedCount;  // number of bytes notified to the listener
};


} // details
} // utility
} // vmime


#endif // VMIME_UTILITY_DETAILS_PROGRESSOUTPUTSTREAM_HPP_INCLUDED
