# 验证范围

从完整检出执行[维护检查](references/publishing.md)。初始化新工程后使用 ESP-IDF 5.5.4 编译，运行 `node scripts/apps.mjs --bin <工程>/build/<项目名>.bin` 离线检查构建。运行 `python3 scripts/simulate.py start <工程>`，在模拟器中检查首帧、操作反馈和空闲状态。设备安装、触摸、电源、网络和数据保留需要在目标设备上单独验收。

Apps 安装在 V3 3.0.31 徽章上验证过槽位检测、写入和校验。旧版 1.1.x 启动器布局仅用模拟 Flash 验证，未在实物上验收。
