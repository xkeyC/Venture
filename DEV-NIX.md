# Venture PC — nix develop 开发环境

本地源码：`/mnt/data/Games/VR/Venture`（v0.3.4.1，来自上游 tgz）。
NixOS 上用 `nix develop` 提供全部工具链（clang 23 / cmake 4.5 / ninja / FFmpeg 8.1.4 源码构建 /
SDL3 依赖 / Monado 25.1 + OpenXR / Xvfb）。

## 一次性准备（已完成）

```sh
cd /mnt/data/Games/VR/Venture
nix develop -c python3 tools/bootstrap.py --jdk   # pinned ninja + JDK + FFmpeg
nix develop -c cmake --preset linux-release       # 配置（.deps/fetch 共享源码缓存）
nix develop -c cmake --build build/linux-release -j $(nproc)
```

flake 内的两个 Nix 适配点：
- `CPATH=...libdrm.../include/libdrm`：FFmpeg 8.1 的 meson 探测 xf86drm.h 不走 pkg-config，
  Nix 的 libdrm 把 drm.h 放在 `include/libdrm/` 子目录。
- `SSL_CERT_FILE=/etc/ssl/certs/ca-certificates.crt`（NixOS 宿主自带），git/FetchContent 下载用。

## 新功能：本地账户 + 库存验证

免 Meta 账号的离线账户（`src/common/meta/local.{h,cpp}`）。开关：

- `VENTURE_LOCAL_ACCOUNT=1` — 启用；`Core::sign_in()` 不走 OAuth，
  直接以库存文件的账户签名（`--offline` 下也可用）。
- `VENTURE_INVENTORY=<路径>`（默认 `<data>/inventory.json`）：

```json
{"account": {"id": "4200000000000001", "name": "PC Player"},
 "owned": ["1856672347794301", {"id": "10080469598666322", "name": "Acron"}]}
```

库存验证：`meta::post` 在本地下直接回答 `/me`（identity）、library 查询和
单品 `is_viewer_entitled` 查询（doc 6549406941839522），owned 只认库存文件；
其余请求（下载、详情页、海报）仍走真实 Meta。
文件缺失 = 账户存在但不拥有任何游戏；非 appId 条目（≥5 位数字）会被忽略并记日志。

运行时侧（游戏管道）：`OwnedLibrary::entitlement`（src/runtime/hle/ovrplatform/provider.cpp）
在 `VENTURE_LOCAL_ACCOUNT=1` 下先查库存——app id 在 owned 里则
`ovr_Entitlement_GetIsViewerEntitled` 直接通过，不发 Meta 请求。
（对应 kukilua/VentureFDRM 的硬编码 entitled 兜底，但按库存门控，不在库存仍走真实 Meta。）

```sh
export VENTURE_LOCAL_ACCOUNT=1 VENTURE_INVENTORY=/tmp/ltest/inventory2.json
./build/linux-release/bin/venture-cli --offline accounts sign-in   # Signed in as PC Player.
./build/linux-release/bin/venture-cli status                       # Account: PC Player (1 signed in)
```

测试：`venture_tests -ts=local_account`（6 例）。

## 无头 XR 验证（参考 astrbot_vrchat_bridge 的 Monado 方案）

shell 已带 `monado`（null compositor 支持）并导出：

```sh
export XR_RUNTIME_JSON=$XR_RUNTIME_JSON   # 指向 monado 的 ICD（shell 里已设）
export XRT_COMPOSITOR_NULL=1 XRT_NO_STDIN=1
monado-service &          # 无显示器、无 SteamVR
monado-cli info           # instance: Ok —— OpenXR 栈无头可用
```

参考仓的做法（ops/vr/build_monado.sh + patches）是在 null compositor 上加
frame-tap / remote-HMD / runtime-fps 补丁；nix 环境的 monado 25.1 原生支持
`XRT_COMPOSITOR_NULL`，冒烟验证不需要打补丁。
Venture 自带 mock OpenXR runtime（`bin/libventure_mock_openxr_runtime.so`）
可用于纯 CI 的 XR 测试。

## 已知粗糙处

- `venture-cli info <appId>` 对仅存在于本地库存（未安装）的游戏暂不匹配
  （visible_games 的可见性过滤），安装后即正常。
- 测试套件里的 JIT guest 用例（如 core_heap_exec）在 NixOS 上基线即挂：
  mimalloc 段没落进 guest heap 窗口 + malloc 断言，和本次改动无关。
- 首次 `nix develop` 会求值/拉取 nixpkgs-unstable（本机已有缓存则秒过）。
