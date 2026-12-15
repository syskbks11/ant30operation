# powermeter_rpcom

RP-COM (FIT) に接続したパワーメーターの `FETC?` 応答を dBm として読み取ります。`make` は同階層にある `../rpcomfit/librpcomfit.a` を使います。既定は `motor_rpcomfit` と同じ32ビットで、64ビットでビルドする場合は `make BUILD_ARCH=64bit` を使います。

| ファイル | 用途 |
| --- | --- |
| `srv_penpowermeter` | 約1秒間隔でパワーメーターを読み、TCP で最後に取得した測定結果を返します。 |
| `cln_powermeter` | サーバーに1回問い合わせて測定値を表示します。 |
| `test_penpower` | RP-COM に直接接続してセンサーを確認します。既定では値を継続記録し、`--read-once` で1回だけ読み取ります。 |
| `libpenguin_power.a` | RP-COM 経由でパワーメーターを読むドライバーです。 |

次の例では RP-COM の IPv4 アドレスを `192.168.11.3`、デバイス ID を `1`、気象・フロントエンド用のポートとは別の待受ポートを `10103` としています。

```sh
make
./test_penpower 192.168.11.3 1 --read-once
./srv_penpowermeter 192.168.11.3 1 10103
```

別端末でサーバーへ問い合わせます。別ホストから実行する場合は、サーバーの IPv4 アドレスを指定します。

```sh
./cln_powermeter 127.0.0.1 10103
```

サーバーとクライアントの既定ポートは旧 `srv_powermeter` と同じ TCP `10003` です。サーバーは旧プロトコルの32ビット形式と64ビット形式の両方に応答します。

## ant30 と GUI

`ant30.conf` にパワーメーターサーバーの IPv4 アドレスとポートを設定します。下記は `ant30` と同じマシンでサーバーを起動する例です。

```ini
PowerMeterIp    127.0.0.1
PowerMeterPort  10103
```

`PowerMeterIp` 未設定時は監視を無効とします。再ビルドした `ant30` と `tkb32clgui` を起動すると、GUI の **Power Meter [dBm]** に値が表示されます。通信やセンサー読み取りが途切れると、最後の正常値を **Held** と表示し、復旧後は新しい値を表示します。

監視値は `ant30` のメモリに保持します。単体確認の `--read-once` は標準出力に値を表示して終了します。
