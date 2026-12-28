#!/bin/bash
# Starts the game in a window. Usage: Scripts/play.sh [extra Unreal arguments]
set -u
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"

exec "$UE_EDITOR" "$UPROJECT" -game -windowed -ResX="${LF_RESX:-1600}" -ResY="${LF_RESY:-900}" \
	-abslog="$LOG_DIR/game.log" "$@"
