#!/bin/bash
# Lets the game play itself and saves screenshots.
# Usage: Scripts/autoplay.sh <script> [extra Unreal arguments]
#   scripts: smoke, street, night-talk, night-kill, night-bounce, night-shot, keys, deck, haldane, animation, ferry, bell, traversal, family, wire, well, pike, cast, portrait, performances
#   street walks all three shops and a full night, checking the sign, booth, laundry and window. Use -Seed=2.
#   Add -LFCast -LFOffice to street for the short walk around the folding table and back out.
#   Add -LFLastWash to street to stage the painted counts from nine to five and inspect all four loads together.
#   performances compares the two homecomings using the real number keys.
#   portrait orbits Haldane at the landing and checks the return to normal play.
#   cast visits all nine speakers after a bloodless fight and checks their dialogue textures.
#   pike follows Hester and Odell, the portrait, the cap and the second washer. Use -Seed=2.
#   well checks the well, Tobiah and Jubal, the fight and the fourth drum. Use -Seed=2.
#   wire checks the office, Wick at the counter and on deck, the closet and the call. Use -Seed=2.
#   family checks the print, ledger, room and people across the three outcomes. Use -Seed=2.
#   bell waits behind cover for Pike's drawing hand, then tries the bank through the lamp. Add -LFEyes for first person.
#   ferry checks the walk-up, cover, lamp, winch and both gates. Use -LFBlockout for comparison.
#   Set LF_AUDIO=1 to save the game mix as mix.wav offline, without using speakers.
#   keys, traversal and deck exercise the real input bindings.
#   animation defaults to B. Use -LFAnim=A for the original. Add -LFCompare to deck to verify T and R.
# Output lands in Saved/AutoPlay/<script>/ (PNG files and result.json).
# It renders off screen, so no window appears. Set LF_VISIBLE=1 to watch it.
#
# The Operator: by default the phone talks to a stand-in server started here
# (Scripts/standin_operator.py), so a run costs nothing and repeats exactly.
#   LF_OPERATOR=good     a well-behaved stand-in (default)
#   LF_OPERATOR=bad      a stand-in that misbehaves, one fault per request (default for night-kill).
#                        The game gives up on her after two bad answers, so one run sees
#                        only faults 1 and 2 of the six.
#   LF_OPERATOR=fault/N  a stand-in that always makes fault N (1 to 6; the list is at the
#                        top of Scripts/standin_operator.py), to aim a run at one of them
#   LF_OPERATOR=slow     a stand-in that never answers in time
#   LF_OPERATOR=live     the real Venice AI, using VENICE_API_KEY from the environment or .env
#   LF_OPERATOR=none     no key at all: the call runs on written lines
set -u
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"

# The two things this script starts, and the only two it ever stops.
PID=""
STANDIN_PID=""
stop_started() {
	if [ -n "$PID" ]; then /bin/kill "$PID" 2>/dev/null; fi
	if [ -n "$STANDIN_PID" ]; then /bin/kill "$STANDIN_PID" 2>/dev/null; fi
}
# Interrupted: do not leave an Unreal with no window, or the stand-in, running behind.
trap 'stop_started; echo "AUTOPLAY FAILED: interrupted"; exit 1' INT TERM

SCRIPT="${1:?usage: Scripts/autoplay.sh <script>}"
shift
if [ "$SCRIPT" = "performances" ]; then
	set -- -LFPerformances -LFPike -AutoPlayRealInput "$@"
elif [ "$SCRIPT" = "portrait" ]; then
	set -- -LFPortrait -LFLanding -AutoPlayRealInput "$@"
elif [ "$SCRIPT" = "cast" ]; then
	set -- -LFCast -LFLanding "$@"
elif [ "$SCRIPT" = "bell" ]; then
	set -- -LFDeck "$@"
elif [ "$SCRIPT" = "deck" ]; then
	set -- -LFDeck -AutoPlayRealInput "$@"
elif [ "$SCRIPT" = "traversal" ]; then
	set -- -AutoPlayRealInput "$@"
fi
OUT="$PROJ_DIR/Saved/AutoPlay/$SCRIPT"
OFFSCREEN="-RenderOffScreen"
if [ "${LF_VISIBLE:-0}" = "1" ]; then OFFSCREEN=""; fi
LOG="$LOG_DIR/autoplay-$SCRIPT.log"
/bin/rm -rf "$OUT" "$LOG"

DEFAULT_OPERATOR="good"
if [ "$SCRIPT" = "night-kill" ]; then DEFAULT_OPERATOR="bad"; fi
OPERATOR="${LF_OPERATOR:-$DEFAULT_OPERATOR}"
# Passed to the game when the night is expected to hear lines of her own.
EXPECT_AI=""
case "$OPERATOR" in
	good|bad|slow|fault/[1-6])
		PORT="${LF_STANDIN_PORT:-8765}"
		/usr/bin/python3 -I "$PROJ_DIR/Scripts/standin_operator.py" "$PORT" > "$LOG_DIR/standin-$SCRIPT.log" 2>&1 &
		STANDIN_PID=$!
		HEALTHY=0
		for _ in 1 2 3 4 5 6 7 8 9 10; do
			if /usr/bin/curl -s -m 1 "http://127.0.0.1:$PORT/health" > /dev/null 2>&1; then HEALTHY=1; break; fi
			/bin/sleep 0.3
		done
		# Both must hold: ours is alive, and the port answers. A port held by an older
		# stand-in answers too, but ours will have stopped, unable to listen.
		if [ "$HEALTHY" -ne 1 ] || ! /bin/kill -0 "$STANDIN_PID" 2>/dev/null; then
			echo "AUTOPLAY FAILED: the stand-in did not start on port $PORT (is something else using it?). See $LOG_DIR/standin-$SCRIPT.log"
			stop_started
			exit 1
		fi
		export VENICE_BASE_URL="http://127.0.0.1:$PORT/$OPERATOR/v1"
		export VENICE_API_KEY="stand-in-not-a-real-key"
		if [ "$OPERATOR" = "good" ]; then EXPECT_AI="-ExpectAI"; fi
		;;
	none)
		# The game reads .env by itself too; LF_NO_DOTENV tells it not to.
		unset VENICE_API_KEY
		export LF_NO_DOTENV=1
		;;
	live)
		if [ -z "${VENICE_API_KEY:-}" ]; then
			echo "AUTOPLAY FAILED: LF_OPERATOR=live needs VENICE_API_KEY in the environment or in .env"
			exit 1
		fi
		EXPECT_AI="-ExpectAI"
		;;
	*)
		echo "AUTOPLAY FAILED: unknown LF_OPERATOR '$OPERATOR'"
		exit 1
		;;
esac

AUDIO="-nosound"
if [ "${LF_AUDIO:-0}" = "1" ]; then
	# Unreal's offline mixer starts at 1/30 second per frame. Keep the pictures at its pace.
	AUDIO="-NonRealtimeAudio -LFRecordMix"
	set -- "-ExecCmds=t.MaxFPS 30" "$@"
fi

"$UE_EDITOR" "$UPROJECT" -game -windowed -ResX="${LF_RESX:-1280}" -ResY="${LF_RESY:-720}" \
	-AutoPlay="$SCRIPT" $OFFSCREEN $EXPECT_AI $AUDIO -unattended -nosplash -abslog="$LOG" "$@" > "$LOG_DIR/autoplay-$SCRIPT.stdout.txt" 2>&1 &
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
PID=""
if [ -n "$STANDIN_PID" ]; then /bin/kill "$STANDIN_PID" 2>/dev/null; fi
STANDIN_PID=""

if [ ! -f "$OUT/result.json" ]; then
	echo "AUTOPLAY FAILED: no result was written. Errors in the log:"
	/usr/bin/grep -nE "Error:|Fatal|Assertion failed|Ensure condition failed" "$LOG" 2>/dev/null | /usr/bin/head -20
	exit 1
fi

/bin/cat "$OUT/result.json"
echo
/bin/ls "$OUT"
/usr/bin/grep -q '"ok":true' "$OUT/result.json"
