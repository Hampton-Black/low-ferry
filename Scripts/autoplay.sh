#!/bin/bash
# Lets the game play itself and saves screenshots. Usage: Scripts/autoplay.sh <script> [extra Unreal arguments]
# Output lands in Saved/AutoPlay/<script>/ (PNG files and result.json).
# It renders off screen, so no window appears. Set LF_VISIBLE=1 to watch it.
set -u
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"

SCRIPT="${1:?usage: Scripts/autoplay.sh <script>}"
shift
OUT="$PROJ_DIR/Saved/AutoPlay/$SCRIPT"
OFFSCREEN="-RenderOffScreen"
if [ "${LF_VISIBLE:-0}" = "1" ]; then OFFSCREEN=""; fi
LOG="$LOG_DIR/autoplay-$SCRIPT.log"
/bin/rm -rf "$OUT" "$LOG"

"$UE_EDITOR" "$UPROJECT" -game -windowed -ResX="${LF_RESX:-1280}" -ResY="${LF_RESY:-720}" \
	-AutoPlay="$SCRIPT" $OFFSCREEN -nosound -unattended -nosplash -abslog="$LOG" "$@" > "$LOG_DIR/autoplay-$SCRIPT.stdout.txt" 2>&1 &
PID=$!

# The game quits by itself. Stop it only if it runs far past any sensible length.
LIMIT="${LF_AUTOPLAY_LIMIT:-900}"
WAITED=0
while /bin/kill -0 "$PID" 2>/dev/null; do
	/bin/sleep 2
	WAITED=$((WAITED + 2))
	if [ "$WAITED" -ge "$LIMIT" ]; then
		echo "AUTOPLAY FAILED: still running after ${LIMIT}s, stopping it"
		/bin/kill "$PID" 2>/dev/null
		break
	fi
done

if [ ! -f "$OUT/result.json" ]; then
	echo "AUTOPLAY FAILED: no result was written. Errors in the log:"
	/usr/bin/grep -nE "Error:|Fatal|Assertion failed|Ensure condition failed" "$LOG" 2>/dev/null | /usr/bin/head -20
	exit 1
fi

/bin/cat "$OUT/result.json"
/bin/ls "$OUT"
/usr/bin/grep -q '"ok":true' "$OUT/result.json"
