import serial

# シリアルポートを開く
devfile = "/dev/ttyUSB7"
try:
    ser = serial.Serial(devfile,timeout=0.1)
#        port=devfile,
#        baudrate=9600,
#        timeout=1,
#       parity=serial.PARITY_NONE,
#       bytesize=serial.EIGHTBITS,
#       stopbits=serial.STOPBITS_ONE
#    )

    # コマンドを送信
    #command = "*IDN?\r\n"  # デバイスの識別コマンド
    command = "FETC?\r\n"
   # command = "MEAS?\r\n"
    ser.write(command.encode())
    print(f"Sent: {command.strip()}")

    # 応答を読み取る
    response = ser.read(100)  # 最大100バイト読み取る
    print(f"Received: {response.decode(errors='replace')}")

    ser.close()
except Exception as e:
    print(f"Error: {e}")
