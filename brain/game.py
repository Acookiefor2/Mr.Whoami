"""Game logic: the coin flip, the timer and checking the guess.

handle() takes one line from the ESP32 and returns the line to send back:

    START              -> (nothing)
    Q:3:are you human? -> A:3:I am a program.
    GUESS:AI           -> RESULT:WRONG:SCRIPT
    anything wrong     -> ERR:<reason>

The 3 is the question number. We send it back so the ESP32 can ignore late answers.
"""

import random
import time

from ai_bot import ask_model
from script_bot import FALLBACK, script_answer

ANSWER_SECONDS = 4.0  # every answer takes this long, script or AI
AI_SECONDS = 3.5      # the AI has to finish before that
MAX_QUESTION = 200    # characters
MAX_ANSWER = 100      # characters, so it fits on the screen


def tidy(text):
    """Clean both bots' answers the same way, so formatting gives nothing away."""
    text = text.replace("\u2019", "'").replace("\u2018", "'")
    text = text.encode("ascii", "ignore").decode()  # the screen font has no emojis
    text = " ".join(text.split()).strip("\"' ")     # one line, no quotes around it
    if not text:
        return FALLBACK
    text = text[0].upper() + text[1:]
    return text[:MAX_ANSWER]


class Game:
    def __init__(self, ask_ai=ask_model, answer_seconds=ANSWER_SECONDS):
        self.ask_ai = ask_ai
        self.answer_seconds = answer_seconds
        self.secret = None   # "SCRIPT", "AI", or None when no round is running
        self.problems = []   # AI errors this round, only shown after the reveal

    def handle(self, line):
        line = line.strip()
        if line == "START":
            return self.start()
        if line.startswith("Q:"):
            number, _, text = line[2:].partition(":")
            return self.question(number, text.strip())
        if line.startswith("GUESS:"):
            return self.guess(line[6:].strip())
        return None  # not for us, e.g. the ESP32's boot messages

    def start(self):
        self.secret = random.choice(["SCRIPT", "AI"])
        self.problems = []
        return None

    def question(self, number, text):
        if self.secret is None:
            return "ERR:NO ROUND"
        if not number.isdigit():
            return "ERR:NO QUESTION NUMBER"
        if not text:
            return "ERR:EMPTY QUESTION"

        started = time.monotonic()
        text = text[:MAX_QUESTION]
        if self.secret == "SCRIPT":
            answer = script_answer(text)
        else:
            answer = self.ai_answer(text)

        # Wait out the rest of the time, so speed gives nothing away.
        left = self.answer_seconds - (time.monotonic() - started)
        if left > 0:
            time.sleep(left)
        return f"A:{number}:{tidy(answer)}"

    def ai_answer(self, text):
        try:
            return self.ask_ai(text, AI_SECONDS)
        except Exception as error:  # too slow, Ollama closed, ...
            self.problems.append(f"{type(error).__name__}: {error}")
            return FALLBACK

    def guess(self, choice):
        if self.secret is None:
            return "ERR:NO ROUND"
        if choice not in ("SCRIPT", "AI"):
            return "ERR:BAD GUESS"
        verdict = "RIGHT" if choice == self.secret else "WRONG"
        result = f"RESULT:{verdict}:{self.secret}"
        self.secret = None
        return result
