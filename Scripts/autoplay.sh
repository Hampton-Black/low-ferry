#!/bin/bash
# Lets the game play itself and saves screenshots.
# Usage: Scripts/autoplay.sh <script> [extra Unreal arguments]
#   scripts: smoke, night-talk, night-kill, night-bounce
# Output lands in Saved/AutoPlay/<script>/ (PNG files and result.json).
# It renders off screen, so no window appears. Set LF_VISIBLE=1 to watch it.
#
# The Operator: by default the phone talks to a stand-in server started here
# (Scripts/standin_operator.py), so a run costs nothing and repeats exactly.
#   LF_OPERATOR=good   a well-behaved stand-in (default)
#   LF_OPERATOR=bad    a stand-in that misbehaves in every way the game must survive (default for night-kill)
#   LF_OPERATOR=slow   a stand-in that never answers in time
#   LF_OPERATOR=live   the real Venice AI, using VENICE_API_KEY from the environment or .env
#   LF_OPERATOR=none   no key at all: the call runs on written lines
set -u
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"

SCRIPT="${1:?usage: Scripts/autoplay.sh <script>}"
shift
OUT="$PROJ_DIR/Saved/AutoPlay/$SCRIPT"
OFFSCREEN="-RenderOffScreen"
if [ "${LF_VISIBLE:-0}" = "1" ]; then OFFSCREEN=""; fi
LOG="$LOG_DIR/autoplay-$SCRIPT.log"
/bin/rm -rf "$OUT" "$LOG"

DEFAULT_OPERATOR="good"
if [ "$SCRIPT" = "night-kill" ]; then DEFAULT_OPERATOR="bad"; fi
OPERATOR="${LF_OPERATOR:-$DEFAULT_OPERATOR}"
STANDIN_PID=""
case "$OPERATOR" in
	good|bad|slow)
		PORT="${LF_STANDIN_PORT:-8765}"
		/usr/bin/python3 -I "$PROJ_DIR/Scripts/standin_operator.py" "$PORT" > "$LOG_DIR/standin-$SCRIPT.log" 2>&1 &
		STANDIN_PID=$!
		for _ in 1 2 3 4 5 6 7 8 9 10; do
			if /usr/bin/curl -s -m 1 "http://127.0.0.1:$PORT/health" > /dev/null 2>&1; then break; fi
			/bin/sleep 0.3
		done
		export VENICE_BASE_URL="http://127.0.0.1:$PORT/$OPERATOR/v1"
		export VENICE_API_KEY="stand-in-not-a-real-key"
		;;
	none)
		unset VENICE_API_KEY
		export LF_NO_DOTENV=1
		;;
	live)
		if [ -z "${VENICE_API_KEY:-}" ]; then
			echo "AUTOPLAY FAILED: LF_OPERATOR=live needs VENICE_API_KEY in the environment or in .env"
			exit 1
		fi
		;;
	*)
		echo "AUTOPLAY FAILED: unknown LF_OPERATOR '$OPERATOR'"
		exit 1
		;;
esac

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
if [ -n "$STANDIN_PID" ]; then /bin/kill "$STANDIN_PID" 2>/dev/null; fi

if [ ! -f "$OUT/result.json" ]; then
	echo "AUTOPLAY FAILED: no result was written. Errors in the log:"
	/usr/bin/grep -nE "Error:|Fatal|Assertion failed|Ensure condition failed" "$LOG" 2>/dev/null | /usr/bin/head -20
	exit 1
fi

/bin/cat "$OUT/result.json"
echo
/bin/ls "$OUT"
/usr/bin/grep -q '"ok":true' "$OUT/result.json"
