# Postfix for the integration tests: accepts messages for vmime.org and
# delivers them to Dovecot with LMTP (see compose.yml)

FROM debian:trixie-slim

RUN apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends postfix \
 && rm -rf /var/lib/apt/lists/*

# Strict about line endings, as in recent Postfix configurations. Messages
# over 1 MiB are refused, to test the SIZE extension
RUN postconf -e \
      'myhostname=mail.vmime.org' \
      'mydestination=localhost' \
      'inet_interfaces=all' \
      'inet_protocols=ipv4' \
      'virtual_mailbox_domains=vmime.org' \
      'virtual_mailbox_maps=inline:{ vmime@vmime.org=ok }' \
      'virtual_transport=lmtp:inet:dovecot:24' \
      'lmtp_host_lookup=native' \
      'message_size_limit=1048576' \
      'smtputf8_enable=yes' \
      'smtpd_forbid_bare_newline=reject' \
      'smtpd_forbid_bare_newline_exclusions=' \
      'maillog_file=/dev/stdout' \
 && postconf -F '*/*/chroot=n' \
 && newaliases

CMD [ "postfix", "start-fg" ]
