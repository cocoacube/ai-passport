# Yoooov 番茄钟 · AI Passport

运行在 FoloToy AI Passport（ESP32-C3，240×320，三键）上的离线番茄钟，用于验证「AI 编写固件 → GitHub Actions 编译 → 浏览器刷入」的流程。

| 按键 | 作用 |
| --- | --- |
| 确定 短按 | 开始 / 暂停 / 继续 / 进入下一步 |
| 确定 长按 | 重置当前阶段 |
| 上 / 下 | 准备状态下调整专注时长（5–60 分钟） |

专注默认 25 分钟，休息 5 分钟，每 4 轮休息 15 分钟。到点响三声。30 秒无操作调暗；未计时且 2 分钟无操作时关闭背光，按任意键亮屏。轮数不保存，断电清零。

固件基于 [FoloToy/ai-passport](https://github.com/FoloToy/ai-passport)（MIT），中文字体子集来自 Noto Sans SC（SIL OFL）。
