class TerminalLink:
    def __init__(self):
        self.playing = False
        self.q_num = 0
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

        self.q_num += 1
        return f"Q:{self.q_num}:{text}"

    def send(self, line):
        if line.startswith("A:"):
            print("whoami >", line.split(":", 2)[2])
        elif line.startswith("RESULT:"):
            _, verdict, secret = line.split(":")
            who = "an AI" if secret == "AI" else "a SCRIPT"
            print(f"\n{verdict}! It was {who}.")
            self.playing = False
        else:
            print(line)


class SerialLink:
    def __init__(self, port):
        import serial

        # matches Serial.begin(115200) on the ESP32; short timeout so Ctrl+C works
        self.ser = serial.serial_for_url(port, baudrate=115200, timeout=0.5)
        self.buf = b""

    def read(self):
        while b"\n" not in self.buf:
            self.buf += self.ser.readline()
        line, self.buf = self.buf.split(b"\n", 1)
        return line.decode("utf-8", "ignore").strip()

    def send(self, line):
        self.ser.write((line + "\n").encode())