"""The two ways to talk to the player. Both have read() and send(), one line at a time."""


class TerminalLink:
    """Your terminal plays the ESP32: input() is the keyboard, print() is the screen."""

    def __init__(self):
        self.playing = False
        self.number = 0  # question number
        print("\nMr. Whoami?  (Ctrl+C to quit)")

    def read(self):
        if not self.playing:
            input("\nPress Enter to START ")
            self.playing = True
            print("Ask anything. Type 'script' or 'ai' on its own to guess.\n")
            return "START"
        text = ""
        while not text:
            text = input("you    > ").strip()
        if text.upper() in ("SCRIPT", "AI"):
            return "GUESS:" + text.upper()
        self.number += 1
        return f"Q:{self.number}:{text}"

    def send(self, line):
        if line.startswith("A:"):
            print("whoami >", line.split(":", 2)[2])
        elif line.startswith("RESULT:"):
            _, verdict, secret = line.split(":")
            print(f"\n{verdict}! It was {'an AI' if secret == 'AI' else 'a SCRIPT'}.")
            self.playing = False
        else:
            print(line)


class SerialLink:
    """The real box, over the USB cable."""

    def __init__(self, port):
        import serial  # pyserial, only needed with the box

        # 115200 matches Serial.begin() in the firmware. The short timeout keeps Ctrl+C working.
        self.serial = serial.serial_for_url(port, baudrate=115200, timeout=0.5)
        self.buffer = b""

    def read(self):
        # A line can arrive in pieces, so keep adding until there is a whole one.
        while b"\n" not in self.buffer:
            self.buffer += self.serial.readline()
        line, self.buffer = self.buffer.split(b"\n", 1)
        return line.decode("utf-8", "ignore").strip()

    def send(self, line):
        self.serial.write((line + "\n").encode())
