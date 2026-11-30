# Nyako SELinux 集成

> **环境提示**：SELinux 与 ROM、内核、厂商策略强相关。本目录规则仅作参考；
> 不同设备的标签、域和权限可能不同，遇到 AVC、资源不可读或无法开机等问题请
> 自行定位并解决。集成前务必备份，并准备 recovery/fastboot 回退。
>
> **公开方案说明**：本方案仅为公开方案，暂不处理具体 ROM/设备的环境问题，
> 请用户自行解决。实测表明，本框架配合静态 SELinux 规则可以解决部分环境
> 问题，但不能保证覆盖所有设备、ROM 或内核。

Nyako 的核心由 ROM 侧已注入依赖的 `app_process64` 加载，插件代码运行在宿主
进程身份下，不会因为加载 SO 自动获得 root 或额外域权限。SELinux 策略需要为
共享数据目录、资源发布和 Hook 可执行内存准备标签与权限。

## 文件

```text
selinux/nyako.cil                     平台策略 CIL
selinux/nyako.rule                    magiskpolicy 语法规则
selinux/file_contexts                 文件标签
selinux/nyako.rc                      init rc
selinux/nyako-safe-mode.cil           安全模式 CIL
selinux/nyako-safe-mode.file_contexts
selinux/nyako-safe-mode.rc
```

## ROM 内置

1. 将 `nyako.cil` 合入平台策略，或把 `nyako.rule` 转换成 ROM 使用的 TE 规则。
   `.rule` 是 magiskpolicy 语法，不能直接当 CIL/TE 编译。
2. 将 `file_contexts` 条目合入 ROM 文件标签表。
3. 将 `nyako.rc` 放到 `/system/etc/init/`，由 init 在 `post-fs-data` 阶段创建目录。
4. init 创建目录后执行 `restorecon_recursive`，覆盖已有子文件/子目录；新内容默认
   继承父目录标签。
5. 保持全局与宿主域原来的 enforcing 状态，不要为安装框架而设置 permissive。

平台策略合并应使用 ROM 自己的工具链，并通过 neverallow/Treble 校验。本文档
不关闭这些检查。

## 兼容加载器

实验性加载器可以应用 `nyako.rule`：

- `.rule` 由 magiskpolicy/兼容工具逐行处理
- 在 `post-fs-data` 创建目录并递归迁移标签
- 不跟随符号链接修改目录外目标
- 升级不替换用户已有的外置 SO/conf，只迁移标签和刷新缓存
- 不依赖 root daemon、su 或运行时重载策略

## 目录与标签

```text
/data/local/nyako/                  u:object_r:nyako_data:s0
├── modules/                        外置模块
├── state/                          运行时状态/资源
└── config/                         安全模式等配置
```

建议权限：

- 模块目录 `0755`，SO/conf `0644`
- 共享 state 目录 `0777`，状态文件 `0666`
- 目录和文件仍受 DAC、父目录权限和 MLS/MCS 约束
- 不要把账户、凭据、密钥等敏感数据放进共享 state

`nyako_data` 是专用文件/目录类型，不是进程域。宿主进程仍使用原有域；SO 标签
不会切换进程域。

## 资源发布

资源/资产接口会在目标进程内发布文件：

- 普通应用优先使用宿主 `filesDir`
- system_server 使用系统数据根下的模块隔离目录
- shared/private 分开，shared 文件才需要跨进程标签
- 新文件写入临时文件、准备标签、校验、fsync，再原子替换
- 命中缓存也重新检查标签
- 保留 SELinux user/role 和 MLS/MCS 分类
- 拒绝异主文件、硬链接、符号链接和组/全局可写资源
- 标签失败明确报错，不自动降级为 permissive

只给明确的宿主/数据类型配对增加改标权限；不要给所有应用域开放整类私有数据
的读取或 `domain domain memfd_file *` 这类全局权限。

## 安全边界

- 共享标签不是隐藏机制，不能替代应用权限、Binder/FD 接收权限或 DAC
- 资源接口只处理通过 API 声明的文件，不递归扫描应用数据
- 框架不启动 root daemon，不在应用内调用 su/magiskpolicy
- 不保证所有 ROM/内核/厂商策略自动兼容；缺失类型或自定义域需要按实际 AVC 补充
- 业务插件直接访问厂商 HAL、sysfs、蓝牙、NFC、安全元件等仍需各自策略
- 修改策略前先备份，确保可以 recovery/fastboot 回退

## 验证

1. 检查文件标签：

```bash
adb shell ls -Z /data/local/nyako /data/local/nyako/modules
```

2. 检查拒绝日志：

```bash
adb shell dmesg | grep avc
adb logcat | grep avc
```

3. 确认 enforcing：

```bash
adb shell getenforce
```

4. 验证目标进程能加载插件、读取配置、发布资源。

合成策略编译或桌面查询不能替代真机 ART/JIT、厂商策略和实际业务验收。
