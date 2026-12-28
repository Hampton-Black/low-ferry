#!/bin/bash
# Builds the game if it needs it, then starts it in a window.
# Usage: Scripts/play.sh [extra Unreal arguments]
set -u
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"

# Build first when there is no compiled game yet (a fresh clone), or when any source file
# is newer than it. The verdict is the printed first line, not the exit code.
MODULE="$PROJ_DIR/Binaries/Mac/libUnrealEditor-LowFerry.dylib"
NEWER=""
if [ -f "$MODULE" ]; then
	NEWER=$(/usr/bin/find "$PROJ_DIR/Source" -type f \( -name "*.cpp" -o -name "*.h" -o -name "*.cs" \) -newer "$MODULE" 2>/dev/null | /usr/bin/head -1)
fi
if [ ! -f "$MODULE" ] || [ -n "$NEWER" ]; then
	echo "Building first (this takes a few minutes on a fresh clone)..."
	BUILD_OUTPUT=$("$PROJ_DIR/Scripts/build.sh" 2>&1)
	echo "$BUILD_OUTPUT"
	case "$BUILD_OUTPUT" in
		"BUILD OK"*) ;;
		*) echo "Not starting the game: the build did not say BUILD OK."; exit 1 ;;
	esac
fi

exec "$UE_EDITOR" "$UPROJECT" -game -windowed -ResX="${LF_RESX:-1600}" -ResY="${LF_RESY:-900}" \
	-abslog="$LOG_DIR/game.log" "$@"
