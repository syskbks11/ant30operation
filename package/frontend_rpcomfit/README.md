# frontend_rpcomfit

Lake Shore 温度計と Pfeiffer 真空計を、指定した RP-COM のシリアルポートから読み取ります。片方の機器だけを指定して起動できます。両方を指定する場合は、別の RP-COM ポートを指定します。デバイス ID は RP-COM 側のポート番号、チャンネルは計測器側の入力番号です。

## ビルド

```sh
make -C package/frontend_rpcomfit
```

モーターと同じ `../rpcomfit/librpcomfit.a` をリンクします。既定は32ビットです。64ビットは `make BUILD_ARCH=64bit` でビルドできます。
通常の `make -C package` でも32ビット版をビルドし、実行ファイル3本を `tcs01/bin/` にコピーします。

| 実行ファイル | 用途 |
|---|---|
| `srv_penfrontend` | 独立した周期処理で各機器を読み、CSV に記録し、最新の状態を TCP で返します。 |
| `cln_penfrontend` | サーバーが返す全チャンネルの値と状態を表示します。 |
| `test_penfrontend` | 指定した機器のポートを開き、1回読み取って表示します。計測ファイルは作成しません。 |

## 起動例

次は同じ RP-COM のデバイス ID 4 に Lake Shore、5 に真空計を接続した例です。実機の IP とデバイス ID を指定してください。

```sh
cd package/frontend_rpcomfit
./test_penfrontend --lakeshore 192.168.10.3 4 --vacgauge 192.168.10.3 5
./srv_penfrontend --lakeshore 192.168.10.3 4 --vacgauge 192.168.10.3 5
```

下記の `ant30.conf` を設定し、`ant30` を停止した状態で `tcs01/bin` から確認します。

```sh
./cln_telemetry frontend
```

温度計だけの場合は `--lakeshore IP DEVICE`、真空計だけの場合は `--vacgauge IP DEVICE` を指定します。温度は既定で Ch1〜3 を読み、`--channels 1,2,3,5,6` で変更できます。真空計は既定で Ch1 を読み、`--gauge-channel 2` で変更できます。Pfeiffer の `UNI` を読み、設定単位を Pa に換算します。計測器の測定値取得には Lake Shore の `KRDG?`、Pfeiffer の `PR1` または `PR2` を使います。
[Pfeiffer TPG 261 通信仕様](https://www.idealvac.com/files/ManualsII/Pfeiffer_Single_Gauge_TPG261.pdf#page=69)

RP-COM 版サーバーの既定はループバック IPv4、TCP `10104`、取得間隔1秒です。`ant30.conf` の接続先はサーバーの `--bind` と `--port` に合わせてください。`cln_penfrontend IPADDRESS` は Raspberry Pi 版の既定と同じ TCP `10003` に接続します。取得間隔は `--interval` で変更できます。単体テストもポートを開閉するため、同じ RP-COM ポートでサーバーを起動していない状態で実行してください。

CSV は既定で `frontend-log/` 内に保存します。既存の親ディレクトリ内の別の場所を使う場合は `--log-dir`、記録せずに配信する場合は `--no-log` を指定します。`lakeshore.csv` は UTC 時刻・チャンネル・温度 [K]、`vacgauge.csv` は UTC 時刻・チャンネル・圧力 [Pa] の順です。初回取得前は取得不能、取得後に異常が起きると直近値を `Held` として配信します。CSV には正常に取得した値だけが入ります。

## ant30

`ant30.conf` の既存キーを使い、サーバーに接続します。

```ini
FeUse   1
FeIp    127.0.0.1
FePort  10104
```

再ビルドした `ant30` と `tkb32clgui` で Frontend 欄に、選択したうち番号が最小の温度チャンネルと、圧力が表示されます。無効または取得前の項目は `--` です。サーバー停止やセンサーの読み取り異常中は、取得済みの直近値を保持してフロントエンドの状態コードに異常を表示します。復旧後は新しい値を表示します。全温度チャンネルと個別の状態は `cln_telemetry frontend` で確認できます。

モニター値は `ant30` のメモリに保持します。ログ記録は `srv_penfrontend` が上記の専用 CSV に行います。
