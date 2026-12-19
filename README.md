# Bamboo

Bamboo 是一个用 C++ 从零写的 **Windows 2D 游戏引擎**，以学习和实用为双目标：C++20、MSVC、OpenGL、entt、CMake。

> **当前状态（2026-12-20 核对）：早期开发中。渲染主链路能出画面，其余子系统多为骨架；Breakout 还不能玩。**
>
> 完整、唯一的项目文档见 **[docs/README.md](docs/README.md)**：当前能力、架构、已知风险、优先级和路线图都在那里。本文只做快速入口。

## 当前能做什么

| 模块 | 状态 |
|---|---|
| 窗口 / OpenGL 上下文 | 可用（Windows + GLFW） |
| ECS（entt + `World` + `SystemRegistry`） | 部分可用，系统按阶段排序 |
| 2D 渲染 | 精灵与四边形批次可出画面；图元/纹理槽满了会自动换批；三角形仍是旧路径（容量边界已保护），圆未实现；相机等仍有已知缺陷 |
| 资源 | 可加载图片生成纹理；资源 UUID 只在内存中，无 `.meta` 持久化，失败回退不完整 |
| 输入 | 仅少量按键/鼠标查询；演示只用 A/D |
| 物理 / 场景序列化 / 编辑器 / UI / 音频 / C# 脚本 | 骨架或未实现 |

**实测（当前工作树）：** Debug 清理后全目标构建成功；GoogleTest **41 条全部通过**（新增 23 条批次/断言回归，含真实 `Renderer2D` 无头公共入口测试）；Sandbox 实际启动仍能显示彩色精灵、一个四边形和带贴图的球拍，但没有球，球拍还被右边界裁切。不能把当前状态理解为“Breakout 可玩”。

## 构建与运行

前置：Windows 10/11，Visual Studio 2022（含“使用 C++ 的桌面开发”），CMake 3.20+。

```powershell
cd Source
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
```

产物位于 `Source/build/bin/Debug/`（`Sandbox.exe`、`Editor.exe`、`BambooTests.exe`）和 `Source/build/lib/Debug/`。运行示例：

```powershell
cd Source\build\bin\Debug
.\Sandbox.exe
# 测试：.\BambooTests.exe
# 或从仓库根：ctest --test-dir Source/build -C Debug --output-on-failure
```

Visual Studio 可直接打开 `Source/` 或 `Source/build/BambooEngine.sln`，启动项选 `Sandbox`。VS Code 可打开仓库根目录；当前 `.vscode/` 是本地忽略目录，不是文档或构建的唯一入口。

## 必须知道的构建约定

- **资源根目录是 configure 时写入的绝对路径**：`Config.in.h` 生成 `build/generated/Config.h`。移动/克隆仓库后必须重新 configure，否则加载不到 `BambooAssets/`。
- **新增 Sandbox 源文件后要重新 configure**：Sandbox 的 `GLOB_RECURSE` 没有 `CONFIGURE_DEPENDS`；Bamboo 与 Tests 的 glob 带该选项。
- **测试依赖 GoogleTest，由 CMake FetchContent 获取**：新环境首次 configure 需要网络。
- `Source/build/` 不入库。遇到 `LNK1168` 先确认旧 `Sandbox.exe`/`Editor.exe` 已退出，不要运行上次的旧二进制。
- 当前只验证了 Windows Debug 构建；没有 CI、静态分析或 `/W4` 门禁。

## 下一步（摘要）

渲染批次安全第一轮已完成：`BAMBOO_ASSERT` 失败会终止；四/三角形第 101 个、精灵第 32 张新纹理都会在提交前自动换批；已有纹理/无效句柄不会因槽满误换批。下一步：

1. **把 Breakout 做成一局可玩的纵向切片**：修正坐标/球拍位置，补球、碰撞、砖块消除、胜负重开与帧时间上限；随后做最小 C# 宿主 spike。
2. **清理半成品并保持绿色基线**：对尚未接入的 `BRefPtr`/反射/`SpriteMaterial`/`TriangleBatch` 决定暂缓或完成，不再同时铺新抽象。
3. 次优级：资源 `.meta` 稳定身份与错误处理、ECS `Init`/相机选择/稳定排序、CI 与更多回归测试。

详见 **[docs/README.md §4](docs/README.md#4-已知风险与当前优先级)**。

## 文档

- [docs/README.md](docs/README.md)：**唯一长期维护的项目文档**，随代码同提交更新。
- 多 Agent 协作方式见 [docs/README.md §7](docs/README.md#7-多-agent-协作约定试点后)。
- 旧版完整缺陷表、长篇路线设计与 2026-09-18 的 C# 调研快照已因过时删除；需要追溯时查看 Git 历史，不再作为现状依据。

## 开发约定（摘要）

- 注释和提交信息用中文；注释少但可信，不留注释掉的旧实现，不写与实现矛盾的 @param。
- 不修改 `Source/ThirdParty/`；运行必要的 `Source/BambooAssets/` 必须入库，构建产物不入库。
- 先做能验证的最小纵向切片；每个新抽象应有真实消费者和测试。详见 [docs/README.md §6](docs/README.md#6-开发约定)。
