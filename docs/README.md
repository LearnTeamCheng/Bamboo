# Bamboo 项目文档

> 最后核对：2026-12-24 晚，当前工作树（基准 `9dcbebc` + 未提交改动）。
> 只把实际验证过的内容写在“已验证”；计划、猜测、已知缺口分开。

Bamboo 是用 C++20 从零写的 Windows 2D 游戏引擎（MSVC/CMake/OpenGL/entt）。当前：**G1 Breakout 纯 C++ 可玩；四边形与精灵已收敛到统一 SpriteBatch；Sandbox 有 ImGui 批次压力测试 HUD；Transform 使用版本化矩阵缓存。** 无通用脚本层；此前尝试过的 C# 宿主已整体移除。

---

## 1. 当前状态

### 1.1 本轮验证（2026-12-24 晚）

- 主构建 `--clean-first` Debug 全目标成功：Bamboo、Sandbox、Editor、BambooTests、BambooGLTests；构建日志无 warning/error。
- 主构建已缓存 `BAMBOO_BUILD_GL_TESTS=ON`，`ctest --test-dir Source/build -C Debug --output-on-failure`：**84/84**。
  - `BambooTests` **72** 条：原41 + MatrixUpload2 + BreakoutGame17 + TransformCache7 + 本轮批次/契约新增5。
  - `BambooGLTests` **12** 条（真实 GL4.5 隐藏窗口+FBO）：深度2D覆盖、alpha、白纹理quad、相机X/Y平移/旋转、真实纹理Sprite颜色乘法/自定义UV、混合Quad/Sprite提交顺序、250 sprites DrawCalls=3、32纹理槽换批、纹理nullptr回退白纹理。
  - 默认 GL OFF 新构建为 **72** 条 CPU/C++；无 GPU CI 必须写 “GL tests excluded”。
- **ImGui Batch Test 实际运行（主构建，真实图片精灵）**：
  - `Source/Sandbox/BatchTest/Assets/` 已放 `arrow.png` (120×120)、`armor.png` (120×120)、`awesomeface.png` (512×512)、`container.jpg` (512×512)，为项目自有图原样复制。日志逐张确认 `Batch test image loaded` 与 ImageAsset 尺寸/有效 handle；可见精灵按 `i % 4` 轮转4张图、颜色 White、uv全零、zorder0，无纯色替代。
  - `Sandbox.exe --batch-test` 默认500可见（启动创建2000 ECS精灵，只切visible）：HUD `Visible 500 / Frame DrawCalls 5 / Batches 5 / Submitted Sprites 500 / Expected 5 / Saved 495 / TextureBindings 25 / Quads,Triangles 0,0 / Image Textures: 4 loaded / Distinct textures in use: 4/4 / BATCHING OK / FPS60 / GL errors0`；实际截图可见箭头/盔甲/笑脸/木箱4种图片，首帧日志 `textureCount=4 distinctTextures=4 ... TextureBindings=25 batching=OK glErrors=0`。
  - 点击 ImGui `1000` 预设：`Visible Sprites 1000` 实际变成更密图片网格，`DrawCalls 10 / Batches 10 / Sprites 1000 / Expected 10 / Saved 990 / TextureBindings 50 / Quads,Triangles 0,0 / Image Textures4 loaded / Distinct4/4 / BATCHING OK / GL errors0`。4张图在同一批的32槽内混用，仍每100精灵一次draw。
  - 关闭后进程正常退出，无崩溃。
- 无参数 Sandbox 仍启动 Breakout：READY 画面正常；Space后实际 `Score100/Bricks49/Lives2`；D移动球拍正常，证明统一shader与Transform缓存未破坏G1。
- 未验证/未做：完整 Release/打包、长时性能基准、GPU级计时；R05/R06/R07/R08/R09等旧债未修；没有通用脚本系统。

### 1.2 能力

| 模块 | 状态 | 说明 |
|---|---|---|
| 窗口/上下文 | 可用 | GLFW，GL4.5 core显式请求/校验。 |
| ECS/调度 | 部分可用 | World/entt/SystemRegistry；Register不调用Init、Physics Init死代码。 |
| Transform | **版本缓存已实现** | TransformSystem仅输入变化时重建local/world矩阵并递增version；Sprite/Quad模型矩阵按worldVersion+size缓存；RenderSystem不再做矩阵乘法；rotation仍不并入矩阵。 |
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
- 可选GL测试：`cmake -S Source -B Source/build -DBAMBOO_BUILD_GL_TESTS=ON` → build → `ctest --test-dir Source/build -C Debug --output-on-failure`。主构建已缓存ON=84；默认全新OFF=72。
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

- `TransformComponent`：保留public position/rotation/scale/localMatrix/worldMatrix以兼容直接字段写（BreakoutSystem逐帧写 position，场景创建写 position）；删除未用 dirty 与死setter/未定义旧接口。已应用输入快照 `NeedsMatrixUpdate()` 检测直接改动；只有 `ApplyMatrices(local,world)` 写矩阵/快照并递增 `m_LocalVersion`、令 `m_WorldVersion=m_LocalVersion`；首次必构建，不变重复Update跳过。无父子层级，world=local，rotation仍不参与矩阵（保持既有，不宣称已修旋转）。
- `TransformSystem`：只调用NeedsMatrixUpdate/ApplyMatrices，实际构建 `Translate(position)*Scale(scale)`；不再无条件每帧重算，不再单独清dirty。
- `SpriteRendererComponent/QuadComponent.GetModelMatrix(transform)`：缓存 `transform.worldMatrix*Scale(size)`；按 `transform.GetWorldVersion()` 与 size 失效；无变化不再乘法。`GetModelVersion()`只在实际重算时递增供测试。RendererSystem仅取 const Matrix4& 提交，已删除sprite/quad每帧 `worldMatrix*Scale` 和旧矩阵/TODO注释；仍保留旧排序规则（仅z不全同才sort，同z用UUID次键，不稳定）；rotation/opacity仍忽略。
- 新增 `Tests/ECS/TransformCacheTest.cpp` 7条：首次版本/矩阵、无变化不递增、直接position/scale/rotation写检测、sprite size缓存失效、quad size、实体独立版本、Logic写→Transform→Render缓存看到最新且下帧不重建。

### 3.4 其余系统/债务

- 阶段顺序仍 Logic→Physics→Transform→Render→UI；Register不调用ISystem::Init；CameraSystem只更新primary，RendererSystem取last camera；Render用可写World&，无只读IRenderSystem。R05默认投影未初始化、R06视图乘法顺序、R07 1/2通道纹理格式0、R08 Shader坏源泄漏/不可用对象、R09无相机UBO未修。
- 资源AssetDatabase纯内存随机UUID，无.meta/路径normalize、按pathLoad不检type、解码失败缓存坏ImageAsset、Unload不删Textures；Resource错误语义不是本轮完成项。
- Core/Memory自研引用计数只test；Reflection只test；UI空实现；无音频；无通用脚本层；无多关卡。
- 旧三角形：DrawTriangle忽略position、固定缩放；未与quad统一。单派生CRTP折叠暂缓。

---

## 4. 已完成的清理/债务清单

### 4.1 本轮已完成
- Quad→Sprite统一；`QuadBatch.h/quad.vert/frag`删除；R04白纹理契约/flush回退；真实GL新增Sprite采样/UV/颜色乘法/混合顺序/250精灵drawcalls/多槽/fallback。
- Stats帧累计精确；HUD；Transform版本缓存+模型缓存；RendererSystem矩阵乘法移出并清理旧无意义注释/注释代码；删除无用QuadBatch旧测试并迁移真实入口回归。
- 前几轮仍有效：2D深度关闭、矩阵上传转置、GL4.5、Shutdown GL引用释放、TriangleBatch/SpriteMaterial/DrawCircle死码清理；G1纯C++。

### 4.2 后续（非本轮）
1. 相机契约R06→R05/R09（可加CPU camera tests）；纹理R07与资源生命周期；Shader R08。
2. 若继续简化：CRTP只剩一个派生时可独立折叠（不减少draw）；无消费者ECS Quad/Triangle入口先确认再删；旧Triangle路径是否完全删需决策。
3. CI/Release/benchmark；真实UI内字体/中文可后续再优化，当前HUD ASCII默认字体可读且已验证。
4. 通用脚本系统不重引C#；若未来要脚本先稳定公开API/组件访问并做可复用设计。

---

## 5. 路线图

| 版本 | 目标 | 状态 |
|---|---|---|
| G1 / v0.1.0 | Breakout一局能玩 | **纯C++完成**；无脚本层；打包/Release未做 |
| v0.2.0 | 编辑器鼠标摆关卡试玩 | 未开始：需Scene序列化/共享SceneRenderer/Undo预制体 |
| v0.3.0 | 幸存者1500实体60FPS | 未开始：需空间查询/对象池/基准；本轮仅100容量批次可观测，不宣称性能达标 |
| v0.4.0 | UI编辑器搭开箱界面 | 未开始 |
| v1.0.0 | SLG战棋发布 | 长期目标 |

G1 作为永久回归：默认 Sandbox Breakout 可玩；CPU72+有GPU时GL12均绿；BatchTest以4张真实图片验证500/1000 DrawCalls且TextureBindings分别25/50、4/4图片加载；不得用C#胶水或临时统计假绿。

---

## 6. 开发约定

- Windows+MSVC+CMake+C++20，OpenGL4.5；无dotnet/C#。
- 当前用户要求**不提交**：不要 git commit/push/stash/reset/checkout；多Agent时各写不重叠范围，Lead 审核最终diff并复验。
- 注释少而可信：无用的注释掉旧实现、错缺陷号、重复废话应删；保留不变量/坐标/版本/ABI/使用边界说明。RendererSystem/Renderer2D/Transform注释本轮已精简，不要加回旧材料/TODO。
- Source/ThirdParty不改（imgui现成target可链接）；BambooAssets必须入库；Source/build不入库。
- 改行为同步docs/README"已验证事实"与测试；不虚报GL/dotnet/C#；无GPU标excluded；无性能实测不吹性能提升。

---

## 7. 多 Agent 讨论/执行记录

- 2026-12-20渲染修复试点：架构/验证分离，初稿76退回，修订93通过；测试必须真正触达生产入口。
- 2026-12-21 G1 C#版；2026-12-24用户判定C#只耦合Sandbox无复用→全部移除，10个C#文件/4个宿主接线删，纯C++ BreakoutGame/System保留17tests；Lead清理构建残留/nethost/dotnet及缓存，CTest当时65（现本轮84）。
- 2026-12-24小组讨论批次：架构师/反方/调用侧共识——Breakout本来1 batch；真正重复是Quad与Sprite管线；先helper/清死入口，合并需白纹理契约+GL测试；不混Triangle/CRTP。
- 2026-12-24晚实施：用户批准。渲染Agent统一Quad→Sprite、R04、统计、Transform版本和注释清理；Sandbox UI Agent新增BatchTestApp/ImGui HUD/参数；随后用户要求图片化，复制4张项目自有图片到BatchTest/Assets、经AssetManager真实加载、i%4轮转并白色tint，HUD/日志改为Image Textures及Distinct统计；Lead重建复验84/84、主窗口实测图片网格500→5 drawcalls/TextureBindings25、点击1000→10/50、Breakout回归、文档同步。所有改动未提交。
