"""Mr. Whoami? brain. Runs on the laptop and does all the thinking.

    python brain.py              play in the terminal, no hardware needed
    python brain.py --port COM5  talk to the ESP32
"""

import argparse
import sys

from ai_bot import MODEL, warm_up
from game import Game
from links import SerialLink, TerminalLink


def main():
    parser = argparse.ArgumentParser(description="Mr. Whoami? brain")
    parser.add_argument("--port", help="serial port of the ESP32, like COM5")
    args = parser.parse_args()

    print(f"Waking up {MODEL}...")
    try:
        warm_up()
    except Exception as error:
        sys.exit(f"The AI isn't working: {error}\n"
                 f"Is Ollama running? Is the model there? (ollama pull {MODEL})")

    if args.port:
        try:
            link = SerialLink(args.port)
        except ImportError:
            sys.exit("pyserial is missing: pip install -r requirements.txt")
        except OSError as error:  # wrong port, or the serial monitor has it open
            sys.exit(f"Can't open {args.port}: {error}")
        print(f"Listening on {args.port}. Ctrl+C to quit.")
    else:
        link = TerminalLink()

    game = Game()
    try:
        while True:
            reply = game.handle(link.read())
            if reply is None:
                continue
            link.send(reply)
            if reply.startswith("RESULT:"):
                for problem in game.problems:
                    print("(the AI failed on a question:", problem + ")")
    except (KeyboardInterrupt, EOFError):
        print("\nBye.")
    except OSError as error:
        sys.exit(f"Lost the connection: {error}")


if __name__ == "__main__":
    main()
