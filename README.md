# UniRemoteLite Mirror 驱动包

该驱动包将原始 Oray mirror 二进制文件重新封装为
`uniremotelitemirror` 命名方案，以便与 UniRemoteLite 的 Win7
驱动包目录结构保持一致。

文件说明：

- `uniremotelitemirror.sys`：由原始 `OrayMir.sys` 复制而来
- `uniremotelitemirror.dll`：由原始 `OrayMir.dll` 复制而来
- `omirhelp.dll`：原始辅助 DLL，保留原文件名
- `uniremote_lite_capture_probe.exe`：面向
  `UniRemoteLite Mirror Driver` 的持续抓屏工具

在 Win7 x64 上安装：

```bat
install_uniremotelite_mirror_driver.bat
```

如果要先移除同一 HWID 的设备实例：

```bat
uninstall_uniremotelite_mirror_driver.bat
```

启动持续录屏：

```cmd
uniremote_lite_capture_probe.exe --frames 0 --out capture_probe_frames --detach-on-exit
```

说明：

- 硬件 ID：`6F70361E-AD32-4D82-93A1-6F44F0B5B111`
- 设备字符串：`UniRemoteLite Mirror Driver`
- 该驱动包保留了原始 Oray 辅助 DLL 的名称，因为显示驱动会通过固定文件名加载 `omirhelp.dll`。
- 此处未包含新的 catalog 或数字签名；如果目标 Win7 机器启用了驱动签名校验，则需要开启测试模式，或重新生成并签名 catalog。
