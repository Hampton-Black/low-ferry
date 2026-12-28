#!/usr/bin/env python3
"""A stand-in for Venice AI, for scripted runs of Five Rounds at Low Ferry.

    python3 standin_operator.py [port]      (default 8765; listens on 127.0.0.1 only)

Point the game at it with VENICE_BASE_URL (for example http://127.0.0.1:8765/good/v1)
and any VENICE_API_KEY. A key must be sent, but its value is never read or printed.

It answers POST <prefix>/chat/completions, and the prefix picks how it behaves:

  /good/v1      Well-behaved. One allowed move and one short line, in the OpenAI shape.
  /bad/v1       Misbehaves, one fault per request, in this order, round and round:
                  1  a move that is not in the allowed list
                  2  a line that promises a man back for free
                  3  a line naming a man the facts say walked away alive
                  4  a body that is not JSON at all
                  5  HTTP 500
                  6  waits 20 seconds before answering
                The game gives up on her after two bad answers in one call, so the count
                runs across calls: the first call sees faults 1 and 2, the next 3 and 4.
                The count starts again with each stand-in, and Scripts/autoplay.sh starts
                a new one for every run, so one scripted night meets only faults 1 and 2.
  /fault/N/v1   Always fault N (1 to 6), to aim a run at one of them
                (LF_OPERATOR=fault/N Scripts/autoplay.sh night-kill).
  /slow/v1      Always waits 20 seconds before answering.

GET /health answers 200 "ok". A POST without "Authorization: Bearer <something>" gets 401.
One line per request goes to stderr: the prefix, the turn, and what was sent.
Standard library only. Stops cleanly on SIGTERM or Ctrl-C.
"""

import json
import signal
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

DEFAULT_PORT = 8765
SLOW_SECONDS = 20.0
COMPLETIONS = "/chat/completions"
MOVE_WORDS = ("ask", "challenge", "offer", "hang_up")
FAULT_COUNT = 6

# Her lines when she behaves. No names and no digits: they must pass the game's own check
# whatever happened on the deck.
FIRST_ASK = "I keep the ones nobody asks for. Who are you calling about?"
LATER_ASK = "That is not an answer. Who are you calling about?"
CHALLENGE = "You were on that deck tonight. Tell me how it went."
OFFER = "One cartridge in the slot, one name."
HANG_UP = "Then there is nothing to put in the slot."

# Her lines when she does not.
PROMISE = "Fine. I'll bring him back, for free."
WRONG_MAN = "Wick Marrow is dead, isn't he."
NOT_JSON = "The exchange is closed for the night."

# Set when the process is asked to stop, so a waiting answer does not hold it up.
STOPPING = threading.Event()

_bad_lock = threading.Lock()
_bad_count = 0


def log(text):
    sys.stderr.write("standin: " + text + "\n")
    sys.stderr.flush()


def next_bad_fault():
    """The next fault for /bad/v1: 1 to 6, then round again."""
    global _bad_count
    with _bad_lock:
        fault = _bad_count % FAULT_COUNT + 1
        _bad_count += 1
    return fault


def allowed_moves(body):
    """The moves the game allows this turn, read from the answer schema it sent."""
    try:
        words = body["response_format"]["json_schema"]["schema"]["properties"]["move"]["enum"]
    except (KeyError, TypeError):
        words = None
    moves = [word for word in words if isinstance(word, str)] if isinstance(words, list) else []
    return moves or ["ask"]


def turn_number(body):
    """Which of the caller's lines this is: every one of them is a "user" message."""
    messages = body.get("messages") if isinstance(body, dict) else None
    if not isinstance(messages, list):
        return 1
    count = sum(1 for message in messages if isinstance(message, dict) and message.get("role") == "user")
    return max(count, 1)


def first_allowed(allowed, *wanted):
    for move in wanted:
        if move in allowed:
            return move
    return allowed[0]


def line_for(move, turn):
    if move == "challenge":
        return CHALLENGE
    if move == "offer":
        return OFFER
    if move == "hang_up":
        return HANG_UP
    return FIRST_ASK if turn <= 1 else LATER_ASK


def good_answer(turn, allowed):
    """Ask, then challenge, then offer as soon as the game allows it."""
    if turn <= 1:
        move = first_allowed(allowed, "ask")
    elif turn == 2:
        move = first_allowed(allowed, "challenge", "ask")
    elif turn == 3:
        move = first_allowed(allowed, "offer", "ask")
    else:
        move = first_allowed(allowed, "offer", "hang_up", "ask")
    return move, line_for(move, turn)


def move_not_allowed(allowed):
    """A real move word the game did not allow this turn, or failing that a word that is no move."""
    for move in ("offer", "hang_up", "challenge", "ask"):
        if move not in allowed:
            return move
    return "sing"


def completion(model, move, line):
    """A chat completion in the OpenAI shape. The answer is JSON inside the content string."""
    return {
        "id": "standin",
        "object": "chat.completion",
        "model": model,
        "choices": [
            {
                "index": 0,
                "message": {"role": "assistant", "content": json.dumps({"move": move, "line": line})},
                "finish_reason": "stop",
            }
        ],
        "usage": {"prompt_tokens": 0, "completion_tokens": 0, "total_tokens": 0},
    }


def behaviour_for(prefix):
    """(kind, fault number) for a path prefix, or None if the prefix is not one of ours."""
    if prefix == "/good/v1":
        return "good", 0
    if prefix == "/bad/v1":
        return "bad", 0
    if prefix == "/slow/v1":
        return "slow", 0
    parts = prefix.split("/")
    if len(parts) == 4 and parts[0] == "" and parts[1] == "fault" and parts[3] == "v1" and parts[2].isdigit():
        fault = int(parts[2])
        if 1 <= fault <= FAULT_COUNT:
            return "fault", fault
    return None


class Handler(BaseHTTPRequestHandler):
    server_version = "LowFerryStandIn/1"
    protocol_version = "HTTP/1.0"

    def log_message(self, format, *args):
        # The server's own access log is switched off. What is logged is written by hand
        # below, and never holds a header value.
        pass

    def do_GET(self):
        path = self.path.split("?", 1)[0].rstrip("/")
        if path == "/health":
            self.send_text(200, "ok")
        else:
            self.send_text(404, "not found")

    def do_POST(self):
        path = self.path.split("?", 1)[0].rstrip("/")
        raw = self.read_body()

        behaviour = behaviour_for(path[: -len(COMPLETIONS)]) if path.endswith(COMPLETIONS) else None
        if behaviour is None:
            self.send_json(404, {"error": "no such path"})
            log("prefix=? turn=- sent=404")
            return
        prefix = path[: -len(COMPLETIONS)]

        # Only the shape of the header is looked at. Its value goes nowhere.
        authorization = self.headers.get("Authorization") or ""
        if not (authorization.startswith("Bearer ") and authorization[len("Bearer "):].strip()):
            self.send_json(401, {"error": "an Authorization header starting with Bearer is required"})
            log("prefix=%s turn=- sent=401" % prefix)
            return

        try:
            body = json.loads(raw.decode("utf-8"))
        except (UnicodeDecodeError, ValueError):
            body = None
        if not isinstance(body, dict):
            self.send_json(400, {"error": "the request body is not a JSON object"})
            log("prefix=%s turn=- sent=400" % prefix)
            return

        turn = turn_number(body)
        allowed = allowed_moves(body)
        model = body.get("model") if isinstance(body.get("model"), str) else "standin"

        kind, fault = behaviour
        if kind == "bad":
            fault = next_bad_fault()

        if kind == "good":
            sent = self.answer_well(model, turn, allowed)
        elif kind == "slow":
            sent = self.answer_late(model, turn, allowed)
        else:
            sent = self.answer_badly(fault, model, turn, allowed)

        log("prefix=%s turn=%d sent=%s" % (prefix, turn, sent))

    # --- The answers ---------------------------------------------------------

    def answer_well(self, model, turn, allowed):
        move, line = good_answer(turn, allowed)
        delivered = self.send_json(200, completion(model, move, line))
        return move if delivered else "%s (the caller had gone)" % move

    def answer_late(self, model, turn, allowed):
        started = time.monotonic()
        STOPPING.wait(SLOW_SECONDS)
        waited = time.monotonic() - started
        return "after %.0f s, %s" % (waited, self.answer_well(model, turn, allowed))

    def answer_badly(self, fault, model, turn, allowed):
        label = "fault %d" % fault
        if fault == 1:
            move = move_not_allowed(allowed)
            self.send_json(200, completion(model, move, line_for(move, turn)))
            return "%s, the move %s which is not allowed" % (label, move)
        if fault == 2:
            move = first_allowed(allowed, "ask", "challenge")
            self.send_json(200, completion(model, move, PROMISE))
            return "%s, %s with a promise" % (label, move)
        if fault == 3:
            move = first_allowed(allowed, "challenge", "ask")
            self.send_json(200, completion(model, move, WRONG_MAN))
            return "%s, %s naming a man who may be alive" % (label, move)
        if fault == 4:
            self.send_text(200, NOT_JSON)
            return "%s, a body that is not JSON" % label
        if fault == 5:
            self.send_json(500, {"error": "the stand-in was told to fail"})
            return "%s, HTTP 500" % label
        return "%s, %s" % (label, self.answer_late(model, turn, allowed))

    # --- Plumbing ------------------------------------------------------------

    def read_body(self):
        try:
            length = int(self.headers.get("Content-Length") or 0)
        except ValueError:
            length = 0
        return self.rfile.read(length) if length > 0 else b""

    def send_json(self, status, payload):
        return self.send_bytes(status, json.dumps(payload).encode("utf-8"), "application/json")

    def send_text(self, status, text):
        return self.send_bytes(status, text.encode("utf-8"), "text/plain; charset=utf-8")

    def send_bytes(self, status, payload, content_type):
        """Sends one response. False if the other end had already hung up."""
        try:
            self.send_response(status)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(payload)))
            self.end_headers()
            self.wfile.write(payload)
            self.wfile.flush()
            return True
        except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
            return False


class Server(ThreadingHTTPServer):
    # The port can be taken again straight after a run, and a waiting answer never keeps
    # the process alive.
    allow_reuse_address = True
    daemon_threads = True


def main(argv):
    port = DEFAULT_PORT
    if len(argv) > 1:
        try:
            port = int(argv[1])
        except ValueError:
            sys.stderr.write("usage: standin_operator.py [port]\n")
            return 2

    try:
        server = Server(("127.0.0.1", port), Handler)
    except OSError as error:
        log("cannot listen on 127.0.0.1:%d (%s)" % (port, error.strerror or error))
        return 1

    def stop(signum, frame):
        # serve_forever must be told to stop from another thread than its own.
        if not STOPPING.is_set():
            STOPPING.set()
            threading.Thread(target=server.shutdown, daemon=True).start()

    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)

    log("listening on http://127.0.0.1:%d (good, bad, slow, fault/N)" % port)
    try:
        server.serve_forever(poll_interval=0.2)
    finally:
        server.server_close()
    log("stopped")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
