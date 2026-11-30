# 运行权限对齐

> **环境提示**：SELinux 权限与 ROM、内核、厂商策略强相关。本文仅提供通用
> 参考；实际 AVC、标签和权限问题请自行排查解决，并准备回退方案。
>
> **公开方案说明**：本方案仅为公开方案，暂不处理具体环境问题，请用户自行
> 解决。实测表明，本框架配合静态 SELinux 规则可以解决部分环境问题。

注入后的代码使用宿主进程身份，不会因为加载 SO 自动获得 root、任意 ioctl 或
跨域 Binder 权限。下表是框架自身的通用权限需求；厂商 HAL、sysfs、蓝牙、NFC、
安全元件等业务能力仍由插件或配套策略单独声明。

| 能力 | 需要准备的权限 | 边界 |
| --- | --- | --- |
| SO/DEX/共享资源 | `nyako_data` 文件/目录类型，宿主域按需 read/open/map/execute | 所有权、父目录、FD 传递仍单独检查 |
| Hook 可执行内存 | 宿主域自身 `execmem`（仅核心实际使用的域） | 不开放全局 `domain domain execmem` |
| 新内核 memfd | 宿主域自身 `memfd_file` create/open/read/write/getattr/map/execute | 不授予跨宿主内存执行、ptrace、域切换 |
| 资源改标 | 按宿主/私有数据类型配对 `relabelfrom` | 只增加改标，不开放整类私有数据读取 |
| 媒体资源 | 通过文件描述符传递已发布文件 | 不依赖媒体服务遍历应用私有目录 |
| 共享内存/服务 | 仅业务实际需要的 Binder/FD/SharedMemory 权限 | 不引入 root daemon 或全局宽容 |

## 关键原则

1. 共享文件使用专用类型，不要复用通用应用数据标签。
2. `execmem`/`memfd_file` 只给真正需要执行自身缓冲区的宿主域，不写
   `domain domain memfd_file *`。
3. 资源改标按“宿主域 + 目标数据类型”逐对声明，不使用 appdomain 对所有
   `app_data_file_type` 的通配改标。
4. 不增加对整类私有数据的 read/open/write/search，也不授予 DAC override。
5. 不设置全局或宿主域 permissive；`dontaudit` 只抑制日志，不授予权限。
6. 文件所有权、父目录权限、Binder/FD 接收权限和 MLS/MCS 仍需单独满足。

## 新旧策略兼容

- 新内核才有的类型（如 `memfd_file`）放在独立 CIL `optional` 块中，旧策略缺失
  该类型时不至于让整份策略编译失败。
- `.rule` 逐行处理；旧策略缺失新类时对应行不适用，不要伪造新类型。
- ROM 内置优先合入 CIL；兼容加载器使用 `.rule`。
- 不同加载器对批量提交/失败回滚的行为不同，必须以目标设备实际生效结果为准。
- 合成策略测试只能验证语法和权限关系，不能替代目标 ROM 的 neverallow/Treble
  校验与真机验证。

## 手动诊断

可以使用系统自带工具或自行编写只读诊断程序，查询内核真实 allow 位，并单独检查
permissive 标记，避免把“宽容下调用了没报错”误当成规则补齐。本开发包不附带
诊断源码。

查询示例：

```text
u:r:system_server:s0 u:r:system_server:s0 memfd_file execute
u:r:bluetooth:s0 u:object_r:nyako_data:s0 file read
```

诊断工具只查询、不修改策略，不编进核心/管理器/启动脚本。实际 Context 应根据
目标进程和文件采集，保留 MLS/MCS 分类。

## 验证清单

- [ ] 目标文件/目录标签为 `nyako_data`
- [ ] 宿主域能读取所需模块和配置
- [ ] 目标进程能发布 shared/private 资源
- [ ] `getenforce` 仍为 `Enforcing`
- [ ] `dmesg`/`logcat` 中没有新的相关 AVC
- [ ] 关闭/卸载插件后系统行为可恢复
- [ ] 已准备 recovery/fastboot 回退方案

不要用 permissive 模式、关闭 SELinux 或给宿主域全局权限来“解决”单个 AVC。
