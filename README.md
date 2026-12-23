## Mr. Whoami?

A physical extension of my [Script or AI?](https://github.com/Acookiefor2/script-or-ai) project from the meta ai hackathon
the original idea was can a ai distinguish another ai from a script, but this time its a human who will act as in interrogator and decide who it is.

## whats the concept 
Here **you** as the human will question it.

every round it flips a coin
- heads its a script.
- tails its an ai pretending to be one

## How a round should work
- press start. the laptop will pick either script or ai
- type questions on the keyboard and mr.whoami will answer it
- choose and press if its an ai or a script
- it'll reveal what it was and if the guess was right

## how it works
```
keyboard -> usb -> Esp32 -> cable -> laptop
```

## Hardware
listed in [`BOM.csv`](./BOM.csv).

## notes
- I'll be using a local model instead of cloud one due to most western apis being blocked
- Both the script and ai will take the same time to spew the answer so no one can guess on speed
- its my first pcb so its simple
- i assembled the enclosure in on onshape

  ## pics
  schemematic
  ![Schematic](images/Mr.Whoami.svg)

  pcb
  ![PCB layout](images/pcb.png)

  3d pcb view
  ![3D view of the PCB](images/3dview1.png)

  onshape enclosure
![Enclosure, closed](images/enclosure-closed.png)
![Enclosure, lid off](images/enclosure-inside.png)
![Enclosure, front](images/enclosure-front.png)

onshape mode in https://cad.onshape.com/documents/b74af73a844940a9566ad19c/w/d542cf5fa6340909a52c948a/e/57c35baeb29c6b37f6020392

STEP files: [`CAD/Mr.Whoami-enclosure.step`](CAD/Mr.Whoami-enclosure.step) and [`CAD/Mr.Whoami.step`](CAD/Mr.Whoami.step)

## firmware
- install vscode
- download platfromIO
- open the firmware folder
- click the check mark to start
- plug in devkit into the port and upload

## brain
the python program on the laptop, it picks script or ai and answers the questions
- install [ollama](https://ollama.com) and run `ollama pull llama3.2:3b`
- `cd brain`
- `pip install -r requirements.txt`
- `python brain.py` to play in the terminal without the box
- `python brain.py --port COM5` to use the box (change COM5 to your port)

 ## status
 rewrting firmware and python brain is in progress still
