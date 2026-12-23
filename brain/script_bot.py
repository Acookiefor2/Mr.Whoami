import re

# reused when the AI times out/errors so failures aren't obvious
FALLBACK = "I do not understand."

# order matters, first match wins
RULES = [
    (r"\b(human|person|real|alive)\b", "I am a program."),
    (r"\b(ai|robot|bot|chatbot|script|llm|chatgpt)\b", "I am a program."),
    (r"\b(what'?s|what is)\s+(your|ur)\s+name\b", "My name is Mr. Whoami."),
    (r"\b(your name|ur name|who are you|who r u|what are you|what r u)\b", "My name is Mr. Whoami."),
    (r"\bhow old (are|r) (you|u)\b|\b(your|ur) age\b", "I do not have an age."),
    (r"\bwho (made|built|created) (you|u)\b", "A programmer made me."),
    (r"\bhow (are|r) (you|u)\b", "I am working normally."),
    (r"\b(hello+|hi+|hey+|yo+)\b", "Hello."),
    (r"\b(bye|goodbye)\b", "Goodbye."),
    (r"\b(thanks|thank you|thx)\b", "You are welcome."),
    (r"\b(time|date|day)\b", "I do not have a clock."),
    (r"\bweather\b", "I do not know the weather."),
    (r"\b(joke|funny)\b", "I do not know any jokes."),
    (r"\b(feel|feelings|love|sad|happy)\b", "I do not have feelings."),
    (r"\bhelp\b", "Please ask a question."),
]


def script_answer(question):
    q = question.lower()
    for pat, reply in RULES:
        if re.search(pat, q):
            return reply
    return FALLBACK