# 星轨 · Orbit for Codex

为 Windows 版 Codex 加上一片会随模型变化的星空。星光从侧边栏延伸到会话区，鼠标经过时会轻轻聚拢。窗口切到后台，动画就暂停。

**[下载 Windows x64 便携版](https://github.com/allowing8628/codex-orbit/releases/latest)**　·　[English](docs/README.en.md)　·　[构建与测试](#从源码构建)　·　[MITNC-1.0](LICENSE)

> **拒绝 Claude 访问**　维护者明确拒绝 Claude、Claude Code 及 Anthropic 的爬虫和代理读取、索引或处理本仓库及发布物。请勿将项目内容提交给 Claude。[完整声明](CLAUDE.md)不改变 [MITNC-1.0 第 2(c) 条](LICENSE#L61-L69)或第三方素材许可。

![星轨独立预览，左上为银河，右上为太阳，左下为月亮，右下为地球](docs/preview.png)

*图为纯黑底的全亮度预览。日常使用时，透明叠加层保留 Codex 的原生底色，并降低正文和输入框附近的亮度。推荐搭配深色主题。*

| 模型 | 场景 | 鼠标经过时 |
| --- | --- | --- |
| Astra | 完整的漩涡星系，旋臂和星尘从屏幕正面看逆时针旋转，约 4 分 22 秒一圈 | 星光向指针聚拢 |
| Sol | 流动的太阳表面和日珥 | 日面和边缘局部变亮 |
| Luna / Lunna | 有明暗变化的月海和环形山 | 照亮指针附近的地形 |
| Terra | 自转的地球、云层和夜间灯光 | 绘出一道绿色极光 |

## 开始使用

1. 到 [Releases](https://github.com/allowing8628/codex-orbit/releases) 下载 `Orbit-v1.0.0-windows-x64.zip` 并解压。
2. 双击 `Orbit.exe`，切回 Codex。可以照常选择文字、滚动和输入。
3. 在 Windows 任务栏的通知区域找到银河图标。左键暂停或恢复，右键选择自动跟随、固定天体、亮度、60 / 120 FPS 或退出。

再次运行 `Orbit.exe` 可打开独立预览。也可以直接执行 `Orbit.exe /preview`，无需安装 Codex。预览里按 **1–4** 切换天体，方向键或空格依次切换，**Esc** 关闭。快捷键只对预览窗口生效。

适用于 Windows x64 和支持 Direct3D 11 的显卡。已在 Windows 11 上测试。120 FPS 是目标上限，实际帧率取决于刷新率、显卡负载和电源策略。程序没有数字签名。下载页提供 ZIP 的 SHA-256 校验文件。

## 自动跟随与隐私

- 星轨是独立程序，使用鼠标穿透窗口和 DirectComposition 合成。它不注入 Codex 进程，不修改安装目录，不联网，也不添加开机启动。
- 在自动模式下，星轨根据 Codex 已保存的当前会话模型、默认模型和近期模型设置选择场景。只读访问 `CODEX_HOME` 或用户目录下的 `.codex`，查询会话路由和模型字段，不查询消息正文。具体读法见 [model.h](src/model.h)。
- 当前适配 Microsoft Store 的 `OpenAI.Codex` Windows 包。多窗口、尚未落盘的模型切换或客户端更新都可能影响识别。切换后若没有立即变化，可以发出下一条消息再看，或从托盘手动选场景。
- Codex 最小化或失去焦点时，叠加层隐藏并停止绘制。关闭 Codex 后，星轨会留在托盘。卸载时从托盘退出，删除解压目录即可。

## 从源码构建

在 Windows x64 上准备 PowerShell 和 [Zig 0.14.1](https://ziglang.org/download/#release-0.14.1)。将 `zig.exe` 加入 PATH，或向脚本传入 `-Zig` 指定位置。贴图、图标和 HLSL 都会嵌入可执行文件，普通构建无需 Python 或额外素材下载。

```powershell
git clone https://github.com/allowing8628/codex-orbit.git
Set-Location codex-orbit
.\build.ps1
.\build\Orbit.exe /preview
```

生成带许可和使用说明的便携包可运行 `.\build.ps1 -Package`。文件写入 `dist\`。

### 运行测试

在有图形桌面和 Direct3D 11 显卡的 Windows 环境中，安装 Python 3 和测试依赖，再运行下面的命令。

```powershell
python -m pip install -r requirements-dev.txt
.\build.ps1 -Test
```

测试使用模拟会话数据库，覆盖模型识别、托盘控制、暂停与恢复、鼠标响应、银河转向和切换连续性。渲染测试比较 GPU 输出帧，长时检查通过跳转动画时间取样。测试文件留在 `build\` 下。

想修改转速、颜色或鼠标效果，可从 [space.hlsl](src/space.hlsl) 开始。[renderer.h](src/renderer.h) 管理渲染资源，[host.h](src/host.h) 负责窗口、托盘与帧率控制。若需重新制作贴图，将[素材说明](ASSET_NOTICES.md)中的四张原始图片按原文件名放入 `input\`，运行 `python tools/textures.py`。新贴图输出到 `build\textures\`，不会覆盖原图。

## 许可

本项目以 **[MIT + NO CLAUDE（MITNC-1.0）](LICENSE)** 公开源码。该许可对 Anthropic 及许可中定义的其他主体设有限制，不符合 [OSI 开源定义第 5 条](https://opensource.org/osd)。使用和再分发时请保留完整许可。参见[上游原文](https://github.com/the-shop/mitnc/blob/main/versions/MITNC-1.0/LICENSE)。

地表、云层、夜景和月面素材沿用各自的使用条款，详见 [ASSET_NOTICES.md](ASSET_NOTICES.md)。星轨是独立社区项目，与 OpenAI 没有隶属关系。
