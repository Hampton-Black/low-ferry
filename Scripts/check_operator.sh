#!/bin/bash
# Asks the real Operator one small question, to prove the key, the endpoint and the model
# before a night is judged on her. Usage: Scripts/check_operator.sh
#
# It sends ONE request shaped like the game's (same endpoint, headers, model, answer
# shape and Venice switches) and prints one verdict:
#   OPERATOR OK ...        she answered in the shape the game reads
#   OPERATOR FAILED: ...   the HTTP status and what the service said
# The key is read from VENICE_API_KEY in the environment or .env, exactly as the game
# reads it. It is handed to curl on standard input, so it is never on a command line,
# and it is never printed.
set -u
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"

if [ -z "${VENICE_API_KEY:-}" ]; then
	echo "OPERATOR NOT CHECKED: no VENICE_API_KEY in the environment or in .env (copy .env.example to .env and fill it in)"
	exit 1
fi

# The game's own defaults (Source/LowFerry/Game/LFSessionSubsystem.cpp).
BASE="${VENICE_BASE_URL:-https://api.venice.ai/api/v1}"
while [ "${BASE%/}" != "$BASE" ]; do BASE="${BASE%/}"; done
export LF_CHECK_MODEL="${VENICE_MODEL:-claude-haiku-5-5}"

# The key only goes out encrypted, or to this machine: the game refuses anything else too.
SAFE=0
case "$BASE" in
	https://?*) SAFE=1 ;;
	http://127.0.0.1|http://127.0.0.1[:/]*|http://localhost|http://localhost[:/]*|"http://[::1]"|"http://[::1]"[:/]*)
		case "$BASE" in *@*) ;; *) SAFE=1 ;; esac
		;;
esac
if [ "$SAFE" -ne 1 ]; then
	echo "OPERATOR FAILED: the base URL $BASE was refused (it must be https, or http on this machine), so the key was not sent"
	exit 1
fi

WORK="$(/usr/bin/mktemp -d "${TMPDIR:-/tmp}/lf-check-operator.XXXXXX")" || exit 1
trap '/bin/rm -rf "$WORK"' EXIT

# The request body, built as LFVeniceWire::BuildRequestBody builds it: her rules first,
# then her opening line, then the caller. There is no secret in it.
/usr/bin/python3 -I - > "$WORK/request.json" <<'PY'
import json, os
body = {
    "model": os.environ["LF_CHECK_MODEL"],
    "stream": False,
    "temperature": 0.7,
    "max_tokens": 200,
    "messages": [
        {"role": "system", "content": "You are the night operator at a small telephone exchange. Answer the caller with one short line. Reply with a JSON object holding \"move\" and \"line\"."},
        {"role": "assistant", "content": "Exchange. You took your time."},
        {"role": "user", "content": "Is anyone there?"},
    ],
    "response_format": {
        "type": "json_schema",
        "json_schema": {
            "name": "operator_turn",
            "strict": True,
            "schema": {
                "type": "object",
                "additionalProperties": False,
                "required": ["move", "line"],
                "properties": {
                    "move": {"type": "string", "enum": ["ask"]},
                    "line": {"type": "string"},
                },
            },
        },
    },
    "venice_parameters": {
        "include_venice_system_prompt": False,
        "strip_thinking_response": True,
        "disable_thinking": True,
    },
}
print(json.dumps(body, separators=(",", ":")))
PY

# The Authorization header reaches curl as a config line on standard input. printf is part
# of the shell, so the key is in no process's arguments.
KEY_FOR_CONFIG="${VENICE_API_KEY//\\/\\\\}"
KEY_FOR_CONFIG="${KEY_FOR_CONFIG//\"/\\\"}"
STATUS=$(printf 'header = "Authorization: Bearer %s"\n' "$KEY_FOR_CONFIG" | /usr/bin/curl --config - \
	-sS -m 30 -X POST \
	-H "Content-Type: application/json" -H "Accept: application/json" \
	--data-binary "@$WORK/request.json" \
	-o "$WORK/response.txt" -w '%{http_code}' \
	"$BASE/chat/completions" 2> "$WORK/curl-error.txt")
CURL_EXIT=$?
unset KEY_FOR_CONFIG

# The verdict. Whatever came back is read here, and the key is struck out of anything printed.
export LF_CHECK_BASE="$BASE"
/usr/bin/python3 -I - "$WORK/response.txt" "$WORK/curl-error.txt" "${STATUS:-000}" "$CURL_EXIT" <<'PY'
import json, os, sys

response_path, curl_error_path, status_text, curl_exit_text = sys.argv[1:5]
key = os.environ.get("VENICE_API_KEY", "")
model = os.environ.get("LF_CHECK_MODEL", "")
base = os.environ.get("LF_CHECK_BASE", "")


def clean(text, limit=300):
    """One line, cut short, and never the key."""
    text = " ".join(str(text).split())
    if key:
        text = text.replace(key, "[key]")
    return text[:limit]


def read(path):
    try:
        with open(path, encoding="utf-8", errors="replace") as handle:
            return handle.read()
    except OSError:
        return ""


def error_message(body):
    """What the service said: {"error": "..."}, {"error": {"message": "..."}} or {"message": "..."}."""
    if not isinstance(body, dict):
        return ""
    error = body.get("error")
    if isinstance(error, str):
        return error
    if isinstance(error, dict) and isinstance(error.get("message"), str):
        return error["message"]
    if isinstance(body.get("message"), str):
        return body["message"]
    return ""


def turn_from(text):
    """The {move, line} object in a piece of text, read as leniently as the game reads it."""
    if not isinstance(text, str):
        return None
    candidates = [text]
    first, last = text.find("{"), text.rfind("}")
    if 0 <= first < last:
        candidates.append(text[first:last + 1])
    for candidate in candidates:
        try:
            turn = json.loads(candidate)
        except ValueError:
            continue
        if isinstance(turn, dict) and isinstance(turn.get("move"), str) and isinstance(turn.get("line"), str):
            return turn
    return None


def fail(text):
    print("OPERATOR FAILED: " + clean(text, 600))
    print("Asked: %s/chat/completions, model %s" % (clean(base), clean(model)))
    sys.exit(1)


try:
    status = int(status_text)
except ValueError:
    status = 0
try:
    curl_exit = int(curl_exit_text)
except ValueError:
    curl_exit = 1

raw = read(response_path)
if curl_exit != 0 or status == 0:
    fail("no answer (curl exit %d): %s" % (curl_exit, clean(read(curl_error_path)) or "no reason given"))

try:
    body = json.loads(raw)
except ValueError:
    body = None

if status < 200 or status >= 300:
    said = error_message(body) or (raw if body is None else json.dumps(body))
    fail("http %d: %s" % (status, clean(said) or "no error text in the answer"))

try:
    choice = body["choices"][0]
    message = choice["message"]
except (KeyError, IndexError, TypeError):
    fail("http %d, but the answer has no choices[0].message: %s" % (status, clean(raw)))

turn = turn_from(message.get("content")) if isinstance(message, dict) else None
if turn is None and isinstance(message, dict):
    calls = message.get("tool_calls")
    if isinstance(calls, list) and calls and isinstance(calls[0], dict):
        arguments = (calls[0].get("function") or {}).get("arguments")
        turn = arguments if isinstance(arguments, dict) and isinstance(arguments.get("move"), str) and isinstance(arguments.get("line"), str) else turn_from(arguments)

if turn is None:
    finish = choice.get("finish_reason") if isinstance(choice, dict) else None
    fail("http %d, but the answer is not the {move, line} object the game reads (finish_reason %s): %s"
         % (status, finish, clean(message.get("content") if isinstance(message, dict) else message)))

print("OPERATOR OK: http %d, model %s" % (status, clean(model)))
print("She said (%s): %s" % (clean(turn["move"], 40), clean(turn["line"])))
PY
