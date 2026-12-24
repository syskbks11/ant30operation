# weather-bme280

既存の `package/weather` と同じ penweather プロトコルで、BME280 の測定値を `ant30` に返す Raspberry Pi OS 向けの実装です。このディレクトリだけをコピーして使えます。Raspberry Pi OS の BME280 カーネルドライバーと Python 3 標準ライブラリで動作します。

## 配線

Raspberry Pi の電源を切ってから接続します。下表のピン番号は Raspberry Pi の40ピンヘッダーの物理番号です。スイッチサイエンス SSCI-022361 の基板は、出荷時に Vcore と Vio が接続されています。 [製品仕様](https://www.switch-science.com/products/2236) · [配線資料](https://trac.switch-science.com/wiki/BME280)

| BME280 基板 | Raspberry Pi |
| --- | --- |
| Vio、CSB | 3.3 V（1番ピン） |
| GND、SDO | GND（6番ピン、I²C アドレスは `0x76`） |
| SDI | GPIO2 / SDA（3番ピン） |
| SCK | GPIO3 / SCL（5番ピン） |

SDO を 3.3 V に接続した場合はアドレスが `0x77` になります。 [製品仕様](https://www.switch-science.com/products/2236)

## Raspberry Pi OS の設定と起動

1. Raspberry Pi の `/boot/firmware/config.txt` の `[all]` セクションに以下を設定し、再起動します。SDO の配線が `0x77` の場合は `addr=0x77` にします。 [Raspberry Pi の設定ファイル](https://www.raspberrypi.com/documentation/computers/config_txt.html) · [i2c-sensor オーバーレイ](https://github.com/raspberrypi/firmware/blob/master/boot/overlays/README)

   ```ini
   dtparam=i2c_arm=on
   dtoverlay=i2c-sensor,bme280,addr=0x76
   ```

2. 作業ツリーからラズパイへフォルダーをコピーします。ユーザー名とホスト名は実機に合わせます。

   ```sh
   scp -r package/weather-bme280 pi@raspberrypi.local:~/
   ```

3. ラズパイ上でセンサーを1回読み、温湿度と気圧が表示されたらサーバーを起動します。

   ```sh
   cd ~/weather-bme280
   python3 srv_penweather.py --read-once
   python3 srv_penweather.py --log-dir ./log
   ```

   サーバーは約1秒ごとに測定し、IPv4 の TCP `10102` で最新の値を返します。IIO デバイスは名前 `bme280` で検出します。複数台ある場合は `--iio-device /sys/bus/iio/devices/iio:device0` のように対象を指定します。`--log-dir` を指定すると、測定値が変化したときに日別ログに追記します。

4. 別の端末から疎通を確認します。ラズパイ上で試す場合はホスト名の代わりに `127.0.0.1` を指定できます。

   ```sh
   python3 cln_penweather.py raspberrypi.local
   ```

## ant30 から接続する

`tcs01/bin` から、Raspberry Pi の IPv4 アドレスを指定して温湿度と気圧を1回読み取れます。`cln_penweather` も同じコマンドです。どちらも TCP `10102` を使い、既存のシリアルセンサー版と BME280 版の両方に接続できます。

```sh
./cln_weather 192.168.11.33
```

ant30 ホストからラズパイの TCP `10102` に接続できる状態で、ant30 側の `tcs01/etc/ant30.conf` を設定して再起動します。`WeathIp` はラズパイの実際の IPv4 アドレスに置き換えます。

```ini
WeathUse  1
WeathIp   192.168.1.50
WeathPort 10102
```

`WeathUse 0` では `ant30` 本体は気象サーバーに問い合わせません。ant30 ホストの `tcs01/bin` で `./cln_telemetry weather` を実行すると、このフラグに関わらず `ant30.conf` の接続先に同じ通信関数で問い合わせます。`./cln_telemetry all` は天候、FE、モーター、パワーメーター、信号発生器を順に確認し、すべての値が得られれば終了コードは `0` です。

`cln_telemetry` は `ant30` を停止してから実行してください。`ant30` の起動中は、どの機器にも問い合わせずに終了します。

応答は既存の `tDatWeath` と同じ64バイトのリトルエンディアン形式です。気温は K、相対湿度は %、気圧と水蒸気圧は hPa で返します。水蒸気圧は既存サーバーと同じ式で気温と相対湿度から求めます。風向・平均風速・最大瞬間風速はすべて `0` です。測定できない間は非ゼロのステータスを返すので、ant30 は手動値または既定値を使用します。センサーの読み取りが復旧すると実測値の応答を再開します。
