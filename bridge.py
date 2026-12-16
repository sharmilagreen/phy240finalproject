import mido
import serial

PORT = "/dev/cu.usbserial-DN02SF6G"   # change to your port
BAUD = 115200                   # must match Serial.begin() in your sketch

out = mido.open_output("Arduino Uno", virtual=True)
ser = serial.Serial(PORT, BAUD)

print("Bridge running. Press Ctrl+C to stop.")

buf = []
while True:
    b = ser.read(1)[0]
    if b & 0x80:          # status byte starts a new message
        buf = [b]
    elif buf:
        buf.append(b)
    if len(buf) == 3:     # note on/off messages are 3 bytes
        out.send(mido.Message.from_bytes(buf))
        buf = []