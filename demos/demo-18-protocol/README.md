# demo-18-protocol（核验 18）

## 目标

- MCU 以 50 Hz 上报 `0xAA55 | len | cmd | payload | CRC16-Modbus` 帧。
- 每 20 帧翻转 CRC 最低位，注入 1 位错误，验证 CRC 能拦住。
- PC 端 `tools/parse_frames.py` 用字节流状态机处理半包/粘包，统计总帧、CRC 错、丢帧。
- 帧头、长度、CRC 各司其职；不使用“换行分隔 + eval”。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| UART TX | PA9 | 串口监视器 RX |
| UART RX | PA10 | 串口监视器 TX |

## 编译与仿真

```bash
cd demos/demo-18-protocol
pio run
```

Wokwi 运行 30 秒以上，或：

```bash
wokwi-cli . --timeout 30000 --serial-log-file serial.log
python3 tools/parse_frames.py serial.log
```

期望输出类似：

```
frames_ok=1425 crc_err=75 frame_err=0 lost=0 seq_first=0 seq_last=1499
```

- `crc_err` ≈ 总帧数 / 20（注入比例 5%）。
- `lost=0`：被 CRC 拒绝的帧不推进序号，正常帧序号连续。
- 若把 `CORRUPT_EVERY_N` 改成 0，`crc_err=0`。

## 帧格式

```
offset 0  1  2    3    4..7          8  9
        AA 55 len  cmd  payload[4]    CRC16 little-endian
CRC 覆盖 len、cmd、payload
```

## 验收现象

- 串口日志中二进制帧以 20 ms 间隔出现，每帧 10 字节。
- Python 解析器能处理串口启动文本、半包与粘包。
- 注入的 1 位 CRC 错误全部被计入 `crc_err`，不会污染 `frames_ok`。

## 关键点

- 帧头用于重新同步，长度用于界定载荷，CRC 用于拒绝损坏帧；三者缺一不可。
- 状态机必须在任意字节处可恢复，不能假设一次 `read()` 就是一帧。
- 不要用“偶尔能收对”证明协议可用；统计结果才是验收依据。
