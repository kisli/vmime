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

#include "vmime/parameter.hpp"
#include "vmime/parserHelpers.hpp"

#include "vmime/text.hpp"
#include "vmime/encoding.hpp"
#include "vmime/wordEncoder.hpp"

#include "vmime/utility/outputStreamAdapter.hpp"
#include "vmime/utility/outputStreamStringAdapter.hpp"
#include "vmime/utility/stringUtils.hpp"
#include "vmime/utility/details/classicOStringStream.hpp"

#include <algorithm>


namespace vmime {


parameter::parameter(const string& name)
	: m_name(name),
	  m_value(make_shared <word>()) {

}


parameter::parameter(const string& name, const word& value)
	: m_name(name),
	  m_value(make_shared <word>(value)) {

}


parameter::parameter(const string& name, const string& value)
	: m_name(name),
	  m_value(make_shared <word>(value)) {

}


parameter::parameter(const parameter&)
	: component() {

}


shared_ptr <component> parameter::clone() const {

	shared_ptr <parameter> p = make_shared <parameter>(m_name);
	p->copyFrom(*this);

	return (p);
}


void parameter::copyFrom(const component& other) {

	const parameter& param = dynamic_cast <const parameter&>(other);

	m_name = param.m_name;
	m_value->copyFrom(*param.m_value);
}


parameter& parameter::operator=(const parameter& other) {

	copyFrom(other);
	return (*this);
}


const string& parameter::getName() const {

	return m_name;
}


const word& parameter::getValue() const {

	return *m_value;
}


void parameter::setValue(const component& value) {

	utility::details::classicOStringStream oss;
	utility::outputStreamAdapter vos(oss);

	value.generate(vos);

	setValue(word(oss.str(), vmime::charsets::US_ASCII));
}


void parameter::setValue(const word& value) {

	*m_value = value;
}


void parameter::parseImpl(
	parsingContext& ctx,
	const string& buffer,
	const size_t position,
	const size_t end,
	size_t* newPosition
) {

	m_value->setBuffer(string(buffer.begin() + position, buffer.begin() + end));

	m_value->setCharset(word::unencodedCharset(ctx, m_value->getBuffer()));

	if (newPosition) {
		*newPosition = end;
	}
}


void parameter::parse(
	parsingContext& ctx,
	const std::vector <valueChunk>& chunks
) {

	bool foundCharsetChunk = false;

	charset ch(charsets::US_ASCII);
	string lang;

	utility::details::classicOStringStream value;

	for (std::vector <valueChunk>::size_type i = 0 ; i < chunks.size() ; ++i) {

		const valueChunk& chunk = chunks[i];

		// Decode following data
		if (chunk.encoded) {

			const size_t len = chunk.data.length();
			size_t pos = 0;

			// If this is the first encoded chunk, extract charset
			// and language information
			if (!foundCharsetChunk) {

				// Eg. "us-ascii'en'This%20is%20even%20more%20"
				size_t q = chunk.data.find_first_of('\'');

				if (q != string::npos) {

					const string chs = chunk.data.substr(0, q);

					if (!chs.empty()) {
						ch = charset(chs);
					}

					++q;
					pos = q;
				}

				q = chunk.data.find_first_of('\'', pos);

				if (q != string::npos) {

					// Extract language
					lang = chunk.data.substr(pos, q - pos);

					++q;
					pos = q;
				}

				foundCharsetChunk = true;
			}

			for (size_t i = pos ; i < len ; ++i) {

				const char c = chunk.data[i];

				if (c == '%' && i + 2 < len) {

					unsigned int v = 0;

					// First char
					switch (chunk.data[i + 1]) {

						case 'a': case 'A': v += 10; break;
						case 'b': case 'B': v += 11; break;
						case 'c': case 'C': v += 12; break;
						case 'd': case 'D': v += 13; break;
						case 'e': case 'E': v += 14; break;
						case 'f': case 'F': v += 15; break;
						default: // assume 0-9

							v += (chunk.data[i + 1] - '0');
							break;
					}

					v *= 16;

					// Second char
					switch (chunk.data[i + 2]) {

						case 'a': case 'A': v += 10; break;
						case 'b': case 'B': v += 11; break;
						case 'c': case 'C': v += 12; break;
						case 'd': case 'D': v += 13; break;
						case 'e': case 'E': v += 14; break;
						case 'f': case 'F': v += 15; break;
						default: // assume 0-9

							v += (chunk.data[i + 2] - '0');
							break;
					}

					value << static_cast <char>(v);

					i += 2; // skip next 2 chars

				} else {

					value << c;
				}
			}

		// Simply copy data, as it is not encoded
		} else {

			// This syntax is non-standard (expressly prohibited
			// by RFC-2047), but is used by Mozilla:
			//
    		// Content-Type: image/png;
			//    name="=?us-ascii?Q?Logo_VMime=2Epng?="

			// Using 'vmime::text' to parse the data is safe even
			// if the data is not encoded, because it can recover
			// from parsing errors.
			vmime::text t;
			t.parse(ctx, chunk.data);

			if (t.getWordCount() != 0) {

				value << t.getWholeBuffer();

				if (!foundCharsetChunk) {

					// This is still wrong. Each word can have it's own charset, and can
					// be mixed (eg. iso-8859-1 and iso-2022-jp), but very unlikely. Real
					// fix is to have parameters store a vmime::text instead of a
					// vmime::word in m_value. But that changes the interface.
					// Likewise for the language of encoded words (RFC 2231, section 5).
					for (size_t i = 0 ; i < t.getWordCount() ; ++i) {

						const shared_ptr <const word> w = t.getWordAt(i);

						if (w->getCharset() != ch && ch == charsets::US_ASCII) {
							ch = w->getCharset();
						}

						if (lang.empty()) {
							lang = w->getLanguage();
						}
					}
				}
			}
		}
	}

	m_value->setBuffer(value.str());
	m_value->setCharset(ch);
	m_value->setLanguage(lang);
}


// Whether "c" cannot be written as is in a parameter value: control characters
// other than tab are not allowed in a quoted-string (RFC 5322, section 3.2.4),
// and CR or LF would end the header field
static bool isControlOtherThanTab(const char_t c) {

	return parserHelpers::isControl(c) && c != '\t';
}


// Flags to generate a parameter value as a word: RFC 2047 encoded
// words only if they are needed, else folded at white-space
static int getWordFlags(const generationContext& ctx, const word& value) {

	const string& buffer = value.getBuffer();

	// Quotes and backslashes are not escaped in an unencoded word, nor
	// control characters
	if (wordEncoder::isEncodingNeeded(ctx, buffer, value.getCharset(), value.getLanguage()) ||
	    buffer.find_first_of("\"\\") != string::npos ||
	    std::find_if(buffer.begin(), buffer.end(), isControlOtherThanTab) != buffer.end()) {

		return text::FORCE_ENCODING;
	}

	return text::FORCE_NO_ENCODING;
}


// Generate "value" as a word which starts at "pos"
static string generateWordValue(
	const generationContext& ctx,
	const word& value,
	const int flags,
	const size_t pos
) {

	// Leave room for a closing quote and a ';' after it
	generationContext valueCtx(ctx);

	if (ctx.getMaxLineLength() != lineLengthLimits::infinite && ctx.getMaxLineLength() > 2) {
		valueCtx.setMaxLineLength(ctx.getMaxLineLength() - 2);
	}

	string buffer;
	utility::outputStreamStringAdapter os(buffer);

	value.generate(valueCtx, os, pos, NULL, flags, NULL);

	return buffer;
}


// Position on the current line after writing "str" at "pos"
static size_t positionAfter(const string& str, const size_t pos) {

	const size_t lastLF = str.rfind('\n');

	return (lastLF == string::npos) ? pos + str.length() : str.length() - lastLF - 1;
}


// Whether "c" is percent-encoded in an extended parameter value: only an
// attribute-char may be written as is, that is a US-ASCII character other
// than space, controls, '*', ''', '%' and tspecials (RFC 2231, section 7)
static bool needsRFC2231Encoding(const char_t c) {

	if (!parserHelpers::isPrint(c) || c == ' ') {
		return true;
	}

	switch (c) {

		case '*':
		case '\'':
		case '%':
		// tspecials (RFC 2045, section 5.1)
		case '(':
		case ')':
		case '<':
		case '>':
		case '@':
		case ',':
		case ';':
		case ':':
		case '\\':
		case '"':
		case '/':
		case '[':
		case ']':
		case '?':
		case '=':

			return true;

		default:

			return false;
	}
}


// Whether all bytes of a value in "ch" are percent-encoded in an extended
// parameter: in charsets for which Base64 is recommended (ISO-2022), bytes
// in the ASCII range do not stand for ASCII characters
static bool needsRFC2231EncodingOfAllBytes(const charset& ch) {

	encoding recommendedEnc;

	return ch.getRecommendedEncoding(recommendedEnc) &&
	       recommendedEnc == encoding(encodingTypes::BASE64);
}


void parameter::generateImpl(
	const generationContext& ctx,
	utility::outputStream& os,
	const size_t curLinePos,
	size_t* newLinePos
) const {

	const string& name = m_name;
	const string& value = m_value->getBuffer();

	// For compatibility with implementations that do not understand RFC-2231,
	// we may also generate a normal "7bit/us-ascii" parameter
	generationContext::EncodedParameterValueModes
		genMode = ctx.getEncodedParameterValueMode();

#if VMIME_ALWAYS_GENERATE_7BIT_PARAMETER
	genMode = generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047;
#endif

	// [By Eugene A. Shatokhin]
	// Note that if both the normal "7bit/us-ascii" value and the extended
	// value are present, the latter can be ignored by mail processing systems.
	// This may lead to annoying problems, for example, with strange names of
	// attachments with all but 7-bit ascii characters removed, etc. To avoid
	// this, I would suggest not to create "7bit/us-ascii" value if the extended
	// value is to be generated.

	// A stream for a temporary storage
	string sevenBitBuffer;
	utility::outputStreamStringAdapter sevenBitStream(sevenBitBuffer);

	size_t pos = curLinePos;

	if (pos + name.length() + 10 + value.length() > ctx.getMaxLineLength()) {

		sevenBitStream << NEW_LINE_SEQUENCE;
		pos = NEW_LINE_SEQUENCE_LENGTH;
	}

	// A token cannot be empty: an empty value is a quoted-string (RFC 2045,
	// section 5.1), and it is never encoded, as there is nothing to encode
	const bool emptyValue = value.empty();

	bool needQuoting = emptyValue;
	bool needQuotedPrintable = false;
	size_t valueLength = 0;

	for (size_t i = 0 ; i < value.length() ; ++i) {

		// Use worst-case length name.length()+2 for 'name=' part of line
		if (pos + name.length() + 2 + valueLength < ctx.getMaxLineLength() - 4) {
			++valueLength;
		}

		switch (value[i]) {

			// Characters that need to be quoted _and_ escaped
			case '"':
			case '\\':
			// Other characters that need quoting
			case ' ':
			case '\t':
			case '(':
			case ')':
			case '<':
			case '>':
			case '@':
			case ',':
			case ';':
			case ':':
			case '/':
			case '[':
			case ']':
			case '?':
			case '=':

				needQuoting = true;
				break;

			default:

				// 8-bit and control characters cannot be written as is
				if (!parserHelpers::isAscii(value[i]) || isControlOtherThanTab(value[i])) {
					needQuotedPrintable = true;
					needQuoting = true;
				}

				break;
		}
	}

	const bool cutValue = (valueLength != value.length());  // has the value been cut?

	// Send the value as RFC 2047 encoded words if needed, so that outlook
	// express et.al. will understand the real filename (this is non-standard,
	// RFC 2047 section 5), else fold it at white-space
	const bool wordValue =
		!emptyValue &&
		(needQuotedPrintable || cutValue || !m_value->getLanguage().empty()) &&
		genMode != generationContext::PARAMETER_VALUE_NO_ENCODING;

	const int wordFlags = wordValue ? getWordFlags(ctx, *m_value) : 0;

	// Encoded words contain tspecials ('=', '?'), which are not
	// allowed in a token (RFC 2045 section 5.1)
	if (wordFlags & text::FORCE_ENCODING) {
		needQuoting = true;
	}

	const size_t namePos = pos;

	if (needQuoting) {

		sevenBitStream << name << "=\"";
		pos += name.length() + 2;

	} else {

		sevenBitStream << name << "=";
		pos += name.length() + 1;
	}

	// Values which are encoded as a whole are only sent in an extended parameter
	const bool encodeAllBytes = !emptyValue && needsRFC2231EncodingOfAllBytes(m_value->getCharset());
	bool extended = encodeAllBytes;

	if (wordValue) {

		// Not output if there is only an extended parameter
		if (genMode != generationContext::PARAMETER_VALUE_RFC2231_ONLY) {

			string wordBuffer = generateWordValue(ctx, *m_value, wordFlags, pos);

			// A fold before the first encoded word would add a space
			// to the value: rather fold before the parameter
			if ((wordFlags & text::FORCE_ENCODING) &&
			    wordBuffer.compare(0, CRLF.length(), CRLF) == 0) {

				if (namePos > NEW_LINE_SEQUENCE_LENGTH) {

					sevenBitBuffer.clear();
					sevenBitStream << NEW_LINE_SEQUENCE << name << "=\"";
					pos = NEW_LINE_SEQUENCE_LENGTH + name.length() + 2;

					wordBuffer = generateWordValue(ctx, *m_value, wordFlags, pos);
				}

				// Not even enough room on a new line: let it be longer
				if (wordBuffer.compare(0, CRLF.length(), CRLF) == 0) {
					wordBuffer.erase(0, NEW_LINE_SEQUENCE.length());
				}
			}

			sevenBitStream << wordBuffer;
			pos = positionAfter(wordBuffer, pos);
		}

		extended = true;		// also send with RFC-2231 encoding

	} else {

		string plainValue;

		for (size_t i = 0 ; i < value.length() ; ++i) {

			const char c = value[i];

			if (/* needQuoting && */ (c == '"' || c == '\\')) {  // 'needQuoting' is implicit

				plainValue += '\\';  // escape 'x' with '\x'
				plainValue += c;

			} else if (parserHelpers::isAscii(c) && !isControlOtherThanTab(c)) {

				plainValue += c;

			} else {

				extended = true;
			}
		}

		// Do not chop off a value which does not fit on the line (in the
		// NO_ENCODING mode), but fold it at white-space in the quoted-string
		// (RFC 5322, section 3.2.4), or write it on a longer line
		if (cutValue) {

			plainValue = generateWordValue(
				ctx, word(plainValue, charsets::US_ASCII), text::FORCE_NO_ENCODING, pos
			);
		}

		sevenBitStream << plainValue;
		pos = positionAfter(plainValue, pos);

	} // !needQuotedPrintable

	if (needQuoting) {

		sevenBitStream << '"';
		++pos;
	}

	if (genMode == generationContext::PARAMETER_VALUE_RFC2047_ONLY ||
	    genMode == generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047) {

		os << sevenBitBuffer;
	}

	// Also generate an extended parameter if the value contains 8-bit characters
	// or is too long for a single line
	if ((extended || cutValue) &&
		genMode != generationContext::PARAMETER_VALUE_NO_ENCODING &&
	    genMode != generationContext::PARAMETER_VALUE_RFC2047_ONLY) {


		if (genMode == generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047) {

			os << ';';
			++pos;

		} else {

			// The data output to 'sevenBitBuffer' will be discarded in this case
			pos = curLinePos;
		}

		/* RFC-2231
		 * ========
		 *
		 * Content-Type: message/external-body; access-type=URL;
		 *    URL*0="ftp://";
		 *    URL*1="cs.utk.edu/pub/moore/bulk-mailer/bulk-mailer.tar"
		 *
		 * Content-Type: application/x-stuff;
		 *    title*=us-ascii'en-us'This%20is%20%2A%2A%2Afun%2A%2A%2A
		 *
		 * Content-Type: application/x-stuff;
		 *    title*0*=us-ascii'en'This%20is%20even%20more%20
		 *    title*1*=%2A%2A%2Afun%2A%2A%2A%20
		 *    title*2="isn't it!"
		 */

		// Check whether there is enough space for the first section:
		// parameter name, section identifier, charset, language and
		// separators + at least 5 characters for the value
		const size_t firstSectionLength =
			  name.length() + 4 /* *0*= */ + 2 /* '' */
			+ m_value->getCharset().getName().length()
			+ m_value->getLanguage().length();

		if (pos + firstSectionLength + 5 >= ctx.getMaxLineLength()) {

			os << NEW_LINE_SEQUENCE;
			pos = NEW_LINE_SEQUENCE_LENGTH;
		}

		// Split text into multiple sections that fit on one line;
		// the first section starts at the current position
		int sectionCount = 0;
		std::vector <string> sectionText;

		string currentSection;
		size_t currentSectionLength = pos + firstSectionLength;

		for (size_t i = 0 ; i < value.length() ; ++i) {

			// Check whether we should start a new line (taking into
			// account the next character will be encoded = worst case)
			if (currentSectionLength + 3 >= ctx.getMaxLineLength()) {

				sectionText.push_back(currentSection);
				sectionCount++;

				currentSection.clear();
				currentSectionLength = NEW_LINE_SEQUENCE_LENGTH + name.length() + 6;
			}

			// Output next character
			const char_t c = value[i];

			if (encodeAllBytes || needsRFC2231Encoding(c)) {

				const int h1 = static_cast <unsigned char>(c) / 16;
				const int h2 = static_cast <unsigned char>(c) % 16;

				currentSection += '%';
				currentSection += "0123456789ABCDEF"[h1];
				currentSection += "0123456789ABCDEF"[h2];

				currentSectionLength += 3;

			} else {

				currentSection += value[i];

				++currentSectionLength;
			}
		}

		if (!currentSection.empty()) {

			sectionText.push_back(currentSection);
			sectionCount++;
		}

		// Output sections
		for (int sectionNumber = 0 ; sectionNumber < sectionCount ; ++sectionNumber) {

			os << name;
			pos += name.length();

			if (sectionCount != 1) {  // no section specifier when only a single one

				const string number = utility::stringUtils::toString(sectionNumber);
				os << '*' << number;
				pos += 1 + number.length();
			}

			os << "*=";
			pos += 2;

			if (sectionNumber == 0) {

				os << m_value->getCharset().getName();
				os << '\'' << m_value->getLanguage() << '\'';
				pos += m_value->getCharset().getName().length()
					+ m_value->getLanguage().length() + 2;
			}

			os << sectionText[sectionNumber];
			pos += sectionText[sectionNumber].length();

			if (sectionNumber + 1 < sectionCount) {

				os << ';';
				os << NEW_LINE_SEQUENCE;
				pos = NEW_LINE_SEQUENCE_LENGTH;
			}
		}

	} else if (!(genMode == generationContext::PARAMETER_VALUE_RFC2047_ONLY ||
	             genMode == generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047)) {

		// The value does not contain 8-bit characters and
		// is short enough for a single line.
		// "7bit/us-ascii" will suffice in this case.

		// Output what has been stored in temporary buffer so far
		os << sevenBitBuffer;
	}

	if (newLinePos) {
		*newLinePos = pos;
	}
}


size_t parameter::getGeneratedSize(const generationContext& ctx) {

	const string& name = m_name;
	const string& value = m_value->getBuffer();

	const size_t valueLength = value.length();

	// Compute generated length in the very worst case

	// Non-encoded parameter + value (worst case: fold + quoting + escaping,
	// or white-space replaced with a fold)
	size_t len = NEW_LINE_SEQUENCE.length() + name.length() + 1 /* = */ + 2 /* "" */
		+ valueLength * 3 + 1 /* ; */;

	generationContext::EncodedParameterValueModes
		genMode = ctx.getEncodedParameterValueMode();

#if VMIME_ALWAYS_GENERATE_7BIT_PARAMETER
	genMode = generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047;
#endif

	// Or the value as a word (RFC 2047 encoded words or folded): as generated
	// on a new line, + one more word if it starts further on the line
	if (genMode == generationContext::PARAMETER_VALUE_RFC2047_ONLY ||
	    genMode == generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047) {

		const string wordBuffer = generateWordValue(
			ctx, *m_value, getWordFlags(ctx, *m_value), NEW_LINE_SEQUENCE_LENGTH + name.length() + 2
		);

		const size_t wordLength = NEW_LINE_SEQUENCE.length() + 8 /* =?*?Q??= */
			+ m_value->getCharset().getName().length() + m_value->getLanguage().length()
			+ 4 /* Base64 padding */;

		len = std::max(len, NEW_LINE_SEQUENCE.length() + name.length() + 3 /* ="" */
			+ wordBuffer.length() + wordLength + 1 /* ; */);
	}

	// + an extended parameter
	if (genMode == generationContext::PARAMETER_VALUE_RFC2231_ONLY ||
	    genMode == generationContext::PARAMETER_VALUE_RFC2231_AND_RFC2047) {

		const bool encodeAllBytes = needsRFC2231EncodingOfAllBytes(m_value->getCharset());

		size_t encodedValueLength = 0;

		for (size_t i = 0 ; i < valueLength ; ++i) {
			encodedValueLength += (encodeAllBytes || needsRFC2231Encoding(value[i])) ? 3 : 1;
		}

		// As split in generateImpl(), a section ends when the next character, if
		// encoded, would reach the maximum line length: all but the first one,
		// which may be empty, and the last one hold at least this
		const size_t maxLineLength = ctx.getMaxLineLength();
		const size_t sectionStart = NEW_LINE_SEQUENCE_LENGTH + name.length() + 6;

		const size_t minSectionLength =
			(maxLineLength > sectionStart + 3) ? maxLineLength - sectionStart - 3 : 1;

		const size_t numberOfSections = 2 + encodedValueLength / minSectionLength;

		size_t sectionNumberLength = 1;

		for (size_t n = numberOfSections - 1 ; n >= 10 ; n /= 10) {
			++sectionNumberLength;
		}

		len += numberOfSections * (name.length() + 1 /* * */ + sectionNumberLength + 2 /* *= */
			+ 1 /* ; */ + NEW_LINE_SEQUENCE.length() /* fold */)
			+ m_value->getCharset().getName().length() + m_value->getLanguage().length() + 2 /* 2 x ' */
			+ encodedValueLength;
	}

	return len;

}


std::vector <shared_ptr <component> > parameter::getChildComponents() {

	std::vector <shared_ptr <component> > list;

	list.push_back(m_value);

	return list;
}


} // vmime
