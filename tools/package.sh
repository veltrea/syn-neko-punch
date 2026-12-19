#!/bin/sh
# Builds the plugin for the MPC and makes the zip for Releases. Run from anywhere.
set -e
cd "$(dirname "$0")/.."
python3 art/make_art.py > /dev/null
python3 ../sdk/tools/build.py .
python3 ../sdk/tools/package.py .
# The MIT text goes at the top of the zip, next to INSTALL.txt
# (the SDK's package.py does not add it).
version=$(python3 -c 'import json;print(json.load(open("plugin.json"))["version"])')
zip="dist/neko-punch-$version-mpc.zip"
tmp=$(mktemp -d)
cp LICENSE "$tmp/LICENSE.txt"
(cd "$tmp" && zip -X -q "$OLDPWD/$zip" LICENSE.txt)
rm -rf "$tmp"
echo "Packaged: $zip"
