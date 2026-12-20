# 开发、测试和发布

使用 ESP-IDF 5.5.3，esp32s3，espressif/mdns 1.16.1。保留仓库的 sdkconfig 和 dependencies.lock。激活 ESP-IDF 的 Python 环境后，在工程根目录执行以下命令。

```bash
python package.py
idf.py -DIDF_TARGET=esp32s3 build
```

每次修改 main/index.html、panel.js、plugin.js 或 encode.js，必须先重新生成 main/web.gz。使用 ESP-IDF 组件管理器获取 mdns。源代码仓库不包含 HP 运行文件，开发板可在无打印机时启动设置页面。

## 本机回归

macOS 需 Command Line Tools、CUPS 的 ipptool 和样例、Python 3、Node 20 或以上。执行 `bash tests/check.sh`。可传本地 1020 插件文件路径测试提取，测试仅在回环地址 127.0.0.1:18632 启动模拟服务。

- 检查 IEEE 1284 字段、异常长度和型号白名单。网页脚本解析与控件引用测试。
- 覆盖 Get-Printer-Attributes、Print-Job、Create-Job / Send-Document、URF、PWG、单色及非法输入。
- 比较参考 ZjStream 与浏览器、C 编码结果。软件测试无法证明真实打印质量和设备稳定性。
- 实机回归包括首次导入、打印机冷启动、手机照片、电脑多页、弱网、拔插及打印中升级互斥。V2.3 还需测试签名正确与错误、传输中断和更新后首次启动。

## 发布

```bash
# V2.4，使用新输出目录，私钥必须放在仓库外
python tools/release.py --out ../dist --key /path/to/private.pem
```

脚本默认按 Git 索引文件名从工作区读取源码。先核对新增文件已纳入索引，或用 --source-list 提供核准过的 NUL 分隔相对路径清单。生成后自动比对 OTA、工厂镜像、安装 ZIP 与源码 ZIP。请保留原签名密钥以支持已有设备升级。

在 V2.4 自建发行时可用 `openssl ecparam -name prime256v1 -genkey -noout -out ../private.pem` 创建独立密钥，再用 `openssl ec -in ../private.pem -pubout -out main/release.pem` 导出公钥。私钥限持有人访问。换公钥后须先有线安装对应版本。不要提交私钥，不要在不受信任的 PR 里运行签名。

网页 OTA 包由 128 字节头及 ESP 应用镜像组成。头部包含 PB23OTA1、小端长度、镜像 SHA-256、签名长度、最多 72 字节的 DER 格式 P-256 签名与填充。固件先验证签名，再流式写入备用槽并核对镜像摘要。固件羊只上传 factory 合并镜像，地址 0x0。为每个发行版保留对应源码标签、变更记录和校验值。不要上传开发板读回的 Flash。
