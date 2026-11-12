# Integration tests

These tests run the `net` module against a real mail server: Dovecot 2.4,
in a Docker container. They cover IMAP, POP3 and SMTP submission, with clear
text connections, STARTTLS and TLS, and the different authentication methods
(SASL mechanisms, IMAP LOGIN, POP3 USER/PASS and APOP). For IMAP and POP3,
they also cover basic operations on folders and messages.

The unit tests (`tests/net/`) use scripted servers to check that VMime follows
the RFCs. Real servers are usually more lenient, so the integration tests
check interoperability instead. Both kinds of tests are needed.

The integration tests are not run by `make test` or `ctest`. In CI, they are
run by the `integration-linux` job (see `.github/workflows/build.yml`).


## Running the tests

You need Docker (with Compose v2), the `openssl` command and CppUnit.

Generate the test certificates and start the server:

    cd tests/integration
    ./gen-certs.sh
    docker compose up -d --wait

Then build and run the tests (in the build directory):

    cmake <vmime-source-dir> -DVMIME_BUILD_TESTS=ON -DVMIME_BUILD_INTEGRATION_TESTS=ON
    make run-integration-tests
    ./build/bin/run-integration-tests

Set `VMIME_INTEGRATION_TRACE=1` to print the commands sent and the responses
received (credentials are hidden) on the standard error.

The tests clean up after themselves, so the same server can be used for
several runs. Stop it with `docker compose down`, which also deletes its
mailboxes.


## Files

- `compose.yml`: the Dovecot container, which listens on localhost:
  31143 (IMAP), 31993 (IMAPS), 31110 (POP3), 31995 (POP3S), 31587
  (submission) and 31465 (submissions);
- `dovecot/`: configuration and test accounts, added to the default
  configuration of the image;
- `gen-certs.sh`: generates a test CA and a server certificate for
  "localhost" in `certs/` (not committed);
- `integrationTestUtils.*`: helpers (accounts, creation of the services,
  certificate verifier which trusts the test CA, etc.);
- `*IntegrationTest.cpp`: the tests. Those for SCRAM mechanisms are only
  built with GNU SASL.


## Not covered yet

- Sending messages: the submission service of Dovecot needs to relay to a
  real MTA (Postfix, for example), which would deliver back to Dovecot.
- Other servers (Cyrus, Stalwart, older Dovecot versions...).
- Disabling SASL-IR: with Dovecot 2.4, this cannot be done for a single
  listener. A second container would be needed, and Dovecot accepts an
  initial response anyway.
