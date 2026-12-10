# Integration tests

These tests run the `net` module against real mail servers: Dovecot 2.4 and
Postfix, in Docker containers. They cover IMAP, POP3 and SMTP submission, with
clear text connections, STARTTLS and TLS, and the different authentication
methods (SASL mechanisms, IMAP LOGIN, POP3 USER/PASS and APOP). For IMAP and
POP3, they also cover basic operations on folders and messages.

Messages are sent to Postfix (directly, or through the submission service of
Dovecot), which delivers them to Dovecot: the tests then check with IMAP that
they arrived unchanged.

The unit tests (`tests/net/`) use scripted servers to check that VMime follows
the RFCs. Real servers are usually more lenient, so the integration tests
check interoperability instead. Both kinds of tests are needed.

The integration tests are not run by `make test` or `ctest`. In CI, they are
run by the `integration-linux` job (see `.github/workflows/build.yml`).


## Running the tests

You need Linux, Docker (with Compose v2), the `openssl` command and CppUnit,
and the ports listed below must be free. Then run:

    tests/integration/run.sh <build-dir>

The script:

- configures `<build-dir>` with `-DVMIME_BUILD_TESTS=ON` and
  `-DVMIME_BUILD_INTEGRATION_TESTS=ON` (the other options of an existing
  build directory are kept), and builds the tests;
- generates the test certificates if needed;
- starts fresh servers, with empty mailboxes (the Postfix image is built the
  first time);
- runs the tests, and writes the protocol trace (commands sent and responses
  received, credentials hidden) to `<build-dir>/integration-trace.log`. If a
  test fails, the logs of the servers are also printed;
- stops the servers, unless `--keep` is given.

The CI job runs the same script. With `--keep`, the tests can then be run
again directly: `<build-dir>/build/bin/run-integration-tests` (set
`VMIME_INTEGRATION_TRACE=1` to print the trace on the standard error). Stop
the servers with `docker compose -f tests/integration/compose.yml down`.


## Files

- `compose.yml`: the Dovecot and Postfix containers, which listen on
  localhost: 31143 (IMAP), 31993 (IMAPS), 31110 (POP3), 31995 (POP3S), 31587
  (submission) and 31465 (submissions) for Dovecot, and 31525 (SMTP) for
  Postfix;
- `dovecot/`: configuration and test accounts, added to the default
  configuration of the image;
- `postfix/`: image which accepts messages for vmime@vmime.org without
  authentication, and delivers them to Dovecot with LMTP;
- `run.sh`: builds and runs the tests (see above);
- `gen-certs.sh`: generates a test CA and a server certificate for
  "localhost" in `certs/` (not committed);
- `integrationTestUtils.*`: helpers (accounts, creation of the services,
  certificate verifier which trusts the test CA, etc.);
- `*IntegrationTest.cpp`: the tests. Those for SCRAM mechanisms are only
  built with GNU SASL.


## Not covered yet (aka TODO)

- Other servers (Cyrus, Stalwart, older Dovecot versions...).
- Disabling SASL-IR: with Dovecot 2.4, this cannot be done for a single
  listener. A second container would be needed, and Dovecot accepts an
  initial response anyway.
