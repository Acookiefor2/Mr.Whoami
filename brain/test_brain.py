import time

import pytest

from game import Game, tidy
from links import SerialLink
from script_bot import FALLBACK, script_answer


def fake_ai(question, timeout):
    return "beep"


def broken_ai(question, timeout):
    raise TimeoutError("too slow")


def make_game(secret, ask_ai=fake_ai, answer_seconds=0):
    g = Game(ask_ai, answer_seconds)
    g.handle("START")
    g.secret = secret
    return g


def test_script_answers():
    assert script_answer("Are you HUMAN?") == "I am a program."
    assert script_answer("hi") == "Hello."
    assert script_answer("hii") == "Hello."
    assert script_answer("this thing") == FALLBACK
    assert script_answer("whats ur name") == "My name is Mr. Whoami."
    assert script_answer("who r u") == "My name is Mr. Whoami."
    assert script_answer("how old are you") == "I do not have an age."
    assert script_answer("who made you") == "A programmer made me."


def test_coin_flip_gives_both():
    g = Game(fake_ai, 0)
    seen = set()
    for _ in range(100):
        g.handle("START")
        seen.add(g.secret)
    assert seen == {"SCRIPT", "AI"}


def test_question_routing():
    assert make_game("SCRIPT").handle("Q:1:hello") == "A:1:Hello."
    assert make_game("AI").handle("Q:2:hello") == "A:2:Beep."


def test_question_with_colons():
    seen = []
    g = make_game("AI", lambda q, t: seen.append(q) or "ok: yes")
    assert g.handle("Q:12:pick one: a or b") == "A:12:Ok: yes."
    assert seen == ["pick one: a or b"]


@pytest.mark.parametrize("secret", ["SCRIPT", "AI"])
def test_fixed_delay(secret):
    g = make_game(secret, answer_seconds=0.3)
    t0 = time.monotonic()
    g.handle("Q:1:hello")
    assert 0.28 <= time.monotonic() - t0 < 0.45


@pytest.mark.parametrize("secret, guess, expected", [
    ("AI", "AI", "RESULT:RIGHT:AI"),
    ("AI", "SCRIPT", "RESULT:WRONG:AI"),
    ("SCRIPT", "SCRIPT", "RESULT:RIGHT:SCRIPT"),
    ("SCRIPT", "AI", "RESULT:WRONG:SCRIPT"),
])
def test_guess(secret, guess, expected):
    g = make_game(secret)
    assert g.handle("GUESS:" + guess) == expected
    assert g.handle("GUESS:" + guess) == "ERR:NO ROUND"


def test_ai_error_falls_back():
    g = make_game("AI", broken_ai)
    assert g.handle("Q:1:hello") == "A:1:" + FALLBACK
    assert g.problems


def test_bad_lines():
    g = Game(fake_ai, 0)
    assert g.handle("Q:1:hello") == "ERR:NO ROUND"
    assert g.handle("SCRIPT pressed") is None
    g.handle("START")
    assert g.handle("Q:1:") == "ERR:EMPTY QUESTION"
    assert g.handle("Q:hello") == "ERR:NO QUESTION NUMBER"
    assert g.handle("GUESS:CAT") == "ERR:BAD GUESS"


def test_tidy():
    assert tidy('"hello\nthere \U0001f600"') == "Hello there."
    assert tidy("already fine!") == "Already fine!"
    assert tidy("\U0001f600") == FALLBACK
    assert len(tidy("a" * 500)) == 100
    assert tidy("a" * 500).endswith(".")


def test_serial_link():
    pytest.importorskip("serial")
    link = SerialLink("loop://")
    link.ser.write(b"Q:are you")
    link.ser.write(b" human?\r\nGUESS:AI\r\n")
    assert link.read() == "Q:are you human?"
    assert link.read() == "GUESS:AI"
    link.send("A:Hello.")
    assert link.read() == "A:Hello."