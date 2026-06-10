import socket
import serial
import threading
import time

SERIAL_PORT = "/dev/ttyUSB0"
BAUD_RATE = 115200
HOST = "0.0.0.0"
PORT = 5000

ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=0.2)
serial_lines = []
lock = threading.Lock()

def serial_reader():
    global serial_lines
    while True:
        try:
            line = ser.readline().decode(errors="ignore").strip()
            if line:
                print("[MOTE]", line)
                with lock:
                    serial_lines.append(line)
        except Exception as e:
            print("Serial read error:", e)
            break

def send_command_to_mote(command):
    global serial_lines
    with lock:
        serial_lines = []
    ser.write((command.strip() + "\n").encode())
    time.sleep(4)
    with lock:
        output = "\n".join(serial_lines)
    return output if output.strip() else "No response from mote."

def handle_client(conn, addr):
    print("Remote user connected:", addr)
    welcome = (
        "WSN Internet Gateway Connected\n"
        "Available commands:\n"
        "get-led\nset-led 7\nset-led 0\nset-led 3 7\nset-led 3 0\n"
        "get-voltage\nget-temp\nget-channel\nget-tx-power\nget-stats\n"
        "Type quit to exit.\n\n"
    )
    conn.sendall(welcome.encode())
    while True:
        try:
            conn.sendall(b"wsn> ")
            data = conn.recv(1024)
            if not data:
                break
            command = data.decode(errors="ignore").strip()
            if command.lower() in ["quit", "exit"]:
                conn.sendall(b"Connection closed.\n")
                break
            if command:
                print("[REMOTE CMD]", command)
                response = send_command_to_mote(command)
                conn.sendall((response + "\n\n").encode())
        except Exception as e:
            print("Client error:", e)
            break
    conn.close()
    print("Remote user disconnected:", addr)

def main():
    print("Starting WSN Internet Gateway...")
    print("Serial port:", SERIAL_PORT)
    print("TCP server: port", PORT)
    print("Waiting for remote users...")
    threading.Thread(target=serial_reader, daemon=True).start()
    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.bind((HOST, PORT))
    server.listen(5)
    while True:
        conn, addr = server.accept()
        threading.Thread(target=handle_client, args=(conn, addr), daemon=True).start()

if __name__ == "__main__":
    main()
