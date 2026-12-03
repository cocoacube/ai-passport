# Yoooov 小工具模板 · AI Passport

三键小工具的公共底座：模板处理屏幕、按键、背光、声音和掉电保存，每个小工具只需实现 `main/app.c`（接口见 `main/app.h`）。

改动文案后运行 `python3 tools/gen_app_font.py <NotoSansSC-Regular.otf>` 重新生成中文字体子集，再用 GitHub Actions 的 Build firmware 编译。

基于 [FoloToy/ai-passport](https://github.com/FoloToy/ai-passport)（MIT），字体子集来自 Noto Sans SC（SIL OFL）。
