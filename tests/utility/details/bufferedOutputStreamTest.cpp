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

#include "vmime/utility/details/bufferedOutputStream.hpp"


VMIME_TEST_SUITE_BEGIN(bufferedOutputStreamTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testSmallWrites)
		VMIME_TEST(testLargeWrite)
		VMIME_TEST(testFlush)
		VMIME_TEST(testNotWrittenOnDestruction)
		VMIME_TEST(testDefaultBufferSize)
		VMIME_TEST(testBufferSizeZero)
	VMIME_TEST_LIST_END


	typedef vmime::utility::details::bufferedOutputStream BUFFER;


	// Output stream which records each write, and counts the flushes
	class recordingOutputStream : public vmime::utility::outputStream {

	public:

		recordingOutputStream()
			: m_flushCount(0) {

		}

		void flush() override {

			++m_flushCount;
		}

		const std::vector <std::string>& getWrites() const {

			return m_writes;
		}

		size_t getFlushCount() const {

			return m_flushCount;
		}

	protected:

		void writeImpl(const vmime::byte_t* const data, const size_t count) override {

			m_writes.push_back(std::string(data, data + count));
		}

	private:

		std::vector <std::string> m_writes;
		size_t m_flushCount;
	};


	// Small writes are only written once the buffer is full
	void testSmallWrites() {

		recordingOutputStream ros;
		BUFFER bos(ros, 4);

		bos.write("ab", 2);
		VASSERT_EQ("1", 0, ros.getWrites().size());

		bos.write("cd", 2);
		VASSERT_EQ("2.1", 1, ros.getWrites().size());
		VASSERT_EQ("2.2", "abcd", ros.getWrites()[0]);

		bos.write("e", 1);
		VASSERT_EQ("3", 1, ros.getWrites().size());

		bos.flush();
		VASSERT_EQ("4.1", 2, ros.getWrites().size());
		VASSERT_EQ("4.2", "e", ros.getWrites()[1]);
	}

	// A write larger than the buffer is written in blocks of the size of
	// the buffer
	void testLargeWrite() {

		recordingOutputStream ros;
		BUFFER bos(ros, 4);

		bos.write("x", 1);
		bos.write("abcdefghij", 10);

		VASSERT_EQ("1.1", 2, ros.getWrites().size());
		VASSERT_EQ("1.2", "xabc", ros.getWrites()[0]);
		VASSERT_EQ("1.3", "defg", ros.getWrites()[1]);

		bos.flush();

		VASSERT_EQ("2.1", 3, ros.getWrites().size());
		VASSERT_EQ("2.2", "hij", ros.getWrites()[2]);
	}

	// Flushing writes the data buffered, if any, then flushes the next stream
	void testFlush() {

		recordingOutputStream ros;
		BUFFER bos(ros, 4);

		bos.flush();

		VASSERT_EQ("1.1", 0, ros.getWrites().size());
		VASSERT_EQ("1.2", 1, ros.getFlushCount());

		bos.write("ab", 2);
		bos.flush();
		bos.flush();

		VASSERT_EQ("2.1", 1, ros.getWrites().size());
		VASSERT_EQ("2.2", "ab", ros.getWrites()[0]);
		VASSERT_EQ("2.3", 3, ros.getFlushCount());
	}

	// The data buffered is discarded if the stream is not flushed (eg. after
	// an error)
	void testNotWrittenOnDestruction() {

		recordingOutputStream ros;

		{
			BUFFER bos(ros, 4);
			bos.write("ab", 2);
		}

		VASSERT_EQ("1", 0, ros.getWrites().size());
		VASSERT_EQ("2", 0, ros.getFlushCount());
	}

	// The default buffer size is 64 KB, which is also the block size
	void testDefaultBufferSize() {

		recordingOutputStream ros;
		BUFFER bos(ros);

		const std::string data(100000, 'x');
		bos.write(data.data(), data.length());
		bos.flush();

		VASSERT_EQ("1", 65536, bos.getBlockSize());
		VASSERT_EQ("2", 2, ros.getWrites().size());
		VASSERT_EQ("3", 65536, ros.getWrites()[0].length());
		VASSERT_EQ("4", 100000 - 65536, ros.getWrites()[1].length());
	}

	// A buffer size of 0 is taken as 1
	void testBufferSizeZero() {

		recordingOutputStream ros;
		BUFFER bos(ros, 0);

		bos.write("ab", 2);

		VASSERT_EQ("1", 1, bos.getBlockSize());
		VASSERT_EQ("2", 2, ros.getWrites().size());
		VASSERT_EQ("3", "a", ros.getWrites()[0]);
		VASSERT_EQ("4", "b", ros.getWrites()[1]);
	}

VMIME_TEST_SUITE_END
