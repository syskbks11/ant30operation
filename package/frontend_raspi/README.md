# frontend_raspi

Lake Shore 温度計と Pfeiffer 真空計を Raspberry Pi OS 上で読み取り、TCP で最新の値を返します。このディレクトリをラズパイにコピーして使えます。Python 3.7 以降の標準ライブラリで動作します。

計測器は USB–RS-232 アダプター経由で接続し、ラズパイ上の `/dev/serial/by-id/...` を指定します。読み書きできるユーザーで起動してください。Lake Shore は既定で Ch1〜3 を 9600 baud・7O1 で読みます。Pfeiffer は既定で Ch1 を 9600 baud・8N1 で読み、`UNI` で読み取った単位を基に Pa に換算します。実機のボーレートと通信設定を合わせてください。[Lake Shore 218 マニュアル](https://www.lakeshore.com/docs/default-source/product-downloads/manuals/218_manual.pdf#page=73) [Pfeiffer TPG 261 マニュアル](https://www.idealvac.com/files/ManualsII/Pfeiffer_Single_Gauge_TPG261.pdf#page=69)

## ラズパイで起動

```sh
cd ~/frontend_raspi
python3 srv_penfrontend.py --lakeshore /dev/ttyUSB0 --vacgauge /dev/ttyUSB1 --read-once
python3 srv_penfrontend.py --lakeshore /dev/ttyUSB0 --vacgauge /dev/ttyUSB1
```

片方だけ使う場合は対応するオプションだけ指定します。Lake Shore は `--channels 1,2,3,5,6`、Pfeiffer は `--gauge-channel 2` でチャンネルを変更できます。

サーバーは既定で `192.168.11.33` の TCP `10003` で待ち受け、両機器をそれぞれ約1秒間隔で読みます。変更には `--bind`、`--port`、`--interval` を使います。接続ごとにメモリ上の最新スナップショットを返します。読み取りが途切れた項目は直近の正常値を `Held` として返し、初回取得前は取得不能を返します。正常値を再取得すると更新を再開します。

```sh
python3 cln_penfrontend.py 192.168.11.33
```

## 計測ログの保存先

サーバー起動時に `--log-dir` を指定すると、ラズパイ上のそのディレクトリに日別ログを追記します。相対パスはサーバーを起動したディレクトリが基準です。

```sh
python3 srv_penfrontend.py --lakeshore /dev/ttyUSB0 --vacgauge /dev/ttyUSB1 --log-dir ~/logger/frontend-log
```

`weather-bme280` と同じ日別ファイル、ヘッダー付きの空白区切り、ラズパイのローカル時刻 `YYYYMMDDHHMMSS.ffffff` を使います。`penguin-lakeshore-YYYYMMDD.log` の列は日時、チャンネル、温度 [K] です。`penguin-vacgauge-YYYYMMDD.log` の列は日時、チャンネル、圧力 [Pa] です。各日の初回取得と、各チャンネルの値が表示桁で変わったときに記録します。ログ記録は通常のサーバー起動時に `--log-dir` を指定した場合に有効です。

## 稼働中の Lake Shore ロガーから配信

`srv_penfrontend_logreader.py` は、既存ロガーの `YYYY/MM/YYYYMMDD_lakeshore.raw` を読み取り、最新行を同じ `PENFRONTEND1` 形式で返します。パスの既定はこのスクリプトから見て `../data/thermo` です。

```sh
cd ~/logger/frontend_raspi
python3 srv_penfrontend_logreader.py --read-once
python3 srv_penfrontend_logreader.py --log-dir ../data/thermo
```

日付が変わると新しい日付のファイルを読み始めます。特定のファイルを指定して確認する場合は `--log-file` を使います。既定では1秒ごとに確認し、最後の測定の Unix 時刻が45秒より古ければ値を `Held` として配信します。`--interval` と `--max-age` で変更できます。

ログの `ch0[K]`〜`ch7[K]` は配信上の Ch1〜Ch8 に対応します。配信チャンネルを絞る場合は、たとえばログの `ch1[K]` に対して `--channels 2` を指定します。真空圧の欄は無効です。既定の待受先は `192.168.11.33:10003` です。直接計測版と同時に動かす場合は `--port` で別ポートを指定してください。

## ant30 から接続

`package/frontend_rpcomfit` と同じ `PENFRONTEND1` 形式なので、現在の `ant30` の実行ファイルと GUI をそのまま使えます。`FeUse 1` で、`FeIp` と `FePort` に設定済みの接続先でラズパイを稼働できる場合は設定もそのまま使えます。接続先が異なる場合の設定例です。

```ini
FeUse  1
FeIp   192.168.11.33
FePort 10003
```

ant30 ホストの `tcs01/bin` では、`./cln_penfrontend 192.168.11.33` で TCP `10003` の測定値を確認できます。

別のラズパイで使う場合は、そのラズパイの IPv4 アドレスをサーバーの `--bind` と `ant30.conf` の `FeIp` に指定します。

ant30 ホストでは、`ant30` 本体を停止した状態で `tcs01/bin` の `./cln_telemetry frontend` を実行できます。`ant30.conf` の `FeIp` と `FePort` を使い、本体と同じ通信関数で問い合わせます。`FeUse 0` でも確認できます。`unavailable` はそのチャンネルの初回取得前または取得失敗、`Held` は最後に取得した値です。ログ読み取り版は Lake Shore の温度を配信し、真空圧は空欄になります。ラズパイ側から確認するときは先述の `cln_penfrontend.py` を使えます。
