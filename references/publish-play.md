# 发布作品到玩法社区

适用于 Sugarat ESP32-S3 圆形徽章的普通创作者玩法。用户要求把作品上传或提交到玩法社区时，按本页整理表单并等待用户确认，再上传单个应用镜像。官方玩法由维护者通过管理渠道发布，不走本流程。

## 发布前检查

1. 确认目标工程和构建产物是当前要发布的版本：ESP-IDF 应用镜像 `build/<project-name>.bin`，不是合并镜像或启动器。版本号需为 `MAJOR.MINOR.PATCH` 且高于该玩法已有版本。
2. 运行 `python3 tools/check_build.py BUILD_DIR PROJECT VERSION`，修复失败和 REVIEW 项；确认启动器返回路径与 V3 兼容。区分构建检查、主机退出模拟和真机验证，只有真机验证过的功能才能写进测试说明。
3. 准备 300×300 风格的圆屏封面（真实屏幕截图、[模拟器截图](simulator.md)或设计图，PNG/JPG/WebP 均可，工具会居中裁剪）。保存为项目旁的 `cover.png` 或 `cover.jpg`。
4. 填写发布清单 `community-play.json`（放在工程目录内或旁边）：

```json
{
  "firmware": "build/my_play.bin",
  "cover": "cover.png",
  "title": "My Play",
  "summary": "一句话介绍（≤500 字）",
  "content": "## 玩法介绍\n详细说明，支持 Markdown（≤20000 字）",
  "category": "Focus",
  "tags": ["focus", "timer"],
  "requirements": "使用条件（≤2000 字，没有请写 None）",
  "testing": "真机测试设备、已验证功能和已知问题（≤2000 字，未测试需注明）",
  "changelog": "本版本说明（≤2000 字）",
  "license": "mit",
  "sourceUrl": null,
  "creatorLinks": [],
  "isPublic": true
}
```

- 必填：`firmware`、`title`、`summary`、`content`、`category`、`requirements`、`testing`、`changelog`、`license`；新建玩法还需要 `cover`。
- `license` 只能是 `mit`、`apache`、`personal`。`tags` 最多 5 个、每个不超过 20 字符。`creatorLinks` 最多 3 条，支持 `youtube`、`instagram`、`tiktok`、`github`、`facebook`、`reddit`、`x`、`website`，每条为 `{"platform": "...", "url": "https://..."}`，平台不能重复。
- `category` 先按平台目录名称或 ID 匹配；匹配不到时作为 1–30 字符的自定义分类保存，在平台目录中归入 Others。预览中的 `categoryKind` 说明是平台分类（`catalog`）还是自定义（`custom`）。
- `sourceUrl` 选填，必须是 https，指向已发布的源码 tag 与附件；源码尚未发布时留空，不要填写不存在的地址。
- `isPublic`: `true` 表示申请公开并进入平台审核，审核通过后才展示在玩法社区；`false` 只保存为自己可见的版本，之后可在“我的玩法”申请公开。
- 更新已有玩法可加 `productId`（或 `productKey`）。未指定时工具按镜像中的应用标识自动匹配账号下的已有玩法；匹配到唯一玩法即上传新版本，匹配不到则创建新玩法。

## 桌面端内置 Agent

1. 完成构建检查和封面准备后，调用 `hardware_prepare_publish`，传入整理好的字段和项目内相对路径的固件、封面。工具在 Host 本地检查镜像、版本、封面和字段，并生成待确认的发布单。
2. 聊天页会显示提交表单卡片，列出封面、标题、分类、标签、简介、正文摘要、使用条件、测试说明、版本说明、许可、发布方式（新建或更新已有玩法）和是否申请公开。用户未登录时，卡片提供“登录 Sugarat 账号”按钮。
3. 等待用户点击卡片上的“确认提交到社区”。点击后卡片调用本地路由完成上传并显示结果（已提交审核、仅自己可见或具体失败原因）。不要绕过卡片直接上传，也不要在用户确认前修改“我的玩法”数据。
4. 用户要求改内容时，修改字段后重新调用 `hardware_prepare_publish` 生成新卡片。

## 外部 Agent（CLI）

发布脚本 `scripts/publish.py` 使用 Python 3 标准库；裁剪封面需要 Pillow（`python3 -m pip install --user pillow`），没有 Pillow 时使用已裁好的 300×300 JPEG，模拟器的 `screenshot cover.jpg` 可直接生成。

```sh
python3 scripts/publish.py inspect community-play.json     # 离线校验字段、镜像和封面
python3 scripts/publish.py submit community-play.json      # 打印摘要，等待确认，不写入
python3 scripts/publish.py submit community-play.json --yes # 用户确认后上传
python3 scripts/publish.py submit community-play.json --dry-run # 只读预览：包含登录态下的新建/更新与重复版本检查
python3 scripts/publish.py login                          # 手动登录（submit 缺令牌时也会自动调用）
python3 scripts/publish.py whoami                         # 查看登录与平台状态
python3 scripts/publish.py list                           # 查看账号下的玩法、版本和审核状态
python3 scripts/publish.py logout                         # 清除本机令牌
```

1. 先运行 `inspect`，有问题修正后再把 `submit`（不带 `--yes`）输出的摘要发给用户确认。摘要包含标题、分类、版本、封面、镜像 SHA-256、测试/许可说明和是否申请公开。
2. 得到用户明确确认后才运行 `submit --yes`。未带 `--yes` 时不会上传任何文件。
3. 首次提交或令牌失效时，脚本会自动打开本机浏览器到 Sugarat 授权页（同桌面端 OAuth，回环回调 `http://127.0.0.1:57439/api/sugarat-account/callback`），用户在浏览器完成授权后脚本自动继续。令牌缓存在 `~/.config/sugarat-publish/token.json`（权限 600，按服务地址绑定），不要打印、复制或提交该文件，也不要让用户在聊天里发账号密码。
4. `--yes` 提交会依次上传封面、创建或更新玩法产品、预签名上传固件并创建版本。输出里的 `reviewStatus` 为 `pending` 表示进入审核；`isPublic: false` 时为 `none`（仅自己可见）。
5. 在 Agent 沙箱中登录需要申请联网、监听本机端口和打开浏览器的权限，只为 `publish.py` 申请。回调端口 `57439` 被另一个登录流程占用时脚本会报 `port_in_use`，稍后重试；无法打开浏览器时终端会打印授权链接，用户在浏览器打开即可（需要本机可访问回环端口）。

## 常见错误

| 代码 | 处理 |
|---|---|
| `firmware_invalid` / `firmware_too_large` | 使用 ESP-IDF 生成的单个应用 `.bin`，检查校验和、目标 esp32s3、大小不超过 `0xFE0000` |
| `firmware_version_invalid` / `version_exists` | 版本号需为 `MAJOR.MINOR.PATCH` 且高于已有版本，修改后重新编译 |
| `cover_invalid` / `cover_missing` / `cover_requires_pillow` | 提供可读的 PNG/JPG/WebP 封面并安装 Pillow，或换用[模拟器](simulator.md)导出的 300×300 JPEG |
| `invalid_creator_link` / `source_url_invalid` | 修正 https 链接、平台域名或移除无效项 |
| `ambiguous_product` | 账号下多个玩法使用同一应用标识，在清单中指定 `productId` |
| `token_rejected` / `login_required` | 重新运行 `login`，或让 `submit --yes` 继续自动打开授权页 |
| `network` / `timeout` | 联网失败或超时，先运行 `list` 核对结果，不要盲目重复上传 |
