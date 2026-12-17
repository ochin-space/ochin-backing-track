#!/bin/bash
# Install a tested bundle and keep the previous version outside the LV2 path.
set -euo pipefail
cd "$(dirname "$0")/.."
bundle=build/ochin_backing_track.lv2
target=/usr/lib/lv2/OchinBackingTrack.lv2
if [[ -e /usr/lib/lv2/ochin_backing_track.lv2 ]]; then
    echo "Another copy exists in /usr/lib/lv2/ochin_backing_track.lv2. Resolve the duplicate first." >&2
    exit 1
fi
cmp plugin.ttl "$bundle/plugin.ttl"
build/test_bundle "$bundle/"
sudo -v
stage=$(sudo mktemp -d /usr/lib/ochin-stage.XXXXXXXX)
sudo cp -R "$bundle" "$stage/new"
sudo chmod -R a+rX "$stage/new"
if [[ -e "$target" ]]; then
    echo "Previous bundle saved in $stage/previous"
    sudo mv -T "$target" "$stage/previous"
fi
if ! sudo mv -T "$stage/new" "$target"; then
    if sudo test -e "$stage/previous"; then
        sudo mv -T "$stage/previous" "$target"
    fi
    exit 1
fi
sudo systemctl restart pipedald
systemctl is-active pipedald
build/test_bundle "$target/"
