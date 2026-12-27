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

#include "vmime/utility/details/progressOutputStream.hpp"


VMIME_TEST_SUITE_BEGIN(progressOutputStreamTest)

	VMIME_TEST_LIST_BEGIN
		VMIME_TEST(testDataWritten)
		VMIME_TEST(testNotifiedByBlocks)
		VMIME_TEST(testTotalNotLowerThanCount)
		VMIME_TEST(testNoData)
		VMIME_TEST(testNotStoppedOnError)
		VMIME_TEST(testNoListener)
		VMIME_TEST(testDefaultBlockSize)
		VMIME_TEST(testBlockSizeZero)
	VMIME_TEST_LIST_END


	typedef vmime::utility::details::progressOutputStream PROGRESS;


	// The data is written to the next stream as is, and counted
	void testDataWritten() {

		vmime::string data;
		vmime::utility::outputStreamStringAdapter os(data);

		recordingProgressListener listener;
		PROGRESS ps(os, &listener, 5, 4);

		ps.write("ab", 2);
		ps.write("cde", 3);

		VASSERT_EQ("data", "abcde", data);
		VASSERT_EQ("count", 5, ps.getCount());
	}

	// The listener is notified when the stream is constructed, then each
	// time a block has been written since the previous notification, rather
	// than for each write, then of the rest when the stream is stopped
	void testNotifiedByBlocks() {

		vmime::string data;
		vmime::utility::outputStreamStringAdapter os(data);

		recordingProgressListener listener;
		PROGRESS ps(os, &listener, 10, 4);

		VASSERT_EQ("1", "start 10", listener.toString());

		ps.write("ab", 2);
		ps.write("c", 1);

		VASSERT_EQ("2", "start 10", listener.toString());

		ps.write("def", 3);

		VASSERT_EQ("3", "start 10, progress 6/10", listener.toString());

		ps.write("ghij", 4);

		VASSERT_EQ("4", "start 10, progress 6/10, progress 10/10", listener.toString());

		// Everything has already been notified
		ps.stop();

		VASSERT_EQ("5", "start 10, progress 6/10, progress 10/10, stop 10", listener.toString());

		// The rest is notified before stopping
		recordingProgressListener listener2;
		PROGRESS ps2(os, &listener2, 10, 4);

		ps2.write("abcde", 5);
		ps2.write("fg", 2);
		ps2.stop();

		VASSERT_EQ("6", "start 10, progress 5/10, progress 7/10, stop 7", listener2.toString());
	}

	// The total notified is the number of bytes written, if it is greater
	// than the expected number (eg. if it is not known)
	void testTotalNotLowerThanCount() {

		vmime::string data;
		vmime::utility::outputStreamStringAdapter os(data);

		recordingProgressListener listener;
		PROGRESS ps(os, &listener, 0, 4);

		ps.write("abcd", 4);
		ps.write("ef", 2);
		ps.stop();

		VASSERT_EQ("1", "start 0, progress 4/4, progress 6/6, stop 6", listener.toString());
	}

	void testNoData() {

		vmime::string data;
		vmime::utility::outputStreamStringAdapter os(data);

		recordingProgressListener listener;
		PROGRESS ps(os, &listener, 0, 4);

		ps.stop();

		VASSERT_EQ("1", "start 0, stop 0", listener.toString());
		VASSERT_EQ("2", 0, ps.getCount());
	}

	// If the next stream fails, the data is not counted, and the operation
	// is not notified as stopped
	void testNotStoppedOnError() {

		failingOutputStream os;

		recordingProgressListener listener;

		{
			PROGRESS ps(os, &listener, 10, 4);

			VASSERT_THROW("write", ps.write("abcd", 4), vmime::exception);
			VASSERT_EQ("count", 0, ps.getCount());
		}

		VASSERT_EQ("notifications", "start 10", listener.toString());
	}

	// The bytes are counted even without a listener
	void testNoListener() {

		vmime::string data;
		vmime::utility::outputStreamStringAdapter os(data);

		PROGRESS ps(os, NULL, 0, 4);

		ps.write("abcde", 5);
		ps.stop();

		VASSERT_EQ("data", "abcde", data);
		VASSERT_EQ("count", 5, ps.getCount());
	}

	// The progress is notified every 64 KB by default
	void testDefaultBlockSize() {

		vmime::string data;
		vmime::utility::outputStreamStringAdapter os(data);

		recordingProgressListener listener;
		PROGRESS ps(os, &listener, 100000);

		const vmime::string block(65535, 'x');

		ps.write(block.data(), block.length());
		VASSERT_EQ("1", "start 100000", listener.toString());

		ps.write("x", 1);
		VASSERT_EQ("2", "start 100000, progress 65536/100000", listener.toString());
	}

	// A block size of 0 is taken as 1
	void testBlockSizeZero() {

		vmime::string data;
		vmime::utility::outputStreamStringAdapter os(data);

		recordingProgressListener listener;
		PROGRESS ps(os, &listener, 2, 0);

		ps.write("a", 1);
		ps.write("b", 1);
		ps.stop();

		VASSERT_EQ("1", "start 2, progress 1/2, progress 2/2, stop 2", listener.toString());
	}

VMIME_TEST_SUITE_END
