# powermeter_rpcom

RP-COM (FIT) に接続したパワーメーターの `FETC?` 応答を dBm として読み取ります。`make` は同階層にある `../rpcomfit/librpcomfit.a` を使います。既定は `motor_rpcomfit` と同じ32ビットで、64ビットでビルドする場合は `make BUILD_ARCH=64bit` を使います。

| ファイル | 用途 |
| --- | --- |
| `srv_penpowermeter` | 約0.5秒間隔でパワーメーターを読み、約1秒間隔で日別ログに記録し、TCP で最新の測定結果を返します。 |
| `cln_powermeter` | サーバーに1回問い合わせて測定値を表示します。 |
| `test_penpower` | RP-COM に直接接続し、1回測定して dBm を表示して終了します。測定ログは作りません。 |
| `libpenguin_power.a` | RP-COM 経由でパワーメーターを読むドライバーです。 |

次の例では RP-COM の IPv4 アドレスを `192.168.11.3`、デバイス ID を `5` としています。

```sh
make
./test_penpower 192.168.11.3 5
./srv_penpowermeter 192.168.11.3 5
```

別端末でサーバーへ問い合わせます。別ホストから実行する場合は、サーバーの IPv4 アドレスを指定します。

```sh
./cln_powermeter 127.0.0.1
```

`cln_powermeter` は、サーバーの既定ポートと同じ TCP `10013` に接続します。サーバーを別ポートで起動した場合は `ant30.conf` に接続先を設定し、`cln_telemetry powermeter` を使います。サーバーは旧プロトコルの32ビット形式と64ビット形式の両方に応答します。

測定ログは `srv_penpowermeter` 実行ファイルの場所を基準に `../log/powermeter/penguin-powermeter-YYYYMMDD.log` へ追記します。たとえば `tcs01/bin` にインストールした場合の保存先は `tcs01/log/powermeter/` です。サーバーのローカル時刻で日付を切り替え、正常に取得した値を日時 `YYYYMMDDHHMMSS.mmm` と電力 `[dBm]` の2列で記録します。

## ant30 と GUI

`ant30.conf` にパワーメーターサーバーの IPv4 アドレスとポートを設定します。下記は `ant30` と同じマシンでサーバーを起動する例です。

```ini
PowerMeterIp    127.0.0.1
PowerMeterPort  10013
```

`PowerMeterIp` 未設定時は監視を無効とします。再ビルドした `ant30` と `tkb32clgui` を起動すると、GUI の **Power Meter [dBm]** に値が表示されます。通信やセンサー読み取りが途切れると、最後の正常値を **Held** と表示し、復旧後は新しい値を表示します。

ant30 ホストでは、`ant30` 本体を停止した状態で `tcs01/bin` の `./cln_telemetry powermeter` を実行できます。`ant30.conf` の同じ接続先に問い合わせて dBm を表示します。

`srv_penpowermeter` の第1引数には RP-COM 本体の IP を指定します。`PowerMeterIp` には `srv_penpowermeter` を実行しているホストの IP を指定します。同じホストなら `127.0.0.1` を使用し、`PowerMeterPort` はサーバーの待受ポートに合わせます。`PowerMeterPort` を省略すると TCP `10013` に接続します。

クライアントが `measurement unavailable` を返した場合は、サーバーは応答していますが測定値を取得できていません。同じデバイス ID を使うサーバーを停止してから、`./test_penpower RPCOM_IPV4 DEVICE_ID` で RP-COM から直接読み取れるか確認します。このテストはシリアルポートを開閉します。

サーバーは待受メッセージを出す前に1回測定します。ACU と同様に開いたポートで短い周期の問い合わせを続けます。応答を取得できなかった場合は、次回の測定前にポートを開き直します。初回の結果と、その後の測定不能・復旧は標準エラーに表示します。

監視値は `ant30` のメモリに保持します。日別ログは `srv_penpowermeter` 側に保存されます。
