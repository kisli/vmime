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

#ifndef VMIME_UTILITY_DETAILS_COUNTINGOUTPUTSTREAM_HPP_INCLUDED
#define VMIME_UTILITY_DETAILS_COUNTINGOUTPUTSTREAM_HPP_INCLUDED


#include "vmime/utility/outputStream.hpp"


namespace vmime {
namespace utility {
namespace details {


/** An output stream which only counts the bytes written to it.
  *
  * This is an internal class: it is not part of the public API.
  */
class countingOutputStream : public outputStream {

public:

	countingOutputStream()
		: m_count(0) {

	}

	/** Return the number of bytes written so far.
	  *
	  * @return number of bytes written
	  */
	size_t getCount() const {

		return m_count;
	}

	void flush() override {

	}

protected:

	void writeImpl(const byte_t* const /* data */, const size_t count) override {

		m_count += count;
	}

private:

	size_t m_count;
};


} // details
} // utility
} // vmime


#endif // VMIME_UTILITY_DETAILS_COUNTINGOUTPUTSTREAM_HPP_INCLUDED
