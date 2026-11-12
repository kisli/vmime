#!/bin/sh
#
# Generates the test CA and the server certificate used by the integration
# tests, in the "certs" directory next to this script (see README.md)
#

set -eu

cd "$(dirname "$0")"
mkdir -p certs
cd certs

openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes \
	-keyout ca.key -out ca.crt -days 30 \
	-subj "/CN=VMime Integration Tests CA" \
	-addext "basicConstraints=critical,CA:TRUE" \
	-addext "keyUsage=critical,keyCertSign,cRLSign"

openssl req -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes \
	-keyout server.key -out server.csr \
	-subj "/CN=localhost"

cat > server.ext <<EOF
basicConstraints = critical,CA:FALSE
keyUsage = critical,digitalSignature
extendedKeyUsage = serverAuth
subjectAltName = DNS:localhost
EOF

openssl x509 -req -in server.csr -CA ca.crt -CAkey ca.key -set_serial 1 \
	-days 30 -extfile server.ext -out server.crt

rm server.csr server.ext

# Read by the unprivileged user of the container
chmod 644 server.key
