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

#include "vmime/security/digest/md5/md5MessageDigest.hpp"

#include <algorithm>
#include <cstring>


// MD5 message-digest algorithm, implemented from its description
// in RFC 1321, section 3.


namespace vmime {
namespace security {
namespace digest {
namespace md5 {


namespace {


// Amount of the left rotation in each step, per round (section 3.4)
const unsigned int ROTATIONS[4][4] = {
	{ 7, 12, 17, 22 },
	{ 5,  9, 14, 20 },
	{ 4, 11, 16, 23 },
	{ 6, 10, 15, 21 }
};

// T[i] = floor(4294967296 * abs(sin(i + 1))), for i = 0..63 (section 3.4)
const vmime_uint32 T[64] = {
	0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee,
	0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
	0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be,
	0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
	0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa,
	0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
	0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed,
	0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
	0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c,
	0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
	0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05,
	0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
	0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039,
	0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
	0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
	0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391
};


inline vmime_uint32 rotateLeft(const vmime_uint32 x, const unsigned int n) {

	return (x << n) | (x >> (32 - n));
}


} // namespace


md5MessageDigest::md5MessageDigest() {

	init();
}


void md5MessageDigest::reset() {

	init();
}


void md5MessageDigest::init() {

	// Initial values of the A, B, C and D buffers (section 3.3)
	m_state[0] = 0x67452301;
	m_state[1] = 0xefcdab89;
	m_state[2] = 0x98badcfe;
	m_state[3] = 0x10325476;

	m_length = 0;

	std::memset(m_buffer, 0, sizeof(m_buffer));
	std::memset(m_digest, 0, sizeof(m_digest));
}


void md5MessageDigest::update(const byte_t b) {

	update(&b, 1);
}


void md5MessageDigest::update(const string& s) {

	update(reinterpret_cast <const byte_t*>(s.data()), s.length());
}


void md5MessageDigest::update(const byte_t* buffer, const size_t offset, const size_t len) {

	update(buffer + offset, len);
}


void md5MessageDigest::update(const byte_t* buffer, const size_t len) {

	if (len == 0) {
		return;
	}

	size_t buffered = static_cast <size_t>(m_length % 64);
	size_t pos = 0;

	m_length += len;

	// Complete the block started by a previous call
	if (buffered != 0) {

		pos = std::min(len, 64 - buffered);

		std::memcpy(m_buffer + buffered, buffer, pos);

		if (buffered + pos < 64) {
			return;
		}

		processBlock(m_buffer);
	}

	// Process complete blocks directly from the input
	for ( ; len - pos >= 64 ; pos += 64) {
		processBlock(buffer + pos);
	}

	// Keep the remaining bytes until the next call
	std::memcpy(m_buffer, buffer + pos, len - pos);
}


void md5MessageDigest::finalize() {

	// Length of the message in bits, before padding, modulo 2^64 (section 3.2)
	const vmime_uint64 bitLength = m_length * 8;

	// Pad with a "1" bit followed by "0" bits, so that the length is
	// congruent to 448 bits (56 bytes), modulo 512 bits (section 3.1)
	static const byte_t padding[64] = { 0x80 };

	const size_t buffered = static_cast <size_t>(m_length % 64);
	update(padding, buffered < 56 ? 56 - buffered : 120 - buffered);

	// Append the length, low-order byte first (section 3.2)
	byte_t lengthBytes[8];

	for (unsigned int i = 0 ; i < 8 ; ++i) {
		lengthBytes[i] = static_cast <byte_t>(bitLength >> (8 * i));
	}

	update(lengthBytes, 8);

	// The digest is A, B, C, D, each low-order byte first (section 3.5)
	for (unsigned int i = 0 ; i < 16 ; ++i) {
		m_digest[i] = static_cast <byte_t>(m_state[i / 4] >> (8 * (i % 4)));
	}
}


void md5MessageDigest::finalize(const string& s) {

	update(s);
	finalize();
}


void md5MessageDigest::finalize(const byte_t* buffer, const size_t len) {

	update(buffer, len);
	finalize();
}


void md5MessageDigest::finalize(
	const byte_t* buffer,
	const size_t offset,
	const size_t len
) {

	update(buffer, offset, len);
	finalize();
}


void md5MessageDigest::processBlock(const byte_t* block) {

	// Split the 64-byte block into sixteen words, low-order byte first
	vmime_uint32 x[16];

	for (unsigned int i = 0 ; i < 16 ; ++i) {

		x[i] = static_cast <vmime_uint32>(block[4 * i])
			| (static_cast <vmime_uint32>(block[4 * i + 1]) << 8)
			| (static_cast <vmime_uint32>(block[4 * i + 2]) << 16)
			| (static_cast <vmime_uint32>(block[4 * i + 3]) << 24);
	}

	vmime_uint32 a = m_state[0];
	vmime_uint32 b = m_state[1];
	vmime_uint32 c = m_state[2];
	vmime_uint32 d = m_state[3];

	// Four rounds of 16 steps (section 3.4). After each step, the buffers
	// rotate: the new value goes to B, and the others shift by one place.
	for (unsigned int step = 0 ; step < 64 ; ++step) {

		const unsigned int round = step / 16;

		vmime_uint32 f;  // value of the auxiliary function F, G, H or I
		unsigned int k;  // index of the word of the block

		switch (round) {

			case 0:

				f = (b & c) | (~b & d);
				k = step;
				break;

			case 1:

				f = (b & d) | (c & ~d);
				k = (5 * step + 1) % 16;
				break;

			case 2:

				f = b ^ c ^ d;
				k = (3 * step + 5) % 16;
				break;

			default:

				f = c ^ (b | ~d);
				k = (7 * step) % 16;
				break;
		}

		const vmime_uint32 newB = b + rotateLeft(a + f + x[k] + T[step], ROTATIONS[round][step % 4]);

		a = d;
		d = c;
		c = b;
		b = newB;
	}

	m_state[0] += a;
	m_state[1] += b;
	m_state[2] += c;
	m_state[3] += d;
}


size_t md5MessageDigest::getDigestLength() const {

	return 16;
}


const byte_t* md5MessageDigest::getDigest() const {

	return m_digest;
}


} // md5
} // digest
} // security
} // vmime
