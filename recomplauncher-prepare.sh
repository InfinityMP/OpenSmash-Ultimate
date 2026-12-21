#!/usr/bin/env bash
# Infinity Launcher's setup step on Linux (recomplauncher.json "prepare"), as recomplauncher-prepare.cmd is on Windows:
# the whole install, unattended. It runs install-opensmash.sh with the game folder and the keys the player picked, never
# asks anything, and turns its steps ("[N/8] ...") and the build's percentages into the lines the launcher reads:
#     progress <0..1> <text>
# Everything else goes to stderr, the launcher's log. Exit 0 when the game is built (build-linux/ssbu).
# On SteamOS and the other image-based systems the build runs in OpenSmash's container (tools/linux/container.sh): it is
# made without asking (--container), since the launcher has no terminal to ask in, and nothing is added to the system.
#
#   recomplauncher-prepare.sh -Game <folder> -ProdKeys <file or folder> [-TitleKeys <file>] [-DryRun]
#
# Without a game folder (the launcher's rebuild after an update: recomplauncher.json "keeps_copy" leaves out the paths
# and keeps the bare -Game, -ProdKeys and -TitleKeys) it builds from what dump/ already holds from the game files.
root="$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"
cd "$root" || exit 1

game="" prod="" title="" dry=()
flag() { case "$1" in -Game|-ProdKeys|-TitleKeys|-DryRun|-AcceptLicense) return 0;; esac; return 1; }
while [ $# -gt 0 ]; do
    # (a flag's value, unless the launcher left it out: then the next is a flag, or there is none)
    if [ $# -ge 2 ] && ! flag "$2"; then value="$2" n=2; else value="" n=1; fi
    case "$1" in
        -Game) game="$value"; shift $n;;
        -ProdKeys) prod="$value"; shift $n;;
        -TitleKeys) title="$value"; shift $n;;
        -DryRun) dry=(--dry-run); shift;;
        -AcceptLicense) shift;;   # (Windows' compiler download: nothing to accept here)
        *) echo "recomplauncher-prepare.sh: unknown argument $1" >&2; exit 2;;
    esac
done

say() {   # <fraction> <text>
    printf 'progress %s %s\n' "$1" "$2"
}

# install-opensmash.sh wants one folder with prod.keys and title.keys: the launcher gives two files
keys="$prod"
if [ -f "$prod" ]; then
    keys="$root/dump/recomplauncher_keys"
    mkdir -p "$keys" && chmod 700 "$keys"
    cp -f "$prod" "$keys/prod.keys"
    if [ -n "$title" ]; then
        [ -d "$title" ] && title="$title/title.keys"
        [ -f "$title" ] && cp -f "$title" "$keys/title.keys"
    fi
fi

# the game files, or none: a rebuild from what dump/ holds (install_linux.py does not ask for them again then)
files=()
[ -n "$game" ] && files+=(--game "$game")
[ -n "$keys" ] && files+=(--keys "$keys")

# (the launcher counts the game as set up once this is there: gone until this build succeeds)
ready="$root/build/infinity_ready.txt"
rm -f "$ready"

# each step's share of the whole (the build, step 8, is most of the time)
step_start() {
    case "$1" in 1) echo 0;; 2) echo 0.01;; 3) echo 0.02;; 4) echo 0.08;; 5) echo 0.12;; 6) echo 0.15;; 7) echo 0.24;; *) echo 0.25;; esac
}

say 0 "Starting the OpenSmash setup"
export PYTHONUNBUFFERED=1
# (the installer, run by the launcher: no window of its own - a container rather than a password dialog where one can
# be made - and no entry in the applications menu. SSBU_ variables reach it in the container too)
export SSBU_INFINITY=1
step=0 nothing="" code=1
while IFS= read -r line; do
    line="${line%$'\r'}"
    if [[ "$line" =~ ^__exit\ ([0-9]+)$ ]]; then   # (the installer's exit code: the last line)
        code="${BASH_REMATCH[1]}"
        continue
    fi
    if [[ "$line" =~ ^\[([0-9])/8\][[:space:]]*(.+)$ ]]; then
        step="${BASH_REMATCH[1]}"
        say "$(step_start "$step")" "${BASH_REMATCH[2]}"
    elif [ "$step" = 8 ]; then
        # the build's bars: "[####----]  15%  about 22 min left  (compiling game: 178 of 1,578 files)"; a bar that
        # redraws itself with \r arrives as one line, its last state at the end
        last="${line##*$'\r'}"
        if [[ "$last" =~ \]\ +([0-9]{1,3})%(.*)$ ]]; then
            pct="${BASH_REMATCH[1]}" rest="${BASH_REMATCH[2]}"
            rest="$(sed -E 's/^ +//; s/ +/ /g' <<<"$rest")"
            # writing the game's code as C, then compiling it: most of the time
            case "$rest" in
                *"writing the C code"*) base=0.25 span=0.20;;
                *compiling*|*linking*) base=0.45 span=0.54;;
                *) base="" ;;
            esac
            if [ -n "$base" ] && [ "$pct" -le 100 ]; then
                text="Building the game: $pct%${rest:+, $rest}"
                say "$(awk "BEGIN { printf \"%.3f\", $base + $span * $pct / 100 }")" "${text:0:120}"
            fi
        fi
    fi
    case "$line" in *"nothing that goes into the game changed"*|*"nothing to compile"*|*"nothing to do (delete it to build again)"*) nothing=1;; esac
    printf '%s\n' "$line" >&2
done < <(bash "$root/install-opensmash.sh" "${files[@]}" --no-firmware --yes --no-update --container \
             "${dry[@]}" </dev/null 2>&1; echo "__exit $?")
if [ "$code" != 0 ]; then
    # (a rebuild that needed the game files after all: with the marker gone, Set up asks for them)
    [ -z "$game" ] && echo "The game could not be rebuilt from what it read before. Press Set up again in Infinity Launcher and choose the game files." >&2
    exit "$code"
fi
if [ ${#dry[@]} -eq 0 ]; then
    if [ ! -f "$root/build-linux/ssbu" ]; then
        echo "The setup ended but the game was not built (build-linux/ssbu is missing): see the log above." >&2
        exit 1
    fi
    mkdir -p "$root/build" && date -u +%Y-%m-%dT%H:%M:%SZ >"$ready"
fi
say 1 "$([ -n "$nothing" ] && echo "Already built" || echo "Done")"
exit 0
