#!/bin/bash
# Runs the unit tests with no window. Usage: Scripts/test.sh [filter]
# The filter defaults to every test whose name starts with LowFerry.
set -u
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"

FILTER="${1:-LowFerry}"
LOG="$LOG_DIR/tests.log"
REPORT="$PROJ_DIR/Saved/TestReport"
/bin/rm -rf "$REPORT" "$LOG"

"$UE_CMD" "$UPROJECT" -game \
	-ExecCmds="Automation RunTests StartsWith:$FILTER; Quit" \
	-nullrhi -nosound -unattended -nopause -nosplash \
	-ReportExportPath="$REPORT" -abslog="$LOG" > "$LOG_DIR/tests.stdout.txt" 2>&1

# On Mac the process always exits 0, so the verdict is read from the report.
if [ ! -f "$REPORT/index.json" ]; then
	echo "TESTS FAILED: no report was written. Last log lines:"
	/usr/bin/tail -30 "$LOG" 2>/dev/null
	exit 1
fi

/usr/bin/python3 -I - "$REPORT/index.json" <<'PY'
import json, sys
report = json.load(open(sys.argv[1], encoding="utf-8-sig"))
passed = report.get("succeeded", 0) + report.get("succeededWithWarnings", 0)
failed = report.get("failed", 0)
for test in report.get("tests", []):
    if test.get("state") != "Success":
        print("FAILED", test.get("fullTestPath"))
        for entry in test.get("entries", []):
            event = entry.get("event", {})
            if event.get("type") in ("Error", "Warning"):
                print("   ", event.get("message"))
print(f"TESTS {'OK' if failed == 0 and passed > 0 else 'FAILED'}: {passed} passed, {failed} failed")
sys.exit(0 if failed == 0 and passed > 0 else 1)
PY
