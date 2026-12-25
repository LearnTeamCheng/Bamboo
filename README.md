# Bamboo

Bamboo 是一个用 **C++20 从零写的 Windows 2D 游戏引擎**，以学习和实用为双目标：MSVC、OpenGL、entt、CMake。当前没有 C#/脚本宿主，游戏与引擎均为纯 C++。

> **当前状态（2026-12-24 核对）：G1 Breakout 可玩切片已完成；2D 四边形/精灵已收敛到统一的带纹理 SpriteBatch；Sandbox 新增 ImGui 批次压力测试场景。**

完整项目文档见 **[docs/README.md](docs/README.md)**。原有累计改动已提交为 `41b3056`，P0 已提交为 `fix(camera)`（均未 push）。

## 现在能做什么

| 模块 | 状态 |
|---|---|
| 窗口 / OpenGL 上下文 | Windows/GLFW，显式请求并校验 OpenGL 4.5 core；纯 C++ 构建不需要 dotnet |
| ECS + SystemRegistry | 部分可用；Transform 现用版本/输入快照缓存，未变化不重建矩阵；Sprite/Quad 的模型矩阵按 transform 版本+size 缓存 |
| 2D 渲染 | DrawQuad 与 DrawSprite 共用同一个 100 图元/32 槽 SpriteBatch；无独立 QuadBatch/quad shader；三角形旧路径仍在；有准确帧级 Statistics |
| 批次测试 / ImGui | `Sandbox.exe --batch-test` 打开 ImGui HUD：可调 0..2000 个精灵，对照实际 DrawCalls/Batches/Sprites/Expected |
| G1 Breakout | 默认 `Sandbox.exe`：纯 C++ 规则驱动，可玩一局（Space 发球、R 重开、A/D 或方向键移拍、3 命/计分/胜负） |
| 资源 | 从 BambooAssets 读图上传；白纹理回退契约本轮已修；UUID/.meta/卸载/灰度等资源债仍在 |
| 脚本系统 | 无通用脚本层；此前 C# 尝试因只耦合 Sandbox、无复用价值已完全移除 |
| 物理 / 场景序列化 / 编辑器 / UI / 音频 | 仍为骨架或未实现；无视频、无音频、无打包 |

**当前实测（2026-12-25，P0 工作树）：** Debug 全目标构建成功；CTest **99/99**（83 条纯 C++ CPU + 16 条真实 GL opt-in）。默认 GL OFF 为 83 条。Sandbox 实测：

- `--batch-test` 默认 500 可见**图片精灵**（4 张真实纹理轮转，启动预创建 2000 ECS 实体，仅切 visible）：HUD `DrawCalls=5, Batches=5, Submitted=500, Expected=5, Saved=495, TextureBindings=25, Batching OK, GL errors=0`，日志确认 4 张图片全部加载。
- 点击 ImGui `1000` 后实时 `DrawCalls=10, Batches=10, Sprites=1000, Expected=10, Saved=990, TextureBindings=50, Batching OK, GL errors=0`；4 张图片通过 32 个纹理槽在同一批内混用。
- 无参数启动 Breakout：READY → Space → 实际 Score 100/Bricks 49/Lives 2 → D 移动成功，默认玩法无回归。
- P0 后真实窗口复验：无参数仍是 Breakout（READY/发球/得分/D 移动），`--batch-test` 仍是 500 图片精灵 / 5 DrawCall / 25 TextureBindings 且网格铺满原视口。

## 构建、运行与批次测试

前置：Windows 10/11、VS2022（C++ 桌面开发）、CMake 3.20+。**不需要 .NET。**

```powershell
cd Source
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
cd build\bin\Debug
.\Sandbox.exe                              # 默认 Breakout
.\Sandbox.exe --batch-test                # ImGui 批次压力测试（默认500可见）
.\Sandbox.exe --batch-test --batch-sprites 300   # 或 --batch-sprites=300
```

ImGui 批次测试 HUD 显示 Visible Sprites / Frame DrawCalls / Batches / Submitted Sprites / Expected DrawCalls / Saved / Texture Bindings / Quads & Triangles / Batching Verdict / FPS / GL errors，以及 `Image Textures: 4 loaded`、已加载文件名和 Distinct textures in use。可用滑块、±100 按钮或预设 300/500/1000/2000 调整。通过标准：`Submitted==Visible` 且 `DrawCalls==Batches==ceil(Visible/100)`（4 张图 <=31 个有效纹理槽，不会额外断批）；界面改动在下一帧统计中反映。

可选真实 GL 测试（默认 OFF；需要 OpenGL 4.5 GPU/驱动）：

```powershell
cmake -S Source -B Source/build -DBAMBOO_BUILD_GL_TESTS=ON
cmake --build Source/build --config Debug
ctest --test-dir Source/build -C Debug --output-on-failure
```

当前主构建已缓存 GL ON → CTest **99**。默认 OFF 的新构建是 83；无 GPU CI 必须如实写 “GL tests excluded”。

注意：`Source/build` 忽略、不入库；资源根路径 `BAMBOO_ASSET_ROOT` configure 时写死为绝对路径，换机器/移动后重配；GoogleTest 由 FetchContent 获取，离线可传 `FETCHCONTENT_SOURCE_DIR_GOOGLETEST`。目前没有 CI、/W4、格式化或完整 Release 验证。

## 本轮关键实现

- **批次收敛**：`QuadBatch.h`、`quad.vert`、`quad.frag` 已删除。`DrawQuad` 以无效 handle+全 UV 提交到同一个 `SpriteBatch`（白色槽0）；纯色输出为 color×white，与旧 quad 等价。四边形与精灵共享容量100/槽32；直接交错调用时绘制顺序=提交顺序（`RendererSystem` 仍按 tri→quad→sprite 调用，G1 原有顺序不变）。`PrimitiveBatch` CRTP 和 `BatchState` 保留，三角形不混入。
- **白纹理契约**：`Renderer2D::Init(ITextureSource*)` 无默认 nullptr；来源必须非空，白纹理仍由 AssetManager/ITextureSource 持有。无效 handle 返回白纹理；Flush 中 `GetTexture` 返回 null 时查询无效句柄回退，仍拿不到则断言，不再沿用旧绑定。纹理所有权没有搬进渲染器。
- **统计**：`Renderer2D::GetStatistics()` 返回本帧 `DrawCalls/Batches/Sprites/Quads/Triangles/TextureBindings`；BeginScene 清帧统计，自动 NextBatch 只清批内状态；DrawCalls 只在真实 DrawIndexed 后累计，TextureBindings 只在实际 Bind 后累计。旧“DrawCalls 每批被重置/只计三角形”的 bug 已修。
- **Transform 版本与缓存**：`TransformComponent` 用输入快照检测直接字段写入，`local/worldVersion` 只在矩阵实际重建时递增；无变化帧 TransformSystem 跳过。`SpriteRendererComponent`/`QuadComponent` 的 `GetModelMatrix` 按 transform world version+size 缓存；`RendererSystem` 不再每帧做 `worldMatrix*Scale`，只读缓存提交。
- **P0 坐标/相机正确性**：TransformSystem 生成 `T(position) * Rz(rotation.z) * S(scale)`（弧度、CCW 正角；rotation.x/y 仅参与变化检测，不进入矩阵）。CameraSystem 在 Render 阶段、Renderer 之前更新所有相机，`view = inverse(camera world)`（含 T/R/S）；`SelectMainCamera` 让 CameraSystem/RendererSystem/Scene::GetMainCamera 统一为 primary 优先、无 primary 回退最后相机。`Camera` 默认构造安全且为 1280×720 正交像素相机；`SetOrthographic(size,..)` 的 size 是 half-height，不再被 viewport 覆盖；0 尺寸 viewport 被忽略并保留上一个有效投影；Scene 显式设 halfHeight360 保持 G1/BatchTest 的 ±640/±360 世界范围。
- **Sandbox**：新增 `Source/Sandbox/BatchTest/BatchTestApp.*` 和测试素材 `Source/Sandbox/BatchTest/Assets/{arrow.png,armor.png,awesomeface.png,container.jpg}`。启动时通过 AssetManager 真正加载 4 张 ImageAsset，精灵按 `i % 4` 轮转贴图、白色不染色。CMake 用 `BAMBOO_BATCH_TEST_ASSET_DIR` 注入测试素材绝对路径（移动/换机需重配）。Sandbox 链接 vendored `imgui`（GLFW+OpenGL3 backend）；默认无参数仍 Breakout，`--batch-test` 才启动 HUD 场景；不改引擎主循环。

## 下一步与残留风险

- 渲染清理仍可继续：CRTP 只有一个具体派生后折叠为单类（机械去重，不减少 draw，应另做）；旧三角形路径（已无游戏消费者）是否彻底删除需产品决定；R-07 1/2 通道纹理、R-08 Shader 失败清理仍在。旧 R-05/R-06/R-09 相机相关项已在 P0 修复/核销（相机 UBO 实际早已存在）。
- CameraSystem 与 RendererSystem 同在 Render phase，目前由 Scene 固定注册顺序（Camera 先）保证正确；若以后允许任意注册顺序，应加显式 pre-render 阶段/系统优先级。Perspective 仍未实现（单位阵占位）；非正 halfHeight/非法 near-far 参数和奇异相机 scale 仍未做输入校验；窗口 resize 仍 no-op。
- TransformSystem 只合成 rotation.z；`dirty` 字段已由版本/快照替代；Sprite/Quad 模型缓存是可变懒计算，组件拷贝默认实现也会复制缓存，改动缓存字段时注意保持一致性。
- 接下来 P1 候选：同 zorder 绘制顺序稳定性/opacity、纹理格式与资源生命周期、1500 精灵真实帧耗时基准；Scene 序列化/最小编辑器应待这些基础契约稳定后推进。
- 渲染统计基于 Renderer2D 的 Flush 路径（当前唯一实际 draw 调用）；`Stats` 是全局静态状态，不面向多线程/多窗口并行。
- G1 没有通用脚本系统；不要重新引入 Sandbox 专属宿主。后续若做脚本，应先稳定引擎公开 API 再设计独立可复用层。

更完整的架构、已知债务和协作记录见 [docs/README.md](docs/README.md)。开发约定见 [AGENTS.md](AGENTS.md)。
