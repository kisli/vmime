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


#if VMIME_HAVE_MESSAGING_FEATURES && VMIME_HAVE_MESSAGING_PROTO_IMAP


#include "vmime/net/imap/IMAPStore.hpp"
#include "vmime/net/imap/IMAPFolder.hpp"
#include "vmime/net/imap/IMAPConnection.hpp"
#include "vmime/net/imap/IMAPFolderStatus.hpp"
#include "vmime/net/imap/IMAPCommand.hpp"

#include "vmime/exception.hpp"
#include "vmime/platform.hpp"

#include <map>


namespace vmime {
namespace net {
namespace imap {


IMAPStore::IMAPStore(
	const shared_ptr <session>& sess,
	const shared_ptr <security::authenticator>& auth,
	const bool secured
)
	: store(sess, getInfosInstance(), auth),
	  m_connection(null),
	  m_isIMAPS(secured) {

}


IMAPStore::~IMAPStore() {

	try {

		if (isConnected()) {
			disconnect();
		}

	} catch (...) {

		// Don't throw in destructor
	}
}


string IMAPStore::getProtocolName() const {

	return "imap";
}


shared_ptr <folder> IMAPStore::getRootFolder() {

	if (!isConnected()) {
		throw exceptions::illegal_state("Not connected");
	}

	return make_shared <IMAPFolder>(
		folder::path(),
		dynamicCast <IMAPStore>(shared_from_this()),
		shared_ptr <folderAttributes>()
	);
}


shared_ptr <folder> IMAPStore::getDefaultFolder() {

	if (!isConnected()) {
		throw exceptions::illegal_state("Not connected");
	}

	return make_shared <IMAPFolder>(
		folder::path::component("INBOX"),
		dynamicCast <IMAPStore>(shared_from_this()),
		shared_ptr <folderAttributes>()
	);
}


shared_ptr <folder> IMAPStore::getFolder(const folder::path& path) {

	if (!isConnected()) {
		throw exceptions::illegal_state("Not connected");
	}

	return make_shared <IMAPFolder>(
		path,
		dynamicCast <IMAPStore>(shared_from_this()),
		shared_ptr <folderAttributes>()
	);
}


bool IMAPStore::isValidFolderName(const folder::path::component& name) const {

	// The hierarchy separator cannot be part of a folder name: it would
	// split the name, and modified Base64 MUST NOT be used to represent
	// a printable US-ASCII character (RFC 3501, section 5.1.3). The
	// separator is known once connected.
	const char separator = (m_connection ? m_connection->hierarchySeparator() : '\0');

	if (separator == '\0') {
		return true;
	}

	try {
		return name.getConvertedText(charset(charsets::UTF_8)).find(separator) == string::npos;
	} catch (exceptions::charset_conv_error&) {
		return false;
	}
}


void IMAPStore::connect() {

	if (isConnected()) {
		throw exceptions::already_connected();
	}

	// Clean up the previous session (eg. connection lost after a network error)
	if (m_connection) {
		disconnect();
	}

	m_connection = make_shared <IMAPConnection>(
		dynamicCast <IMAPStore>(shared_from_this()), getAuthenticator()
	);

	m_connection->connect();
}


bool IMAPStore::isConnected() const {

	return m_connection && m_connection->isConnected();
}


bool IMAPStore::isIMAPS() const {

	return m_isIMAPS;
}


bool IMAPStore::isSecuredConnection() const {

	if (!m_connection) {
		return false;
	}

	return m_connection->isSecuredConnection();
}


shared_ptr <connectionInfos> IMAPStore::getConnectionInfos() const {

	if (!m_connection) {
		return null;
	}

	return m_connection->getConnectionInfos();
}


shared_ptr <IMAPConnection> IMAPStore::getConnection() {

	return m_connection;
}


std::map <string, string> IMAPStore::getServerIdentification() const {

	if (!m_connection) {
		return std::map <string, string>();
	}

	return m_connection->getServerIdentification();
}


void IMAPStore::disconnect() {

	// Connection may have been lost (eg. after a network error):
	// this is not an error, but it still needs to be cleaned up
	const bool wasConnected = !!m_connection;

	for (std::list <IMAPFolder*>::iterator it = m_folders.begin() ;
	     it != m_folders.end() ; ++it) {

		(*it)->onStoreDisconnected();
	}

	m_folders.clear();

	if (m_connection) {

		if (m_connection->isConnected()) {
			m_connection->disconnect();
		}

		m_connection = null;
	}

	if (!wasConnected) {
		throw exceptions::not_connected();
	}
}


void IMAPStore::noop() {

	if (!isConnected()) {
		throw exceptions::not_connected();
	}

	IMAPCommand::NOOP()->send(m_connection);

	scoped_ptr <IMAPParser::response> resp(m_connection->readResponse());

	if (resp->isBad() || resp->response_done->response_tagged->
			resp_cond_state->status != IMAPParser::resp_cond_state::OK) {

		throw exceptions::command_error("NOOP", resp->getErrorLog());
	}


	for (std::list <IMAPFolder*>::iterator it = m_folders.begin() ;
	     it != m_folders.end() ; ++it) {

		if ((*it)->isOpen()) {
			(*it)->noop();
		}
	}
}


shared_ptr <IMAPConnection> IMAPStore::connection() {

	return m_connection;
}


void IMAPStore::registerFolder(IMAPFolder* folder) {

	m_folders.push_back(folder);
}


void IMAPStore::unregisterFolder(IMAPFolder* folder) {

	std::list <IMAPFolder*>::iterator it = std::find(m_folders.begin(), m_folders.end(), folder);

	if (it != m_folders.end()) {
		m_folders.erase(it);
	}
}


int IMAPStore::getCapabilities() const {

	return CAPABILITY_CREATE_FOLDER |
	       CAPABILITY_RENAME_FOLDER |
	       CAPABILITY_ADD_MESSAGE |
	       CAPABILITY_COPY_MESSAGE |
	       CAPABILITY_DELETE_MESSAGE |
	       CAPABILITY_PARTIAL_FETCH |
	       CAPABILITY_MESSAGE_FLAGS |
	       CAPABILITY_EXTRACT_PART;
}



// Service infos

IMAPServiceInfos IMAPStore::sm_infos(false);


const serviceInfos& IMAPStore::getInfosInstance() {

	return sm_infos;
}


const serviceInfos& IMAPStore::getInfos() const {

	return sm_infos;
}


} // imap
} // net
} // vmime


#endif // VMIME_HAVE_MESSAGING_FEATURES && VMIME_HAVE_MESSAGING_PROTO_IMAP

