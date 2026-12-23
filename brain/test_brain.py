"""Run with: python -m pytest   (no Ollama or hardware needed)"""

import time

import pytest

from game import Game, tidy
from links import SerialLink
from script_bot import FALLBACK, script_answer


def fake_ai(question, timeout):
    return "beep"


def broken_ai(question, timeout):
    raise TimeoutError("too slow")


def game_with(secret, ask_ai=fake_ai, answer_seconds=0):
    game = Game(ask_ai, answer_seconds)
    game.handle("START")
    game.secret = secret
    return game


def test_script_answers():
    assert script_answer("Are you HUMAN?") == "I am a program."
    assert script_answer("hi") == "Hello."
    assert script_answer("this thing") == FALLBACK  # "hi" inside "this" doesn't count


def test_coin_flip_gives_both():
    game = Game(fake_ai, 0)
    seen = set()
    for _ in range(100):
        game.handle("START")
        seen.add(game.secret)
    assert seen == {"SCRIPT", "AI"}


def test_question_goes_to_whoever_won():
    assert game_with("SCRIPT").handle("Q:1:hello") == "A:1:Hello."
    assert game_with("AI").handle("Q:2:hello") == "A:2:Beep"


def test_question_can_have_colons():
    asked = []
    game = game_with("AI", lambda question, timeout: asked.append(question) or "ok: yes")
    assert game.handle("Q:12:pick one: a or b") == "A:12:Ok: yes"
    assert asked == ["pick one: a or b"]


@pytest.mark.parametrize("secret", ["SCRIPT", "AI"])
def test_answers_take_the_fixed_time(secret):
    game = game_with(secret, answer_seconds=0.3)
    started = time.monotonic()
    game.handle("Q:1:hello")
    assert 0.28 <= time.monotonic() - started < 0.45


@pytest.mark.parametrize("secret, guess, result", [
    ("AI", "AI", "RESULT:RIGHT:AI"),
    ("AI", "SCRIPT", "RESULT:WRONG:AI"),
    ("SCRIPT", "SCRIPT", "RESULT:RIGHT:SCRIPT"),
    ("SCRIPT", "AI", "RESULT:WRONG:SCRIPT"),
])
def test_guess(secret, guess, result):
    game = game_with(secret)
    assert game.handle("GUESS:" + guess) == result
    assert game.handle("GUESS:" + guess) == "ERR:NO ROUND"  # round is over


def test_broken_ai_looks_normal_to_the_player():
    game = game_with("AI", broken_ai)
    assert game.handle("Q:1:hello") == "A:1:" + FALLBACK
    assert game.problems


def test_bad_lines():
    game = Game(fake_ai, 0)
    assert game.handle("Q:1:hello") == "ERR:NO ROUND"
    assert game.handle("SCRIPT pressed") is None
    game.handle("START")
    assert game.handle("Q:1:") == "ERR:EMPTY QUESTION"
    assert game.handle("Q:hello") == "ERR:NO QUESTION NUMBER"
    assert game.handle("GUESS:CAT") == "ERR:BAD GUESS"


def test_tidy():
    assert tidy('"hello\nthere \U0001f600"') == "Hello there"
    assert tidy("\U0001f600") == FALLBACK
    assert len(tidy("a" * 500)) == 100


def test_serial_link():
    pytest.importorskip("serial")
    link = SerialLink("loop://")  # pyserial's pretend port: what you send comes back
    link.serial.write(b"Q:are you")
    link.serial.write(b" human?\r\nGUESS:AI\r\n")
    assert link.read() == "Q:are you human?"
    assert link.read() == "GUESS:AI"
    link.send("A:Hello.")
    assert link.read() == "A:Hello."
