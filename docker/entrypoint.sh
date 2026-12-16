#!/bin/sh
# Runs one server from the server folder: DistributeServer 1, AgentServer 1 or MapServer <map>.
#   LUNA_DB_SERVER    the SQL Server, as host,port (required)
#   LUNA_DB_ENCRYPT   the driver's Encrypt setting (default no)
#   LUNA_START_DELAY  seconds to wait first, so the servers it connects to are listening
# The server replaces this script, so docker stop's SIGTERM reaches it and it closes cleanly.
set -e
case "$1" in
	DistributeServer|AgentServer|MapServer) ;;
	*) echo "usage: DistributeServer 1 | AgentServer 1 | MapServer <map>" >&2; exit 2 ;;
esac
: "${LUNA_DB_SERVER:?set LUNA_DB_SERVER to the database as host,port}"
for database in LUNA_MEMBERDB LUNA_GAMEDB LUNA_LOGDB; do
	printf '[%s]\nDriver = ODBC Driver 18 for SQL Server\nServer = %s\nDatabase = %s\nEncrypt = %s\n\n' \
		"$database" "$LUNA_DB_SERVER" "$database" "${LUNA_DB_ENCRYPT:-no}"
done > /etc/odbc.ini
sleep "${LUNA_START_DELAY:-0}"
server="$1"
shift
exec "/opt/luna/bin/$server" "$@"
