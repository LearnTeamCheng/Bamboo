# Bamboo 项目文档

> 最后核对：2026-12-20。核对范围：文档/测试基线整理、首个多 Agent 渲染批次修复合并后的当前分支工作树。
> 只有实际验证过的内容才写“已验证”；目标、设想和已知缺口分开记录。

Bamboo 是一个以学习和实用为双目标的 Windows 2D 游戏引擎：C++20、MSVC、CMake、OpenGL、entt。当前处于很早期：**能开窗并画出精灵/四边形，但 Breakout 还不能玩，编辑器、序列化、物理和脚本仍是骨架或未实现。**

本文件是唯一长期维护的项目文档。旧版超长路线设计、历史缺陷表和 2026-09-18 的 C# 技术调研快照已删除，需要时从 Git 历史查看，不再作为现状依据。

---

## 1. 当前状态

### 1.1 验证记录

2026-12-20 在当前工作树实际执行：

- 合并后做了一次 `--clean-first` Debug 构建：`Bamboo` 静态库、`Sandbox`、`Editor`、`BambooTests` 全部生成成功。
- GoogleTest 共 **41** 条、11 个测试套件：**全部通过**；`ctest` 也是 41/41。原 18 条是 Core 的引用计数/反射/UUID；新增 23 条覆盖 `BAMBOO_ASSERT` 终止、CPU 批次容量、Quad/Sprite/Triangle 100/101 边界、纹理槽 31/32 与复用、以及直接调用真实 `Renderer2D` 公共入口的无头回归。渲染测试仍是纯 CPU、不验证真实 GPU 像素；没有资源/ECS 自动化回归。
- `Sandbox` 实际启动观察：合并修复后的新二进制仍能打开并渲染 **50 个彩色精灵、中间的蓝色四边形、右侧带 `awesomeface.png` 贴图的球拍**；画面布局与修复前一致，没有把测试接缝用作运行时路径。球拍仍被右边界裁切，画面中没有球。

尚未验证：Release、多分辨率/窗口缩放、长时间运行、显存/内存泄漏、真实 GL 批处理极限/像素级回归、其他显卡或 OpenGL 上下文版本。

### 1.2 能力清单

| 模块 | 当前状态 | 说明 |
|---|---|---|
| 窗口 / 上下文 | 可用 | GLFW 创建窗口与 OpenGL 上下文；关闭、键盘、窗口大小回调存在。 |
| ECS | 部分可用 | `World` 持有 entt registry，`Entity` 是带 `World*` 的轻量视图，支持有效性检查和组件判空后的安全路径。 |
| 系统调度 | 部分可用 | `Scene` 注册 Transform / Camera / Physics / Renderer 系统，`SystemRegistry` 按阶段顺序执行。`Register()` 目前不会调用 `Init()`。 |
| 渲染：精灵 | 主路径可用，边界已保护 | `SpriteBatch` 按 `AssetHandle` 关联纹理，实际贴图能显示；100 个图元或 32 个槽满时按 handle 情况自动换批，见 §3.2、§4.1。 |
| 渲染：四边形 | 主路径可用，边界已保护 | 三个 `DrawQuad` 重载已接入 `QuadBatch`；第 101 个前自动换批，底层有终止断言兜底。 |
| 渲染：三角形 | 旧路径遗留，容量已保护 | `TriangleBatch` 未接入；`Renderer2D::DrawTriangle` 仍走裸数组并忽略传入位置/缩放，但第 101 个前会换批、不再越界。 |
| 渲染：圆 | 未实现 | 只有声明与未接通的着色器文件，没有可用定义。 |
| 相机 | 部分可用 | 默认是像素正交相机；`SetOrthographic(size, …)` 的值会被视口推导出的 size 覆盖，旋转/缩放相机、窗口缩放和透视投影未完成。 |
| 输入 | 部分可用 | 可通过 GLFW 查询 A~Z 按键和鼠标位置；事件回调大部分未接入输入状态，演示只用了 A/D。 |
| 资源 | 部分可用 | 能从 `BambooAssets/` 读图并上传 GPU 纹理；资源 UUID 只存在内存中，无 `.meta` 持久化，失败路径会缓存坏资源，见 §4。 |
| 物理 | 骨架 | `PhysicsSystem::Update` 没有计算，`PhysicsSystem::Init` 当前也未被调用。 |
| 场景管理 / 序列化 | 骨架 | `SceneManager::LoadScene` 忽略名称并新建场景；`SceneSerializer` 为空。 |
| 编辑器 | 空壳 | 独立 GLFW 窗口，绕过 `Bamboo::Application`；ImGui 只接了 GLFW，未接 OpenGL3 渲染后端。 |
| UI / 音频 / C# 脚本 | 未完成 | `UI/` 多数为空实现；无音频；无脚本宿主或绑定。 |
| 断言 | 已修正 | `BAMBOO_ASSERT` 失败先记录错误再 `std::abort()`，不依赖 NDEBUG；死亡测试证明会终止。 |

### 1.3 演示当前能做什么

`Source/Sandbox/` 是 Breakout 演示，但还不能算游戏：

- `BreakoutApp` 生成 5×10 个彩色精灵、一个球拍和中间一个蓝色四边形。
- 球拍加载 `BambooAssets/Texture2d/awesomeface.png`（该展示实验已独立提交）；实际运行时贴图可见，但球拍位于 `x = 窗口宽度 / 2 = 640`，在当前约 `[-640, 640]` 的横向视口里落在右边界，被裁掉一半。
- `PaddleSystem` 仅实现 A/D 以 100 世界单位/秒平移，没有边界限制。
- `BallSystem` 空实现，场景中没有球实体；没有碰撞、砖块销毁、得分、胜负或重开逻辑。

因此，目前只能“打开示例看到画面并稍许移动球拍”，不能完成一局 Breakout。

---

## 2. 构建、测试与运行

前置：Windows 10/11、Visual Studio 2022（含 C++ 桌面开发）、CMake 3.20+。

```powershell
cd Source
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
```

产物：

- `Source/build/bin/Debug/Sandbox.exe`
- `Source/build/bin/Debug/Editor.exe`
- `Source/build/bin/Debug/BambooTests.exe`
- `Source/build/lib/Debug/Bamboo.lib`

运行：

```powershell
cd Source\build\bin\Debug
.\Sandbox.exe
.\BambooTests.exe
# 或从仓库根执行：ctest --test-dir Source/build -C Debug --output-on-failure
```

Visual Studio 可打开 `Source/` 或生成的 `Source/build/BambooEngine.sln`，选 `Sandbox` 为启动项，F5。CMake 已设置 VS 调试工作目录。

注意：

1. `Source/build/` 是忽略目录，不入库。若上次的 `Sandbox.exe`/`Editor.exe` 未退出，链接会报 `LNK1168`，此时不要运行旧二进制来判断新代码。
2. `Source/Bamboo/Config.in.h` 在 configure 时生成 `Source/build/generated/Config.h`，把 `BAMBOO_ASSET_ROOT` 写成 `Source/BambooAssets/` 的**绝对路径**。移动/克隆仓库或换机器后必须重新 configure，否则找不到资源。
3. `Source/Bamboo` 和 `Source/Tests` 的 `GLOB_RECURSE` 带 `CONFIGURE_DEPENDS`；`Source/Sandbox` 的 glob 不带，新增 Sandbox 源文件后要手动重新 configure。
4. 测试用 `FetchContent` 下载 GoogleTest 1.17.0；新环境首次 configure 需要网络，之后由构建目录缓存。
5. 当前没有 `/W4`、静态分析、格式化或 CI 检查。Linux/macOS 不在支持范围内。

---

## 3. 当前架构

```text
Application
 ├─ Window / OpenGLContext
 ├─ SceneManager → Scene
 │    ├─ World（entt registry）
 │    ├─ SystemRegistry → ISystem
 │    └─ AssetManager*（借用指针）
 └─ AssetManager（实现 ITextureSource）
      ├─ AssetDatabase（当前仅内存）
      ├─ AssetFactory → ImageAsset（CPU 位图）
      └─ Texture2D（GPU 纹理）

RendererSystem（收集、排序）
      → Renderer2D（静态批次状态）
          ├─ QuadBatch / SpriteBatch ← PrimitiveBatch CRTP
          └─ Shader / VertexArray / UniformBuffer（OpenGL 后端）
```

### 3.1 ECS 与系统顺序

- `World` 拥有 registry；`Scene` 还维护 UUID→Entity 映射和系统注册表。`Entity` 持 `World*` 与 entt handle，`IsValid()` 用 `registry.valid()`，无效时 `GetComponent/AddComponent` 会返回静态占位对象并记断言日志。
- `SystemRegistry` 按阶段 order 排序后执行。当前默认顺序是 **Logic(10) → Physics(20) → Transform(30) → Render(40) → UI(100)**；`PreRender`、`None` 未配置默认顺序，新系统不要依赖它们。
- `CameraSystem` 落在默认 Logic 阶段，只更新 `primary` 相机的视图矩阵，且只按相机位置的纯平移 + Z 旋转手算视图矩阵。
- `TransformSystem` 只合成平移 × 缩放，旋转当前被跳过；`dirty` 标志没有发挥作用。
- `ISystem::Init()` 是虚函数，但 `SystemRegistry::Register<T>()` 只构造并入桶，**不调用 Init**。这既与旧文档不符，也使 Physics 初始化成为死代码。
- 渲染阶段通过 `SystemContext` 的可写 `World&` 遍历 registry。原计划的只读 RenderSystem/依赖拓扑等尚未实现，当前仅按阶段顺序和同阶段注册顺序执行。

### 3.2 2D 渲染路径

- `SpriteRendererComponent` 保存 `AssetHandle`、颜色、尺寸、层级、可见性、UV；不保存 GPU 纹理引用。`RendererSystem` 按 `(ZOrder, materialKey)` 收集精灵，提交时再用 `try_get` 取组件。
- `Renderer2D` 是静态状态：`BeginScene(camera)` 写 UBO；`StartBatch` 重置计数；`EndScene` 统一 Flush。`Renderer2D::Init(ITextureSource*)` 由 `Application` 在创建 `AssetManager` 后调用。
- `PrimitiveBatch<TDerived, TVertex>` 通过 CRTP 统一顶点/索引缓冲、布局、容量、`BeginBatch`/`Flush`。`QuadBatch`、`SpriteBatch` 已接入；`TriangleBatch` 未被调用，旧的三角形裸数组路径仍在 `Renderer2D` 中。`BatchState.h` 把容量计数和纹理槽表做成无 GL 的纯 CPU 状态，由批次与 `Renderer2D` 共用。
- `QuadBatch` 与 `SpriteBatch` 单批最多 100 个图元；`SpriteBatch` 最多 32 个纹理槽：槽 0 固定白纹理，所以一批最多 **31 张不同有效纹理**；顶点只存 float 槽号，Flush 前由渲染器通过 `ITextureSource::GetTexture(handle)` 借用 `Texture*` 并 `Bind(slot)`。三个 `DrawQuad` 重载、两个 `DrawSprite` 重载和旧三角形路径都会在写入前判断：图元已达 100 个，或精灵提交的是“尚未占槽的有效新 handle”且 32 槽已满，就先 `NextBatch()`。已有 handle 复用原槽，无效 handle 用槽 0，不会仅因槽满误换批。底层 `AllocVertex`/`Commit`/Submit 有断言兜底；越界和静默回退白纹理的旧路径已移除。
- `Renderer2D::InitHeadless(BatchObserver)` 是测试专用接缝：只分配 CPU 顶点存储并把 `Flush` 转成 `BatchRecord` 回调，不创建 GL 资源。它让测试直接调用真实公共入口而不需要窗口；必须与 `Shutdown()` 配对，不支持 `BeginScene(camera)`，不要把 headless 当成游戏渲染模式。正常 `Init()` 会清除 Headless 和 observer。`Statistics::DrawCalls` 仍在 `StartBatch` 被重置且没有完整统计全部批次，已知但不是本轮目标。
- `SpriteMaterial.h` 当前没有被主链路使用；`RendererSystem` 的次排序键仍是 `AssetHandle::UUID`，不是真正的材质对象。现实现可在同一 SpriteBatch 内混用多张纹理，不应按旧注释假设“每换一次纹理就必须断批”。
- `RendererSystem` 先画三角形、再画四边形、最后画精灵；`zorder` 只在精灵集合内部比较，不控制不同图元类型之间的前后关系。精灵排序只在列表中出现不同 zorder 时触发，同 z 用随机 UUID 作次键；这会造成同层覆盖顺序依赖是否恰好存在其他层，并可能每次运行不同。
- 渲染窗口缩放回调目前没有实际更新 viewport/相机；精灵的 `rotation`、`opacity` 没有进入最终渲染参数。

### 3.3 资源链路

1. `AssetManager::Load<T>(path)` 用路径查 `AssetDatabase`；找不到就生成新 `UUID`、登记 `AssetMetadata{handle,type,path}`，再按 type 走 `AssetFactory::Create`。
2. `ImageAsset::LoadFromFile` 经 `ResolveAssetPath` 找到 `BAMBOO_ASSET_ROOT` 下的文件，用 stb 解码成 CPU 数据；`OpenGLTexture2D(Ref<ImageAsset>)` 上传成 GPU 纹理。
3. `Renderer2D` 只认识 `AssetHandle` 和 `ITextureSource`；`AssetManager` 缓存 `handle→Texture2D`，无效句柄名义上回退白纹理。

边界现状：`AssetManager` 仍用 `Ref = std::shared_ptr`。`AssetDatabase` 是纯内存结构，无 `.meta` 读写；同一路径的不同写法不归一化；按路径加载时没有检查已登记类型；图片解码失败仍返回非空 `ImageAsset` 并被缓存；`Unload(handle)` 只删 CPU 缓存，不删 `m_Textures`。因此当前句柄不能跨进程保存，失败资源也可能得到损坏纹理而不是白纹理。

### 3.4 尚未接入主链路的部分

以下代码存在，但不要当作已完成能力：

- `Core/Memory/BRefPtr.h`、`BWeakPtr.h`、`BRefCounted.*`：自研引用计数只在 `Tests/Core/RefTest.cpp` 使用，生产仍是 `std::shared_ptr`。
- `Core/Reflection/*`：属性反射与前向测试可用，但引擎组件没有注册；`TypeRegister::GetType<T>()` 依赖的 `m_TypeIdMap` 当前没有写入路径。
- `Graphics/SpriteMaterial.h`、`Graphics/Batch/TriangleBatch.h`：没有主链路消费者。
- `UI/*`：与 ECS 平行的旧 UI 树，大部分空实现；`DrawCircle` 只有声明。

---

## 4. 已知风险与当前优先级

### 4.1 已在首个多 Agent 试点完成（2026-12-20）

- **越界与断言保护**：`BAMBOO_ASSERT` 现在无条件记录后 `std::abort()`；三个 DrawQuad、两个 DrawSprite、DrawTriangle 的满批判断已统一放到真实生产入口并在提交前 `NextBatch()`；`QuadBatch`/`SpriteBatch`/`PrimitiveBatch` 底层补了终止断言。原“第 101 个四边形/三角形越界、第 32 张新纹理回退白纹理”已修复。
- **回归**：新增 23 条自动化测试，总计 41/41；包括 18 条 CPU 批次边界/死亡测试和 5 条真实 `Renderer2D` 无头公共入口测试。独立验证 Agent 做过临时变异：去掉三处生产换批条件后 4 条对应新测试变红，恢复后全绿；Lead 合并后 clean build 与 ctest 全绿并实际启动 Sandbox。测试只使用合成 UUID，没有真实 AssetManager/纹理生命周期/GPU 像素断言。
- **非阻断遗留**：`Statistics::DrawCalls` 仍会在 `StartBatch` 被重置且未统计四/精灵批次；真实 GL 路径只通过全目标编译和 Sandbox 短启动烟雾验证，测试覆盖的是同一生产入口的 CPU Flush 决策；`InitHeadless` 是未用宏隔离的公开测试 API，按注释只在测试中配对使用；少数旧源码注释仍说断言只打日志，修到对应文件时纠正。

### 4.2 现在必须处理

1. **把 Breakout 推到可玩的纵向切片**
   - 先把坐标约定和球拍位置统一，当前 `x = 640` 落在视口右边界。
   - 加球实体、帧时间上限、墙/球拍/砖块 AABB 碰撞、砖块销毁、胜负与重开；先让原生 C++ 一局完整可玩，不要先做完整物理引擎。
   - 原生闭环通过后，马上做最小 C# 宿主 spike（加载、每帧回调、热重载、卸载），再决定正式绑定。
2. **清理半成品，保持绿色基线**
   - 保持现有测试全绿；后续每次修复都补能复现原缺陷的回归断言，不能只依靠手工启动。
   - 对未接入的引用计数/反射/`SpriteMaterial`/`TriangleBatch` 明确“暂缓并隔离”或“接入并测试”，不要让多套并行实现继续扩散。
   - `BreakoutApp` 的贴图展示实验已是独立提交；旧 `TEST_SPRITE` 宏开关仍以注释留在正式入口，后续改玩法时清理。

### 4.3 次优级

3. **资源身份与错误语义**：在场景序列化前实现路径规范化、类型校验和持久化 `.meta`（路径↔GUID）；解码失败不缓存、回退白纹理并告警；`Unload` 同时失效 GPU 缓存；明确资源生命周期与帧边界。
4. **ECS 契约**：让 `Register<T>()` 按约定调用 `Init()` 或移除虚 Init；统一主相机选择（CameraSystem 的 primary 与 RendererSystem 的 last-view）；为同 Z 精灵定义稳定确定性排序；不要再依赖同层恰好只有一种 z 才保持顺序。
5. **工程护栏**：保持 `ctest` 41+ 全绿，围绕修改处补最小测试；之后再加 CI、`/W4`、性能基准和多分辨率截图。文档状态必须与代码同提交更新。

### 4.4 暂缓

完整物理/碰撞形状体系、完整 UI、编辑器面板、资源热重载、完整 C# 绑定、多后端抽象和渲染性能优化。等 G1 可玩并留下可重复验证后，再按真实需求引入。

---

## 5. 路线图

北极星：**用游戏验收引擎**，每个版本必须能演示，不按“模块写完了”定义完成。

| 版本 | 验收目标 | 状态 |
|---|---|---|
| v0.1.0 | Breakout：一局能玩，逻辑由最小 C# 脚本驱动 | 未达到；目前只有画面和 A/D 移动 |
| v0.2.0 | 只用鼠标在编辑器里摆出关卡并试玩 | 未开始；需先有 Scene 序列化、编辑器共用引擎 Scene/Renderer、最小预制体/撤销 |
| v0.3.0 | 幸存者类：1,500 实体 60 FPS，全 C# 逻辑 | 未开始；需要空间查询、对象池、性能基线 |
| v0.4.0 | 开箱/抽卡界面全部在 UI 编辑器搭出 | 未开始；UI 需与 ECS/序列化统一 |
| v1.0.0 | SLG 战棋可打包发布 | 长期目标，非当前承诺 |

近期只做 **v0.1.0**。顺序建议：原生 Breakout 完整一局 → 最小脚本宿主 spike → 小范围 C# 逻辑接入。渲染批次安全第一轮已完成。若目标改为纯学习引擎架构，也先保持每个抽象至少有一个真实消费者和测试，再扩下一层。

### C# 脚本的长期约束（尚未实现）

- 开发态需要热重载，倾向 CoreCLR 宿主 + collectible `AssemblyLoadContext`；NativeAOT 不支持卸载原生库，不能作为需要热重载的开发脚本路径。
- 宿主边界优先 C ABI 与稳定代际实体句柄，避免跨 ALC 保存托管对象或裸组件指针；卸载需要弱引用断言与多次重载压测验证。
- 这些是待验证的设计方向，不是已完成能力；旧的技术调研快照已删除，实施前必须重新核对当期 .NET 官方文档并做本机 spike。

---

## 6. 开发约定

- Windows + MSVC + CMake + C++20；渲染后端当前只有 OpenGL。
- 源码注释和提交信息用中文；提交建议 `类型(模块): 描述`，一次提交一个目的。
- 注释少但可信：记录不变量、坐标/矩阵约定和具体 TODO；不写复述代码的注释，不留注释掉的旧代码，不留与实现矛盾的注释。
- `Source/ThirdParty/` 是 vendored 依赖，不要改；新依赖先接入构建。运行必要资源 `Source/BambooAssets/` 必须入库，构建输出不入库。
- 旧源码注释中的 `P0-x/P1-x/...` 是历史缺陷编号，旧总表已删除，不再作为权威索引；新 TODO 请写清具体行为、位置和验收标准。
- 改行为同时更新本文件“已验证事实”；改路线必须把计划和现状分栏，不把目标写成“已修复”。

---

## 7. 多 Agent 协作约定（试点后）

- Lead 先整理绿色基线并拆分提交，再给每个实现者一份自包含任务卡（目标、基线 SHA、允许改的文件、non-goals、验收标准和验证命令）。实现者在独立 worktree/分支工作，不能直接改动主工作树或 push。
- 验证者由未参与实现的独立 Agent 担任，只按原始任务卡复跑构建/测试、审查 diff、寻找反例，不能自己修代码。有阻断问题时退回实现者补提交，再复审；通过后由 Lead 审阅和合并，并在主工作树复验。
- 每个 Agent 汇报实际执行的命令、退出码、测试数量和未验证边界；不能只凭解释或“应当通过”验收。首个试点中验证者发现测试没有触达真实 `Renderer2D` 入口，退回后补了无头公共入口测试与变异验证才通过。
- 小步使用：探索/只读审计可以并行；同时写代码的任务必须有互不重叠的写入范围。不要为了“用了多 Agent”让多个 Agent 同时修改同一批文件。
