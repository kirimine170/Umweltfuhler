# Umweltfuhler BLE protocol v1

全ての多byte整数はlittle-endianです．

## UUID

| 種別 | UUID | Property |
| --- | --- | --- |
| Service | `8f3a1000-7c74-4b2e-a31b-2d2ac0d10000` | - |
| Identity | `8f3a1001-7c74-4b2e-a31b-2d2ac0d10000` | Read |
| Telemetry | `8f3a1002-7c74-4b2e-a31b-2d2ac0d10000` | Notify |
| Status | `8f3a1003-7c74-4b2e-a31b-2d2ac0d10000` | Read／Notify |
| Control | `8f3a1004-7c74-4b2e-a31b-2d2ac0d10000` | Write |

## Identity v1

Identityは20 bytes固定です．`unique_id`だけを永続的なentity IDの導出に使います．
`boot_nonce`は起動ごとに変わります．

| Offset | Size | Field |
| ---: | ---: | --- |
| 0 | 1 | identity version (`1`) |
| 1 | 1 | identity length (`20`) |
| 2 | 8 | Pico unique board ID |
| 10 | 2 | capability bits |
| 12 | 1 | firmware major |
| 13 | 1 | firmware minor |
| 14 | 1 | firmware patch |
| 15 | 1 | reserved (`0`) |
| 16 | 4 | boot nonce |

Capability bit 0はTelemetry，bit 1はStatus，bit 2はControlです．

## CompactFrame v1

TelemetryとStatusのNotificationは20 bytes固定です．

| Offset | Size | Field |
| ---: | ---: | --- |
| 0 | 1 | protocol version (`1`) |
| 1 | 1 | message type (`0x10` telemetry, `0x20` status, `0x30` event) |
| 2 | 1 | flags |
| 3 | 2 | notification sequence |
| 5 | 4 | uptime milliseconds |
| 9 | 1 | payload length (`0..8`) |
| 10 | 8 | payload（未使用末尾は0） |
| 18 | 2 | CRC-16/CCITT-FALSE over bytes 0..17 |

CRC parametersはpoly `0x1021`，init `0xffff`，refin/refout false，
xorout `0x0000`です．

### Scalar telemetry payload

| Offset | Size | Field |
| ---: | ---: | --- |
| 0 | 1 | sensor kind |
| 1 | 1 | value encoding |
| 2 | 4 | value |
| 6 | 1 | quality flags |
| 7 | 1 | unit code |

M1カウンタはsensor kind `0x01`，encoding `0x02`（uint32），
quality bit 0（valid），unit `0x01`（count）を使います．

### Archangel name telemetry payload

大天使名テストではpayloadを次の8 bytes固定で送信します．

| Offset | Size | Field |
| ---: | ---: | --- |
| 0 | 1 | sensor kind (`0x02`, archangel name) |
| 1 | 7 | ASCII英名（未使用末尾は`0x00`） |

候補は`Michael`，`Gabriel`，`Raphael`，`Uriel`です．各Telemetry通知で
Picoの乱数源から直前とは異なる1件を選び，既定では30秒ごとに必ず値を
変更します．永続的なentity IDは従来どおりIdentityの`unique_id`から導出し，
観測値の英名からは導出しません．

### Status payload

| Offset | Size | Field |
| ---: | ---: | --- |
| 0 | 1 | status version (`1`) |
| 1 | 1 | state bits |
| 2 | 2 | telemetry interval ms |
| 4 | 2 | local pending overwrite count |
| 6 | 1 | last accepted control opcode |
| 7 | 1 | reserved |

state bit 0はconnected，bit 1はTelemetry Notify enabled，bit 2はStatus Notify enabled，
bit 3はpausedです．

## Control v1

| Opcode | Request | 動作 |
| ---: | --- | --- |
| `0x01` | opcode + interval `uint16` | 周期を20〜60000 msに変更 |
| `0x02` | opcode | 即時に1回観測 |
| `0x03` | opcode | 周期観測を一時停止 |
| `0x04` | opcode | 周期観測を再開 |

## Advertising

Legacy Connectable AdvertisingにFlags，128-bit Service UUID，短縮local name
`AO-xxxx`だけを含めます．`AO`はArchangel Oracleを表します．切断時は
Advertisingを再開します．GAP Device Nameは`Archangel Oracle`です．
