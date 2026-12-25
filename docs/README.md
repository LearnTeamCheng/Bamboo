# Bamboo 项目文档

> 最后核对：2026-12-25。原有累计改动已由用户授权提交为 `41b3056`；P0 坐标/相机修正经用户同意提交为 `fix(camera)`（均未 push）。
> 只把实际验证过的内容写在“已验证”；计划、猜测、已知缺口分开。

Bamboo 是用 C++20 从零写的 Windows 2D 游戏引擎（MSVC/CMake/OpenGL/entt）。当前：**G1 Breakout 纯 C++ 可玩；四边形与精灵已收敛到统一 SpriteBatch；Sandbox 有 ImGui 图片批次压力测试 HUD；Transform 版本缓存与 P0 相机/旋转坐标契约已实现。** 无通用脚本层；此前尝试过的 C# 宿主已整体移除。

---

## 1. 当前状态

### 1.1 当前验证（2026-12-25，P0 工作树）

- 主构建 `--clean-first` Debug 全目标成功：Bamboo、Sandbox、Editor、BambooTests、BambooGLTests；构建日志无 warning/error。
- 主构建已缓存 `BAMBOO_BUILD_GL_TESTS=ON`，`ctest --test-dir Source/build -C Debug --output-on-failure`：**99/99**（P0 提交 `fix(camera)`）。
  - `BambooTests` **83** 条：原72 + CameraTest9 + TransformCache P0新增2。
  - `BambooGLTests` **16** 条（真实 GL4.5隐藏窗口+FBO）：原12 + P0 ECS相机倾斜组合独立像素、旋转Sprite、旋转Quad、primary选择。
  - 默认 GL OFF 新构建为 **83** 条 CPU/C++；无 GPU CI 必须写 “GL tests excluded”。
- **ImGui Batch Test 实际运行（主构建，真实图片精灵）**：
  - `Source/Sandbox/BatchTest/Assets/` 已放 `arrow.png` (120×120)、`armor.png` (120×120)、`awesomeface.png` (512×512)、`container.jpg` (512×512)，为项目自有图原样复制。日志逐张确认 `Batch test image loaded` 与 ImageAsset 尺寸/有效 handle；可见精灵按 `i % 4` 轮转4张图、颜色 White、uv全零、zorder0，无纯色替代。
  - `Sandbox.exe --batch-test` 默认500可见（启动创建2000 ECS精灵，只切visible）：HUD `Visible 500 / Frame DrawCalls 5 / Batches 5 / Submitted Sprites 500 / Expected 5 / Saved 495 / TextureBindings 25 / Quads,Triangles 0,0 / Image Textures: 4 loaded / Distinct textures in use: 4/4 / BATCHING OK / FPS60 / GL errors0`；实际截图可见箭头/盔甲/笑脸/木箱4种图片，首帧日志 `textureCount=4 distinctTextures=4 ... TextureBindings=25 batching=OK glErrors=0`。
  - 点击 ImGui `1000` 预设：`Visible Sprites 1000` 实际变成更密图片网格，`DrawCalls 10 / Batches 10 / Sprites 1000 / Expected 10 / Saved 990 / TextureBindings 50 / Quads,Triangles 0,0 / Image Textures4 loaded / Distinct4/4 / BATCHING OK / GL errors0`。4张图在同一批的32槽内混用，仍每100精灵一次draw。
  - 关闭后进程正常退出，无崩溃。
- 无参数 Sandbox 仍启动 Breakout：READY 画面正常；Space后实际 `Score100/Bricks49/Lives2`；D移动球拍正常，证明统一shader与Transform缓存未破坏G1。
- 未验证/未做：完整 Release/打包、长时性能基准、GPU级计时；R07/R08等旧债未修；Perspective未实现；没有通用脚本系统。

### 1.2 能力

| 模块 | 状态 | 说明 |
|---|---|---|
| 窗口/上下文 | 可用 | GLFW，GL4.5 core显式请求/校验。 |
| ECS/调度 | 部分可用 | World/entt/SystemRegistry；Register不调用Init、Physics Init死代码。 |
| Transform | **版本缓存+2D旋转** | TransformSystem输入变化时重建 `T*Rz(rotation.z)*S` 矩阵并递增version；Sprite/Quad按worldVersion+size缓存；RenderSystem不做矩阵乘法；rotation.x/y不进入2D矩阵。CameraSystem在Render阶段取相机world完整逆；投影size=半高；primary选择统一。 |
| 2D渲染 | **统一带纹理quad批次** | DrawQuad/DrawSprite共用同一SpriteBatch、100图元/32槽、单顶点缓冲；无QuadBatch/quad shader；旧三角形裸路径独立保留。 |
| 渲染统计 | **真实帧累计已实现** | 见 §3.2；HUD/统计可观测，不再每批清零或漏计。 |
| 批次测试/ImGui | **可用，图片精灵** | `Sandbox.exe --batch-test`，默认500可见，可调0..2000；2000实体按 i%4 轮转 BatchTest/Assets 的4张真实图片，经AssetManager加载；HUD显示图片加载/Distinct in use/TextureBindings及通过判据。Sandbox链接vendored imgui GLFW+OpenGL3。 |
| G1 Breakout | 可玩 | 默认Sandbox；纯C++规则类；A/D/←→移拍、Space发球、R重开、3命、50砖/5000分、Won/Lost；窗口标题/颜色反馈。 |
| 资源 | 部分可用 | R04白纹理路径已按新契约修；仍无.meta持久化/UUID仅内存/错误缓存/Unload不清GPU等。 |
| 通用脚本/UI/音频/物理/序列化/编辑器 | 未完成 | C#已删且无替代；UI旧骨架、物理空、SceneSerializer空、Editor空壳、无音频。 |

---

## 2. 构建、运行、批次测试

前置：Windows 10/11、VS2022（C++桌面开发）、CMake3.20+。**不需要 .NET/dotnet。**

```powershell
cd Source
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
cd build\bin\Debug
.\Sandbox.exe
.\Sandbox.exe --batch-test
.\Sandbox.exe --batch-test --batch-sprites 300
```

- `--batch-sprites N` 或 `--batch-sprites=N`：初值 clamp [1,2000]；非法值告警并保留默认500。无参数默认Breakout；`--batch-test` 才启动BatchTestApp。
- 可选GL测试：`cmake -S Source -B Source/build -DBAMBOO_BUILD_GL_TESTS=ON` → build → `ctest --test-dir Source/build -C Debug --output-on-failure`。主构建已缓存ON=99；默认全新OFF=83。
- `Source/build` 忽略不入库；`BAMBOO_ASSET_ROOT` configure时写绝对路径，移动/克隆/换机重配；GoogleTest FetchContent，新环境需网络或传 `FETCHCONTENT_SOURCE_DIR_GOOGLETEST`。
- 产物：Sandbox/Editor/BambooTests/BambooGLTests(.exe)、Bamboo.lib；无Scripts/nethost/.cs/.csproj/dotnet。Sandbox静态链接imgui（源码在ThirdParty/imgui，ThirdParty CMake已有imgui+GLFW/OpenGL3后端target）。
- 目前无 CI、/W4、格式化、完整Release验证。

### Batch Test HUD 用法/判据

`Source/Sandbox/BatchTest/BatchTestApp.*`：自定义Run在Scene.Update（含Renderer2D::EndScene）后、swap前画ImGui；不调用Window::Update（它自带poll/swap），不改引擎主循环。2000个实体启动时创建，均用真实图片纹理、white tint、uv全零、zorder0；Arrange只改visible/size/position，不销毁实体。素材目录 `Source/Sandbox/BatchTest/Assets/`，CMake configure时以绝对路径宏 `BAMBOO_BATCH_TEST_ASSET_DIR` 注入，AssetManager.ResolveAssetPath对绝对路径原样读取；移动/换机需重跑CMake。图片经AssetManager.Load<ImageAsset>加载，校验 IsLoaded/宽高>0/GetHandle有效后轮转分配；缺图/损坏时日志和HUD红色显示加载失败，不用纯色假称成功。若仓库源素材改名，BatchTest/Assets与BambooAssets源同步。

HUD 显示/控制：Visible Sprites 0..2000 滑块、±100、Reset 500、预设 300/500/1000/2000；Frame DrawCalls、Batches、Submitted Sprites、Expected DrawCalls、Saved draw calls、Texture Bindings、Quads/Triangles、BATCHING OK/MISMATCH、Image Textures 4 loaded、Loaded文件名、Distinct textures in use N/4、FPS/GL errors。期望：4张图≤31有效槽，`Submitted==Visible` 且 `DrawCalls==Batches==ceil(Visible/100)`；Saved=`Visible-DrawCalls`。TextureBindings按实际绑定显示（500时5批×(白槽+4图)=25，1000时50），不作为固定写死判据。UI修改下一帧反映，修改瞬间可能短暂显示上一帧统计/红色mismatch，这是诚实显示。

---

## 3. 架构

```text
Application → Window/GL4.5、SceneManager→Scene(World+SystemRegistry+AssetManager*)、AssetManager(ITextureSource,白纹理权威)
Scene 默认系统 Logic10 → Physics20 → Transform30 → Render40 → UI100
  Sandbox BreakoutApp: BreakoutGame纯C++规则 → BreakoutSystem读取Input/Tick/Snapshot → ECS Sprites/Transform/标题
  TransformSystem: 输入变更才重建矩阵并递增versions
  RendererSystem: 读取Sprite/Quad.GetModelMatrix缓存(按version+size失效) → Renderer2D
Renderer2D: 单SpriteBatch(无纹理/有纹理四边形) + CameraUBO + 旧裸数组Triangle → OpenGL
Sandbox BatchTestApp: 创建2000真实图片精灵(4张图轮转，可见500默认) + ImGui GLFW/OpenGL3 HUD
```

### 3.1 统一批次（本轮集成）

- `SpriteBatch` 是唯一带纹理四边形批次，同时承载 `DrawQuad`（三Vector/Matrix重载）和 `DrawSprite`（两重载）。Quad 内部以 `AssetHandle{}` 无效句柄 + `kFullUV` 提交，槽0白纹理；sprite shader输出 `ourColor * texture(white)` =纯色。删除 `QuadBatch.h`、`quad.vert`、`quad.frag`、`Renderer2DData::quadBatch` 和 Quad专属缓冲/Flush。
- 共享容量：`MaxBatchPrimitives=100` 图元（quad+animated sprite合计）；32槽中0白，最多31有效纹理；已有句柄复用/无效句柄白槽不误换批；自动 `NextBatch()` 在写入前判满，底层AllocVertex/Commit/Submit仍有终止断言。`PrimitiveBatch` CRTP保留（暂只一个派生），`BatchState.h`计数器/槽表保留并CPU测试。
- **提交顺序契约**：直接交错调用DrawQuad/DrawSprite在同一缓冲中按API提交顺序绘制并可能合并一次draw；旧Quad永远先于Sprite的规则不复存在。RendererSystem仍先提交Triangle、再Quad、最后Sprite，所以G1可见顺序与我们旧实现一致；不重做zorder/材质排序。
- 旧三角形裸数组路径仍在Renderer2DData（独立100容量、固定缩放、忽略position、triangle shader）；`TriangleComponent`/`QuadComponent` ECS入口保留暂未删。不要把它和quad/sprite统一到一个大shader。

### 3.2 白纹理与统计

- **R04 + Init契约**：`Renderer2D::Init(ITextureSource*)` 去掉default nullptr；入口断言来源非空。白纹理仍由AssetManager（资源层）持有，渲染器只借用。`ITextureSource::GetTexture`：无效handle应返回白纹理；有效未加载/类型不符可返白纹理或nullptr。Renderer Flush对每槽取纹理，nullptr时向来源查询 `GetTexture(AssetHandle{})` 白纹理并缓存本Flush fallback；仍null则断言失败，不再静默沿用旧绑定。保留Texture::Bind唯一绑定位，不搬所有权进Renderer。
- **Statistics API**（`Renderer2D.h`）：
  `struct Statistics { uint32_t DrawCalls,Batches,Sprites,Quads,Triangles,TextureBindings; }; static Statistics GetStatistics();`
  – `Sprites/Quads/Triangles` 是成功提交的逻辑数量（Quads/Sprites共享同一缓冲但分别计数）；`DrawCalls` 只在真实 `DrawIndexed` 后累计（真实GL路径）；`Batches` 每个非空primitive flush一次（当前draw:batch 1:1；含旧triangle）；`TextureBindings` 只在实际 `Texture::Bind()` 后累计。
  – BeginScene(camera/无参)、InitHeadless清空帧 Stats；StartBatch/NextBatch只重置批内TriangleCounter、BatchQuads/BatchSprites、纹理槽表，**不清 Stats**；EndScene后仍可读。Headless不触GL，DrawCalls/Batches是按非空flush计划计数，供测试，不当真实GPU证明。
  – 删除了旧 BatchStatistics/BatchStats；PrimitiveBatch::Flush/SpriteBatch::Flush返回是否真实发了draw的bool，统一由Renderer2D累计。旧“StartBatch清Stats.DrawCalls/仅Triangle++/BatchStats不清”的bug已解。
- **Headless BatchRecord**：保持 TriangleCount、QuadCount/SpriteCount逻辑计数、统一slot快照、LastSpriteTexIndex（仅当统一批非空有意义）；5个原公共入口测试迁移/扩充，并新增混合容量/槽/顺序/统计/不得无source的死亡回归。

### 3.3 Transform版本与矩阵缓存

- `TransformComponent`：保留public position/rotation/scale/localMatrix/worldMatrix以兼容直接字段写（BreakoutSystem逐帧写 position，场景创建写 position）；无dirty/死setter。已应用输入快照 `NeedsMatrixUpdate()` 检测直接改动；只有 `ApplyMatrices(local,world)` 写矩阵/快照并递增 `m_LocalVersion`、令 `m_WorldVersion=m_LocalVersion`；首次必构建，不变重复Update跳过。无父子层级，world=local。
- `TransformSystem`：只调用NeedsMatrixUpdate/ApplyMatrices，实际构建 `Translate(position)*RotateZ(rotation.z)*Scale(scale)`（row-major、弧度、正角CCW）。rotation.x/y仍被快照检测并触发重建/版本，但不进入矩阵（2D只支持Z旋转）；不要误用有TODO的RotateXYZ。`Tests/Graphics/CameraTest.cpp` 用解析点 `T(5,-2)*Rz(90°)*S(2,3)*(1,2)=(-1,0)` 验证顺序/符号。
- `SpriteRendererComponent/QuadComponent.GetModelMatrix(transform)`：缓存 `transform.worldMatrix*Scale(size)`；按 `transform.GetWorldVersion()` 与 size 失效；无变化不再乘法。`GetModelVersion()`只在实际重算时递增供测试。RendererSystem仅取 const Matrix4& 提交；rotation.z经worldMatrix已生效并触发模型缓存重算，opacity仍未应用；旧排序规则（仅z不全同才sort，同z用UUID次键，不稳定）保留为P1。
- `Tests/ECS/TransformCacheTest.cpp` 9条覆盖版本、position/scale/rotation.z、rotation.x/y版本但矩阵不变、Sprite/Quad旋转缓存、size/实体独立/跨阶段。

### 3.3a P0 相机/坐标正确性（2026-12-25，提交 `fix(camera)`）

- **系统顺序**：`CameraSystem::GetPhase()` 已从默认Logic改为Render；`SystemRegistry`同phase按登记vector顺序执行，Scene固定先注册CameraSystem再RendererSystem。阶段排序后实际顺序为 Logic10→Physics20→Transform30→**Camera→Renderer→UI100**（Physics当前为空；Camera在Render内先于Renderer）。此顺序依赖Scene登记，属low技术债（后续可显式PreRender优先级）。
- `CameraSystem` 更新所有Camera+Transform实体：`SetView(transform.GetWorldMatrix().Inverse())`，完整含T/Rz/S；旧 `Translate(-p)*RotateZ(-z)` 旋转+平移组合顺序错误已修。CPU验证 `view*cameraWorld*localPoint=localPoint`（含非均匀scale）及真实SystemRegistry阶段顺序。
- `CameraSystem.h` 共享 `SelectMainCamera(World&)`：primary优先（多primary取最后遍历primary）；无primary回退旧“最后相机”；RendererSystem与`Scene::GetMainCamera`共用。旧Renderer取last无视primary造成与CameraSystem错配的bug已修。`Camera::m_PrimaryCamera`是旧兼容API不参与选择。
- `Camera`默认构造是安全有限的正交像素相机：1280×720、halfHeight360、aspect16:9。`SetOrthographic(size,near,far)`中size=半高世界单位，立即按当前视口重算且不再被viewport覆盖；先SetOrthographic或先SetViewport最终一致。`SetViewportSize`任一维度0直接忽略并保持上一有效投影/aspect；ScreenToWorld/PixelSize对无效视口返回零有限值。Scene默认相机显式halfHeight360,near1,far100保持±640/±360画面几何。
- R-05（默认投影未初始化）和R-06（相机视图顺序）以及旧R-09“无相机UBO”均已核销：Renderer2D实际在BeginScene(camera)上传CameraUniformBuffer。R-07/R-08仍未修；Perspective仍未实现（单位阵占位）；非正halfHeight/非法nearfar/奇异相机scale未校验；窗口resize仍no-op。
- P0测试：CPU CameraTest9条（含多个非primary fallback）+TransformCache新增/修订2条；GL新增4条（真实World+系统+Renderer路径相机倾斜中心及离轴点、ECSSprite/Quad Rz90几何旋转与modelVersion、primary忽略last非primary）。原12条GL保持通过。审查独立随机1000组T*Rz*S求逆探针误差~3e-5；独立审查结论pass、无blocker/high/medium，其low测试盲点已补强。

### 3.4 其余系统/债务

- 阶段顺序 Logic→Physics→Transform→Render→UI；Register不调用ISystem::Init；Render用可写World&，无只读IRenderSystem。R07 1/2通道纹理格式0、R08 Shader坏源泄漏/不可用对象未修；旧R05/R06/R09相机项已在§3.3a处理/核销。CameraSystem与RendererSystem同在Render内靠Scene注册顺序Camera先于Renderer（low后续改显式阶段）。
- 资源AssetDatabase纯内存随机UUID，无.meta/路径normalize、按pathLoad不检type、解码失败缓存坏ImageAsset、Unload不删Textures；Resource错误语义不是本轮完成项。
- Core/Memory自研引用计数只test；Reflection只test；UI空实现；无音频；无通用脚本层；无多关卡。
- 旧三角形：DrawTriangle忽略position、固定缩放；未与quad统一。单派生CRTP折叠暂缓。

---

## 4. 已完成的清理/债务清单

### 4.1 本轮已完成
- Quad→Sprite统一；`QuadBatch.h/quad.vert/frag`删除；R04白纹理契约/flush回退；真实GL新增Sprite采样/UV/颜色乘法/混合顺序/250精灵drawcalls/多槽/fallback。
- Stats帧累计精确；HUD；Transform版本缓存+模型缓存；RendererSystem矩阵乘法移出并清理旧无意义注释/注释代码；删除无用QuadBatch旧测试并迁移真实入口回归。
- P0（提交 `fix(camera)`）：TransformSystem `T*Rz*S`旋转；CameraSystem在Render阶段写完整相机world逆；SelectMainCamera primary优先统一Renderer/Scene；Camera投影halfHeight/0视口保护/默认安全像素相机；Scene显式360保持像素布局；CPU83+GL16/CTest99，独立审查pass并补强low测试盲点；恢复无参数默认Breakout（原提交中batchTest误为true）。
- 前几轮仍有效：2D深度关闭、矩阵上传转置、GL4.5、Shutdown GL引用释放、TriangleBatch/SpriteMaterial/DrawCircle死码清理；G1纯C++。

### 4.2 后续（非本轮）
1. P1：同zorder稳定绘制顺序/opacity；纹理R07与资源生命周期；Shader R08后置。
2. 真实帧耗时基准（1500精灵目标），再决定剔除/空间分区/对象池；CI/Release/打包。
3. 结构加固：CameraSystem/RendererSystem同phase注册顺序依赖可改显式pre-render阶段；CRTP单派生可折叠；无消费者ECS Quad/Triangle入口/旧Triangle路径需决策。
4. 通用脚本系统不重引C#；Scene序列化/最小编辑器需等基础契约和资产管线稳定。

---

## 5. 路线图

| 版本 | 目标 | 状态 |
|---|---|---|
| G1 / v0.1.0 | Breakout一局能玩 | **纯C++完成**；无脚本层；打包/Release未做 |
| v0.2.0 | 编辑器鼠标摆关卡试玩 | 未开始：需Scene序列化/共享SceneRenderer/Undo预制体 |
| v0.3.0 | 幸存者1500实体60FPS | 未开始：需空间查询/对象池/基准；本轮仅100容量批次可观测，不宣称性能达标 |
| v0.4.0 | UI编辑器搭开箱界面 | 未开始 |
| v1.0.0 | SLG战棋发布 | 长期目标 |

G1 作为永久回归：默认 Sandbox Breakout 可玩；CPU83+有GPU时GL16均绿；BatchTest以4张真实图片验证500/1000 DrawCalls且TextureBindings分别25/50、4/4图片加载；不得用C#胶水或临时统计假绿。

---

## 6. 开发约定

- Windows+MSVC+CMake+C++20，OpenGL4.5；无dotnet/C#。
- 用户已授权把原有累计改动提交为 `41b3056`，P0 随后经用户同意提交为 `fix(camera)`；后续改动仍需用户明确同意才可commit，不要自行push/stash/reset/checkout。多Agent时各写不重叠范围，Lead审核最终diff并复验。
- 注释少而可信：无用的注释掉旧实现、错缺陷号、重复废话应删；保留不变量/坐标/版本/ABI/使用边界说明。RendererSystem/Renderer2D/Transform注释本轮已精简，不要加回旧材料/TODO。
- Source/ThirdParty不改（imgui现成target可链接）；BambooAssets必须入库；Source/build不入库。
- 改行为同步docs/README"已验证事实"与测试；不虚报GL/dotnet/C#；无GPU标excluded；无性能实测不吹性能提升。

---

## 7. 多 Agent 讨论/执行记录

- 2026-12-20渲染修复试点：架构/验证分离，初稿76退回，修订93通过；测试必须真正触达生产入口。
- 2026-12-21 G1 C#版；2026-12-24用户判定C#只耦合Sandbox无复用→全部移除，10个C#文件/4个宿主接线删，纯C++ BreakoutGame/System保留17tests；Lead清理构建残留/nethost/dotnet及缓存，CTest当时65。
- 2026-12-24小组讨论批次：架构师/反方/调用侧共识——Breakout本来1 batch；真正重复是Quad与Sprite管线；先helper/清死入口，合并需白纹理契约+GL测试；不混Triangle/CRTP。
- 2026-12-24晚实施：用户批准。渲染Agent统一Quad→Sprite、R04、统计、Transform版本和注释清理；Sandbox UI Agent新增BatchTestApp/ImGui HUD/参数；随后用户要求图片化，复制4张项目自有图片到BatchTest/Assets、经AssetManager真实加载、i%4轮转并白色tint，HUD/日志改为Image Textures及Distinct统计；Lead重建复验84/84、主窗口实测图片网格500→5 drawcalls/TextureBindings25、点击1000→10/50、Breakout回归、文档同步。
- 2026-12-25：用户授权将累计改动清晰提交为 `41b3056 feat: 完成纯 C++ G1 并统一 2D 渲染批次管线`（不push）。随后P0实施：render-fixer修正Transform/Camera/primary/投影并增CPU/GL测试；独立render-verifier审查pass（无blocker/high/medium；低风险测试盲点已补强）。Lead复跑99/99、真实Breakout默认/发球得分/D移动、BatchTest500图片5drawcall/25绑定；发现并修复提交里`batchTest`默认true回退。用户明确同意后，P0提交为 `fix(camera): 完成 P0 二维变换与相机坐标契约`；两份提交均未push。
