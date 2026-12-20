![PrintBridge 项目示意](assets/overview.svg)

# PrintBridge · 用 ESP32-S3 给老打印机加 Wi-Fi

没有无线功能的 USB 打印机，也可以从手机和电脑直接打印。这个项目在 ESP32-S3 上完成局域网发现、栅格处理、压缩和 USB 传输。打印时不用一直开着电脑，不需要拆打印机、焊接或画 PCB。

**当前为试用版。** 主要适配 HP LaserJet 1020 Plus。使用带原生 USB OTG 的 ESP32-S3 N16R8。仅限可信局域网。

[安装教程](docs/INSTALL.md) · [支持的打印机](compatibility/README.md) · [升级与恢复](docs/UPGRADE.md) · [版本记录](CHANGELOG.md) · [参与共建](CONTRIBUTING.md)

[下载试用版](https://github.com/DWCD-Bingo/ESP32-PrintBridge/releases) · [申请适配或反馈实测](https://github.com/DWCD-Bingo/ESP32-PrintBridge/issues/new/choose)

## 新板快速入口

在电脑 Chrome 或 Edge 打开 [固件羊](https://easyhey.com/)，输入 6 位固件码。**仅用于可清空的新板**，首次烧录会擦除 Flash。旧板需要保留配网时请按[有线迁移教程](https://github.com/DWCD-Bingo/ESP32-PrintBridge/blob/main/docs/INSTALL.md)操作。

| 版本 | 固件羊 | 适合场景 | 下载 |
|---|---|---|---|
| V2.3.1 试用 | `3SAGRT` | 新装体验、签名 OTA、USB 重连 | [安装包](https://github.com/DWCD-Bingo/ESP32-PrintBridge/releases/download/v2.3.1/PrintBridge-v2.3.1.zip) · [发布说明](https://github.com/DWCD-Bingo/ESP32-PrintBridge/releases/tag/v2.3.1) |
| V2.2.1 试用 | `9EH9JZ` | 验证设备识别、导出诊断，无 OTA | [安装包](https://github.com/DWCD-Bingo/ESP32-PrintBridge/releases/download/v2.2.1/PrintBridge-v2.2.1.zip) · [发布说明](https://github.com/DWCD-Bingo/ESP32-PrintBridge/releases/tag/v2.2.1) |

安装助手在压缩包的 `tools/setup.html`。固件码仅用于选版本，热点密码和网页访问码由每块板子生成。HP 打印机运行文件需由用户自行获取，详见教程。

## 我家的打印机能用吗？

| 设备 | 结论 |
|---|---|
| HP LaserJet 1020 Plus · 03F0:2B17 | V2.1 已实测网页、Mac、iPhone、Android 出纸。新版本需复测 |
| HP LaserJet 1020 · 03F0:2B17 | 共用驱动路径，普通版独立实机验证待补充 |
| 其他品牌或型号 | 仅尝试读取 USB 信息，不发送 1020 打印数据。欢迎申请适配 |

Windows 原生打印待测。当前驱动支持 A4 黑白单面。系统打印使用 IPP，接收 URF / PWG Raster。网页支持 PDF 逐页和 JPEG、PNG。暂不支持扫描、彩色、自动双面或公网远程打印。

## 从第一张测试页开始

1. 打开仓库 **Releases**，下载对应版本的 PrintBridge 安装包并解压。源代码压缩包供开发者使用。
2. 先看[接线与安装](docs/INSTALL.md)。准备 HP 运行文件，使用固件羊或安装包自带脚本，有线烧录一次。旧板先备份。
3. 电脑用 Chrome 或 Edge 打开下载包内的 `tools/setup.html`，读取本板热点名、密码和网页访问码。
4. 连板子热点，打开 [192.168.4.1](http://192.168.4.1/)，导入启动文件并加入家庭网络。记下分配的地址。
5. 通过 OTG 接打印机，等到就绪。先在网页预览测试页，再用手机或电脑的系统打印。

> 请勿把开发板暴露到公网。局域网原生打印无需网页访问码。完整备份、串口日志和安装助手截图可能包含凭据，请勿上传。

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
    F --> G[已匹配的 HP 1020]
    H[未知 USB 设备] --> I[只读识别与诊断]
```

| 目录 | 入口 |
|---|---|
| `main/` | 网络、系统打印、USB 主机、诊断页面 |
| `main/drivers/` | 驱动匹配表和 hp1020 编码、启动文件处理 |
| `compatibility/` | 人工可读与机器可读的适配记录 |
| `tools/` | 离线安装助手、串口安装、发布打包 |
| `tests/` | USB 标识解析、网页检查、IPP 和编码回归 |
| `docs/` | 安装、恢复、开发说明 |
| `.github/` | 适配、实测、故障与合并请求模板 |

[构建与测试](docs/DEVELOPMENT.md) · [安全说明](SECURITY.md) · [许可证](LICENSE) · [来源与致谢](NOTICE.md)
