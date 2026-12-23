"""Script bot: plain Python, keywords and canned replies. No AI in here."""

import re

# Also used when the AI fails, so the player can't tell something went wrong.
FALLBACK = "I do not understand."

# Checked from top to bottom, and the first match wins.
# \b means "edge of a word", so "hi" doesn't match inside "this".
# Add your own rules here: (words to look for, what to reply).
RULES = [
    (r"\b(human|person|real|alive)\b", "I am a program."),
    (r"\b(ai|robot|bot|chatbot|script|llm|chatgpt)\b", "I am a program."),
    (r"\b(your name|who are you|what are you)\b", "My name is Mr. Whoami."),
    (r"\bhow are you\b", "I am working normally."),
    (r"\b(hello|hi|hey|yo)\b", "Hello."),
    (r"\b(bye|goodbye)\b", "Goodbye."),
    (r"\b(thanks|thank you)\b", "You are welcome."),
    (r"\b(time|date|day)\b", "I do not have a clock."),
    (r"\bweather\b", "I do not know the weather."),
    (r"\b(joke|funny)\b", "I do not know any jokes."),
    (r"\b(feel|feelings|love|sad|happy)\b", "I do not have feelings."),
    (r"\bhelp\b", "Please ask a question."),
]


def script_answer(question):
    text = question.lower()
    for pattern, reply in RULES:
        if re.search(pattern, text):
            return reply
    return FALLBACK
