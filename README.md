# GB28181_Client_Server

精简版 **GB28181 信令服务**，纯控制台程序，目标平台 Linux / x86-64。

本项目只负责 GB28181 的 **SIP 信令层**，不涉及任何音视频媒体的接收、解码与转发。它同时扮演两个角色：

| 角色 | 对象 | 说明 |
|---|---|---|
| **UAS**（服务端） | 下游摄像机 IPC | 受理 IPC 的 REGISTER，完成摘要鉴权，随后下发 Catalog 查询建立通道列表 |
| **UAC**（客户端） | 上级域 / 上级平台 | 本级作为下级主动 REGISTER，并周期性上报 Keepalive 保持在线 |

---

## 功能范围


- 受理下游摄像机注册（含 401 摘要鉴权挑战、注册成功/失败处理）
- 向上级域注册并保活
- MANSCDP 消息的收发与 XML 解析
- INVITE / BYE 会话信令（仅组包发送，不接收媒体流）
- 设备/通道信息的内存态管理


---

## 架构

```
main.cpp
   │  configParamaters() 填充硬编码配置
   │  初始化 ipc_list[16] 下游设备状态表
   ▼
SipMessageProcessor  ────────► SipMessageEventHandler（纯虚接口）
   │  start() 起线程 run()              ▲
   │  eXosip2 事件循环                   │ 实现
   ▼                                    │
libeXosip2 / libosip2 / libosipparser2  AppEventHandle（控制台版：仅打印）
```

**`SipMessageProcessor`**（`src/SipMessageProcessor.cpp`，约 1840 行）是整个工程的核心，承担全部 SIP 信令逻辑。三层 API 分工：

- `setLocalDomainInfo` / `setParentServerInfo` / `setLocalIp` / `setEventHandle` —— 启动前的参数注入
- `doSendXxx(...)` —— **对外公开**的异步接口，供上层调用（内部成对加 `eXosip_lock` / `eXosip_unlock`）
- `SendXxx(...)` —— **私有**实现，负责实际组包与发送

`run()` 主循环处理 11 类 eXosip 事件：

```
EXOSIP_REGISTRATION_SUCCESS / EXOSIP_REGISTRATION_FAILURE
EXOSIP_MESSAGE_NEW          ← 摄像机的 REGISTER 也走这里
EXOSIP_MESSAGE_ANSWERED
EXOSIP_CALL_ANSWERED / CALL_PROCEEDING / CALL_REQUESTFAILURE
EXOSIP_CALL_MESSAGE_ANSWERED / CALL_MESSAGE_NEW
EXOSIP_CALL_RELEASED / CALL_CLOSED
```

> **注意**：下游摄像机的注册请求**不走** `EXOSIP_REGISTRATION_NEW`，而是在 `EXOSIP_MESSAGE_NEW` 分支内用 `MSG_IS_REGISTER(je->request)` 宏分流处理（见 `SipMessageProcessor.cpp` L247）。修改注册逻辑时不要找错分支。

**`SipMessageEventHandler`**（`src/EventHandle/EventHandle.h`）是回调出口，6 个纯虚方法：

```cpp
onDeviceRegisted(device)      // 设备注册成功
onDeviceUpdate(device)        // Catalog 应答带来的设备信息更新
onReceiveMessage(id, type, body)  // 收到设备消息，type 为 MessageType 枚举
onClientMessage(id, content)  // 收到下级消息
onParentParam(sip, ip, port)  // 获取上级域参数
isDeviceOnline(deviceID)      // 在线状态查询
```

`AppEventHandle` 是其控制台实现（只打印）。要接入自己的业务逻辑，继承 `SipMessageEventHandler` 并通过 `setEventHandle()` 注入即可。

---

## 目录结构

```
GB28181_Client_Server/
├── CMakeLists.txt              构建脚本
├── README.md
├── src/                        自研代码（24 个文件）
│   ├── main.cpp                入口 + 硬编码配置 configParamaters()
│   ├── config.h                Config 结构体声明
│   ├── types.h                 MessageType 枚举
│   ├── util.{h,cpp}            t_ipc_info 设备状态表、IP/索引工具
│   ├── AppConfig.{h,cpp}       静态工具类（时间戳、目录、字符串处理）
│   ├── SipMessageProcessor.{h,cpp}   ★ SIP 信令核心
│   ├── Device/
│   │   ├── CameraDevice.{h,cpp}      设备结构体（含 HostDevice 上级域）
│   │   └── VideoChannel.{h,cpp}      通道结构体
│   ├── EventHandle/
│   │   ├── EventHandle.h             SipMessageEventHandler 纯虚接口
│   │   └── AppEventHandle.{h,cpp}    控制台实现
│   ├── MD5/
│   │   ├── MD5.{h,cpp}               MD5 摘要
│   │   └── HTTPDigest.{h,cpp}        SIP Digest 鉴权计算
│   └── Mutex/
│       ├── Mutex.{h,cpp}             互斥量封装
│       └── Cond.{h,cpp}              条件变量封装
├── third_party/
│   ├── include/                eXosip2(8) + osip2(6) + osipparser2(37) 头文件
│   ├── lib/                    预编译 .so/.a（ELF64 x86-64）
│   └── pugixml/                pugixml.cpp/.hpp（随工程一起编译）
└── 库源码/                     eXosip2 / osip2 / c-ares 上游源码与 tarball
                                
```

---

## 依赖

| 依赖 | 形式 | 说明 |
|---|---|---|
| libeXosip2 | `third_party/lib/` 预编译 | SONAME `libeXosip2.so.12` |
| libosip2 | `third_party/lib/` 预编译 | SONAME `libosip2.so.12` |
| libosipparser2 | `third_party/lib/` 预编译 | SONAME `libosipparser2.so.12` |
| pugixml | `third_party/pugixml/` 源码 | 直接编入可执行文件 |
| pthread | 系统 | |

上游版本参考 `库源码/exosip/osiplib/` 内的 tarball：`libosip2-5.0.0`、`libexosip2-5.0.0`、`c-ares-1.15.0`。

> **架构限制**：`third_party/lib/` 里的预编译库全部是 **ELF64 / x86-64**，只能在 x86-64 工具链上链接。若要移植到 ARM 等其它架构，需用 `库源码/` 内的源码重新编译并替换。

---

## 构建

```bash
cmake -S . -B build
cmake --build build -j
```

产物为单个控制台可执行文件：`build/GB28181`。

要求 CMake ≥ 3.10、支持 C++11 的 gcc。

### 关于运行期库搜索路径

三个 `.so` 并未安装到系统目录，链接时用的是**带完整版本号的绝对路径**（`libeXosip2.so.12.0.0` 等），并靠 `BUILD_RPATH` 指向 `third_party/lib`。这里有一个坑，`CMakeLists.txt` 已做处理：

- `libosip2` 的符号只被 `libeXosip2` 间接调用，本程序没有直接引用；
- gcc 默认的 `--as-needed` 会把它从 `DT_NEEDED` 中剔除，使其退化为**间接依赖**；
- 而 CMake 的 `BUILD_RPATH` 生成的是 `DT_RUNPATH`，**RUNPATH 对间接依赖无效**；
- 结果就是 `ldd` 报 `libosip2.so.12 => not found`。

因此链接选项里加了 `-Wl,--no-as-needed`（强制保留为直接依赖）和 `-Wl,--disable-new-dtags`（改用可传递的 `DT_RPATH`）。验证：

```bash
readelf -d build/GB28181 | grep -E 'NEEDED|RPATH|RUNPATH'
ldd build/GB28181
```

`NEEDED` 中应出现 `libosip2.so.12`，且应为 `RPATH` 而非 `RUNPATH`。

若临时需要运行而未重新构建，可用环境变量绕过（`LD_LIBRARY_PATH` 对间接依赖同样生效）：

```bash
LD_LIBRARY_PATH=$PWD/third_party/lib ./build/GB28181
```

---

## 配置

**没有配置文件。** 所有参数硬编码在 `src/main.cpp` 的 `configParamaters()` 中，部署前必须按现场环境修改：

```cpp
conf.local_port     = 5060;                    // 本级 SIP 监听端口
conf.server_port    = 5060;                    // 上级 SIP 端口
conf.camera_count   = 16;                      // 下游摄像机数量

conf.local_sip      = "34020000002000000001";  // 本级（子平台）SIP ID
conf.sip_realm      = "3402000000";            // 本级域 realm
conf.password       = "12345678";              // 注册鉴权密码

conf.server_sip     = "34020000001000000001";  // 上级域 SIP ID
conf.server_ip      = "127.0.0.1";             // 上级域 IP

conf.local_ip_in    = "127.0.0.1";             // 内网 IP（面向下游摄像机）
conf.local_ip_out   = "127.0.0.1";             // 外网 IP（写入 Via/SDP）
```

下游摄像机的 SIP ID 与 IP 列表在同文件的 `ipc_list_id[16]` / `ipc_list_ip[16]` 两个数组里，当前是占位值，需整体替换。上限 16 路（受 `util.h` 的 `IPC_NUM` 和 `ipc_list[16]` 约束）。

结构体定义见 `src/config.h`。

---

## 运行

```bash
./build/GB28181
```

启动后会先打印配置摘要，然后进入 eXosip 事件循环并阻塞（`main()` 中是 `while(true) sleep(1)`）。程序不会自行退出，需 `Ctrl-C` 终止。

---

## 支持的信令

### 入站（摄像机 → 本级），按 MANSCDP `CmdType` 分派

| CmdType | 处理 |
|---|---|
| `Register` | 摘要鉴权，登记设备，触发 `onDeviceRegisted` |
| `Keepalive` | 回 200 OK，刷新在线状态 |
| `Catalog` | 解析通道列表，更新 `CameraDevice` / `VideoChannel` |
| `DeviceInfo` | 设备基本信息应答 |
| `DeviceStatus` | 设备状态应答 |
| `ConfigDownload` | 配置下载应答 |
| `DeviceConfig` | 设备配置应答 |
| `DeviceControl` | 设备控制命令 |
| `Alarm` | 报警通知 |
| `RecordInfo` | 录像检索应答 |

### 出站（本级 → 摄像机）

`Catalog` / `DeviceInfo` / `DeviceStatus` / `RecordInfo` 查询，`ConfigDownload` 查询（`ConfigType` 为 `BasicParam` 与 `VideoParamOpt`），以及 `INVITE` / `BYE` 会话信令和各类响应（200 OK / 403）。

### 出站（本级 → 上级域）

`REGISTER`（含 401 重注册）、`Keepalive` Notify、以及经 `doSendParentMessage` / `doSendParentCatalog` 上报的 MESSAGE。

---

## 源码导览

| 文件 | 行数 | 职责 |
|---|---|---|
| `SipMessageProcessor.cpp` | 1839 | ★ 全部 SIP 信令逻辑：事件循环、注册鉴权、XML 解析、组包发送 |
| `SipMessageProcessor.h` | 159 | 对外接口与内部状态声明 |
| `AppConfig.cpp` | 198 | 静态工具：时间戳、目录创建、字符串处理、跨平台 `Sleep` |
| `HTTPDigest.cpp` | 139 | SIP Digest 鉴权（`DigestCalcHA1` / `DigestCalcResponse`） |
| `MD5.cpp` | 284 | MD5 实现（RSA Data Security 参考版） |
| `main.cpp` | 129 | 入口、硬编码配置、设备状态表初始化 |
| `Cond.cpp` / `Mutex.cpp` | 98 / 44 | 条件变量与互斥量的跨平台封装 |
| `util.cpp` | 80 | `get_ipc_index` / `get_ipc_online_num` / `get_local_ip` |
| `AppEventHandle.cpp` | 50 | 回调接口的控制台实现 |

---

## 编码与格式约定

- **源文件统一 UTF-8，无 BOM**
- **行尾统一 LF**（仓库 `core.autocrlf = false`，git 不做转换）
- 中文只出现在注释中，代码里没有中文字符串字面量，因此源文件编码不影响运行期输出
- 构建脚本不含 `-finput-charset` / `-fexec-charset` 选项，依赖 gcc 默认的 UTF-8 输入字符集

---

## 已知注意事项

1. **`third_party/lib/` 的 `.so` 是副本而非软链接。** 该目录位于 hgfs / WSL 挂载点上，软链接会丢失并退化成十几字节的文本残骸，导致链接器报 `file format not recognized`。三组库现在各自 `.so` / `.so.12` / `.so.12.0.0` 内容一致，若发现某个文件大小异常（十几字节），用同组的 `.so.12.0.0` 覆盖即可。

2. **`库源码/` 不参与构建**，只是上游源码留档，用于跨架构重编预编译库。

3. 摄像机列表上限 16 路，且是编译期硬编码，改动需重新构建。
