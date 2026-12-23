# Mr. Whoami? runner
#   python brain.py              (terminal mode)
#   python brain.py --port COM5  (ESP32 over serial)

import argparse
import sys

from ai_bot import MODEL, warm_up
from game import Game
from links import SerialLink, TerminalLink


def main():
    parser = argparse.ArgumentParser(description="Mr. Whoami? brain")
    parser.add_argument("--port", help="ESP32 serial port, e.g. COM5")
    args = parser.parse_args()

    print(f"Waking up {MODEL}...")
    try:
        warm_up()
    except Exception as e:
        sys.exit(
            f"Couldn't reach Ollama / {MODEL}: {e}\n"
            f"Make sure Ollama is running and pulled (ollama pull {MODEL})."
        )

    if args.port:
        try:
            link = SerialLink(args.port)
        except ImportError:
            sys.exit("Missing pyserial. Run: pip install -r requirements.txt")
        except OSError as e:
            sys.exit(f"Can't open {args.port} (wrong port or monitor open?): {e}")
        print(f"Listening on {args.port}. Ctrl+C to quit.")
    else:
        link = TerminalLink()

    game = Game()
    try:
        while True:
            out = game.handle(link.read())
            if out is None:
                continue
            link.send(out)
            if out.startswith("RESULT:"):
                for p in game.problems:
                    print(f"(AI error during round: {p})")
    except (KeyboardInterrupt, EOFError):
        print("\nBye.")
    except OSError as e:
        sys.exit(f"Lost connection: {e}")


if __name__ == "__main__":
    main()