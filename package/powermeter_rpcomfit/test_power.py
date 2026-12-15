import serial
import fcntl
from pathlib import Path
from time import sleep
import datetime
import os

class Powermeter(object):
    def __init__(self, devfile, TIMEOUT_IGNORE=True):
        try:
            path = Path('/tmp/powermeter_%s.lock' % devfile.split('/')[-1])
            if not path.is_file():
                path.touch()
                path.chmod(0o777)
            self.lockfile = path.open('r+')
            cnt = 0
            while(True):
                try:
                    fcntl.lockf(self.lockfile.fileno(),
                                fcntl.LOCK_EX | fcntl.LOCK_NB)
                except OSError:
                    if cnt >= 50: raise
                    cnt += 1
                    sleep(0.1)
                    continue
                break
           # self.dev = serial.Serial(devfile, timeout=0.1)
            self.dev = serial.Serial(devfile, baudrate=9600, parity=serial.PARITY_NONE, bytesize=8, stopbits=1, timeout=0.1)
            assert self.dev != None
        except Exception:
            raise #LakeshoreError("open error")
        self.TIMEOUT_IGNORE = TIMEOUT_IGNORE
        pass

    def __del__(self):
        self.close()
        del self

    def __enter__(self): return self

    def __exit__(self, atype, avalue, atraceback): self.close()

    def close(self):
        try:
            self.dev.close()
        except Exception: pass
        try:
            fcntl.lockf(self.lockfile.fileno(), fcntl.LOCK_UN)
        except Exception: pass
        try:
            self.lockfile.close()
        except Exception: pass

    def write(self, command):
        buf = command.strip() + '\r\n'
        self.dev.write(buf.encode())
        sleep(0.5)

    def read(self):
        length = 100
        ret = ''
        while length > 0:
            tmp = self.dev.read(length).decode().strip()
            ret += tmp
            if len(tmp) == 0:
                break
            length -= len(tmp)
        
        # デバッグ用にレスポンスを表示
       # print(f"Received data: '{ret}'")
        return ret

    def measpower(self):
        self.write('MEAS?')
        response = self.read()
        
        # 空文字列の場合にエラー処理
        if not response or response == '-':
            print("Received invalid response, retrying...")
            return None  # 無効なデータの場合はNoneを返す
        
        try:
            return float(response)
        except ValueError:
            raise ValueError(f"Could not convert response '{response}' to float.")

    def getpower(self):
        self.write('FETC?')
        response = self.read()
        
        # 空文字列や'-'の場合にエラー処理
        if not response or response == '-':
            print("Received invalid response, retrying...")
            return None  # 無効なデータの場合はNoneを返す
        
        try:
            return float(response)
        except ValueError:
            raise ValueError(f"Could not convert response '{response}' to float.")


if __name__ == '__main__':
    # Powermeterのインスタンス作成
    b = Powermeter('/dev/ttyUSB0')
    b.write('*IDN?')
    print(b.read())
    
    # ログファイルの名前に現在の日時を使用
    log_dir = 'log/'
    current_time = datetime.datetime.now().strftime("%Y%m%d%H%M%S")
    log_filename = os.path.join(log_dir, f"power-{current_time}.log")
   # log_filename = f"power-{current_time}.log"
    
    powerlist = [0] * 10  # パワーデータを格納するリスト
    with open(log_filename, mode='a') as f:
        while True:
            power_value = b.getpower()
            
            # 無効なレスポンスの場合はリトライ
            if power_value is None:
                print("Skipping invalid data.")
                sleep(0.096)
                continue
            
            temp = f'{datetime.datetime.now()},{power_value}\n'
            print(temp)  # コンソールにも出力
            f.write(temp)
            f.flush()
            sleep(0.096)

