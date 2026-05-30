# 惠勤 ESP32-P4 稳定版固件 v2026.05.25

本目录是惠勤 ESP32-P4 CB 7 寸屏版本的稳定固件包，对应代码提交 `fa50b03ce07987b8def1138b27ac83f5f14081e7`。

## 适用硬件

- 芯片：ESP32-P4
- 闪存：16MB
- 板型：惠勤 ESP32-P4 CB 7 寸屏
- 分区表：`partitions/v2/16m_huiqin_p4_face.csv`

## 固件内容

| 文件 | 大小 | 用途 |
| --- | ---: | --- |
| `merged-binary.bin` | 15109791 | 合并固件，推荐新设备或整机恢复时从 `0x0` 一次烧录 |
| `bootloader/bootloader.bin` | 17856 | 二级启动程序，烧录地址 `0x2000` |
| `partition_table/partition-table.bin` | 3072 | 分区表，烧录地址 `0x8000` |
| `ota_data_initial.bin` | 8192 | OTA 初始数据，烧录地址 `0xd000` |
| `xiaozhi.bin` | 5952960 | 主程序，烧录地址 `0x20000` |
| `generated_assets.bin` | 1216159 | 默认资源分区，烧录地址 `0xd40000` |

## 推荐烧录方式

整机刷入或恢复出厂时，优先使用合并固件：

```powershell
python D:\Espressif\frameworks\esp-idf-v5.5.4\components\esptool_py\esptool\esptool.py --chip esp32p4 -p COM3 -b 460800 --before default_reset --after hard_reset write_flash --flash_mode dio --flash_freq 80m --flash_size 16MB 0x0 releases\v2026.05.25-huiqin-p4-stable\merged-binary.bin
```

如果只想按分区文件烧录，使用：

```powershell
python D:\Espressif\frameworks\esp-idf-v5.5.4\components\esptool_py\esptool\esptool.py --chip esp32p4 -p COM3 -b 460800 --before default_reset --after hard_reset write_flash --flash_mode dio --flash_freq 80m --flash_size 16MB 0x2000 releases\v2026.05.25-huiqin-p4-stable\bootloader\bootloader.bin 0x20000 releases\v2026.05.25-huiqin-p4-stable\xiaozhi.bin 0x8000 releases\v2026.05.25-huiqin-p4-stable\partition_table\partition-table.bin 0xd000 releases\v2026.05.25-huiqin-p4-stable\ota_data_initial.bin 0xd40000 releases\v2026.05.25-huiqin-p4-stable\generated_assets.bin
```

其中 `COM3` 需要按实际串口修改。

## 功能说明

- 保留惠勤 ESP32-P4 CB 屏幕、音频、摄像头和人脸检测相关配置。
- 包含默认资源分区 `generated_assets.bin`，烧录后无需额外写入默认界面资源。
- 主程序固件大小为 `0x5ad5c0` 字节，最小应用分区剩余 `0xe2a40` 字节，约 13% 余量。
- 闪存参数为 `dio` 模式、`80m` 频率、`16MB` 容量。

## 校验值

SHA256：

```text
32f9428a3f9960e832a9df8b0ee47e60f364a7ad03fcea62c99f1847d423ddf9  bootloader/bootloader.bin
dbeb01feb2e7eb853b4fd403842b19d4ed22ed7d58d1e21f16653f6071b28d9c  partition_table/partition-table.bin
7d2c7ac4888bfd75cd5f56e8d61f69595121183afc81556c876732fd3782c62f  ota_data_initial.bin
4efd9196303a834b5fe5b8d9855787e1b818d1aa9384edb925aa24c83da87613  xiaozhi.bin
aa0f1f5c813aa12f288c5d283fa35854336357f401096c371d4ac0baac4f3a82  generated_assets.bin
b3efab0c131f5e46a8e21f78f90f0576e0925aa328f3fc987f1fbb736f1e7c05  merged-binary.bin
```

## 注意事项

- 第一次刷机建议使用 `merged-binary.bin`，避免遗漏资源分区。
- 已经在线升级过的设备，如果分区表没有变化，可以只刷 `xiaozhi.bin`；如果出现界面资源异常，需要同时刷 `generated_assets.bin`。
- 刷机前确认目标设备确实是 16MB 闪存版本。
