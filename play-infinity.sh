#!/usr/bin/env bash
# Infinity Launcher's start on Linux (recomplauncher.json "start"), as build/ssbu.exe is on Windows: the game that
# recomplauncher-prepare.sh built (build-linux/ssbu), with the arguments the launcher gives and its environment - the
# SmashMP sign-in (SSBU_ONLINE_TICKET_FILE, SSBU_OFFICIAL_LOBBY, SSBU_NET_RELAY) among it. Built in OpenSmash's container
# (SteamOS and the other image-based systems), it runs in it: tools/linux/container.sh passes the SSBU_ variables on.
# The log goes to build/play.log.
root="$(dirname "$(readlink -f "$0")")"
[ -f "$root/tools/linux/container.sh" ] && . "$root/tools/linux/container.sh" && container_run "$root" bash "$root/play-infinity.sh" "$@"
cd "$root" || exit 1
export SSBU_GAME_DIR="$root" SSBU_EXE=build-linux/ssbu SSBU_DEPS_HINT="Infinity Launcher's setup (Set up again on the game's page)"
. "$root/tools/linux/bundle/scripts/common.sh"
find_game_data || exit 1
check_libraries || exit 1
mkdir -p build
exec "$SSBU_EXE" "$@" > >(tee build/play.log) 2>&1
