# Umweltfuhler

Raspberry Pi Pico 2 Wで動作するStadtgeist環境センサノードです．
KontextBruckeからBLE GATTで発見・接続でき，CompactFrame v1でランダムな
大天使の英名を既定30秒ごとに直前とは異なる値へ変更して通知します．

現在の実装範囲はPoC M0〜M1です．

- Legacy Connectable Advertising（Service UUIDと短縮名`AO-xxxx`）
- Identity Read
- Telemetry Notify（`Michael`／`Gabriel`／`Raphael`／`Uriel`からランダム選択）
- Status Read／Notify
- Control Write（周期変更，再観測，一時停止，再開）
- 切断後のAdvertising再開
- CRCとgolden vectorのhost test

## 必要環境

- Raspberry Pi Pico C/C++ SDK 2.1以降（Pico 2 WとBTstackを含むもの）
- Arm GNU Toolchain
- CMake 3.13以降
- picotool

環境変数`PICO_SDK_PATH`をpico-sdkのルートへ設定してください．

## ビルド

```sh
PICO_SDK_PATH=/path/to/pico-sdk ./scripts/build.sh
```

生成物は`build/umweltfuhler.uf2`です．host側のprotocol testだけを実行する場合：

```sh
./scripts/test.sh
```

## Pico 2 Wへ書き込む

BOOTSEL modeで接続している場合：

```sh
./scripts/flash.sh
```

通常起動中でも，このfirmwareを書き込み済みならpicotoolのvendor reset interfaceを介して
再書き込みできます．MicroPythonなど別firmwareの初回置換では，BOOTSELを押しながら
USBを接続し直してください．

USB serial logは115200 baudで確認できます．

## BLE

ServiceとCharacteristic UUID，バイナリlayout，control opcodeは
[`docs/protocol/ble-v1.md`](docs/protocol/ble-v1.md)を参照してください．
