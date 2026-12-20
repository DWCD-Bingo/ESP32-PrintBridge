![PrintBridge 项目示意](assets/overview.svg)

# PrintBridge · 用 ESP32-S3 给老打印机加 Wi-Fi

没有无线功能的 USB 打印机，也可以从手机和电脑直接打印。这个项目在 ESP32-S3 上完成局域网发现、栅格处理、压缩和 USB 传输。打印时不用一直开着电脑，不需要拆打印机、焊接或画 PCB。

**V2.4.2** 主要适配 HP LaserJet 1020 Plus。使用带原生 USB OTG 的 ESP32-S3 N16R8。仅限可信局域网。

> **未经授权，禁止商业使用当前 `main` 分支中受 [PolyForm Noncommercial 1.0.0](LICENSE) 约束的项目自有代码。**
>
> 下方下载的 [V2.4.2](https://github.com/DWCD-Bingo/ESP32-PrintBridge/releases/tag/v2.4.2) 及更早版本仍按原 GPL 条款授权。第三方组件保留各自许可，详见[来源与致谢](NOTICE.md)。
> 请勿冒充官方销售，或虚构作者授权、代言。

[固件羊 V2.4.1 · C9KRM3](https://easyhey.com/share/C9KRM3) · [下载正式版](https://github.com/DWCD-Bingo/ESP32-PrintBridge/releases/tag/v2.4.2) · [支持的打印机](compatibility/README.md) · [申请适配或反馈实测](https://github.com/DWCD-Bingo/ESP32-PrintBridge/issues/new/choose) · [参与共建](CONTRIBUTING.md)

## 最新版 V2.4.2

| 文件 | 用途 |
|---|---|
| [完整固件包](https://github.com/DWCD-Bingo/ESP32-PrintBridge/releases/download/v2.4.2/PrintBridge-v2.4.2.zip) | ESP32-S3 N16R8 固件、工具和校验清单 |
| [签名 OTA](https://github.com/DWCD-Bingo/ESP32-PrintBridge/releases/download/v2.4.2/PrintBridge-v2.4.2.ota) | 家庭局域网和设备热点均可在网页直接上传。保留签名、完整性、芯片、工程和版本校验 |
| [源码](https://github.com/DWCD-Bingo/ESP32-PrintBridge/releases/download/v2.4.2/PrintBridge-v2.4.2-source.zip) | 与本次固件对应的源码、组件版本和测试 |

默认热点为 `HP1020-Setup`，热点密码和网页访问码均为 `12345678`。所有设备共用默认凭据，仅限可信网络使用。请勿向公网开放设备。HP 插件和打印机启动文件不随固件分发。

## 我家的打印机能用吗？

| 设备 | 结论 |
|---|---|
| HP LaserJet 1020 Plus · 03F0:2B17 | 内测阶段已实测网页、Mac、iPhone、Android 出纸。新版本需复测 |
| HP LaserJet 1020 · 03F0:2B17 | 共用驱动路径，普通版独立实机验证待补充 |
| HP LaserJet 1018 · 03F0:4117 | 实验性，需独立的 1018 启动文件，待实机出纸 |
| HP LaserJet 1022 / 1022n / 1022nw · 03F0:2C17 / 2D17 / 3017 | 实验性，无需启动文件，待实机出纸 |
| 其他品牌或型号 | 仅尝试读取 USB 信息，不发送 1020 打印数据。欢迎申请适配 |

Windows 原生打印待测。当前驱动支持 A4 黑白单面。系统打印使用 IPP，接收 URF / PWG Raster。网页支持单份 PDF 整份、指定页码范围、当前页，以及多张 JPEG、PNG 批量打印。暂不支持扫描、彩色、自动双面或公网远程打印。

## 一起支持更多打印机

**手上有机器就能参与。** 在「设备识别与启动诊断」导出 JSON，检查内容后在 Issues 里选「申请适配新机型」或「反馈实机测试」。请标明完整型号、硬件版本、客户端系统和实际出纸结果。只读识别也有价值。

**开发者可以从一个最小测试开始。** 先提供不含个人数据的样本和预期输出，再实现对应协议。新机型必须经过冷启动、重复打印、USB 重连的实机验证才提升支持等级。详见[共建指南](CONTRIBUTING.md)。

```mermaid
flowchart LR
    A[手机 / 电脑] -->|IPP| B[URF / PWG Raster]
    B --> C[分行处理与 JBIG 编码]
    D[网页 PDF / 图片] --> E[在浏览器生成打印数据]
    C --> F[USB 发送队列]
    E --> F
    F --> G[已匹配的打印机]
    H[未知 USB 设备] --> I[只读识别与诊断]
```

| 目录 | 入口 |
|---|---|
| `main/` | 网络、系统打印、USB 主机、诊断页面 |
| `main/drivers/` | 驱动匹配表和 hp1020 编码、启动文件处理 |
| `compatibility/` | 人工可读与机器可读的适配记录 |
| `tools/` | 离线安装助手、串口安装、发布打包 |
| `tests/` | USB 标识解析、网页检查、IPP 和编码回归 |
| `docs/` | 开发说明与内测资料 |
| `.github/` | 适配、实测、故障与合并请求模板 |

[构建与测试](docs/DEVELOPMENT.md) · [安全说明](SECURITY.md) · [许可证](LICENSE) · [来源与致谢](NOTICE.md)

## 许可与使用限制

项目自有代码采用 [PolyForm Noncommercial License 1.0.0](LICENSE)，**仅限非商业使用**：

- 允许：个人使用、家庭打印、学习研究、实验与业余项目等非商业用途，可免费使用、修改和分发；
- 禁止：任何商业用途，包括但不限于销售或预装销售本固件及修改版、付费分发、收费安装或维护服务，以及作为商业产品或服务的一部分；
- 再分发时请随附 LICENSE 与 NOTICE.md。

第三方组件（JBIG-KIT、hp1020-macos-driver 衍生文件、PDF.js、tinf、qrcode-generator、ESP-IDF、mDNS）保留各自原许可，详见[来源与致谢](NOTICE.md)。已发布的 V2.4.2 及更早版本仍按 GPL-2.0-or-later 授权。

## ☕ 请导演 BINGO 喝杯咖啡

如果你刚刚用手机打出了第一张纸，欢迎用微信请我喝杯咖啡。你的支持会帮我买来更多二手打印机，一台台试，让更多老机器也能连上 Wi-Fi。

<img src="assets/bingo-wechat.jpg" alt="导演 BINGO 的微信赞赏码" width="260">

赞赏随心。给项目点一颗 ⭐ Star，或[分享你的机型和出纸结果](https://github.com/DWCD-Bingo/ESP32-PrintBridge/issues/new/choose)，也能帮到下一位手里有同款打印机的人。
