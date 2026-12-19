# AGENTS.md

Bamboo 是 Windows-only 的 OpenGL 2D 游戏引擎，使用 C++20（`Source/CMakeLists.txt` 设置，见 `CMAKE_CXX_STANDARD 20`）、MSVC/Visual Studio 2022、CMake 3.20+、entt。源码注释和提交信息使用中文。先读 [docs/README.md](docs/README.md)：它是唯一长期维护的项目文档，记录当前事实、已知风险与优先级；本文件只列代理开发必须知道的操作约定。

## 构建与验证

从 `Source/` 下执行（需要 Visual Studio 2022 的 C++ 桌面开发负载）：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
```

- 产物在 `Source/build/bin/Debug/`（`Sandbox.exe`、`Editor.exe`、`BambooTests.exe`）和 `Source/build/lib/Debug/`。
- 测试用 GoogleTest，位于 `Source/Tests/`；`Tests/CMakeLists.txt` 用 `FetchContent` 下载 v1.17.0，不是 vendored 依赖。运行 `Source/build/bin/Debug/BambooTests.exe` 或 `ctest --test-dir Source/build -C Debug --output-on-failure`。
- **当前核对的基线全绿**：共 41 条全部通过（原有 18 条 Core + 新增 23 条渲染批次/断言回归）。渲染测试为纯 CPU 无头，不验证真实 GPU 像素；仍没有资源/ECS 回归。只有实际跑过才能声称测试通过。
- `Source/build/` 被忽略，不入库。若链接报 `LNK1168`，先确认 `Sandbox`/`Editor` 进程已退出，别运行旧 exe 当作新结果。
- 当前没有 `/W4`、lint、格式化、CI 或 Release 验证门禁。不要把 Debug 构建成功说成“项目全部正常”。

## 仓库和目标

- `Source/Bamboo/` → `Bamboo` 静态库：引擎核心（Core、Math、ECS、Physics、Assets、Graphics、GraphicsAPI/OpenGL、Platform、Scene、Game、UI）。
- `Source/Sandbox/` → `Sandbox.exe`：Breakout 演示（`BreakoutDemo/`），目前只能显示静态画面并用 A/D 移动被裁切的球拍；不是可玩游戏。
- `Source/Editor/` → `Editor.exe`：编辑器空壳，自建 GLFW 窗口，绕过引擎且 ImGui OpenGL3 后端未接通。
- `Source/Tests/` → `BambooTests.exe`；`Source/ThirdParty/` / `Source/BambooAssets/` 分别是 vendored 依赖与运行必要资源。

## 构建易踩点

- `Source/Bamboo/Config.in.h` 在 CMake configure 时由 `configure_file` 生成 `build/generated/Config.h`，`BAMBOO_ASSET_ROOT` 是 `Source/BambooAssets/` 的**绝对路径**。移动/克隆仓库后必须重新 configure，否则资源加载失败。
- 运行时图片走 `ResolveAssetPath`（可接受 `Texture2d/x.png` 或 `BambooAssets/Texture2d/x.png`）；shader 由 `OpenGLShader::ReadFile` 拼资源根。新增资源定位代码应复用同一根路径。
- `Source/Bamboo/CMakeLists.txt` 和 `Source/Tests/CMakeLists.txt` 的 `GLOB_RECURSE` 带 `CONFIGURE_DEPENDS`；`Source/Sandbox/CMakeLists.txt` 的 glob **没有**，新增 Sandbox 文件后要手动重新 configure 或改 CMake。
- `Source/ThirdParty/` 不要修改；新增运行依赖需接入 `Source/ThirdParty/CMakeLists.txt`。`Source/BambooAssets/` 是运行必要资源，必须入库；构建输出不入库。

## 当前架构事实（改代码前核对）

- `Scene` 拥有 `World`（entt registry）、UUID→`Entity` 映射、`SystemRegistry`、可空的 `AssetManager*`。`Entity` 是 `{entt::entity, World*}` 视图：`IsValid()` 用 `registry.valid`，无组件/无效实体时不要裸调 `registry.get`；组件方法失败返回静态占位值并打断言日志。
- `ISystem::Update(SystemContext&, float)` 是主入口；`GetPhase()` 默认 `Logic`。`SystemRegistry` 按阶段 order 排序：默认 Logic(10) → Physics(20) → Transform(30) → Render(40) → UI(100)。同阶段按注册顺序。`PreRender`/`None` 无默认 order，别依赖。
- **`SystemRegistry::Register<T>()` 当前没有调用 `Init()`**；`PhysicsSystem::Init()` 实际不会执行。不要依据旧文档假定生命周期钩子已接通。
- `SystemContext` 目前只有可写 `World&` 和可能为空的 `AssetManager*`，渲染阶段也能写 ECS；原计划的只读 `IRenderSystem`/依赖拓扑未实现。
- `TransformSystem` 目前只算平移×缩放，旋转跳过、`dirty` 未使用；`CameraSystem` 更新 `primary` 相机的视图，只支持平移+Z 旋转的特例；`RendererSystem` 取最后一个相机组件，与 primary 选择不一致。
- `Renderer2D` 是静态状态。`PrimitiveBatch<TDerived,TVertex>` 为 CRTP 模板；`QuadBatch`/`SpriteBatch` 已接入，单批上限 100 个图元；`SpriteBatch` 每批 32 个纹理槽，槽 0 固定白纹理，因此最多 31 张有效纹理。`BatchState.h` 的 `PrimitiveBatchCounter`/`SpriteSlotTable` 是非 GL 的容量/槽状态；`TriangleBatch` 和 `SpriteMaterial.h` 仍未接入主链路，三角形仍是 `Renderer2D` 内旧裸数组路径。
- **批次边界与断言已修（2026-12-20 试点，勿回退）**：`BAMBOO_ASSERT` 失败记录错误后 `std::abort()`（不依赖 NDEBUG）；三个 `DrawQuad`、两个 `DrawSprite`、`DrawTriangle` 都在写入前处理满批：图元 100 个换批；仅“有效、未在槽表的新 handle”在 32 槽满时换批；已有 handle 复用、无效 handle 用槽 0，不误换批。底层 `AllocVertex`/`Commit`/`Submit` 有终止断言兜底。回归测试在 `Source/Tests/Graphics/`；不要修改旧行为后仍声称覆盖。
- `Renderer2D::InitHeadless(BatchObserver)` 是纯 CPU 测试接缝：只分配顶点存储，`Flush()` 记录批次快照并回调，不碰 GL。必须与 `Shutdown()` 配对，不要把 headless 状态当正常渲染模式；普通 `Init()` 会清除 observer/Headless 标志。`Statistics::DrawCalls` 仍会在 `StartBatch` 被重置且未统计全部批次，不要用它判断换批次数。
- 少数未在本轮范围的文件注释（如 `ECS/Entity.h`、`OpenGLTexture.cpp`）还写着“断言只打日志”，已失真；修到对应模块时顺手纠正，不要把注释当现行为。
- 渲染/排序现状：`RendererSystem` 只有在列表中 zorder 不全相同时才排序，同 z 用随机 `AssetHandle::UUID` 作次键，因此同层覆盖顺序可能变化；三角形→四边形→精灵按类型固定顺序画，`zorder` 不跨类型排序。`SpriteRendererComponent` 的 rotation/opacity 当前不参与渲染。
- `AssetManager` 生产代码使用 `Ref = std::shared_ptr`（`Core/Ref.h`），并实现 `ITextureSource`。`Core/Memory/BRefPtr.h`、`BWeakPtr.h` 等自研引用计数只被测试使用，不要当作生产资源基类。
- `AssetDatabase` 当前仅内存中随机生成 UUID，无 `.meta` 持久化、无路径规范化、按路径 `Load<T>` 不校验已有类型；`AssetFactory` 对解码失败仍返回非空 `ImageAsset`，失败会被缓存。`Unload(handle)` 不清 `m_Textures`。当前句柄不能跨进程保存。
- `Core/Reflection/*` 只由测试验证，组件未注册，`TypeRegister::GetType<T>()` 的类型索引表目前未被填充；`UI/` 多为空实现，`SceneSerializer` 为空，`PhysicsSystem::Update` 为空，无音频/C# 脚本。
- `RendererAPI`/`Texture` 等仍有抽象层，但当前只有 OpenGL 可用。

## 当前优先级

1. 用最小 C++ 纵向切片把 Breakout 做成一局可玩（球、AABB 碰撞、砖块消除、胜负重开、帧时间上限、坐标/球拍位置），之后立即做最小 C# 宿主加载/Update/热重载/卸载 spike。
2. 保持测试全绿，整理半成品（自研引用计数、反射、未接线材质/三角形批次）；不要继续横向铺新抽象。
3. 次优：稳定资源 `.meta` 身份/失败语义/卸载；补 ECS Init、相机选择与确定性排序；加 CI。

完整风险与验收见 [docs/README.md](docs/README.md)。旧文档已删除；源码注释中残留的 `P0-x/P1-x` 等是历史编号，不是当前权威索引。

## 注释与修改约定

- 注释少但可信：记录坐标/矩阵存储序、角度制、不变量、前置条件和具体 TODO；不复述代码，不留注释掉的旧实现（用 Git 历史），不留未填占位符，不写与实现矛盾的文档注释。
- 坐标/矩阵约定以现有代码为准：`Matrix4` 行主序；当前默认相机是中心原点的像素正交相机（视口 1280×720 时约 x∈[-640,640]、y∈[-360,360]）；角度/弧度转换处要显式，历史代码有混用。
- 提交信息建议 `类型(模块): 描述`（如 `docs: 重写当前状态与优先级`），一次提交一个主题。
- 改行为/修复/路线时同步更新 `docs/README.md` 的已验证事实；计划不能写进现状，测试未绿不能说绿。不要恢复已删除的旧缺陷总表、历史 C# 调研快照或自动生成的代码统计报告。多 Agent 任务使用独立 worktree，独立验证者未通过前不合并，详见 `docs/README.md §7`。
