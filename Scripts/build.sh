#!/bin/bash
# Compiles the game's C++. Usage: Scripts/build.sh
# LF_JOBS sets the number of parallel compile jobs (default 4; this Mac has 18 GB).
set -u
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"

LOG="$LOG_DIR/build.txt"
STAMP="$LOG_DIR/.build-start"
/usr/bin/touch "$STAMP"

# -NoHotReload: another Unreal editor may be open, and without this the build
#               is treated as a hot reload and the new module is never loaded.
# -WaitMutex:   only one build tool can run per engine install.
"$UE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh" LowFerryEditor Mac Development \
	-Project="$UPROJECT" -NoHotReload -WaitMutex -NoEngineChanges \
	-MaxParallelActions="${LF_JOBS:-4}" -Log="$LOG" > "$LOG_DIR/build.stdout.txt" 2>&1
STATUS=$?

# The engine's script reports success for some failures, so judge by the output.
ERRORS=$(/usr/bin/grep -cE "(: error |: fatal error |Error: |error: )" "$LOG_DIR/build.stdout.txt")
MODULE=$(/usr/bin/find "$PROJ_DIR/Binaries/Mac" -name "*LowFerry*.dylib" -newer "$STAMP" 2>/dev/null | /usr/bin/head -1)
UPTODATE=$(/usr/bin/grep -c "Target is up to date" "$LOG_DIR/build.stdout.txt")

if [ "$STATUS" -eq 0 ] && [ "$ERRORS" -eq 0 ] && { [ -n "$MODULE" ] || [ "$UPTODATE" -gt 0 ]; }; then
	echo "BUILD OK"
	exit 0
fi

echo "BUILD FAILED (exit $STATUS, $ERRORS error lines). First errors:"
/usr/bin/grep -nE "(: error |: fatal error |Error: |error: )" "$LOG_DIR/build.stdout.txt" | /usr/bin/head -40
echo "Full output: $LOG_DIR/build.stdout.txt"
exit 1
