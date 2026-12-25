# AGENTS.md

Bamboo 是 Windows-only 的 OpenGL 2D 游戏引擎：C++20（`Source/CMakeLists.txt`）、MSVC/Visual Studio 2022、CMake 3.20+、entt。**没有 C#/dotnet 依赖；此前实验性宿主已整体移除。** 源码注释和提交信息中文。先读 [docs/README.md](docs/README.md)：唯一长期维护文档。本文件只列代理必须知道的当前事实和操作约定。用户已授权提交 `41b3056`（原有累计改动）与 `fix(camera)`（P0），均未 push；**后续提交仍须用户明确同意，不得自行 push/stash/reset/checkout**。

## 构建与验证

从 `Source/` 下执行：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
```

- 产物：`Source/build/bin/Debug/Sandbox.exe`、`Editor.exe`、`BambooTests.exe`、`BambooGLTests.exe`（opt-in）；库 `Source/build/lib/Debug/Bamboo.lib`。无 `.cs/.csproj/Scripts/nethost/runtimeconfig` 产物；禁止恢复 dotnet/nethost/脚本宿主接线。
- `BambooTests` **83** 条 CPU；`BambooGLTests` **16** 条 opt-in（原12 + P0: ECS相机倾斜独立像素、旋转Sprite/Quad、primary选择）。当前主构建缓存 ON：CTest **99/99**；默认 OFF 新构建 **83/83**。无 GPU CI 必须写 “GL tests excluded”，不能假绿。
- 最近验证（2026-12-25，P0 提交 `fix(camera)`）：Debug 构建成功；CTest99/99；无参数 Sandbox 默认 Breakout，发球得分/D移动正常；`--batch-test` 500图片精灵5 DrawCall/25 TextureBindings；独立审查 Agent pass（无 blocker/high/medium），其low测试盲点已补强。每次交付实际复跑，不只引用历史。
- P0 已修/核销旧 R-05/R-06/R-09（默认投影/视图顺序/相机UBO旧描述）；R-07 纹理格式、R-08 Shader失败清理仍未修。当前无 CI、/W4、完整 Release/打包验证。
- `Source/build` 忽略、不入库；LNK1168 先关旧 exe。

## 仓库和目标

- `Source/Bamboo/` → `Bamboo` 静态库：Core、Math、ECS、Physics、Assets、Graphics、GraphicsAPI/OpenGL、Platform、Scene、Game、UI。无 Scripting 模块。
- `Source/Sandbox/BreakoutDemo/`：G1 默认场景，纯 C++ BreakoutGame（权威规则）+BreakoutSystem（输入/snapshot→ECS/标题）+BreakoutApp。保留这份 17 条纯规则回归，不加脚本/外部运行时。
- `Source/Sandbox/BatchTest/`：ImGui 批次压力场景；`Sandbox.exe --batch-test [--batch-sprites N]` 才进入；默认无参数仍 Breakout。BatchTestApp 自定义 Run，不改引擎主循环；默认预创建2000 ECS精灵，可见数可调0..2000。精灵用 `BatchTest/Assets/` 中4张真实图（arrow.png、armor.png、awesomeface.png、container.jpg，均为项目自有图原样复制；通过AssetManager.Load<ImageAsset>加载，默认handle按 i%4 轮转、白色不染色）。Sandbox CMake 注入绝对路径宏 `BAMBOO_BATCH_TEST_ASSET_DIR`（移动仓库需重配）；HUD需显示 Image Textures4/4、Distinct in use、TextureBindings也应随图片槽增加（500默认通常25、1000时50），不要再把测试写成纯色/白纹理精灵。素材复制源为 Source/BambooAssets/Texture2d/同名文件，修改时保持同步。
- `Source/Sandbox/main.cpp`：解析 `--batch-test` / `--batch-sprites N|N`；非法值告警并用默认500；没有参数→Breakout。
- `Source/Editor/` 空壳；`Source/Tests/` CPU/GL tests；`Source/ThirdParty` vendored（含 imgui 1.92.4 target，Sandbox PRIVATE link imgui，仅BatchTest使用）；`Source/BambooAssets` 运行资源。
- `Source/Tests/CMakeLists.txt`：`target_sources(BambooTests PRIVATE .../BreakoutGame.cpp)` 复用纯规则；GL目录从CPU测试排除，`BAMBOO_BUILD_GL_TESTS=ON` 建 `BambooGLTests` label gl；不要恢复 C# deps。

## 构建易踩点

- `Config.in.h` configure 生成 `build/generated/Config.h`，`BAMBOO_ASSET_ROOT` 为绝对路径；移动/克隆/换机重配。Bamboo/Sandbox/Tests glob 带 `CONFIGURE_DEPENDS`，异常时手动重配。
- GoogleTest FetchContent 1.17.0；离线传 `-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=".../googletest-src"`（本机缓存 Source/build/_deps/googletest-src）。
- GL tests需要 GL4.5 隐藏窗口，无GPU不启用；默认OFF不假算进通过。构建/运行请用实际配置，不把 Debug 当 Release。
- `Source/ThirdParty` 不改；必要资源入库；构建产物不入库。

## 当前架构事实（本轮已变，旧文档/旧注释别信）

### 批次与渲染
- **只有一份统一 SpriteBatch 同时处理纯色 Quad 和纹理 Sprite**。`QuadBatch.h`、`quad.vert/frag` 已删除。DrawQuad 以无效 handle+全 UV 提交到同一个 SpriteBatch，白色槽0采样与纯色等价；共享容量100/槽32。不要再新增第二套 QuadBatch/quad shader。
- 直接交错 DrawQuad/DrawSprite 时**绘制顺序=提交顺序**（同一缓冲一次 draw）；RendererSystem 仍 tri→quad→sprite 调用，G1顺序不变。旧“固定先quad后sprite”不再成立。
- `PrimitiveBatch<TDerived,TVertex>` CRTP 仍保留（现主要一个 SpriteBatch 实例），`BatchState.h` 的 PrimitiveBatchCounter/SpriteSlotTable 保留。旧裸数组三角形仍独立容量100、忽略 position/固定缩放；不与 quad/sprite 合并。别在本次小改时顺手改其几何。
- **白纹理契约**：`Renderer2D::Init(ITextureSource*)` 必须非空（无默认参数；传入nullptr触发断言），白纹理由 AssetManager/ITextureSource 持有，Renderer不持有纹理。GetTexture 无效handle应返白纹理；有效但缺失/类型错可返白纹理/ nullptr，Renderer Flush 对 nullptr 查询 GetTexture(AssetHandle{}) 后回退，仍null断言失败，不静默沿用旧纹理。所有绑定仍只走 Texture::Bind(slot)。
- **统计 API**：`Renderer2D::Statistics { DrawCalls,Batches,Sprites,Quads,Triangles,TextureBindings }`，`Renderer2D::GetStatistics()`。BeginScene/InitHeadless清帧统计；StartBatch/NextBatch只清批内状态（不能重置DrawCalls）；仅在真实 DrawIndexed/Bind 后累计。Headless中DrawCalls/Batches表示计划flush，不冒充GL。旧统计只在triangle++/StartBatch重置已删；不要恢复 BatchStatistics 旧机制。
- 2D深度关闭、blend保留；CPU Matrix4 row-major，GPU上传经 `MatrixUpload.h::TransposeForGLUpload` 转置（Renderer2D相机UBO和OpenGLShader::SetMat4）。GL4.5 core hints/校验，shader #version450；Shutdown释放TriangleVAO/VBO/Shader/UBO Ref。
- `InitHeadless` CPU测试接缝保留：配对Shutdown、不支持camera BeginScene；BatchRecord的逻辑Quad/Sprite计数可区分，但实际共用单批/单draw；slot非空统一批时有效。SpriteBatch的100/101、31有效纹理+白槽、已有/无效handle不误换批、底层写前断言都是必须保留回归。
- RendererSystem现在不做矩阵乘法：`SpriteRendererComponent/QuadComponent.GetModelMatrix(transform)` lazily缓存 `worldMatrix*Scale(size)`，按 transform.GetWorldVersion()+size失效；只读const Matrix4&提交。渲染代码/注释清理后仍保留排序旧逻辑：needsSort只在z不全同时；同z随机UUID次键不稳。tri→quad→sprite类型固定序未改；Sprite/Quad rotation.z 已通过 worldMatrix 生效，opacity仍未应用。

### Transform版本缓存
- `TransformComponent` 保留 public position/rotation/scale/localMatrix/worldMatrix；无dirty字段、无旧无定义setter。TransformSystem用已应用输入快照检测直接字段写入；仅NeedsMatrixUpdate时构建 `Translate(position)*RotateZ(rotation.z)*Scale(scale)`（row-major、弧度、CCW正角），当前无层级 world=local；rotation.x/y仅触发版本重建，不进入矩阵。ApplyMatrices递增localVersion并令worldVersion=localVersion；无变化重复Update不递增/不重建。Sprite/Quad model cache经world version自动含旋转。
- `ApplyMatrices` 是唯一版本递增处；不要在外面直接改版本或叠另一套dirty。GetLocalVersion/GetWorldVersion/GetLocalMatrix/GetWorldMatrix 可读。Sprite/Quad缓存以 transform world version和size失效；size直接改也会检测。改/复制缓存字段保持valid/version/snapshot一致。
- `Tests/ECS/TransformCacheTest.cpp` 覆盖首次/无变化/position/scale/rotation.z、rotation.x/y不改变矩阵但递增版本、Sprite/Quad旋转缓存失效、size/多实体/跨阶段。`Tests/Graphics/CameraTest.cpp` 8条覆盖 Camera默认/投影halfHeight/顺序无关/0视口保护、T*Rz*S解析点、CameraSystem完整逆、调度先后、primary选择与Scene默认像素边界。

### 其余
- Scene World/Entity/SystemRegistry等：阶段 Logic10→Physics20→Transform30→Render40→UI100；Register<T>仍不调用ISystem::Init（Physics Init死代码）。P0：CameraSystem::GetPhase=Render，Scene固定先Register<CameraSystem>再RendererSystem，因此两者同在Render按登记顺序Camera→Renderer；依赖登记顺序是已知low后续可改显式pre-render阶段。CameraSystem更新所有相机 `SetView(new view=transform.GetWorldMatrix().Inverse())`；RendererSystem与Scene::GetMainCamera共用SelectMainCamera(primary优先，多primary取最后遍历，无primary回退最后相机)。Camera默认1280x720正交halfHeight360；SetOrthographic(size)=half-height立即重算不覆盖；SetViewportSize含0则忽略保留旧态；Scene显式halfHeight360保持±640/±360像素相机。Perspective未实现(单位阵占位)；非法size/nearfar与奇异scale未校验。资源 UUID仅内存/无.meta/Unload不清m_Textures等旧债仍在。
- BRefPtr/BWeakPtr/Reflection只实验；UI空；无音频；无脚本层。

## 当前优先级/约定
1. 保持 G1纯C++可玩+批次测试可用；CPU83+GL16（有GPU）都要绿；不要再引C#或Sandbox专属脚本。无参数默认Breakout，`--batch-test`才压力测试；已有回归必须保留。
2. P0已修相机/Transform主契约并提交为`fix(camera)`；P1候选：同zorder稳定排序/opacity、R07纹理格式与资源生命周期、1500精灵真实帧耗时基准；R08后置，Scene序列化/编辑器在基础契约稳定后推进。可选：单派生后折叠CRTP（不减少draw，独立做）；清无用三角形入口先确认需求。后续改动仍需用户明确同意才可commit，不要自行push。
3. 注释少而可信：无注释旧代码、错缺陷号、复述废话；本轮已清 RendererSystem/Renderer2D/Transform中旧矩阵/排序无用注释，别加回。
4. 用户要求本轮不提交：不要 commit/push/stash/reset/checkout；多Agent时Lead整合前别让其他人提交。文档状态同改：README/AGENTS/docs README同步事实，不改计划冒充完成。
5. ImGui仅Sandbox BatchTest使用，不改引擎主循环；BatchTestApp关闭时先Shutdown ImGui再Window；HUD统计必须在Scene.Update(EndScene)后读取，UI调整下一帧生效；默认Breakout不受影响。测试图片均在 `Source/Sandbox/BatchTest/Assets/`，不要再改回纯色；加载失败时HUD红色报错、不得假装显示4图OK。
