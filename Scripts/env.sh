#!/bin/bash
# Shared paths for the other scripts. Source this file; do not run it.

UE_ROOT="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
PROJ_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
UPROJECT="$PROJ_DIR/LowFerry.uproject"
UE_EDITOR="$UE_ROOT/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
UE_CMD="$UE_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd"
LOG_DIR="$PROJ_DIR/Saved/Logs"

if [ ! -x "$UE_EDITOR" ]; then
	echo "Unreal Engine 5.9 was not found at: $UE_ROOT" >&2
	echo "Set UE_ROOT to your install and try again." >&2
	exit 1
fi
/bin/mkdir -p "$LOG_DIR"

# The Operator's key. Real environment variables win; otherwise read .env beside the project.
# Only VENICE_* lines are taken, and nothing is printed.
if [ -z "${VENICE_API_KEY:-}" ] && [ -f "$PROJ_DIR/.env" ]; then
	while IFS='=' read -r name value; do
		case "$name" in
			VENICE_API_KEY|VENICE_BASE_URL|VENICE_MODEL)
				value="${value%\"}"; value="${value#\"}"
				export "$name=$value"
				;;
		esac
	done < <(/usr/bin/grep -E '^VENICE_[A-Z_]+=' "$PROJ_DIR/.env")
fi
