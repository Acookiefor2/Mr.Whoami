import random
import time

from ai_bot import ask_model
from script_bot import FALLBACK, script_answer

ANSWER_SECONDS = 4.0  # pad replies so timing doesn't give away script vs AI
AI_SECONDS = 3.5
MAX_QUESTION = 200
MAX_ANSWER = 100      # display limit on the ESP32 screen


def tidy(text):
    text = text.replace("\u2019", "'").replace("\u2018", "'")
    text = text.encode("ascii", "ignore").decode()  # no emoji support in font
    text = " ".join(text.split()).strip("\"' ")
    if not text:
        return FALLBACK
    text = (text[0].upper() + text[1:])[:MAX_ANSWER - 1].rstrip()
    if text[-1] not in ".!?":
        text += "."
    return text


class Game:
    def __init__(self, ask_ai=ask_model, answer_seconds=ANSWER_SECONDS):
        self.ask_ai = ask_ai
        self.answer_seconds = answer_seconds
        self.secret = None
        self.problems = []

    def handle(self, line):
        # START | Q:<n>:<text> | GUESS:<SCRIPT|AI>
        line = line.strip()
        if line == "START":
            return self.start()
        if line.startswith("Q:"):
            num, _, text = line[2:].partition(":")
            return self.question(num, text.strip())
        if line.startswith("GUESS:"):
            return self.guess(line[6:].strip())
        return None  # ignore boot noise etc.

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

        t0 = time.monotonic()
        text = text[:MAX_QUESTION]
        if self.secret == "SCRIPT":
            ans = script_answer(text)
        else:
            ans = self.ai_answer(text)

        wait = self.answer_seconds - (time.monotonic() - t0)
        if wait > 0:
            time.sleep(wait)
        return f"A:{number}:{tidy(ans)}"

    def ai_answer(self, text):
        try:
            return self.ask_ai(text, AI_SECONDS)
        except Exception as e:
            self.problems.append(f"{type(e).__name__}: {e}")
            return FALLBACK

    def guess(self, choice):
        if self.secret is None:
            return "ERR:NO ROUND"
        if choice not in ("SCRIPT", "AI"):
            return "ERR:BAD GUESS"
        verdict = "RIGHT" if choice == self.secret else "WRONG"
        res = f"RESULT:{verdict}:{self.secret}"
        self.secret = None
        return res