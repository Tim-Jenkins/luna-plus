#!/bin/sh
# Sets up the game data folder LunaPlus.app reads (docs/macos.md, "Game data"), from a copy of the
# Windows client install and, optionally, the server data and the local server list:
#
#   tools/macos/install-game-data.sh <client install> [<server data> [<client config>]]
#
# for example, from the repository:
#
#   tools/macos/install-game-data.sh ~/luna-data/client/"Eternal Luna CBT Client" build/data config/local/client
#
# The folder is $LUNA_DATA_DIR if it is set, otherwise ~/Library/Application Support/LunaPlus/GameData.
# A folder this script made before is replaced; any other folder there is left alone. Files are
# cloned (APFS), so the copy takes no space until one side changes. The install's Windows programs
# and libraries (*.exe, *.dll) are left out. The game data is never put in the app, the repository
# or a CI artifact.
set -eu

if [ $# -lt 1 ] || [ $# -gt 3 ]; then
	sed -n '2,15p' "$0" | sed 's/^# \{0,1\}//'
	exit 2
fi

install=$1
server_data=${2:-}
client_config=${3:-}
target=${LUNA_DATA_DIR:-"$HOME/Library/Application Support/LunaPlus/GameData"}

for folder in "$install" ${server_data:+"$server_data"} ${client_config:+"$client_config"}; do
	[ -d "$folder" ] || { echo "$folder is not a folder" >&2; exit 1; }
done
[ -d "$install/Data" ] || { echo "$install has no Data folder: is it the client install?" >&2; exit 1; }

echo "Game data: $target"
if [ -e "$target" ]; then
	# Only a folder this script made, which has its marker.
	[ -f "$target/.lunaplus-game-data" ] || {
		echo "$target exists and wasn't made by this script: move it away first" >&2
		exit 1
	}
	rm -rf "$target"
fi
mkdir -p "$target"
touch "$target/.lunaplus-game-data"

# The install, without its Windows files. cp -c clones where the file system can (APFS).
(cd "$install" && find . -type d) | while IFS= read -r folder; do mkdir -p "$target/$folder"; done
(cd "$install" && find . -type f ! -iname '*.exe' ! -iname '*.dll') | while IFS= read -r file; do
	cp -c "$install/$file" "$target/$file" 2>/dev/null || cp "$install/$file" "$target/$file"
done

# The server data over it (System/Resource must match the servers'), then the server list.
for overlay in ${server_data:+"$server_data"} ${client_config:+"$client_config"}; do
	echo "Adding $overlay"
	cp -c -R "$overlay/" "$target/" 2>/dev/null || cp -R "$overlay/" "$target/"
done

echo "Done. Start LunaPlus.app, or: LUNA_SOUND_DEVICE=null <build>/LunaPlus.app/Contents/MacOS/LunaPlus"
