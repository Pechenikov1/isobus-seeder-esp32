import time, threading, serial
log = bytearray()
stop = False
p = serial.Serial()
p.port = "COM3"
p.baudrate = 115200
p.timeout = 0.1
p.dtr = False
p.rts = False
p.open()
def reader():
    while not stop:
        log.extend(p.read(4096))
th = threading.Thread(target=reader)
th.start()
def send(cmd, wait):
    p.write((cmd + "\r\n").encode())
    time.sleep(wait)
time.sleep(1)
send("bench on", 0.3)
send("hyd 3000", 0.3)
send("v 8", 0.3)
send("tc 00", 1)
send("cmd mode", 1)
# старт посред нивата: TC включва двете секции
send("tc 11", 7)
# цикъл 1
send("tc 00", 8)
send("tc 11", 9)
# цикъл 2 (наученото време за спускане)
send("tc 00", 8)
send("tc 11", 9)
# цикъл 3 при 12 km/h
send("v 12", 1)
send("tc 00", 8)
send("tc 11", 9)
# пауза: спира по време на чакането за вдигане
send("v 8", 1)
send("tc 00", 0.5)
send("v 0", 12)
send("v 8", 6)
send("tc 11", 9)
# няма скорост
send("v -", 4)
send("v 8", 1)
send("cmd ack", 1)
# край
send("cmd mode", 0.5)
send("tc real", 0.3)
send("bench off", 2)
stop = True
th.join()
p.close()
open(r"C:\Espressif\dl\bench_log.bin", "wb").write(bytes(log))
